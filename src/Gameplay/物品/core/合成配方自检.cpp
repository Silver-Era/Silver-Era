#include "Gameplay/物品/合成配方.h"

#include "Foundation/运行日志/运行日志.h"

namespace SilverEra
{
    namespace
    {
        /*
        自检项检查
        条件不成立时记录失败项名称并返回假。
        */
        bool 检查(bool condition, const char* name)
        {
            // 失败项单独留痕
            if (!condition)
                日志错误("合成配方自检：{} 失败", name);
            return condition;
        }

        // 构造单项材料配方
        合成配方 单项(物品类型 材料, std::uint32_t 材料数量,
            物品类型 产物, std::uint32_t 产物数量)
        {
            合成配方 recipe{};
            recipe.材料[0].物品 = 材料;
            recipe.材料[0].数量 = 材料数量;
            recipe.材料数 = 1;
            recipe.产物 = 产物;
            recipe.产物数量 = 产物数量;
            return recipe;
        }
    }

    bool 合成自检运行(void)
    {
        bool ok = true;

        // 默认配方表
        const 配方表 defaults = 默认配方表获取();
        ok = 检查(defaults.数量() == 3, "默认配方三条") && ok;
        bool valid_all = true;
        for (std::int32_t index = 0; index < defaults.数量(); ++index)
        {
            if (!配方合法(defaults.配方获取(index)))
                valid_all = false;
        }
        ok = 检查(valid_all, "默认配方合法") && ok;

        // 配置替换：木材×2 → 砂砾 2，未知物品条目被跳过
        const nlohmann::json config = nlohmann::json::parse(R"({
            "recipes": [
                { "output": "砂砾", "count": 2,
                  "materials": [ { "item": "木材", "count": 2 } ] },
                { "output": "不存在", "count": 1,
                  "materials": [ { "item": "木材", "count": 1 } ] }
            ]
        })");
        配方表 configured;
        ok = 检查(configured.配置加载(config), "配置加载") && ok;
        ok = 检查(configured.数量() == 1, "非法配方被跳过") && ok;
        ok = 检查(configured.配方获取(0).产物 == 物品类型::砂砾
            && configured.配方获取(0).产物数量 == 2, "配置配方生效") && ok;
        // 缺 recipes 或空表：拒绝且保留旧表
        ok = 检查(!configured.配置加载(nlohmann::json::object()), "缺 recipes 拒绝") && ok;
        ok = 检查(configured.数量() == 1, "失败保留旧表") && ok;
        ok = 检查(!configured.配置加载(nlohmann::json::parse(R"({"recipes":[]})")),
            "空配方表拒绝") && ok;

        // 材料足够并成功合成
        物品栏 bag;
        bag.添加(物品类型::木材, 4);
        const 合成配方 grass_to_dirt = defaults.配方获取(0);
        ok = 检查(配方可合成(grass_to_dirt, bag), "材料足够可合成") && ok;
        ok = 检查(配方合成(grass_to_dirt, bag), "合成执行成功") && ok;
        ok = 检查(bag.数量获取(物品类型::木材) == 0, "材料已扣除") && ok;
        ok = 检查(bag.数量获取(物品类型::纤维) == 1, "产物已入包") && ok;

        // 材料不足：拒绝且不改背包
        物品栏 poor;
        poor.添加(物品类型::木材, 3);
        const std::uint32_t before = poor.数量获取(物品类型::木材);
        ok = 检查(!配方可合成(grass_to_dirt, poor), "材料不足不可合成") && ok;
        ok = 检查(!配方合成(grass_to_dirt, poor), "材料不足合成失败") && ok;
        ok = 检查(poor.数量获取(物品类型::木材) == before, "失败不改背包") && ok;

        // 多材料配方
        配方表 multi;
        合成配方 two_materials{};
        two_materials.材料[0].物品 = 物品类型::纤维;
        two_materials.材料[0].数量 = 1;
        two_materials.材料[1].物品 = 物品类型::木材;
        two_materials.材料[1].数量 = 1;
        two_materials.材料数 = 2;
        two_materials.产物 = 物品类型::砂砾;
        two_materials.产物数量 = 1;
        ok = 检查(multi.注册(two_materials), "注册多材料配方") && ok;
        物品栏 multi_bag;
        multi_bag.添加(物品类型::纤维, 1);
        multi_bag.添加(物品类型::木材, 1);
        ok = 检查(配方合成(two_materials, multi_bag), "多材料合成") && ok;
        ok = 检查(multi_bag.数量获取(物品类型::纤维) == 0
            && multi_bag.数量获取(物品类型::木材) == 0, "多材料已扣除") && ok;
        ok = 检查(multi_bag.数量获取(物品类型::砂砾) == 1, "多材料产物") && ok;

        // 容量上限
        配方表 full;
        const 合成配方 single = 单项(物品类型::木材, 1, 物品类型::纤维, 1);
        std::int32_t registered = 0;
        for (std::int32_t index = 0; index < full.容量获取(); ++index)
        {
            if (full.注册(single))
                ++registered;
        }
        ok = 检查(registered == full.容量获取(), "填满配方表") && ok;
        ok = 检查(!full.注册(single), "容量满拒绝注册") && ok;

        // 容量可配置：4 条上限时第 5 条被拒绝
        配方表 limited;
        limited.容量设置(4);
        ok = 检查(limited.容量获取() == 4, "配方容量设置") && ok;
        std::int32_t limited_registered = 0;
        for (std::int32_t index = 0; index < 5; ++index)
        {
            if (limited.注册(single))
                ++limited_registered;
        }
        ok = 检查(limited_registered == 4 && limited.数量() == 4, "四容量上限") && ok;
        limited.容量设置(2);
        ok = 检查(limited.数量() == 2, "缩小容量截断配方") && ok;

        // 非法配方
        配方表 invalid_table;
        合成配方 no_product = single;
        no_product.产物 = 物品类型::无;
        ok = 检查(!invalid_table.注册(no_product), "无产物拒绝") && ok;
        合成配方 no_material = single;
        no_material.材料数 = 0;
        ok = 检查(!invalid_table.注册(no_material), "无材料拒绝") && ok;
        合成配方 empty_material = single;
        empty_material.材料[0].物品 = 物品类型::无;
        ok = 检查(!invalid_table.注册(empty_material), "空材料拒绝") && ok;
        ok = 检查(!配方合法(no_product), "非法配方不可合成") && ok;

        日志信息("合成配方自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
