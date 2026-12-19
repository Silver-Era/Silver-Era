#include "Foundation/应用配置/应用配置.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string_view>

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "Foundation/配置加载/配置加载.h"
#include "Foundation/资产路径/资产路径.h"

namespace SilverEra
{
    namespace
    {
        //JSON 类型别名
        using Json = nlohmann::json;

        //字段读取结果
        enum class 读取结果
        {
            缺失,
            非法,
            成功
        };

        /*
        读取无符号整数参数
        成功时写入 out 并返回真；缺失或非法返回假。
        */
        bool 参数读取无符号(int argc, char** argv, int& index, std::uint64_t& out)
        {
            //缺少参数值
            if (index + 1 >= argc)
                return false;

            //解析十进制无符号整数
            const char* text = argv[index + 1];
            char* end = nullptr;
            const unsigned long long value = std::strtoull(text, &end, 10);
            //非法或空串
            if (end == text || *end != '\0')
                return false;

            out = static_cast<std::uint64_t>(value);
            ++index;
            return true;
        }

        /*
        读取浮点参数
        成功时写入 out 并返回真；缺失或非法返回假。
        */
        bool 参数读取浮点(int argc, char** argv, int& index, float& out)
        {
            //缺少参数值
            if (index + 1 >= argc)
                return false;

            //解析十进制浮点
            const char* text = argv[index + 1];
            char* end = nullptr;
            const float value = std::strtof(text, &end);
            //非法、空串或非有限值
            if (end == text || *end != '\0' || !std::isfinite(value))
                return false;

            out = value;
            ++index;
            return true;
        }

        /*
        读取文本参数
        成功时写入 out 并返回真；缺失返回假。
        */
        bool 参数读取文本(int argc, char** argv, int& index, std::string& out)
        {
            //缺少参数值
            if (index + 1 >= argc)
                return false;

            out = argv[index + 1];
            ++index;
            return !out.empty();
        }

        //路径转 UTF-8 文本（日志用）复用 资产路径 模块

        //字段：无符号整数
        读取结果 取无符号(const Json& object, const char* key,
            std::uint64_t minimum, std::uint64_t maximum, std::uint64_t& out)
        {
            if (!object.contains(key))
                return 读取结果::缺失;
            if (!object[key].is_number())
                return 读取结果::非法;

            const double value = object[key].get<double>();
            //要求整数且在区间内
            if (value < static_cast<double>(minimum) || value > static_cast<double>(maximum)
                || std::floor(value) != value)
                return 读取结果::非法;

            out = static_cast<std::uint64_t>(value);
            return 读取结果::成功;
        }

        //字段：浮点数
        读取结果 取浮点(const Json& object, const char* key,
            float minimum, float maximum, float& out)
        {
            if (!object.contains(key))
                return 读取结果::缺失;
            if (!object[key].is_number())
                return 读取结果::非法;

            const float value = object[key].get<float>();
            if (!(value >= minimum && value <= maximum))
                return 读取结果::非法;

            out = value;
            return 读取结果::成功;
        }

        //字段：布尔
        读取结果 取布尔(const Json& object, const char* key, bool& out)
        {
            if (!object.contains(key))
                return 读取结果::缺失;
            if (!object[key].is_boolean())
                return 读取结果::非法;

            out = object[key].get<bool>();
            return 读取结果::成功;
        }

        //字段：非空文本
        读取结果 取文本(const Json& object, const char* key, std::string& out)
        {
            if (!object.contains(key))
                return 读取结果::缺失;
            if (!object[key].is_string())
                return 读取结果::非法;

            const std::string value = object[key].get<std::string>();
            if (value.empty() || value.size() > 128)
                return 读取结果::非法;

            out = value;
            return 读取结果::成功;
        }

        //字段：浮点数组
        读取结果 取浮点数组(const Json& object, const char* key,
            float* out, std::size_t count, float minimum, float maximum)
        {
            if (!object.contains(key))
                return 读取结果::缺失;
            if (!object[key].is_array() || object[key].size() != count)
                return 读取结果::非法;

            for (std::size_t index = 0; index < count; ++index)
            {
                const Json& item = object[key][index];
                if (!item.is_number())
                    return 读取结果::非法;
                const float value = item.get<float>();
                if (!(value >= minimum && value <= maximum))
                    return 读取结果::非法;
                out[index] = value;
            }
            return 读取结果::成功;
        }
    }

