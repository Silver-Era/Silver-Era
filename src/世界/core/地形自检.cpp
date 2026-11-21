#include "世界/地形生成.h"

#include "世界/生物群系.h"
#include "世界/水体生成.h"
#include "框架/运行日志.h"

namespace Sliver_Era
{
    namespace
    {
        /*
        自检项检查
        条件不成立时记录失败项名称并返回假。
        */
        bool 检查(bool condition, const char* name)
        {
            // 失败项单独留痕
            if (!condition)
                日志错误("地形自检：{} 失败", name);
            return condition;
        }
    }

    bool 地形自检运行(void)
    {
        bool ok = true;

        // 高度范围
        bool range_ok = true;
        for (std::int32_t x = -8; x <= 8; ++x)
            for (std::int32_t z = -8; z <= 8; ++z)
            {
                const std::int32_t height = 地形高度生成(20261121, x, z);
                if (height < 地形高度最小 || height > 地形高度最大)
                    range_ok = false;
            }
        ok = 检查(range_ok, "高度范围 2..5") && ok;

        // 确定性
        ok = 检查(地形高度生成(1, 3, 4) == 地形高度生成(1, 3, 4), "同种子同坐标一致") && ok;

        // 不同种子产生差异
        bool differs = false;
        for (std::int32_t x = 0; x < 32 && !differs; ++x)
            for (std::int32_t z = 0; z < 32 && !differs; ++z)
            {
                if (地形高度生成(1, x, z) != 地形高度生成(2, x, z))
                    differs = true;
            }
        ok = 检查(differs, "不同种子产生差异") && ok;

        // 分层
        区块数据 chunk(0, 0, 0);
        区块地形生成(chunk, 20261121);
        bool layers_ok = true;
        for (std::int32_t z = 0; z < 区块边长; ++z)
            for (std::int32_t x = 0; x < 区块边长; ++x)
            {
                const std::int32_t height = 地形高度生成(20261121, x, z);
                // 顶部为群系地表，其下两层为沙或土
                const 方块类型 surface = 群系地表方块(群系获取(20261121, x, z));
                const 方块类型 below = surface == 方块类型::沙
                    ? 方块类型::沙 : 方块类型::土;
                if (chunk.方块获取(x, height, z) != surface)
                    layers_ok = false;
                if (height >= 1 && chunk.方块获取(x, height - 1, z) != below)
                    layers_ok = false;
                if (height >= 2 && chunk.方块获取(x, height - 2, z) != below)
                    layers_ok = false;
                if (height >= 3 && chunk.方块获取(x, height - 3, z) != 方块类型::石)
                    layers_ok = false;
                // 低地表面上一层为水，高地为空气
                if (height + 1 <= 海平面)
                {
                    if (chunk.方块获取(x, height + 1, z) != 方块类型::水)
                        layers_ok = false;
                }
                else if (chunk.方块获取(x, height + 1, z) != 方块类型::空气)
                    layers_ok = false;
            }
        ok = 检查(layers_ok, "分层正确") && ok;

        // 跨区块连续：区块 (1,0,0) 的局部 (0,z) 与区块 (0,0,0) 的世界 x=16 高度一致
        区块数据 right(1, 0, 0);
        区块地形生成(right, 20261121);
        bool continuous = true;
        for (std::int32_t z = 0; z < 区块边长; ++z)
        {
            const std::int32_t world_height = 地形高度生成(20261121, 16, z);
            // 跨区块列顶部同样按群系地表
            const 方块类型 surface = 群系地表方块(群系获取(20261121, 16, z));
            if (right.方块获取(0, world_height, z) != surface)
                continuous = false;
        }
        ok = 检查(continuous, "跨区块连续") && ok;

        日志信息("地形自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
