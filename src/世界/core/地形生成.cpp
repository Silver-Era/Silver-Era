#include "世界/地形生成.h"

namespace Sliver_Era
{
    std::int32_t 地形高度生成(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z)
    {
        // 混合种子与坐标（确定性哈希）
        std::uint64_t mix = seed;
        mix ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(world_x))
            * 0x9E3779B97F4A7C15ull;
        mix ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(world_z))
            * 0xC2B2AE3D27D4EB4Full;
        mix ^= mix >> 33;
        mix *= 0xff51afd7ed558ccdull;
        mix ^= mix >> 33;

        // 映射到 2..5
        return 地形高度最小 + static_cast<std::int32_t>(mix % 4);
    }

    void 区块地形生成(区块数据& chunk, std::uint64_t seed)
    {
        // 区块原点
        const std::int32_t origin_x = chunk.坐标X() * 区块边长;
        const std::int32_t origin_z = chunk.坐标Z() * 区块边长;

        // 逐列填充
        for (std::int32_t z = 0; z < 区块边长; ++z)
            for (std::int32_t x = 0; x < 区块边长; ++x)
            {
                const std::int32_t height = 地形高度生成(seed, origin_x + x, origin_z + z);
                for (std::int32_t y = 0; y <= height; ++y)
                {
                    // 顶部草，下两层土，其余石
                    if (y == height)
                        chunk.方块设置(x, y, z, 方块类型::草);
                    else if (y >= height - 2)
                        chunk.方块设置(x, y, z, 方块类型::土);
                    else
                        chunk.方块设置(x, y, z, 方块类型::石);
                }
            }
    }
}
