#include "System/输入/游戏输入.h"

#include <functional>
#include <optional>
#include <utility>

#include <nlohmann/json.hpp>

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "Engine/EngineFoundation/src/event/Common/事件协议.h"
//平台窗口与输入聚合器（原始键盘 / 指针帧发布者）
#include "Engine/EngineSystem/src/platform/平台窗口.h"
#include "Engine/EngineSystem/src/input/aggregator/输入聚合.h"

namespace SilverEra
{
    namespace
    {
        /*
        终端端口绑定
        把终端的接入端口与发送端口接到主循环持有的总线；接收端口由各系统 attach 时自行登记。
        */
        void 端口绑定(SilverEngine::Event_Terminal& terminal, SilverEngine::Event_Broker& broker)
        {
            //中转站接入端口（转交中转站处理并回传接入应答）
            terminal->bind(SilverEngine::Port_ID::Broker_Attacher,
                [&broker](std::shared_ptr<SilverEngine::Event> attach_info,
                    std::function<void(std::shared_ptr<SilverEngine::Event>)> receiver)
                {
                    return broker.attach(std::move(attach_info), std::move(receiver));
                });
            //单事件发送端口
            terminal->bind(SilverEngine::Port_ID::Evt_Sender,
                [&broker](std::shared_ptr<SilverEngine::Event> evt)
                {
                    broker.receive(std::move(evt));
                });
        }
    }

    void 游戏输入::接线(SilverEngine::Renderer* renderer, SilverEngine::Event_Broker& broker)
    {
        //空渲染器无法取得渲染层终端
        if (renderer == nullptr)
        {
            SilverEngine::logger.error("游戏输入：渲染器为空，无法接线");
            return;
        }

        //渲染层输入事件桥终端
        SilverEngine::Event_Terminal* renderer_terminal = renderer->ui().input_event_terminal();
        if (renderer_terminal != nullptr)
            端口绑定(*renderer_terminal, broker);
        //游戏侧终端、焦点系统、输入管理器
        端口绑定(事件终端, broker);
        端口绑定(焦点.event_terminal, broker);
        端口绑定(输入管理器.event_terminal, broker);
        /*
        平台输入聚合器终端（原始键盘 / 指针帧发布者）
        未绑定端口时聚合器无法接入中转站，Input/Raw 永不发布，键鼠将全部无响应。
        */
        if (SilverEngine::Platform_Window* window = renderer->platform_window())
        {
            if (SilverEngine::Input_Aggregator* aggregator = window->input_aggregator())
                端口绑定(aggregator->event_terminal, broker);
        }
    }

