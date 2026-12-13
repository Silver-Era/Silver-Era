#include "Gameplay/物品/合成配方.h"

namespace Sliver_Era
{
    namespace
    {
        /*
        单项材料配方构造
        用于默认配方表。
        */
        合成配方 单项配方(物品类型 材料, std::uint32_t 材料数量,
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

    void 配方表::清空(void)
    {
        for (std::int32_t index = 0; index < 配方表容量; ++index)
            配方[index] = 合成配方{};
        已注册 = 0;
    }

    bool 配方表::注册(const 合成配方& recipe)
    {
        //非法配方或已满
        if (!配方合法(recipe) || 已注册 >= 配方表容量)
            return false;
        配方[已注册] = recipe;
        ++已注册;
        return true;
    }

    std::int32_t 配方表::数量(void) const
    {
        return 已注册;
    }

    合成配方 配方表::配方获取(std::int32_t index) const
    {
        //越界返回空配方
        if (index < 0 || index >= 已注册)
            return 合成配方{};
        return 配方[index];
    }

    bool 配方合法(const 合成配方& recipe)
    {
        //产物必须有效
        if (recipe.产物 == 物品类型::无 || recipe.产物数量 == 0)
            return false;
        //材料数必须在 1..3
        if (recipe.材料数 <= 0 || recipe.材料数 > 配方材料上限)
            return false;
        //逐项材料有效
        for (std::int32_t index = 0; index < recipe.材料数; ++index)
        {
            if (recipe.材料[index].物品 == 物品类型::无
                || recipe.材料[index].数量 == 0)
                return false;
        }
        return true;
    }

    配方表 默认配方表获取(void)
    {
        配方表 table;
        table.注册(单项配方(物品类型::木材, 4, 物品类型::纤维, 1));
        table.注册(单项配方(物品类型::纤维, 4, 物品类型::石料, 1));
        table.注册(单项配方(物品类型::石料, 4, 物品类型::砂砾, 1));
        return table;
    }

    bool 配方可合成(const 合成配方& recipe, const 物品栏& bag)
    {
        //配方必须合法
        if (!配方合法(recipe))
            return false;
        //逐项校验材料
        for (std::int32_t index = 0; index < recipe.材料数; ++index)
        {
            if (bag.数量获取(recipe.材料[index].物品) < recipe.材料[index].数量)
                return false;
        }
        return true;
    }

    bool 配方合成(const 合成配方& recipe, 物品栏& bag)
    {
        //先校验，失败不动背包
        if (!配方可合成(recipe, bag))
            return false;

        //在副本上执行，保证事务性
        物品栏 copy = bag;
        for (std::int32_t index = 0; index < recipe.材料数; ++index)
        {
            if (copy.移除(recipe.材料[index].物品, recipe.材料[index].数量)
                != recipe.材料[index].数量)
                return false;
        }
        //产物必须完整入包
        if (copy.添加(recipe.产物, recipe.产物数量) != recipe.产物数量)
            return false;

        //提交
        bag = copy;
        return true;
    }
}
