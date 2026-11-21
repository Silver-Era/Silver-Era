#include "世界/地形生成.h"

#include "世界/生物群系.h"
#include "世界/洞穴生成.h"
#include "世界/水体生成.h"

namespace Sliver_Era
{
    namespace
    {
        //群系高度偏移
        std::int32_t 群系高度偏移(群系类型 type)
        {
            switch (type)
            {
            case 群系类型::沙漠:
                return -1;
            case 群系类型::森林:
            case 群系类型::雪原:
                return 1;
            case 群系类型::平原:
                return 0;
            }
            return 0;
        }
    }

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

        // 基础高度 2..5，叠加群系偏移后钳制
        std::int32_t height = 地形高度最小 + static_cast<std::int32_t>(mix % 4);
        height += 群系高度偏移(群系获取(seed, world_x, world_z));
        if (height < 地形高度最小)
            height = 地形高度最小;
        if (height > 地形高度最大)
            height = 地形高度最大;
        return height;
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
                const std::int32_t world_x = origin_x + x;
                const std::int32_t world_z = origin_z + z;
                const std::int32_t height = 地形高度生成(seed, world_x, world_z);
                // 群系地表与地下层
                const 方块类型 surface = 群系地表方块(群系获取(seed, world_x, world_z));
                const 方块类型 below = surface == 方块类型::沙
                    ? 方块类型::沙 : 方块类型::土;
                for (std::int32_t y = 0; y <= height; ++y)
                {
                    // 顶部为群系地表，下两层为沙或土，其余石
                    if (y == height)
                        chunk.方块设置(x, y, z, surface);
                    else if (y >= height - 2)
                        chunk.方块设置(x, y, z, below);
                    else
                        chunk.方块设置(x, y, z, 方块类型::石);
                }
            }

        // 地形完成后雕刻洞穴
        区块洞穴雕刻(chunk, seed);
        // 低地注水至海平面
        区块水体填充(chunk, seed);
    }
}