    bool 游戏输入::初始化(SilverEngine::Renderer* renderer)
    {
        //空渲染器拒绝
        if (renderer == nullptr)
        {
            SilverEngine::logger.error("游戏输入：渲染器为空");
            return false;
        }

        //重复初始化直接返回
        if (ready)
            return true;
        this->renderer = renderer;

        //渲染层输入事件桥接入（终端端口已由 接线 接好）
        if (!renderer->ui().input_system_attach())
        {
            SilverEngine::logger.error("游戏输入：渲染层输入事件桥接入失败");
            return false;
        }

        //游戏侧事件终端接入（用于创建对象与焦点请求）
        const std::optional<std::int64_t> key = 事件终端.key();
        if (!key.has_value())
        {
            SilverEngine::logger.error("游戏输入：游戏侧终端密钥生成失败");
            return false;
        }
        事件密钥 = key.value();
        //接收端口：语义输入事件由引擎内部消费，本作只做订阅登记，收到即丢弃
        事件终端->bind(SilverEngine::Port_ID::Evt_Receiver,
            [](std::shared_ptr<SilverEngine::Event>) {}, 事件密钥);

        //游戏侧终端接入中转站（取回中转站分配的用户身份密钥）
        if (!事件终端.attach(事件密钥).has_value())
        {
            SilverEngine::logger.error("游戏输入：游戏侧终端接入失败");
            return false;
        }

        //焦点系统接入
        if (!焦点.attach())
        {
            SilverEngine::logger.error("游戏输入：焦点系统接入失败");
            return false;
        }

        //输入管理器接入
        if (!输入管理器.attach())
        {
            SilverEngine::logger.error("游戏输入：输入管理器接入失败");
            return false;
        }

        //平台输入聚合器接入（原始帧经中转站组播，键鼠输入链路起点）
        if (SilverEngine::Platform_Window* window = renderer->platform_window())
        {
            if (SilverEngine::Input_Aggregator* aggregator = window->input_aggregator())
            {
                if (aggregator->attach())
                    SilverEngine::logger.info("游戏输入：平台输入聚合器已接入");
                else
                    SilverEngine::logger.warn("游戏输入：平台输入聚合器接入失败（键鼠可能无响应）");
            }
        }

        //原始输入订阅（Input/Raw 为组播，未订阅时中转器会逐帧报「订阅者不存在」）
        {
            //中转站身份密钥（订阅管理事件须定向投递）
            const std::optional<std::uint64_t> broker_key = 事件终端.broker();
            if (!broker_key.has_value())
            {
                SilverEngine::logger.error("游戏输入：中转站身份密钥缺失");
                return false;
            }

            nlohmann::json identifiers = nlohmann::json::array();
            nlohmann::json identifier = nlohmann::json::object();
            for (const char* tag : { "Raw", "Forward", "AxisState" })
            {
                nlohmann::json item = nlohmann::json::object();
                item[SilverEngine::event_protocol::field_category] = "Input";
                item[SilverEngine::event_protocol::field_tag] = tag;
                identifiers.push_back(item);
            }

            //订阅事件路径（接收者为中转站）
            SilverEngine::Event_Path path{};
            path.receiver = broker_key;
            auto subscribe_evt = 事件终端.build(path,
                SilverEngine::Event_Identity(SilverEngine::event_protocol::subscribed_events,
                    SilverEngine::event_protocol::add));
            if (subscribe_evt == nullptr)
            {
                SilverEngine::logger.error("游戏输入：原始输入订阅事件构造失败");
                return false;
            }
            /*
            写入订阅清单
            用户身份密钥与终端身份密钥由终端发送时自动补入，此处无需填写。
            */
            subscribe_evt->config[SilverEngine::event_protocol::field_subscribed_events] = identifiers;
            if (!事件终端.send(subscribe_evt, 事件密钥))
            {
                SilverEngine::logger.error("游戏输入：原始输入订阅事件发送失败");
                return false;
            }
        }

        //创建玩家映射对象并转移焦点
        映射配置.默认填充();
        const std::filesystem::path mapping_path = 映射配置默认路径();
        映射监视.路径设置(mapping_path);
        if (映射配置加载(mapping_path, 映射配置))
        {
            映射已加载 = true;
            映射监视.记录();
        }
        else
            映射缺失告警 = true;
        if (!对象创建() || !焦点转移())
        {
            SilverEngine::logger.error("游戏输入：玩家输入对象建立失败");
            return false;
        }
        //立即应用焦点转移，保证首帧前即可查询输入
        焦点.frame_begin();

        ready = true;
        SilverEngine::logger.info("游戏输入：已接入（主对象 {}）", 焦点.current_main_get());
        return true;
    }

    void 游戏输入::关闭(void)
    {
        //未接入无需清理
        if (!ready)
            return;

        //退出渲染层输入事件桥
        if (renderer != nullptr)
            renderer->ui().input_system_detach();
        ready = false;
    }

    bool 游戏输入::可用(void) const
    {
        return ready;
    }

    void 游戏输入::帧首(void)
    {
        //应用上一帧登记的焦点转移
        if (ready)
            焦点.frame_begin();
    }

    void 游戏输入::热重载更新(float dt)
    {
        //未接入不检查
        if (!ready)
            return;

        //配置变更检测（内部限频到每秒一次）
        const bool changed = 映射监视.变更检测(dt);

        //文件不存在只告警一次
        if (!映射监视.文件存在())
        {
            if (!映射缺失告警)
            {
                SilverEngine::logger.warn("游戏输入：映射文件不存在，继续使用当前配置");
                映射缺失告警 = true;
            }
            return;
        }
        映射缺失告警 = false;

        //修改时间未变化则跳过
        if (!changed)
            return;

        //重新加载并下发
        if (映射重载())
            SilverEngine::logger.info("游戏输入：键位配置已热重载");
    }

