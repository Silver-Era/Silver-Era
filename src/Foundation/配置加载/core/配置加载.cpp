#include "Foundation/配置加载/配置加载.h"

#include <cstdint>
#include <fstream>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "Engine/EngineFoundation/src/detail/methods/路径字符串转换.h"
#include "Engine/EngineFoundation/src/event/Common/事件协议.h"
#include "Engine/EngineFoundation/src/event/Event_Broker/事件中转器.h"
#include "Engine/EngineFoundation/src/event/Event_Terminal/事件终端.h"
#include "Engine/EngineFoundation/src/loader/config/Config_Loader/Common/配置事件.h"
#include "Engine/EngineFoundation/src/loader/config/Config_Loader/配置加载器.h"
#include "Engine/EngineFoundation/src/log/日志系统运行包.h"

#include "Foundation/资产路径/资产路径.h"

namespace Sliver_Era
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
            //中转站接入端口
            terminal->bind(SilverEngine::Port_ID::Broker_Attacher,
                [&broker](const std::string& name, const std::uint64_t& acl_key,
                    std::function<void(std::shared_ptr<SilverEngine::Event>)> receiver)
                {
                    broker.attach(name, acl_key, std::move(receiver));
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
            entry[SilverEngine::event_protocol::field_object] = 接收对象;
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
            //订阅事件标识
            nlohmann::json identifier = nlohmann::json::object();
            identifier[SilverEngine::event_protocol::field_category] = SilverEngine::event_protocol::config;
            identifier[SilverEngine::event_protocol::field_tag] = SilverEngine::event_protocol::load;
            //订阅事件清单
            nlohmann::json subscribed = nlohmann::json::array({ identifier });

            //构造订阅事件
            auto evt = state.接收终端.build("", "",
                SilverEngine::event_protocol::subscribed_events, SilverEngine::event_protocol::add);
            if (evt == nullptr)
            {
                SilverEngine::logger.error("配置：订阅事件构造失败");
                return false;
            }
            //写入目标对象名、权限密钥与订阅清单
            evt->config[SilverEngine::event_protocol::field_object] = 接收对象;
            evt->config[SilverEngine::event_protocol::field_acl_key] = state.接收密钥;
            evt->config[SilverEngine::event_protocol::field_subscribed_events] = subscribed;
            //发送订阅事件
            if (!state.接收终端.send(evt, state.接收密钥))
            {
                SilverEngine::logger.error("配置：订阅事件发送失败");
                return false;
            }
            return true;
        }

        //可信根目录事件发送（目标为引擎配置加载器）
        bool 可信根事件发送(配置模块状态& state, const std::string& route,
            const std::string& directory_text, const char* tag)
        {
            //构造可信根目录事件
            auto evt = state.接收终端.build(接收对象, "Config_Loader",
                SilverEngine::config_event::believed_root, tag);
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
        const std::optional<std::int64_t> key = state.接收终端.key();
        if (!key.has_value())
        {
            SilverEngine::logger.error("配置：接收终端密钥生成失败");
            return false;
        }
        state.接收密钥 = static_cast<std::uint64_t>(key.value());

        //接收终端接收入口（仅收下目标为本模块的配置投递）
        state.接收终端->bind(SilverEngine::Port_ID::Evt_Receiver,
            [](std::shared_ptr<SilverEngine::Event> evt)
            {
                //空事件或非本模块目标则略过
                if (evt == nullptr || evt->receiver != 接收对象)
                    return;
                状态获取().投递结果 = evt->config;
            });

        //接收终端接入中转站
        if (!state.接收终端.attach(接收对象, state.接收密钥))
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
            SilverEngine::event_protocol::load))
            return false;
        //可信根目录卸载（清除缓存与条目标记，便于同进程内重复读取）
        if (!可信根事件发送(state, 动态路由目录名, directory_text,
            SilverEngine::event_protocol::unload))
            return false;

        //若未收到配置投递
        if (state.投递结果.is_null())
            return false;

        receiver = std::move(state.投递结果);
        state.投递结果 = nlohmann::json();
        return true;
    }
}
