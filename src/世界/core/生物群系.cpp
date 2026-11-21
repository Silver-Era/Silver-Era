#include "世界/生物群系.h"

namespace Sliver_Era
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
    }

    群系采样 生物群系采样(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z)
    {
        //坐标编码
        const std::uint64_t x = static_cast<std::uint64_t>(static_cast<std::uint32_t>(world_x));
        const std::uint64_t z = static_cast<std::uint64_t>(static_cast<std::uint32_t>(world_z));
        const std::uint64_t base = seed ^ (x * 坐标盐_x) ^ (z * 坐标盐_z);

        群系采样 sample{};
        sample.温度 = 归一(混合(base ^ 温度盐));
        sample.湿度 = 归一(混合(base ^ 湿度盐));
        return sample;
    }

    群系类型 群系判定(const 群系采样& sample)
    {
        //高温低湿为沙漠
        if (sample.温度 >= 0.7f && sample.湿度 < 0.4f)
            return 群系类型::沙漠;
        //低温为雪原
        if (sample.温度 <= 0.3f)
            return 群系类型::雪原;
        //高湿为森林
        if (sample.湿度 >= 0.6f)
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

    方块类型 群系地表方块(群系类型 type)
    {
        switch (type)
        {
        case 群系类型::沙漠:
            return 方块类型::沙;
        case 群系类型::雪原:
            return 方块类型::土;
        case 群系类型::森林:
        case 群系类型::平原:
            return 方块类型::草;
        }
        return 方块类型::草;
    }
}