    bool 游戏输入::映射重载(void)
    {
        //读取新配置（失败保留旧配置）
        输入映射配置 loaded;
        if (!映射配置加载(映射配置默认路径(), loaded))
            return false;
        映射配置 = std::move(loaded);

        //构造重载事件
        const nlohmann::json json = 映射配置转JSON(映射配置);
        auto evt = 事件终端.build(SilverEngine::Event_Identity(
            SilverEngine::input_event::category, SilverEngine::input_event::reload));
        if (!evt)
        {
            SilverEngine::logger.error("游戏输入：重载事件构造失败");
            return false;
        }
        evt->config[SilverEngine::input_event::field_object] = 玩家输入对象;
        evt->config["mapping"] = json["mapping"];
        evt->config["axes"] = json["axes"];
        return 事件终端.send(evt, 事件密钥);
    }

    手柄状态 游戏输入::手柄状态获取(void) const
    {
        //占位：当前不读取手柄
        return 手柄状态{};
    }

    bool 游戏输入::输入启用设置(bool enabled)
    {
        //未接入不处理
        if (!ready)
            return false;

        //构造重载事件，仅更新能力位
        auto evt = 事件终端.build(SilverEngine::Event_Identity(
            SilverEngine::input_event::category, SilverEngine::input_event::reload));
        if (!evt)
        {
            SilverEngine::logger.error("游戏输入：启用事件构造失败");
            return false;
        }
        evt->config[SilverEngine::input_event::field_object] = 玩家输入对象;
        evt->config[SilverEngine::input_event::field_enabled] = enabled;
        return 事件终端.send(evt, 事件密钥);
    }

    bool 游戏输入::键按住(SilverEngine::Input_Key key) const
    {
        //未接入视为未按住
        if (!ready)
            return false;
        return 输入管理器.key_held_get(key);
    }

    bool 游戏输入::指针增量(float& dx, float& dy) const
    {
        dx = 0.0f;
        dy = 0.0f;
        //未接入返回假
        if (!ready)
            return false;
        //取引擎输入管理器缓存的指针快照
        const SilverEngine::Input_Cursor_Snapshot cursor = 输入管理器.cursor_get();
        dx = static_cast<float>(cursor.dx);
        dy = static_cast<float>(cursor.dy);
        return true;
    }

    float 游戏输入::轴值(const char* axis) const
    {
        //未接入返回零
        if (!ready || axis == nullptr)
            return 0.0f;
        return static_cast<float>(输入管理器.object_axis_value_get(玩家输入对象, axis));
    }

    const std::string& 游戏输入::主对象获取(void) const
    {
        return 焦点.current_main_get();
    }

    bool 游戏输入::映射配置已加载(void) const
    {
        return 映射已加载;
    }

    bool 游戏输入::对象创建(void)
    {
        using Json = nlohmann::json;

        // 外部配置（缺省已填默认值）
        Json config = 映射配置转JSON(映射配置);
        config["name"] = 玩家输入对象;

        //构造创建事件并发送
        auto evt = 事件终端.build(SilverEngine::Event_Identity(
            SilverEngine::input_event::category, SilverEngine::input_event::create));
        if (!evt)
        {
            SilverEngine::logger.error("游戏输入：创建事件构造失败");
            return false;
        }
        evt->config = config;
        return 事件终端.send(evt, 事件密钥);
    }

    bool 游戏输入::焦点转移(void)
    {
        //构造鼠标焦点事件（目标为玩家对象，接收方按载荷对象名过滤）
        auto evt = 事件终端.build(SilverEngine::Event_Identity(
            SilverEngine::input_event::category, SilverEngine::input_event::mouse_focus));
        if (!evt)
        {
            SilverEngine::logger.error("游戏输入：焦点事件构造失败");
            return false;
        }
        evt->config[SilverEngine::input_event::field_object] = 玩家输入对象;
        return 事件终端.send(evt, 事件密钥);
    }
}