    bool 配置加载(应用配置& config, const std::filesystem::path& path)
    {
        //经引擎配置加载器投递读取配置
        nlohmann::json root;
        if (!配置读取(path, root))
        {
            SilverEngine::logger.warn("配置：未找到或投递失败 {}，使用默认值", 路径文本(path));
            return false;
        }

        return 配置应用(config, root, 路径文本(path));
    }

    bool 配置应用(应用配置& config, const nlohmann::json& root, const std::string& 来源)
    {
        //根节点必须是对象
        if (!root.is_object())
        {
            SilverEngine::logger.warn("配置：根节点不是对象（{}），使用默认值", 来源);
            return false;
        }

        //窗口
        if (root.contains("窗口") && root["窗口"].is_object())
        {
            const Json& section = root["窗口"];
            std::uint64_t number = 0;
            if (取无符号(section, "宽度", 320, 16384, number) == 读取结果::成功)
                config.窗口宽度 = static_cast<std::uint32_t>(number);
            else if (取无符号(section, "宽度", 320, 16384, number) == 读取结果::非法)
                SilverEngine::logger.warn("配置：窗口.宽度 非法，保留默认值");

            if (取无符号(section, "高度", 240, 16384, number) == 读取结果::成功)
                config.窗口高度 = static_cast<std::uint32_t>(number);
            else if (取无符号(section, "高度", 240, 16384, number) == 读取结果::非法)
                SilverEngine::logger.warn("配置：窗口.高度 非法，保留默认值");

            std::string title;
            if (取文本(section, "标题", title) == 读取结果::成功)
                config.窗口标题 = title;
            else if (取文本(section, "标题", title) == 读取结果::非法)
                SilverEngine::logger.warn("配置：窗口.标题 非法，保留默认值");

            bool vsync = true;
            if (取布尔(section, "垂直同步", vsync) == 读取结果::成功)
                config.垂直同步 = vsync;
            else if (取布尔(section, "垂直同步", vsync) == 读取结果::非法)
                SilverEngine::logger.warn("配置：窗口.垂直同步 非法，保留默认值");
        }

        //渲染
        if (root.contains("渲染") && root["渲染"].is_object())
        {
            const Json& section = root["渲染"];
            std::uint64_t number = 0;

            const 读取结果 msaa = 取无符号(section, "多重采样", 1, 8, number);
            if (msaa == 读取结果::成功
                && (number == 1 || number == 2 || number == 4 || number == 8))
                config.多重采样 = static_cast<std::uint32_t>(number);
            else if (msaa == 读取结果::非法
                || (msaa == 读取结果::成功 && number != 1 && number != 2 && number != 4 && number != 8))
                SilverEngine::logger.warn("配置：渲染.多重采样 仅支持 1/2/4/8，保留默认值");

            const 读取结果 fps = 取无符号(section, "帧率上限", 0, 1000, number);
            if (fps == 读取结果::成功)
                config.帧率上限 = static_cast<std::uint32_t>(number);
            else if (fps == 读取结果::非法)
                SilverEngine::logger.warn("配置：渲染.帧率上限 非法，保留默认值");
        }

        //模拟
        if (root.contains("模拟") && root["模拟"].is_object())
        {
            const Json& section = root["模拟"];
            std::uint64_t number = 0;

            const 读取结果 rate = 取无符号(section, "逻辑帧率", 20, 240, number);
            if (rate == 读取结果::成功)
                config.逻辑帧率 = number;
            else if (rate == 读取结果::非法)
                SilverEngine::logger.warn("配置：模拟.逻辑帧率 非法，保留默认值");

            const 读取结果 catchup = 取无符号(section, "最大追赶步数", 1, 20, number);
            if (catchup == 读取结果::成功)
                config.最大追赶步数 = number;
            else if (catchup == 读取结果::非法)
                SilverEngine::logger.warn("配置：模拟.最大追赶步数 非法，保留默认值");
        }

        //相机
        if (root.contains("相机") && root["相机"].is_object())
        {
            const Json& section = root["相机"];
            float values[3] = {};
            if (取浮点数组(section, "位置", values, 3, -100000.0f, 100000.0f) == 读取结果::成功)
                std::memcpy(config.相机位置, values, sizeof(values));
            else if (取浮点数组(section, "位置", values, 3, -100000.0f, 100000.0f) == 读取结果::非法)
                SilverEngine::logger.warn("配置：相机.位置 非法，保留默认值");

            if (取浮点数组(section, "注视", values, 3, -100000.0f, 100000.0f) == 读取结果::成功)
                std::memcpy(config.相机注视, values, sizeof(values));
            else if (取浮点数组(section, "注视", values, 3, -100000.0f, 100000.0f) == 读取结果::非法)
                SilverEngine::logger.warn("配置：相机.注视 非法，保留默认值");

            //视场角按度读取，内部存弧度
            float fov_deg = 60.0f;
            if (取浮点(section, "视场角", 10.0f, 120.0f, fov_deg) == 读取结果::成功)
                config.相机视场角 = fov_deg * 0.017453292f;
            else if (取浮点(section, "视场角", 10.0f, 120.0f, fov_deg) == 读取结果::非法)
                SilverEngine::logger.warn("配置：相机.视场角 非法，保留默认值");

            float near_plane = config.相机近平面;
            float far_plane = config.相机远平面;
            if (取浮点(section, "近平面", 0.001f, 10000.0f, near_plane) == 读取结果::成功)
                config.相机近平面 = near_plane;
            if (取浮点(section, "远平面", 0.1f, 1000000.0f, far_plane) == 读取结果::成功)
                config.相机远平面 = far_plane;
            //近远平面交叉校验
            if (!(config.相机远平面 > config.相机近平面))
            {
                SilverEngine::logger.warn("配置：相机远平面不大于近平面，恢复默认值");
                config.相机近平面 = 0.1f;
                config.相机远平面 = 2000.0f;
            }
        }

        //场景
        if (root.contains("场景") && root["场景"].is_object())
        {
            const Json& section = root["场景"];
            float values[4] = {};
            if (取浮点数组(section, "清屏色", values, 4, 0.0f, 1.0f) == 读取结果::成功)
                std::memcpy(config.清屏色, values, sizeof(values));
            else if (取浮点数组(section, "清屏色", values, 4, 0.0f, 1.0f) == 读取结果::非法)
                SilverEngine::logger.warn("配置：场景.清屏色 非法，保留默认值");

            float direction[3] = {};
            if (取浮点数组(section, "光照方向", direction, 3, -1.0f, 1.0f) == 读取结果::成功)
            {
                //全零方向非法
                if (direction[0] == 0.0f && direction[1] == 0.0f && direction[2] == 0.0f)
                    SilverEngine::logger.warn("配置：场景.光照方向 全零，保留默认值");
                else
                    std::memcpy(config.光照方向, direction, sizeof(direction));
            }
            else if (取浮点数组(section, "光照方向", direction, 3, -1.0f, 1.0f) == 读取结果::非法)
                SilverEngine::logger.warn("配置：场景.光照方向 非法，保留默认值");

            float color[3] = {};
            if (取浮点数组(section, "光照颜色", color, 3, 0.0f, 1.0f) == 读取结果::成功)
                std::memcpy(config.光照颜色, color, sizeof(color));
            else if (取浮点数组(section, "光照颜色", color, 3, 0.0f, 1.0f) == 读取结果::非法)
                SilverEngine::logger.warn("配置：场景.光照颜色 非法，保留默认值");

            float number = config.光照强度;
            if (取浮点(section, "光照强度", 0.0f, 100.0f, number) == 读取结果::成功)
                config.光照强度 = number;
            else if (取浮点(section, "光照强度", 0.0f, 100.0f, number) == 读取结果::非法)
                SilverEngine::logger.warn("配置：场景.光照强度 非法，保留默认值");

            number = config.环境光;
            if (取浮点(section, "环境光", 0.0f, 1.0f, number) == 读取结果::成功)
                config.环境光 = number;
            else if (取浮点(section, "环境光", 0.0f, 1.0f, number) == 读取结果::非法)
                SilverEngine::logger.warn("配置：场景.环境光 非法，保留默认值");

            number = config.起始时刻;
            if (取浮点(section, "起始时刻", 0.0f, 24.0f, number) == 读取结果::成功)
                config.起始时刻 = number;
            else if (取浮点(section, "起始时刻", 0.0f, 24.0f, number) == 读取结果::非法)
                SilverEngine::logger.warn("配置：场景.起始时刻 非法，保留默认值");
        }

        //日志
        if (root.contains("日志") && root["日志"].is_object())
        {
            const Json& section = root["日志"];
            std::string level;
            const 读取结果 result = 取文本(section, "级别", level);
            if (result == 读取结果::成功
                && (level == "debug" || level == "info" || level == "warn" || level == "error"))
                config.日志级别 = level;
            else if (result == 读取结果::非法
                || (result == 读取结果::成功
                    && level != "debug" && level != "info" && level != "warn" && level != "error"))
                SilverEngine::logger.warn("配置：日志.级别 非法，保留默认值");
        }

        SilverEngine::logger.info("配置：已加载 {}", 来源);
        return true;
    }

