#include "Foundation/配置加载/配置加载.h"

#include <cstdint>
#include <chrono>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "Engine/EngineFoundation/src/detail/methods/路径字符串转换.h"
#include "Engine/EngineFoundation/src/event/Common/事件协议.h"
#include "Engine/EngineFoundation/src/event/Event_Broker/事件中转器.h"
#include "Engine/EngineFoundation/src/event/Event_Terminal/事件终端.h"
#include "Engine/EngineFoundation/src/loader/config/Config_Loader/Common/配置事件.h"
#include "Engine/EngineFoundation/src/loader/config/Config_Loader/配置加载器.h"
#include "Engine/EngineFoundation/src/log/日志系统运行包.h"

#include "Foundation/资产路径/资产路径.h"
#include "Foundation/运行日志/运行日志.h"

namespace SilverEra
{
    namespace
    {
        //接收对象名（路由条目与中转站登记名一致）
        constexpr const char* 接收对象 = "白银纪元";
        //动态路由目录名（相对可执行文件目录）
        constexpr const char* 动态路由目录名 = "config_route";
        //动态路由目录路径
        const std::filesystem::path 动态路由目录 = std::filesystem::path(u8"config_route");
        //动态路由文件名
        const std::filesystem::path 动态路由文件 = std::filesystem::path(u8"动态路由.json");

        //配置模块状态
        struct 配置模块状态
        {
            //接收终端
            SilverEngine::Event_Terminal 接收终端{};
            //引擎配置加载器
            SilverEngine::Config_Loader 加载器{};
            //接收终端密钥
            std::uint64_t 接收密钥 = 0;
            //本次投递收到的配置根对象
            nlohmann::json 投递结果{};
            //是否已就绪
            bool 就绪 = false;
        };

        //配置模块状态获取
        配置模块状态& 状态获取(void)
        {
            static 配置模块状态 状态{};
            return 状态;
        }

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

        /*
        配置路径文本化
        位于可执行文件目录内者改写为相对路径，否则保留绝对路径；
        同时给出配置目录文本，供可信根目录登记做路径安全检查。
        */
        bool 路径文本化(const std::filesystem::path& target, std::string& config_text,
            std::string& directory_text)
        {
            //可执行文件目录
            const std::filesystem::path base = 可执行文件目录();
            //目标相对可执行文件目录的路径
            const std::filesystem::path relative = target.lexically_relative(base);
            //目标是否位于可执行文件目录内（首节非父目录返回符号）
            const bool inside = !relative.empty()
                && *relative.begin() != std::filesystem::path(u8"..");

            //位于目录内则以相对路径交给引擎（引擎按可执行文件目录拼接）
            const std::filesystem::path config_path = inside ? relative : target;
            config_text = SilverEngine::detail::path_to_string(config_path);
            directory_text = SilverEngine::detail::path_to_string(config_path.parent_path());

            //配置目录文本缺失则无法登记可信根目录
            if (config_text.empty() || directory_text.empty())
            {
                SilverEngine::logger.error("配置：配置路径无有效目录 {}", config_text);
                return false;
            }
            return true;
        }

        //路由文件写入（单条目：本模块接收对象 × 目标配置文件）
        bool 路由文件写入(const std::filesystem::path& file, const std::string& config_text)
        {
            //路由条目
            nlohmann::json entry = nlohmann::json::object();
            entry[SilverEngine::config_event::field_object] = 接收对象;
            entry[SilverEngine::config_event::field_config_path] = config_text;
            //路由文件内容
            nlohmann::json route = nlohmann::json::object();
            route[SilverEngine::config_event::field_config_routes] =
                nlohmann::json::array({ entry });

            //写入路由文件
            std::ofstream stream(file);
            if (!stream.is_open())
            {
                SilverEngine::logger.error("配置：路由文件写入失败 {}", 路径文本(file));
                return false;
            }
            stream << route.dump(4);
            return static_cast<bool>(stream);
        }

