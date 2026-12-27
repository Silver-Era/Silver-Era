#include "Foundation/游戏设置/游戏设置.h"

#include <fstream>

#include <nlohmann/json.hpp>

#include "Foundation/资产路径/资产路径.h"
#include "Foundation/运行日志/运行日志.h"

namespace SilverEra
{
    游戏设置 设置默认获取(const 应用配置& config)
    {
        游戏设置 settings{};
        settings.多重采样 = config.多重采样;
        settings.垂直同步 = config.垂直同步;
        settings.分辨率宽度 = config.窗口宽度;
        settings.分辨率高度 = config.窗口高度;
        settings.帧率上限 = config.帧率上限;
        // 视距使用默认 2
        return settings;
    }

    void 设置归一(游戏设置& settings)
    {
        // 多重采样仅支持 1/2/4/8
        if (settings.多重采样 != 1 && settings.多重采样 != 2
            && settings.多重采样 != 4 && settings.多重采样 != 8)
            settings.多重采样 = 4;

        // 画质档仅支持 0 低 / 1 中 / 2 高
        if (settings.画质档 > 2)
            settings.画质档 = 2;

        // 视距钳制到 1..8
        if (settings.视距 < 1)
            settings.视距 = 1;
        else if (settings.视距 > 8)
            settings.视距 = 8;

        // 分辨率白名单
        const bool valid_resolution =
            (settings.分辨率宽度 == 1600 && settings.分辨率高度 == 900)
            || (settings.分辨率宽度 == 1280 && settings.分辨率高度 == 720)
            || (settings.分辨率宽度 == 1920 && settings.分辨率高度 == 1080);
        if (!valid_resolution)
        {
            settings.分辨率宽度 = 1600;
            settings.分辨率高度 = 900;
        }

        // 亮度钳制到 0.5..1.5
        if (!(settings.亮度 >= 0.5f && settings.亮度 <= 1.5f))
            settings.亮度 = 1.0f;

        // 帧率上限白名单（0 = 不限制）
        if (settings.帧率上限 != 0 && settings.帧率上限 != 30 && settings.帧率上限 != 60
            && settings.帧率上限 != 120 && settings.帧率上限 != 144)
            settings.帧率上限 = 60;

        // 视角灵敏度钳制到 0.0005..0.02
        if (!(settings.视角灵敏度 >= 0.0005f && settings.视角灵敏度 <= 0.02f))
            settings.视角灵敏度 = 0.0025f;
    }

    std::filesystem::path 设置文件路径(void)
    {
        return 存档目录() / std::filesystem::path(u8"设置.json");
    }

    bool 设置保存(const std::filesystem::path& path, const 游戏设置& settings)
    {
        // 确保父目录存在
        目录确保(path.parent_path());

        // 写入 JSON
        nlohmann::json root;
        root["msaa"] = settings.多重采样;
        root["quality"] = settings.画质档;
        root["vsync"] = settings.垂直同步;
        root["view_distance"] = settings.视距;
        root["width"] = settings.分辨率宽度;
        root["height"] = settings.分辨率高度;
        root["brightness"] = settings.亮度;
        root["fps_cap"] = settings.帧率上限;
        root["look_sensitivity"] = settings.视角灵敏度;

        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        if (!file)
        {
            日志警告("设置：无法写入 {}", 路径文本(path));
            return false;
        }
        file << root.dump(2);
        if (!file)
        {
            日志警告("设置：写入失败 {}", 路径文本(path));
            return false;
        }
        日志信息("设置：已保存 {}", 路径文本(path));
        return true;
    }

    bool 设置加载(const std::filesystem::path& path, 游戏设置& settings)
    {
        // 打开文件
        std::ifstream file(path, std::ios::binary);
        if (!file)
        {
            日志警告("设置：未找到 {}，使用当前设置", 路径文本(path));
            return false;
        }

        // 解析 JSON
        nlohmann::json root;
        try
        {
            file >> root;
        }
        catch (const std::exception& error)
        {
            日志警告("设置：解析失败 {}（{}），保留当前设置", 路径文本(path), error.what());
            return false;
        }
        if (!root.is_object())
        {
            日志警告("设置：根节点不是对象（{}），保留当前设置", 路径文本(path));
            return false;
        }

        // 临时设置，全部字段合法后再提交
        游戏设置 loaded = settings;
        for (const char* key : { "msaa", "quality", "width", "height", "view_distance", "fps_cap" })
        {
            // 存在但类型非法视为整体非法
            if (root.contains(key) && !root[key].is_number_unsigned())
            {
                日志警告("设置：字段 {} 类型非法，保留当前设置", key);
                return false;
            }
        }
        if (root.contains("vsync") && !root["vsync"].is_boolean())
        {
            日志警告("设置：字段 vsync 类型非法，保留当前设置");
            return false;
        }
        for (const char* key : { "brightness", "look_sensitivity" })
        {
            // 浮点项存在但类型非法视为整体非法
            if (root.contains(key) && !root[key].is_number())
            {
                日志警告("设置：字段 {} 类型非法，保留当前设置", key);
                return false;
            }
        }

        if (root.contains("msaa"))
            loaded.多重采样 = root["msaa"].get<std::uint32_t>();
        if (root.contains("quality"))
            loaded.画质档 = root["quality"].get<std::uint32_t>();
        if (root.contains("vsync"))
            loaded.垂直同步 = root["vsync"].get<bool>();
        if (root.contains("view_distance"))
            loaded.视距 = root["view_distance"].get<std::uint32_t>();
        if (root.contains("width"))
            loaded.分辨率宽度 = root["width"].get<std::uint32_t>();
        if (root.contains("height"))
            loaded.分辨率高度 = root["height"].get<std::uint32_t>();
        if (root.contains("brightness"))
            loaded.亮度 = static_cast<float>(root["brightness"].get<double>());
        if (root.contains("fps_cap"))
            loaded.帧率上限 = root["fps_cap"].get<std::uint32_t>();
        if (root.contains("look_sensitivity"))
            loaded.视角灵敏度 = static_cast<float>(root["look_sensitivity"].get<double>());

        设置归一(loaded);
        settings = loaded;
        日志信息("设置：已加载 {}", 路径文本(path));
        return true;
    }
}
