#pragma once

#include <cstdint>

#include "世界/体素类型.h"

namespace Sliver_Era
{
    /*
    物品类型
    首版与方块一一对应；「无」表示空格，数值会写入存档，只能追加。
    */
    enum class 物品类型 : std::uint8_t
    {
        无 = 0,
        草 = 1,
        土 = 2,
        石 = 3,
        沙 = 4,
        水 = 5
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
    // 方块类型转物品类型（空气返回「无」）
    物品类型 物品从方块(方块类型 type);
    // 物品类型转方块类型（「无」返回空气）
    方块类型 方块从物品(物品类型 type);
}