        //订阅事件登记（登记配置投递标识，否则配置事件被中转站丢弃）
        bool 订阅事件登记(配置模块状态& state)
        {
            //中转站身份密钥（订阅管理事件须定向投递）
            const std::optional<std::uint64_t> broker_key = state.接收终端.broker();
            if (!broker_key.has_value())
            {
                SilverEngine::logger.error("配置：中转站身份密钥缺失");
                return false;
            }

            //订阅事件标识
            nlohmann::json identifier = nlohmann::json::object();
            identifier[SilverEngine::event_protocol::field_category] = SilverEngine::config_event::config;
            identifier[SilverEngine::event_protocol::field_tag] = SilverEngine::config_event::load;
            //订阅事件清单
            nlohmann::json subscribed = nlohmann::json::array({ identifier });

            //订阅事件路径（接收者为中转站）
            SilverEngine::Event_Path path{};
            path.receiver = broker_key;
            //构造订阅事件
            auto evt = state.接收终端.build(path,
                SilverEngine::Event_Identity(SilverEngine::event_protocol::subscribed_events,
                    SilverEngine::event_protocol::add));
            if (evt == nullptr)
            {
                SilverEngine::logger.error("配置：订阅事件构造失败");
                return false;
            }
            /*
            写入订阅清单
            用户身份密钥与终端身份密钥由终端发送时自动补入，此处无需填写。
            */
            evt->config[SilverEngine::event_protocol::field_subscribed_events] = subscribed;
            //发送订阅事件
            if (!state.接收终端.send(evt, state.接收密钥))
            {
                SilverEngine::logger.error("配置：订阅事件发送失败");
                return false;
            }
            return true;
        }

        //可信根目录事件发送（组播给订阅该标识的引擎配置加载器）
        bool 可信根事件发送(配置模块状态& state, const std::string& route,
            const std::string& directory_text, const char* tag)
        {
            //构造可信根目录事件（接收者留空即组播）
            auto evt = state.接收终端.build(SilverEngine::Event_Path(),
                SilverEngine::Event_Identity(SilverEngine::config_event::believed_root, tag));
            if (evt == nullptr)
            {
                SilverEngine::logger.error("配置：可信根目录事件构造失败");
                return false;
            }
            //写入索引目录与配置目录
            evt->config[SilverEngine::config_event::field_route] = route;
            evt->config[SilverEngine::config_event::field_config] = directory_text;
            //发送可信根目录事件
            if (!state.接收终端.send(evt, state.接收密钥))
            {
                SilverEngine::logger.error("配置：可信根目录事件发送失败");
                return false;
            }
            return true;
        }

        //配置清单缓存（文件名 → 期望键路径）
        std::map<std::string, std::vector<std::string>> 配置清单缓存{};
        //清单是否已尝试加载（只尝试一次）
        bool 清单已加载 = false;
        //清单读取中的递归保护
        bool 清单读取中 = false;

        /*
        键路径收集
        对象递归展开为「组.键」，数组与标量按叶子记录；
        数组下标不进清单，避免列表型配置（按键映射、配方）产生动态键。
        */
        void 键路径收集(const nlohmann::json& node, const std::string& prefix,
            std::vector<std::string>& out)
        {
            //非对象即叶子
            if (!node.is_object())
            {
                out.push_back(prefix);
                return;
            }
            for (auto it = node.begin(); it != node.end(); ++it)
            {
                const std::string path = prefix.empty() ? it.key() : prefix + "." + it.key();
                键路径收集(it.value(), path, out);
            }
        }

        //键列表摘要（最多展示 8 项，其余省略）
        std::string 键摘要(const std::vector<std::string>& keys)
        {
            std::string text;
            const std::size_t limit = keys.size() < 8 ? keys.size() : 8;
            for (std::size_t index = 0; index < limit; ++index)
            {
                if (index > 0)
                    text += "、";
                text += keys[index];
            }
            //超出部分以省略号收尾
            if (keys.size() > limit)
                text += "…";
            return text;
        }

        //配置清单加载（惰性一次；清单缺失时缓存保持为空）
        void 配置清单加载(void)
        {
            //只尝试一次
            if (清单已加载)
                return;
            清单已加载 = true;

            //读取清单文件（置递归保护，避免清单自身触发核对）
            nlohmann::json root;
            清单读取中 = true;
            const bool ok = 配置读取(
                资产路径(std::filesystem::path(u8"config/配置清单.json")), root);
            清单读取中 = false;
            if (!ok || !root.is_object())
            {
                日志警告("配置核对：配置清单.json 缺失或非法，跳过键核对");
                return;
            }

            //逐文件收集期望键
            for (auto it = root.begin(); it != root.end(); ++it)
            {
                std::vector<std::string> keys;
                if (it.value().is_array())
                {
                    for (const nlohmann::json& item : it.value())
                    {
                        if (item.is_string())
                            keys.push_back(item.get<std::string>());
                    }
                }
                //空清单项视为未登记
                if (!keys.empty())
                    配置清单缓存[it.key()] = std::move(keys);
            }
            日志信息("配置核对：清单已加载（{} 份配置）", 配置清单缓存.size());
        }
    }

    void 配置模块接线(SilverEngine::Event_Broker& broker)
    {
        配置模块状态& state = 状态获取();

        //接收终端：接入端口与发送端口
        端口绑定(state.接收终端, broker);
        //配置加载器终端：接入端口与发送端口
        端口绑定(state.加载器.event_terminal, broker);
    }

