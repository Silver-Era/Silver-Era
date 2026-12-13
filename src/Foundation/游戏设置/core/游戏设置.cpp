#include "Foundation/游戏设置/游戏设置.h"

#include <fstream>

#include <nlohmann/json.hpp>

#include "Foundation/资产路径/资产路径.h"
#include "Foundation/运行日志/运行日志.h"

namespace Sliver_Era
{
    游戏设置 设置默认获取(const 应用配置& config)
    {
        游戏设置 settings{};
        settings.多重采样 = config.多重采样;
        settings.垂直同步 = config.垂直同步;
        settings.分辨率宽度 = config.窗口宽度;
        settings.分辨率高度 = config.窗口高度;
        // 视距使用默认 2
        return settings;
    }

    void 设置归一(游戏设置& settings)
    {
        // 多重采样仅支持 1/2/4/8
        if (settings.多重采样 != 1 && settings.多重采样 != 2
            && settings.多重采样 != 4 && settings.多重采样 != 8)
            settings.多重采样 = 4;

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
        root["vsync"] = settings.垂直同步;
        root["view_distance"] = settings.视距;
        root["width"] = settings.分辨率宽度;
        root["height"] = settings.分辨率高度;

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
        for (const char* key : { "msaa", "width", "height", "view_distance" })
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

        if (root.contains("msaa"))
            loaded.多重采样 = root["msaa"].get<std::uint32_t>();
        if (root.contains("vsync"))
            loaded.垂直同步 = root["vsync"].get<bool>();
        if (root.contains("view_distance"))
            loaded.视距 = root["view_distance"].get<std::uint32_t>();
        if (root.contains("width"))
            loaded.分辨率宽度 = root["width"].get<std::uint32_t>();
        if (root.contains("height"))
            loaded.分辨率高度 = root["height"].get<std::uint32_t>();

        设置归一(loaded);
        settings = loaded;
        日志信息("设置：已加载 {}", 路径文本(path));
        return true;
    }
}
