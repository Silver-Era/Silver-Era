#pragma once

#include <cstdint>

#include "区块数据.h"

namespace Sliver_Era
{
    // 地形高度范围（含）
    inline constexpr std::int32_t 地形高度最小 = 2;
    inline constexpr std::int32_t 地形高度最大 = 5;

    // 世界坐标列的地形高度（最高实心方块 y）
    std::int32_t 地形高度生成(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z);

    // 按高度图填充区块（草 / 土 / 石）
    void 区块地形生成(区块数据& chunk, std::uint64_t seed);

    /*
    地形生成自检
    校验高度范围、确定性、种子差异、分层与跨区块连续。
    */
    bool 地形自检运行(void);
}
