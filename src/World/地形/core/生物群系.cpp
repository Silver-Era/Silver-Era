#include "World/地形/生物群系.h"

#include <cmath>

#include "Foundation/玩法参数/玩法参数.h"

namespace SilverEra
{
    namespace
    {
        //坐标混合常量
        constexpr std::uint64_t 坐标盐_x = 0x9E3779B185EBCA87ULL;
        constexpr std::uint64_t 坐标盐_z = 0xC2B2AE3D27D4EB4FULL;
        //温度盐
        constexpr std::uint64_t 温度盐 = 0x165667B19E3779F9ULL;
        //湿度盐
        constexpr std::uint64_t 湿度盐 = 0x27D4EB2F165667C5ULL;

        /*
        64 位混合
        murmur 风格终混，保证坐标变化充分扩散。
        */
        std::uint64_t 混合(std::uint64_t value)
        {
            value ^= value >> 33;
            value *= 0xFF51AFD7ED558CCDULL;
            value ^= value >> 33;
            value *= 0xC4CEB9FE1A85EC53ULL;
            value ^= value >> 33;
            return value;
        }

        //取高位归一化到 0..1
        float 归一(std::uint64_t value)
        {
            return static_cast<float>(value >> 40) / 16777216.0f;
        }

        //坐标哈希归一化（0..1）
        float 格点值(std::uint64_t seed, std::int32_t x, std::int32_t z)
        {
            return 归一(混合(seed ^ (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) * 坐标盐_x)
                ^ (static_cast<std::uint64_t>(static_cast<std::uint32_t>(z)) * 坐标盐_z)));
        }

        //平滑值噪声（连续过渡，避免群系逐格跳变）
        float 平滑噪声(std::uint64_t seed, float x, float z, float cell)
        {
            const float fx = x / cell;
            const float fz = z / cell;
            const std::int32_t x0 = static_cast<std::int32_t>(std::floor(fx));
            const std::int32_t z0 = static_cast<std::int32_t>(std::floor(fz));
            const float tx = fx - static_cast<float>(x0);
            const float tz = fz - static_cast<float>(z0);
            const float sx = tx * tx * (3.0f - 2.0f * tx);
            const float sz = tz * tz * (3.0f - 2.0f * tz);
            const float v00 = 格点值(seed, x0, z0);
            const float v10 = 格点值(seed, x0 + 1, z0);
            const float v01 = 格点值(seed, x0, z0 + 1);
            const float v11 = 格点值(seed, x0 + 1, z0 + 1);
            const float a = v00 + (v10 - v00) * sx;
            const float b = v01 + (v11 - v01) * sx;
            return a + (b - a) * sz;
        }

        //双倍频平滑场（对比拉伸到 0..1，覆盖完整温湿度区间）
        float 气候场(std::uint64_t seed, float x, float z, float cell)
        {
            const float n = 平滑噪声(seed, x, z, cell) * 0.7f
                + 平滑噪声(seed + 0x9E3779B97F4A7C15ULL, x, z, cell * 0.5f) * 0.3f;
            const float stretched = (n - 0.5f) * 1.7f + 0.5f;
            return stretched < 0.0f ? 0.0f : (stretched > 1.0f ? 1.0f : stretched);
        }
    }

    群系采样 生物群系采样(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z)
    {
        //域扭曲让气候带边界弯曲自然
        const float fx = static_cast<float>(world_x);
        const float fz = static_cast<float>(world_z);
        const float warp_x = (平滑噪声(seed ^ 0x243f6a88ULL, fx, fz, 96.0f) - 0.5f) * 30.0f;
        const float warp_z = (平滑噪声(seed ^ 0x85a308d3ULL, fx, fz, 96.0f) - 0.5f) * 30.0f;
        群系采样 sample{};
        sample.温度 = 气候场(seed ^ 温度盐, fx + warp_x, fz + warp_z, 46.0f);
        sample.湿度 = 气候场(seed ^ 湿度盐, fx + warp_x, fz + warp_z, 38.0f);
        return sample;
    }

    群系类型 群系判定(const 群系采样& sample)
    {
        //群系分档阈值（配置可调）
        const 玩法参数表& 参数 = 玩法参数获取();
        //高温低湿为沙漠
        if (sample.温度 >= 参数.群系沙漠温度下限 && sample.湿度 < 参数.群系沙漠湿度上限)
            return 群系类型::沙漠;
        //低温为雪原
        if (sample.温度 <= 参数.群系雪原温度上限)
            return 群系类型::雪原;
        //高湿为森林
        if (sample.湿度 >= 参数.群系森林湿度下限)
            return 群系类型::森林;
        return 群系类型::平原;
    }

    群系类型 群系获取(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z)
    {
        return 群系判定(生物群系采样(seed, world_x, world_z));
    }

    const char* 群系名称(群系类型 type)
    {
        switch (type)
        {
        case 群系类型::平原:
            return "平原";
        case 群系类型::沙漠:
            return "沙漠";
        case 群系类型::雪原:
            return "雪原";
        case 群系类型::森林:
            return "森林";
        }
        return "未知";
    }

}
