#include "World/区块/区块坐标.h"

namespace Sliver_Era
{
    bool operator==(const 区块坐标& left, const 区块坐标& right)
    {
        return left.x == right.x && left.y == right.y && left.z == right.z;
    }

    bool operator!=(const 区块坐标& left, const 区块坐标& right)
    {
        return !(left == right);
    }

    std::size_t 区块坐标哈希::operator()(const 区块坐标& key) const
    {
        // 64 位 FNV-1a 混合
        std::uint64_t hash = 1469598103934665603ull;
        const std::int32_t axes[3] = { key.x, key.y, key.z };
        for (const std::int32_t value : axes)
        {
            hash ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(value));
            hash *= 1099511628211ull;
        }
        return static_cast<std::size_t>(hash);
    }
}
