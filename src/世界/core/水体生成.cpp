#include "世界/水体生成.h"

#include "世界/地形生成.h"

namespace Sliver_Era
{
    void 区块水体填充(区块数据& chunk, std::uint64_t seed)
    {
        const std::int32_t origin_x = chunk.坐标X() * 区块边长;
        const std::int32_t origin_z = chunk.坐标Z() * 区块边长;

        for (std::int32_t z = 0; z < 区块边长; ++z)
            for (std::int32_t x = 0; x < 区块边长; ++x)
            {
                const std::int32_t height = 地形高度生成(seed,
                    origin_x + x, origin_z + z);
                // 高于海平面无需注水
                if (height >= 海平面)
                    continue;
                // 表面以上到海平面填水
                for (std::int32_t y = height + 1; y <= 海平面; ++y)
                {
                    if (chunk.方块获取(x, y, z) == 方块类型::空气)
                        chunk.方块设置(x, y, z, 方块类型::水);
                }
            }
    }
}