    void 配置路径解析(int argc, char** argv, std::filesystem::path& path)
    {
        for (int index = 1; index < argc; ++index)
        {
            if (std::string_view(argv[index]) != "--config")
                continue;

            //缺少参数值则保持默认路径
            if (index + 1 >= argc)
                return;

            const std::string text = argv[index + 1];
            if (!text.empty())
                path = 文本路径(text);
            return;
        }
    }

    bool 配置自检运行(const std::filesystem::path& default_path)
    {
        bool ok = true;

        //默认配置必须可加载
        应用配置 loaded{};
        if (!配置加载(loaded, default_path))
        {
            SilverEngine::logger.error("配置自检：默认配置加载失败");
            ok = false;
        }
        if (loaded.窗口宽度 < 320 || loaded.窗口高度 < 240)
        {
            SilverEngine::logger.error("配置自检：窗口尺寸非法");
            ok = false;
        }
        if (loaded.多重采样 != 1 && loaded.多重采样 != 2
            && loaded.多重采样 != 4 && loaded.多重采样 != 8)
        {
            SilverEngine::logger.error("配置自检：多重采样非法");
            ok = false;
        }
        if (!(loaded.相机远平面 > loaded.相机近平面))
        {
            SilverEngine::logger.error("配置自检：相机近远平面非法");
            ok = false;
        }

        //缺失文件必须保留默认值且返回假
        应用配置 missing{};
        const std::uint32_t default_width = missing.窗口宽度;
        if (配置加载(missing, default_path.parent_path() / std::filesystem::path(u8"不存在的配置.json")))
        {
            SilverEngine::logger.error("配置自检：缺失文件未被识别");
            ok = false;
        }
        if (missing.窗口宽度 != default_width)
        {
            SilverEngine::logger.error("配置自检：缺失文件破坏了默认值");
            ok = false;
        }

        //非法值必须回落默认值
        应用配置 invalid{};
        const std::filesystem::path invalid_path = default_path.parent_path()
            / std::filesystem::path(u8"非法配置_测试.json");
        if (!配置加载(invalid, invalid_path))
        {
            SilverEngine::logger.error("配置自检：非法值配置读取失败");
            ok = false;
        }
        if (invalid.窗口宽度 != 1600 || invalid.多重采样 != 4)
        {
            SilverEngine::logger.error("配置自检：非法值未回落默认值");
            ok = false;
        }
        if (!(invalid.相机远平面 > invalid.相机近平面))
        {
            SilverEngine::logger.error("配置自检：非法近远平面未修正");
            ok = false;
        }

        SilverEngine::logger.info("配置自检：{}", ok ? "通过" : "失败");
        return ok;
    }

