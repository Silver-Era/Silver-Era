#pragma once

#include <cstdint>

namespace Sliver_Era
{
    /*
    方块类型
    首版六类；数值会写入存档，新增类型只能追加到末尾，不得改动既有编号。
    */
    enum class 方块类型 : std::uint8_t
    {
        空气 = 0,
        草 = 1,
        土 = 2,
        石 = 3,
        沙 = 4,
        水 = 5
    };

    // 方块类型总数（含空气）
    inline constexpr std::uint8_t 方块类型数量 = 6;

    // 类型名称（日志与自检用；越界值返回"未知"）
    const char* 方块类型名称(方块类型 type);
    // 是否固体（占满方块的碰撞与遮挡体；空气与水为假）
    bool 方块类型是固体(方块类型 type);
}
