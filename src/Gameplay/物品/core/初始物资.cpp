#include "Gameplay/物品/初始物资.h"

#include <string>
#include <utility>
#include <vector>

#include "Foundation/资产路径/资产路径.h"
#include "Foundation/运行日志/运行日志.h"
#include "Foundation/配置加载/配置加载.h"
#include "Gameplay/物品/物品类型.h"

namespace SilverEra
{
    namespace
    {
        //物品名称解析（缺失、非字符串或未知返回无）
        物品类型 物品解析(const nlohmann::json& object)
        {
            //字段缺失或不是字符串
            if (!object.contains("item") || !object["item"].is_string())
                return 物品类型::无;
            return 物品类型解析(object["item"].get<std::string>());
        }

        //正数数量读取（缺失、非整数或非正返回假）
        bool 数量读取(const nlohmann::json& object, std::uint32_t& out)
        {
            //字段缺失或不是整数
            if (!object.contains("count") || !object["count"].is_number_integer())
                return false;
            const std::int64_t raw = object["count"].get<std::int64_t>();
            if (raw <= 0 || raw > 0xFFFFFFFFLL)
                return false;
            out = static_cast<std::uint32_t>(raw);
            return true;
        }

        //自检项检查
        bool 检查(bool condition, const char* name)
        {
            //失败项单独留痕
            if (!condition)
                日志错误("初始物资自检：{} 失败", name);
            return condition;
        }
    }

    std::vector<物资项> 默认初始物资获取(void)
    {
        return {
            { 物品类型::木材, 32 },
            { 物品类型::纤维, 32 },
            { 物品类型::石料, 16 },
            { 物品类型::砂砾, 16 }
        };
    }

    bool 初始物资应用(const nlohmann::json& root, std::vector<物资项>& receiver)
    {
        //总表字段缺失
        if (!root.is_object() || !root.contains("items") || !root["items"].is_array())
        {
            日志错误("初始物资：配置缺少 items 数组");
            return false;
        }

        //逐条解析，非法条目跳过
        std::vector<物资项> loaded{};
        for (const nlohmann::json& entry : root["items"])
        {
            //条目非对象
            if (!entry.is_object())
            {
                日志警告("初始物资：清单条目非对象，已跳过");
                continue;
            }
            const 物品类型 item = 物品解析(entry);
            std::uint32_t count = 0;
            if (item == 物品类型::无 || !数量读取(entry, count))
            {
                日志警告("初始物资：物品名未知或数量非法，已跳过");
                continue;
            }
            loaded.push_back(物资项{ item, count });
        }

        //没有有效物资视为失败
        if (loaded.empty())
        {
            日志错误("初始物资：没有有效物资，保留默认清单");
            return false;
        }

        receiver = std::move(loaded);
        return true;
    }

    std::vector<物资项> 初始物资加载(const std::filesystem::path& path)
    {
        //默认清单兜底
        std::vector<物资项> items = 默认初始物资获取();
        nlohmann::json root{};
        if (!配置读取(path, root))
            return items;
        if (!初始物资应用(root, items))
            日志警告("初始物资：{} 加载失败，使用默认清单", 路径文本(path));
        return items;
    }

    std::size_t 初始物资发放(const std::vector<物资项>& items, 物品栏& bag)
    {
        //逐项入包并累计实际入包数量
        std::size_t granted = 0;
        for (const 物资项& item : items)
        {
            if (item.物品 == 物品类型::无 || item.数量 == 0)
                continue;
            granted += bag.添加(item.物品, item.数量);
        }
        return granted;
    }

    bool 初始物资自检运行(void)
    {
        bool ok = true;

        //默认清单四项且数量一致
        const std::vector<物资项> defaults = 默认初始物资获取();
        ok = 检查(defaults.size() == 4, "默认清单四项") && ok;
        ok = 检查(defaults[0].物品 == 物品类型::木材 && defaults[0].数量 == 32,
            "默认木材三十二") && ok;
        ok = 检查(defaults[3].物品 == 物品类型::砂砾 && defaults[3].数量 == 16,
            "默认砂砾十六") && ok;

        //配置替换：未知物品与零数量条目被跳过
        const nlohmann::json config = nlohmann::json::parse(R"({
            "items": [
                { "item": "砂砾", "count": 5 },
                { "item": "不存在", "count": 1 },
                { "item": "木材", "count": 0 }
            ]
        })");
        std::vector<物资项> items;
        ok = 检查(初始物资应用(config, items), "配置应用") && ok;
        ok = 检查(items.size() == 1 && items[0].物品 == 物品类型::砂砾
            && items[0].数量 == 5, "非法条目跳过") && ok;

        //缺 items 与空表拒绝且保留旧清单
        ok = 检查(!初始物资应用(nlohmann::json::object(), items), "缺 items 拒绝") && ok;
        ok = 检查(items.size() == 1, "失败保留旧清单") && ok;
        ok = 检查(!初始物资应用(nlohmann::json::parse(R"({"items":[]})"), items),
            "空清单拒绝") && ok;

        //发放到背包
        物品栏 bag;
        const std::size_t granted = 初始物资发放(defaults, bag);
        ok = 检查(granted == 32 + 32 + 16 + 16, "发放件数") && ok;
        ok = 检查(bag.数量获取(物品类型::木材) == 32
            && bag.数量获取(物品类型::砂砾) == 16, "入包数量") && ok;

        日志信息("初始物资自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
