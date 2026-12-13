#pragma once

#include <cstdint>

namespace Sliver_Era
{
    // 地形高度范围（含）
    inline constexpr std::int32_t 地形高度最小 = 2;
    inline constexpr std::int32_t 地形高度最大 = 5;

    // 世界坐标列的地形高度（最高实心层索引；地表顶面为 高度 + 1）
    std::int32_t 地形高度生成(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z);
}
