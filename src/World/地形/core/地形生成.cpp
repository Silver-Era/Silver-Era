#include "World/地形/地形生成.h"

#include <cmath>

#include "World/地形/生物群系.h"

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

        //坐标哈希归一化到 0..1（确定性）
        float 哈希单位(std::uint64_t seed, std::int32_t x, std::int32_t z)
        {
            std::uint64_t mix = seed;
            mix ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(x))
                * 0x9E3779B97F4A7C15ull;
            mix ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(z))
                * 0xC2B2AE3D27D4EB4Full;
            mix ^= mix >> 33;
            mix *= 0xff51afd7ed558ccdull;
            mix ^= mix >> 33;
            return static_cast<float>(mix % 1000003ull) / 1000003.0f;
        }

        /*
        平滑高度采样
        以 cell 为格距对哈希值做双线性 + 平滑插值，得到连续起伏的高度场，
        避免逐列随机导致的锯齿状坑洼。
        */
        float 平滑采样(std::uint64_t seed, float x, float z, float cell)
        {
            const float fx = x / cell;
            const float fz = z / cell;
            const std::int32_t x0 = static_cast<std::int32_t>(std::floor(fx));
            const std::int32_t z0 = static_cast<std::int32_t>(std::floor(fz));
            const float tx = fx - static_cast<float>(x0);
            const float tz = fz - static_cast<float>(z0);
            //平滑曲线（smoothstep）
            const float sx = tx * tx * (3.0f - 2.0f * tx);
            const float sz = tz * tz * (3.0f - 2.0f * tz);
            const float v00 = 哈希单位(seed, x0, z0);
            const float v10 = 哈希单位(seed, x0 + 1, z0);
            const float v01 = 哈希单位(seed, x0, z0 + 1);
            const float v11 = 哈希单位(seed, x0 + 1, z0 + 1);
            const float a = v00 + (v10 - v00) * sx;
            const float b = v01 + (v11 - v01) * sx;
            return a + (b - a) * sz;
        }
    }

    std::int32_t 地形高度生成(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z)
    {
        // 两级平滑采样：大尺度起伏 + 小尺度细节
        const float fx = static_cast<float>(world_x);
        const float fz = static_cast<float>(world_z);
        const float broad = 平滑采样(seed, fx, fz, 14.0f);
        const float detail = 平滑采样(seed ^ 0x5bd1e995ull, fx, fz, 5.0f);
        const float mixed = broad * 0.72f + detail * 0.28f;

        // 映射到高度区间
        const std::int32_t span = 地形高度最大 - 地形高度最小 + 1;
        std::int32_t height = 地形高度最小 + static_cast<std::int32_t>(mixed * span);
        // 群系偏移
        height += 群系高度偏移(群系获取(seed, world_x, world_z));
        // 钳制到合法高度
        if (height < 地形高度最小)
            height = 地形高度最小;
        if (height > 地形高度最大)
            height = 地形高度最大;
        return height;
    }
}
