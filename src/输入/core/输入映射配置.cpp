#include "输入/输入映射配置.h"

#include <exception>
#include <fstream>
#include <utility>

#include "框架/资产路径.h"
#include "框架/运行日志.h"

namespace Sliver_Era
{
    void 输入映射配置::默认填充(void)
    {
        映射.clear();
        轴表.clear();

        // 移动与系统键
        映射.push_back({ "W", "前进" });
        映射.push_back({ "S", "后退" });
        映射.push_back({ "A", "左移" });
        映射.push_back({ "D", "右移" });
        映射.push_back({ "SPACE", "跳跃" });
        映射.push_back({ "ESCAPE", "菜单" });

        // 鼠标视角
        轴表.push_back({ "鼠标X", "pointer.dx", 0.002, 0.2 });
        轴表.push_back({ "鼠标Y", "pointer.dy", 0.002, 0.2 });
    }

    bool 映射配置加载(const std::filesystem::path& path, 输入映射配置& config)
    {
        // 打开文件
        std::ifstream file(path, std::ios::binary);
        if (!file)
        {
            日志警告("输入映射：未找到 {}，保留当前配置", 路径文本(path));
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
            日志警告("输入映射：解析失败 {}（{}），保留当前配置", 路径文本(path), error.what());
            return false;
        }
        if (!root.is_object())
        {
            日志警告("输入映射：根节点不是对象（{}），保留当前配置", 路径文本(path));
            return false;
        }

        // 临时配置，解析成功后再提交
        输入映射配置 loaded;

        // 键位映射
        if (root.contains("mapping"))
        {
            if (!root["mapping"].is_array())
            {
                日志警告("输入映射：mapping 不是数组，保留当前配置");
                return false;
            }
            for (const auto& item : root["mapping"])
            {
                // 缺少字段视为非法
                if (!item.is_object() || !item.contains("key") || !item.contains("command")
                    || !item["key"].is_string() || !item["command"].is_string())
                {
                    日志警告("输入映射：键位项非法，保留当前配置");
                    return false;
                }
                const std::string key = item["key"].get<std::string>();
                const std::string command = item["command"].get<std::string>();
                if (key.empty() || command.empty())
                {
                    日志警告("输入映射：键位项为空，保留当前配置");
                    return false;
                }
                loaded.映射.push_back({ key, command });
            }
        }

        // 轴映射
        if (root.contains("axes"))
        {
            if (!root["axes"].is_array())
            {
                日志警告("输入映射：axes 不是数组，保留当前配置");
                return false;
            }
            for (const auto& item : root["axes"])
            {
                // 缺少字段视为非法
                if (!item.is_object() || !item.contains("axis") || !item.contains("source")
                    || !item["axis"].is_string() || !item["source"].is_string())
                {
                    日志警告("输入映射：轴项非法，保留当前配置");
                    return false;
                }
                轴映射 axis{};
                axis.轴 = item["axis"].get<std::string>();
                axis.来源 = item["source"].get<std::string>();
                if (axis.轴.empty() || axis.来源.empty())
                {
                    日志警告("输入映射：轴项为空，保留当前配置");
                    return false;
                }
                if (item.contains("scale") && item["scale"].is_number())
                    axis.缩放 = item["scale"].get<double>();
                if (item.contains("clamp") && item["clamp"].is_number())
                    axis.钳制 = item["clamp"].get<double>();
                loaded.轴表.push_back(axis);
            }
        }

        // 空配置视为非法
        if (loaded.映射.empty() && loaded.轴表.empty())
        {
            日志警告("输入映射：配置为空，保留当前配置");
            return false;
        }

        config = std::move(loaded);
        日志信息("输入映射：已加载 {}", 路径文本(path));
        return true;
    }

    std::filesystem::path 映射配置默认路径(void)
    {
        return 资产路径(std::filesystem::path(u8"config/输入映射.json"));
    }

    nlohmann::json 映射配置转JSON(const 输入映射配置& config)
    {
        using Json = nlohmann::json;

        // 键位映射
        Json mapping = Json::array();
        for (const auto& item : config.映射)
        {
            Json entry = Json::object();
            entry["key"] = item.键;
            entry["command"] = item.命令;
            mapping.push_back(entry);
        }

        // 轴映射
        Json axes = Json::array();
        for (const auto& item : config.轴表)
        {
            Json entry = Json::object();
            entry["axis"] = item.轴;
            entry["source"] = item.来源;
            entry["scale"] = item.缩放;
            entry["clamp"] = item.钳制;
            axes.push_back(entry);
        }

        Json root = Json::object();
        root["mapping"] = mapping;
        root["axes"] = axes;
        return root;
    }
}