    bool 配置解析(应用配置& config, int argc, char** argv)
    {
        for (int index = 1; index < argc; ++index)
        {
            //当前参数
            const std::string_view argument(argv[index]);

            //窗口宽度
            if (argument == "--width")
            {
                std::uint64_t value = 0;
                if (!参数读取无符号(argc, argv, index, value) || value == 0 || value > 16384)
                    return false;
                config.窗口宽度 = static_cast<std::uint32_t>(value);
            }
            //窗口高度
            else if (argument == "--height")
            {
                std::uint64_t value = 0;
                if (!参数读取无符号(argc, argv, index, value) || value == 0 || value > 16384)
                    return false;
                config.窗口高度 = static_cast<std::uint32_t>(value);
            }
            //最大帧数
            else if (argument == "--frames")
            {
                std::uint64_t value = 0;
                if (!参数读取无符号(argc, argv, index, value))
                    return false;
                config.最大帧数 = value;
            }
            //固定更新次数
            else if (argument == "--updates")
            {
                std::uint64_t value = 0;
                if (!参数读取无符号(argc, argv, index, value))
                    return false;
                config.固定更新次数 = value;
            }
            //帧率上限
            else if (argument == "--fps")
            {
                std::uint64_t value = 0;
                if (!参数读取无符号(argc, argv, index, value) || value > 1000)
                    return false;
                config.帧率上限 = static_cast<std::uint32_t>(value);
            }
            //多重采样
            else if (argument == "--msaa")
            {
                std::uint64_t value = 0;
                if (!参数读取无符号(argc, argv, index, value))
                    return false;
                //仅支持 1 / 2 / 4 / 8
                if (value != 1 && value != 2 && value != 4 && value != 8)
                    return false;
                config.多重采样 = static_cast<std::uint32_t>(value);
            }
            //窗口标题
            else if (argument == "--title")
            {
                std::string value;
                if (!参数读取文本(argc, argv, index, value))
                    return false;
                config.窗口标题 = value;
            }
            //垂直同步
            else if (argument == "--vsync")
            {
                std::string value;
                if (!参数读取文本(argc, argv, index, value))
                    return false;
                if (value == "on")
                    config.垂直同步 = true;
                else if (value == "off")
                    config.垂直同步 = false;
                else
                    return false;
            }
            //配置文件路径（已由预扫描处理，这里只消费参数值）
            else if (argument == "--config")
            {
                std::string value;
                if (!参数读取文本(argc, argv, index, value))
                    return false;
            }
            //日志级别
            else if (argument == "--log-level")
            {
                std::string value;
                if (!参数读取文本(argc, argv, index, value))
                    return false;
                if (value != "debug" && value != "info" && value != "warn" && value != "error")
                    return false;
                config.日志级别 = value;
            }
            /*
            日志自检
            校验四级写入、级别过滤与文件行数。
            */
            else if (argument == "--log-test")
            {
                config.日志自检 = true;
            }
            /*
            体素模型自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--terrainmesh-test")
            {
                config.地形网格自检 = true;
            }
            /*
            区块管理器自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--terrainstream-test")
            {
                config.流式自检 = true;
            }
            /*
            区块网格生成自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--resourcepoint-test")
            {
                config.掉落自检 = true;
            }
            /*
            实体与组件自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--entity-test")
            {
                config.实体自检 = true;
            }
            /*
            玩家实体自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--player-test")
            {
                config.玩家自检 = true;
            }
            /*
            玩家碰撞自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--collision-test")
            {
                config.碰撞自检 = true;
            }
            /*
            输入系统自检
            需要渲染器与系统输入事件桥，由游戏应用在初始化后校验。
            */
            else if (argument == "--input-test")
            {
                config.隐藏窗口 = true;
                config.垂直同步 = false;
                config.多重采样 = 1;
                config.输入自检 = true;
            }
            /*
            相机自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--camera-test")
            {
                config.相机自检 = true;
            }
            /*
            方块交互自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--interact-test")
            {
                config.交互自检 = true;
            }
            /*
            输入映射配置自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--binding-test")
            {
                config.绑定自检 = true;
            }
            /*
            界面自检
            需要渲染器 UI 上下文，由游戏应用在初始化后校验。
            */
            else if (argument == "--ui-test")
            {
                config.隐藏窗口 = true;
                config.垂直同步 = false;
                config.多重采样 = 1;
                config.界面自检 = true;
            }
            /*
            调试面板自检
            需要渲染器 UI 上下文，由游戏应用在初始化后校验。
            */
            else if (argument == "--debug-test")
            {
                config.隐藏窗口 = true;
                config.垂直同步 = false;
                config.多重采样 = 1;
                config.调试自检 = true;
            }
            /*
            设置自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--settings-test")
            {
                config.设置自检 = true;
            }
            /*
            提示界面自检
            需要渲染器 UI 上下文，由游戏应用在初始化后校验。
            */
            else if (argument == "--overlay-test")
            {
                config.隐藏窗口 = true;
                config.垂直同步 = false;
                config.多重采样 = 1;
                config.提示自检 = true;
            }
            /*
            存档数据自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--save-test")
            {
                config.存档自检 = true;
            }
            /*
            存档文件自检
            纯数据校验（读写临时文件），不初始化渲染器。
            */
            else if (argument == "--savefile-test")
            {
                config.存档文件自检 = true;
            }
            /*
            全量纯数据自检
            依次运行不依赖渲染器的全部自检。
            */
            else if (argument == "--suite-test")
            {
                config.全量自检 = true;
            }
            /*
            区块流式加载自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--terrainflow-test")
            {
                config.流式自检 = true;
            }
            /*
            地形生成自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--terraindata-test")
            {
                config.地形网格自检 = true;
            }
            /*
            世界时间自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--time-test")
            {
                config.时间自检 = true;
            }
            /*
            世界性能自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--perf-test")
            {
                config.性能自检 = true;
            }
            /*
            物品栏自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--inventory-test")
            {
                config.物品栏自检 = true;
            }
            /*
            掉落规则自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--drop-test")
            {
                config.掉落自检 = true;
            }
            /*
            快捷栏自检
            需要渲染器 UI 上下文，由游戏应用在初始化后校验。
            */
            else if (argument == "--hotbar-test")
            {
                config.隐藏窗口 = true;
                config.垂直同步 = false;
                config.多重采样 = 1;
                config.快捷栏自检 = true;
            }
            /*
            掉落物自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--dropitem-test")
            {
                config.掉落物自检 = true;
            }
            /*
            合成配方自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--craft-test")
            {
                config.合成自检 = true;
            }
            /*
            合成界面自检
            需要渲染器 UI 上下文，由游戏应用在初始化后校验。
            */
            else if (argument == "--craftui-test")
            {
                config.隐藏窗口 = true;
                config.垂直同步 = false;
                config.多重采样 = 1;
                config.合成界面自检 = true;
            }
            /*
            采集规则自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--terrainray-test")
            {
                config.地形射线自检 = true;
            }
            /*
            玩法闭环自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--loop-test")
            {
                config.闭环自检 = true;
            }
            /*
            生物群系自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--resourceinteract-test")
            {
                config.资源交互自检 = true;
            }
            /*
            洞穴自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--terrainedge-test")
            {
                config.地形网格自检 = true;
            }
            /*
            水体自检
            纯数据校验，不初始化渲染器，直接从主程序返回。
            */
            else if (argument == "--terrainseam-test")
            {
                config.地形网格自检 = true;
            }
            /*
            世界起始时刻
            以小时为单位覆盖配置，范围 0..24。
            */
            else if (argument == "--time")
            {
                float value = 0.0f;
                if (!参数读取浮点(argc, argv, index, value) || value < 0.0f || value > 24.0f)
                    return false;
                config.起始时刻 = value;
            }
            //隐藏窗口
            else if (argument == "--hidden")
            {
                config.隐藏窗口 = true;
                config.垂直同步 = false;
            }
            /*
            离屏抓图
            隐藏窗口渲染到指定帧后把整帧像素读回写成 BMP 并退出；不弹出窗口、不抢占桌面。
            */
            else if (argument == "--capture")
            {
                std::string value;
                if (!参数读取文本(argc, argv, index, value) || value.empty())
                    return false;
                config.抓图路径 = value;
                config.隐藏窗口 = true;
                config.垂直同步 = false;
                config.多重采样 = 1;
            }
            //离屏抓图帧序号（从 1 计）
            else if (argument == "--capture-frame")
            {
                std::uint64_t value = 0;
                if (!参数读取无符号(argc, argv, index, value) || value == 0)
                    return false;
                config.抓图帧 = value;
            }
            /*
            抓图前置模型
            把角色摆到相机正前方近距离取景，便于核对贴图与材质（默认相机落在玩家正面斜上方）。
            */
            else if (argument == "--capture-front")
            {
                config.抓图前置模型 = true;
            }
            /*
            自检模式
            隐藏窗口跑固定更新次数后退出，用于构建后的可用性验证。
            */
            else if (argument == "--self-test")
            {
                config.隐藏窗口 = true;
                config.垂直同步 = false;
                config.多重采样 = 1;
                config.固定更新次数 = 3;
                config.最大帧数 = 600;
            }
            /*
            状态机自检
            隐藏窗口按时间脚本切换 暂停 → 游戏中 → 退出，验证暂停不推进更新。
            */
            else if (argument == "--state-test")
            {
                config.隐藏窗口 = true;
                config.垂直同步 = false;
                config.多重采样 = 1;
                config.状态自检 = true;
            }
            /*
            模块调度自检
            隐藏窗口校验模块注册、初始化正序、更新正序与关闭逆序。
            */
            else if (argument == "--module-test")
            {
                config.隐藏窗口 = true;
                config.垂直同步 = false;
                config.多重采样 = 1;
                config.模块自检 = true;
            }
            /*
            配置加载自检
            校验默认配置、缺失文件与非法值配置的加载与归一。
            */
            else if (argument == "--config-test")
            {
                config.配置自检 = true;
            }
            /*
            资产路径自检
            校验 exe 目录、资产命中、缺失识别、中文路径往返与存档/日志目录创建。
            */
            else if (argument == "--path-test")
            {
                config.路径自检 = true;
            }
            /*
            资源缓存自检
            隐藏窗口校验引用计数、条目数、资产路径加载与缺失资产识别。
            */
            else if (argument == "--resource-test")
            {
                config.隐藏窗口 = true;
                config.垂直同步 = false;
                config.多重采样 = 1;
                config.资源自检 = true;
            }
        }

        return true;
    }
}