    bool 配置模块初始化(void)
    {
        配置模块状态& state = 状态获取();
        //重复初始化直接返回
        if (state.就绪)
            return true;

        //接收终端密钥生成
        const std::optional<std::uint64_t> key = state.接收终端.key();
        if (!key.has_value())
        {
            SilverEngine::logger.error("配置：接收终端密钥生成失败");
            return false;
        }
        state.接收密钥 = key.value();

        //接收终端接收入口（仅收下目标为本模块的配置投递）
        state.接收终端->bind(SilverEngine::Port_ID::Evt_Receiver,
            [](std::shared_ptr<SilverEngine::Event> evt)
            {
                //空事件则略过
                if (evt == nullptr)
                    return;
                //取载荷目标对象名（配置投递已改为组播，接收方按载荷过滤）
                const auto object = evt->config.find(SilverEngine::config_event::field_object);
                //非本模块目标则略过
                if (object == evt->config.end() || !object->is_string() ||
                    object->get<std::string>() != 接收对象)
                    return;
                //剔除投递语义字段与终端发送时注入的身份密钥，只保留配置本体
                evt->config.erase(SilverEngine::config_event::field_object);
                evt->config.erase(SilverEngine::event_protocol::field_user_key);
                evt->config.erase(SilverEngine::event_protocol::field_terminal_key);
                状态获取().投递结果 = evt->config;
            }, state.接收密钥);

        //接收终端接入中转站（取回中转站分配的用户身份密钥）
        const std::optional<std::uint64_t> user_key = state.接收终端.attach(state.接收密钥);
        if (!user_key.has_value())
        {
            SilverEngine::logger.error("配置：接收终端接入失败");
            return false;
        }

        //订阅配置投递事件标识
        if (!订阅事件登记(state))
            return false;

        //配置加载器接入（终端端口已由 配置模块接线 接好）
        state.加载器.attach();

        state.就绪 = true;
        SilverEngine::logger.info("配置：引擎配置加载器已接入");
        return true;
    }

    void 配置模块关闭(void)
    {
        配置模块状态& state = 状态获取();
        //未就绪无需清理
        if (!state.就绪)
            return;

        state.投递结果 = nlohmann::json();
        state.就绪 = false;
    }

    bool 配置读取(const std::filesystem::path& path, nlohmann::json& receiver)
    {
        receiver = nlohmann::json();

        //确保配置模块已就绪
        if (!配置模块初始化())
            return false;
        配置模块状态& state = 状态获取();

        //绝对化目标配置文件路径
        std::filesystem::path target = path;
        if (target.is_relative())
            target = 可执行文件目录() / target;

        //配置路径与配置目录文本
        std::string config_text;
        std::string directory_text;
        if (!路径文本化(target, config_text, directory_text))
            return false;

        //动态路由目录与路由文件路径
        const std::filesystem::path route_directory = 可执行文件目录() / 动态路由目录;
        if (!目录确保(route_directory))
        {
            SilverEngine::logger.error("配置：路由目录创建失败 {}", 路径文本(route_directory));
            return false;
        }
        const std::filesystem::path route_file = route_directory / 动态路由文件;

        //写入动态路由文件
        if (!路由文件写入(route_file, config_text))
            return false;

        //清空上次投递结果
        state.投递结果 = nlohmann::json();

        //可信根目录加载（引擎扫描路由文件并投递配置）
        if (!可信根事件发送(state, 动态路由目录名, directory_text,
            SilverEngine::config_event::load))
            return false;
        //可信根目录卸载（清除缓存与条目标记，便于同进程内重复读取）
        if (!可信根事件发送(state, 动态路由目录名, directory_text,
            SilverEngine::config_event::unload))
            return false;

        //若未收到配置投递
        if (state.投递结果.is_null())
            return false;

        receiver = std::move(state.投递结果);
        state.投递结果 = nlohmann::json();
        //配置核对（缺键/未知键报告）
        配置核对(target, receiver);
        return true;
    }

