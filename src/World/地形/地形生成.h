#pragma once

#include <cstdint>

namespace SilverEra
{
    // 地形高度范围（含；实际起伏由玩法参数「世界」组的山脉/丘陵/谷底参数决定）
    inline constexpr std::int32_t 地形高度最小 = 1;
    inline constexpr std::int32_t 地形高度最大 = 64;

    // 世界坐标列的地形高度（最高实心层索引；地表顶面为 高度 + 1）
    std::int32_t 地形高度生成(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z);
}
