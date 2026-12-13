#pragma once

#include <cstdint>

#include "Gameplay/物品/物品栏.h"

namespace Sliver_Era
{
    // 单配方材料种类上限
    inline constexpr std::int32_t 配方材料上限 = 3;
    // 配方表容量
    inline constexpr std::int32_t 配方表容量 = 32;

    /*
    配方材料
    一种输入物品及其数量。
    */
    struct 配方材料
    {
        //材料物品
        物品类型 物品 = 物品类型::无;
        //材料数量
        std::uint32_t 数量 = 0;
    };

    /*
    合成配方
    最多三种材料与一项产物。
    */
    struct 合成配方
    {
        //材料列表
        配方材料 材料[配方材料上限]{};
        //有效材料数
        std::int32_t 材料数 = 0;
        //产物物品
        物品类型 产物 = 物品类型::无;
        //产物数量
        std::uint32_t 产物数量 = 0;
    };

    /*
    配方表
    固定容量配方集合；非法配方拒绝注册。
    */
    class 配方表
    {
    public:
        // 清空全部配方
        void 清空(void);
        // 注册配方（非法或已满返回假）
        bool 注册(const 合成配方& recipe);
        // 已注册数量
        std::int32_t 数量(void) const;
        // 按下标获取（越界返回空配方）
        合成配方 配方获取(std::int32_t index) const;

    private:
        //固定配方槽
        合成配方 配方[配方表容量]{};
        //已注册数量
        std::int32_t 已注册 = 0;
    };

    // 配方是否合法（产物有效、材料数 1..3、材料非空）
    bool 配方合法(const 合成配方& recipe);
    // 默认配方表（草×4→土、土×4→石、石×4→沙）
    配方表 默认配方表获取(void);
    // 材料是否足够
    bool 配方可合成(const 合成配方& recipe, const 物品栏& bag);
    /*
    执行合成
    成功扣材料并加产物；失败不改动背包。
    */
    bool 配方合成(const 合成配方& recipe, 物品栏& bag);

    /*
    合成配方自检
    校验默认表、材料不足、成功合成、多材料、容量与非法注册。
    */
    bool 合成自检运行(void);
}
