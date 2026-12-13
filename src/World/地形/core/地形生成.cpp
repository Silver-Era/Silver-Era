#include "World/地形/地形生成.h"

#include <cmath>

#include "Foundation/玩法参数/玩法参数.h"
#include "World/地形/生物群系.h"

namespace SilverEra
{
    namespace
    {
        //群系高度偏移（山脉化后只保留轻微差异）
        float 群系高度偏移(群系类型 type)
        {
            switch (type)
            {
            case 群系类型::沙漠:
                return -1.5f;
            case 群系类型::森林:
            case 群系类型::雪原:
                return 1.0f;
            case 群系类型::平原:
                return 0.0f;
            }
            return 0.0f;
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

        /*
        多倍频值噪声
        每层格距减半、振幅减半，叠加后按总振幅归一，得到 0..1 的分形起伏。
        */
        float 分形采样(std::uint64_t seed, float x, float z, float cell, int octaves)
        {
            float sum = 0.0f;
            float amplitude = 1.0f;
            float total = 0.0f;
            float 当前格距 = cell;
            for (int index = 0; index < octaves; ++index)
            {
                //每层用不同偏移的种子，避免层间对齐出现网格纹
                const std::uint64_t 层种子 = seed
                    + static_cast<std::uint64_t>(index) * 0x9E3779B97F4A7C15ull;
                sum += 平滑采样(层种子, x, z, 当前格距) * amplitude;
                total += amplitude;
                当前格距 *= 0.5f;
                amplitude *= 0.5f;
            }
            return total > 0.0f ? sum / total : 0.0f;
        }

        /*
        脊线噪声
        取 1-|2n-1| 得到山脊状折线，再平方锐化，结果 0..1（1 为脊顶）。
        */
        float 脊线采样(std::uint64_t seed, float x, float z, float cell, int octaves)
        {
            const float n = 分形采样(seed, x, z, cell, octaves);
            const float ridge = 1.0f - std::fabs(2.0f * n - 1.0f);
            return ridge * ridge;
        }

        //平滑阶梯（把 0..1 压缩到 edge0..edge1 区间）
        float 平滑阶梯(float value, float edge0, float edge1)
        {
            if (!(edge1 > edge0))
                return value >= edge1 ? 1.0f : 0.0f;
            const float t = (value - edge0) / (edge1 - edge0);
            const float clamped = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
            return clamped * clamped * (3.0f - 2.0f * clamped);
        }
    }

    std::int32_t 地形高度生成(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z)
    {
        const float fx = static_cast<float>(world_x);
        const float fz = static_cast<float>(world_z);
        const 玩法参数表& 参数 = 玩法参数获取();

        //大陆度：大尺度起伏，决定丘陵基面高低
        const float 大陆度 = 分形采样(seed ^ 0x6a09e667ull, fx, fz, 180.0f, 3);
        //丘陵细节
        const float 丘陵 = 分形采样(seed ^ 0xbb67ae85ull, fx, fz, 48.0f, 3);
        //山脉覆盖：先把噪声对比拉伸到 0..1，再由密度阈值切出山脉带
        const float 山脉原始 = 分形采样(seed ^ 0x3c6ef372ull, fx, fz, 180.0f, 2);
        const float 山脉噪声 = 平滑阶梯(山脉原始, 0.28f, 0.72f);
        const float 山脉下限 = 参数.地形山脉密度 - 0.12f < 0.0f
            ? 0.0f : 参数.地形山脉密度 - 0.12f;
        const float 山脉上限 = 参数.地形山脉密度 + 0.12f > 1.0f
            ? 1.0f : 参数.地形山脉密度 + 0.12f;
        const float 山脉覆盖 = 平滑阶梯(山脉噪声, 山脉下限, 山脉上限);
        //山脊：覆盖区内的高脊线
        const float 山脊 = 脊线采样(seed ^ 0xa54ff53aull, fx, fz, 85.0f, 3);
        //谷底起伏：低洼地带的下切形状
        const float 谷底 = 分形采样(seed ^ 0x510e527full, fx, fz, 72.0f, 2);

        //基础高度：谷底面 + 大陆丘陵
        float height = static_cast<float>(地形高度最小);
        height += 大陆度 * 参数.地形丘陵高度;
        height += 丘陵 * 参数.地形丘陵高度 * 0.55f;
        //山脉抬升（脊线越高越陡）
        height += 山脉覆盖 * 山脊 * 参数.地形山脉高度;
        //山间谷底：覆盖区内脊线之外的区域额外下切
        height -= 山脉覆盖 * (1.0f - 山脊) * 参数.地形谷底深度;
        //低地河谷：谷底噪声低谷处继续下切
        height -= (1.0f - 谷底) * 参数.地形谷底深度 * 0.6f;
        //群系微调
        height += 群系高度偏移(群系获取(seed, world_x, world_z));

        //取整并钳到合法区间
        std::int32_t result = static_cast<std::int32_t>(std::lround(height));
        if (result < 地形高度最小)
            result = 地形高度最小;
        if (result > 地形高度最大)
            result = 地形高度最大;
        return result;
    }
}
