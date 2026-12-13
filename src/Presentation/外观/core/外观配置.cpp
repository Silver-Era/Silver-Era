#include "Presentation/外观/外观配置.h"

#include <cstddef>
#include <string>
#include <utility>

#include "Foundation/资产路径/资产路径.h"
#include "Foundation/运行日志/运行日志.h"
#include "Foundation/配置加载/配置加载.h"

namespace SilverEra
{
    namespace
    {
        //全局外观配置
        外观配置& 配置内部获取(void)
        {
            static 外观配置 config{};
            return config;
        }

        /*
        自检项检查
        条件不成立时记录失败项名称并返回假。
        */
        bool 检查(bool condition, const char* name)
        {
            //失败项单独留痕
            if (!condition)
                日志错误("外观配置自检：{} 失败", name);
            return condition;
        }
    }

    bool 外观配置::配置加载(const nlohmann::json& root)
    {
        //根节点必须是对象
        if (!root.is_object())
        {
            日志错误("外观：根节点不是对象");
            return false;
        }

        //先解析到副本，成功后再整体替换
        std::unordered_map<std::string, 颜色项> loaded_colors{};
        std::unordered_map<std::string, float> loaded_values{};
        bool has_group = false;

        //颜色分组：键 → 四元数值数组
        if (root.contains("颜色") && root["颜色"].is_object())
        {
            has_group = true;
            for (auto it = root["颜色"].begin(); it != root["颜色"].end(); ++it)
            {
                const nlohmann::json& value = it.value();
                //必须是四元数值数组
                if (!value.is_array() || value.size() != 4)
                {
                    日志警告("外观：颜色 {} 不是四元数组，已跳过", it.key());
                    continue;
                }
                颜色项 item{};
                bool valid = true;
                for (std::size_t index = 0; index < 4; ++index)
                {
                    //分量为非数值
                    if (!value[index].is_number())
                    {
                        valid = false;
                        break;
                    }
                    item.rgba[index] = static_cast<float>(value[index].get<double>());
                }
                if (!valid)
                {
                    日志警告("外观：颜色 {} 含非数值，已跳过", it.key());
                    continue;
                }
                loaded_colors[it.key()] = item;
            }
        }

        //数值分组：键 → 数字
        if (root.contains("数值") && root["数值"].is_object())
        {
            has_group = true;
            for (auto it = root["数值"].begin(); it != root["数值"].end(); ++it)
            {
                if (!it.value().is_number())
                {
                    日志警告("外观：数值 {} 不是数字，已跳过", it.key());
                    continue;
                }
                loaded_values[it.key()] = static_cast<float>(it.value().get<double>());
            }
        }

        //两个分组都缺失
        if (!has_group)
        {
            日志错误("外观：配置缺少 颜色/数值 分组");
            return false;
        }

        //没有有效项视为失败
        if (loaded_colors.empty() && loaded_values.empty())
        {
            日志错误("外观：没有有效项，保留旧配置");
            return false;
        }

        颜色表 = std::move(loaded_colors);
        数值表 = std::move(loaded_values);
        return true;
    }

    bool 外观配置::颜色获取(const char* key, float out[4]) const
    {
        //空键直接未命中
        if (key == nullptr)
            return false;
        const auto it = 颜色表.find(key);
        if (it == 颜色表.end())
            return false;
        for (std::size_t index = 0; index < 4; ++index)
            out[index] = it->second.rgba[index];
        return true;
    }

    bool 外观配置::数值获取(const char* key, float& out) const
    {
        //空键直接未命中
        if (key == nullptr)
            return false;
        const auto it = 数值表.find(key);
        if (it == 数值表.end())
            return false;
        out = it->second;
        return true;
    }

    bool 外观配置::空(void) const
    {
        return 颜色表.empty() && 数值表.empty();
    }

    外观配置& 外观配置获取(void)
    {
        return 配置内部获取();
    }

    bool 外观配置文件加载(const std::filesystem::path& path)
    {
        //读取配置文件
        nlohmann::json root{};
        if (!配置读取(path, root))
        {
            日志警告("外观：未找到或投递失败 {}，使用内置默认值", 路径文本(path));
            return false;
        }
        if (!外观配置获取().配置加载(root))
        {
            日志警告("外观：{} 解析失败，使用内置默认值", 路径文本(path));
            return false;
        }
        return true;
    }

    SilverEngine::Ui_Color 外观颜色(const char* key, float r, float g, float b, float a)
    {
        //命中则以配置覆盖默认
        float rgba[4] = { r, g, b, a };
        外观配置获取().颜色获取(key, rgba);
        return SilverEngine::Ui_Color{ rgba[0], rgba[1], rgba[2], rgba[3] };
    }

    float 外观数值(const char* key, float fallback)
    {
        //命中则以配置覆盖默认
        float value = fallback;
        外观配置获取().数值获取(key, value);
        return value;
    }

    bool 外观配置自检运行(void)
    {
        bool ok = true;

        //未加载时全局查询回落默认
        ok = 检查(外观数值("不存在.数值", 7.0f) == 7.0f, "全局未命中回落") && ok;
        const SilverEngine::Ui_Color fallback = 外观颜色("不存在.颜色", 0.1f, 0.2f, 0.3f, 0.4f);
        ok = 检查(fallback.r == 0.1f && fallback.a == 0.4f, "颜色未命中回落") && ok;

        //样本解析：非法颜色/数值被跳过
        外观配置 config;
        const nlohmann::json sample = nlohmann::json::parse(R"({
            "颜色": {
                "a": [0.1, 0.2, 0.3, 0.4],
                "b": [1.0, 2.0],
                "c": [0.0, 0.0, 0.0, "x"]
            },
            "数值": { "x": 12.5, "y": "bad" }
        })");
        ok = 检查(config.配置加载(sample), "配置加载") && ok;
        float rgba[4] = {};
        ok = 检查(config.颜色获取("a", rgba) && rgba[0] == 0.1f && rgba[3] == 0.4f,
            "颜色命中") && ok;
        ok = 检查(!config.颜色获取("b", rgba) && !config.颜色获取("c", rgba),
            "非法颜色跳过") && ok;
        float value = 0.0f;
        ok = 检查(config.数值获取("x", value) && value == 12.5f, "数值命中") && ok;
        ok = 检查(!config.数值获取("y", value), "非法数值跳过") && ok;

        //分组缺失或空配置拒绝
        ok = 检查(!config.配置加载(nlohmann::json::object()), "缺分组拒绝") && ok;
        ok = 检查(!config.配置加载(nlohmann::json::parse(R"({"颜色":{},"数值":{}})")),
            "空配置拒绝") && ok;
        ok = 检查(config.数值获取("x", value) && value == 12.5f, "失败保留旧配置") && ok;

        日志信息("外观配置自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
