#pragma once

#include <cstdint>
#include <string>

namespace SilverEra
{
    /*
    物品类型
    网格世界的资源材料种类；「无」表示空格。数值会写入存档，只能追加。
    */
    enum class 物品类型 : std::uint8_t
    {
        无 = 0,
        木材 = 1,
        纤维 = 2,
        石料 = 3,
        砂砾 = 4,
        清水 = 5
    };

    // 物品类型总数（含「无」）
    inline constexpr std::uint8_t 物品类型数量 = 6;

    // 单格堆叠上限
    inline constexpr std::uint32_t 物品堆叠上限 = 64;
    // 物品栏格数
    inline constexpr std::int32_t 物品栏格数 = 9;

    // 物品名称（日志与自检用；越界返回"未知"）
    const char* 物品类型名称(物品类型 type);
    // 物品短名（HUD 显示用；「无」返回空串）
    const char* 物品类型短名(物品类型 type);
    // 按名称解析物品类型（未匹配返回「无」）
    物品类型 物品类型解析(const std::string& name);
}
