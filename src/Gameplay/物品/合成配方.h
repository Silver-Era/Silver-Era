#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

#include <nlohmann/json.hpp>

#include "Gameplay/物品/物品栏.h"

namespace SilverEra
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
    容量可配置的配方集合；非法配方拒绝注册。
    */
    class 配方表
    {
    public:
        // 清空全部配方
        void 清空(void);
        // 容量设置（清空超出的配方；钳制到 1..1024）
        void 容量设置(std::int32_t capacity);
        // 当前容量
        std::int32_t 容量获取(void) const;
        // 注册配方（非法或已满返回假）
        bool 注册(const 合成配方& recipe);
        /*
        配置加载
        读取 recipes[].{output,count,materials[].{item,count}}；
        解析成功且至少一条合法配方时整体替换旧表，否则保留旧表并返回假。
        */
        bool 配置加载(const nlohmann::json& config);
        // 已注册数量
        std::int32_t 数量(void) const;
        // 按下标获取（越界返回空配方）
        合成配方 配方获取(std::int32_t index) const;

    private:
        //配方列表
        std::vector<合成配方> 配方{};
        //当前容量
        std::int32_t 容量 = 配方表容量;
    };

    // 配方是否合法（产物有效、材料数 1..3、材料非空）
    bool 配方合法(const 合成配方& recipe);
    // 默认配方表（木材×4→纤维、纤维×4→石料、石料×4→砂砾）
    配方表 默认配方表获取(void);
    // 从配置文件加载配方（取不到或解析失败时返回默认表）
    配方表 配方表加载(const std::filesystem::path& path,
        std::int32_t 容量 = 配方表容量);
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
