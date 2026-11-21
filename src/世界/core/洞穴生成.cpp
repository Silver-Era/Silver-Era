#include "世界/洞穴生成.h"

#include "世界/地形生成.h"

namespace Sliver_Era
{
    namespace
    {
        //坐标混合常量
        constexpr std::uint64_t 盐_x = 0x9E3779B185EBCA87ULL;
        constexpr std::uint64_t 盐_y = 0xC2B2AE3D27D4EB4FULL;
        constexpr std::uint64_t 盐_z = 0x165667B19E3779F9ULL;

        /*
        64 位混合
        murmur 风格终混。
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

    bool 洞穴点判定(std::uint64_t seed, std::int32_t x, std::int32_t y, std::int32_t z)
    {
        const std::uint64_t mix = seed
            ^ (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) * 盐_x)
            ^ (static_cast<std::uint64_t>(static_cast<std::uint32_t>(y)) * 盐_y)
            ^ (static_cast<std::uint64_t>(static_cast<std::uint32_t>(z)) * 盐_z);
        return 归一(混合(mix)) < 洞穴阈值;
    }

    void 区块洞穴雕刻(区块数据& chunk, std::uint64_t seed)
    {
        const std::int32_t origin_x = chunk.坐标X() * 区块边长;
        const std::int32_t origin_z = chunk.坐标Z() * 区块边长;

        for (std::int32_t z = 0; z < 区块边长; ++z)
            for (std::int32_t x = 0; x < 区块边长; ++x)
            {
                const std::int32_t world_x = origin_x + x;
                const std::int32_t world_z = origin_z + z;
                const std::int32_t height = 地形高度生成(seed, world_x, world_z);
                // 只雕刻 height-4 及以下，保留地表三层
                for (std::int32_t y = 1; y <= height - 4; ++y)
                {
                    if (chunk.方块获取(x, y, z) != 方块类型::石)
                        continue;
                    if (洞穴点判定(seed, world_x, y, world_z))
                        chunk.方块设置(x, y, z, 方块类型::空气);
                }
            }
    }
}