    void 配置核对(const std::filesystem::path& config_path, const nlohmann::json& root)
    {
        //清单自身读取期间不核对（避免递归）
        if (清单读取中 || !root.is_object())
            return;
        //文件名即清单键
        const std::string name = 路径文本(config_path.filename());
        if (name == "配置清单.json")
            return;

        //惰性加载清单
        配置清单加载();
        const auto entry = 配置清单缓存.find(name);
        //未登记的文件不核对
        if (entry == 配置清单缓存.end())
            return;

        //实际键集合
        std::vector<std::string> actual;
        键路径收集(root, "", actual);
        const std::set<std::string> actual_set(actual.begin(), actual.end());
        const std::set<std::string> expect_set(entry->second.begin(), entry->second.end());

        //缺失键：清单有而配置没有
        std::vector<std::string> missing;
        for (const std::string& key : entry->second)
        {
            if (!actual_set.count(key))
                missing.push_back(key);
        }
        //未知键：配置有而清单没有
        std::vector<std::string> extra;
        for (const std::string& key : actual_set)
        {
            if (!expect_set.count(key))
                extra.push_back(key);
        }

        //键齐全
        if (missing.empty() && extra.empty())
        {
            日志信息("配置核对：{} 键齐全（{} 项）", name, entry->second.size());
            return;
        }
        //缺键：缺失字段会静默回落默认值，必须显式提示
        if (!missing.empty())
            日志警告("配置核对：{} 缺少 {} 项（{}）", name, missing.size(), 键摘要(missing));
        //未知键：多半是拼写错误，不会生效
        if (!extra.empty())
            日志警告("配置核对：{} 多出 {} 项（{}）", name, extra.size(), 键摘要(extra));
    }

    void 配置监视::路径设置(const std::filesystem::path& path)
    {
        监视路径 = path;
        文件时间 = std::filesystem::file_time_type{};
        已记录 = false;
        存在 = false;
        缺失过 = false;
        累计 = 0.0f;
    }

    void 配置监视::记录(void)
    {
        std::error_code ec;
        const std::filesystem::file_time_type write_time =
            std::filesystem::last_write_time(监视路径, ec);
        存在 = !ec;
        已记录 = 存在;
        缺失过 = false;
        if (存在)
            文件时间 = write_time;
    }

    bool 配置监视::变更检测(float dt)
    {
        //路径未设置
        if (监视路径.empty())
            return false;

        //限制到每秒一次
        累计 += dt;
        if (累计 < 1.0f)
            return false;
        累计 = 0.0f;

        //读取当前文件时间
        std::error_code ec;
        const std::filesystem::file_time_type write_time =
            std::filesystem::last_write_time(监视路径, ec);

        //文件不可读：标记缺失并清除记录，恢复可读时报告一次变更
        if (ec)
        {
            存在 = false;
            已记录 = false;
            缺失过 = true;
            return false;
        }
        存在 = true;

        //首次读取仅记录；若刚经历缺失则报告一次变更
        if (!已记录)
        {
            文件时间 = write_time;
            已记录 = true;
            if (缺失过)
            {
                缺失过 = false;
                return true;
            }
            return false;
        }

        //时间未变化
        if (write_time == 文件时间)
            return false;

        //记录新时间并报告变更
        文件时间 = write_time;
        return true;
    }

    bool 配置监视::文件存在(void) const
    {
        return 存在;
    }

    const std::filesystem::path& 配置监视::路径获取(void) const
    {
        return 监视路径;
    }

    bool 配置监视自检运行(void)
    {
        //自检项检查
        const auto 检查 = [](bool condition, const char* name)
        {
            //失败项单独留痕
            if (!condition)
                日志错误("配置监视自检：{} 失败", name);
            return condition;
        };

        //临时目录
        std::error_code ec;
        const std::filesystem::path directory = std::filesystem::temp_directory_path(ec);
        if (ec)
        {
            日志错误("配置监视自检：临时目录不可用");
            return false;
        }
        const std::filesystem::path path = directory / u8"silverera_配置监视_测试.json";

        //写入初版文件
        {
            std::ofstream stream(path, std::ios::binary | std::ios::trunc);
            stream << "{}";
        }

        bool ok = true;
        配置监视 monitor;
        monitor.路径设置(path);
        monitor.记录();

        //未修改不报告变更
        ok = 检查(!monitor.变更检测(1.0f) && monitor.文件存在(), "未修改不报告") && ok;

        //不足一秒不检测
        {
            std::ofstream stream(path, std::ios::binary | std::ios::trunc);
            stream << "{\"a\":1}";
        }
        ok = 检查(!monitor.变更检测(0.5f), "不足一秒不检测") && ok;

        //修改后报告变更（等待文件时间粒度）
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        {
            std::ofstream stream(path, std::ios::binary | std::ios::trunc);
            stream << "{\"a\":2}";
        }
        ok = 检查(monitor.变更检测(1.0f), "修改后报告变更") && ok;

        //文件缺失不报告变更
        std::filesystem::remove(path, ec);
        ok = 检查(!monitor.变更检测(1.0f) && !monitor.文件存在(), "缺失不报告") && ok;

        //文件恢复报告一次变更
        {
            std::ofstream stream(path, std::ios::binary | std::ios::trunc);
            stream << "{\"a\":3}";
        }
        ok = 检查(monitor.变更检测(1.0f), "恢复后报告变更") && ok;

        //清理临时文件
        std::filesystem::remove(path, ec);
        日志信息("配置监视自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
