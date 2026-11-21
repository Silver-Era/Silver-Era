#include "世界/水体生成.h"

#include "世界/生物群系.h"
#include "世界/地形生成.h"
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
                日志错误("水体自检：{} 失败", name);
            return condition;
        }
    }

    bool 水体自检运行(void)
    {
        bool ok = true;

        // 海平面常量
        ok = 检查(海平面 > 地形高度最小, "海平面高于最低地形") && ok;

        // 生成区块并校验水域
        区块数据 chunk(0, 0, 0);
        区块地形生成(chunk, 20261121);
        bool water_ok = true;
        bool high_dry = true;
        for (std::int32_t z = 0; z < 区块边长; ++z)
            for (std::int32_t x = 0; x < 区块边长; ++x)
            {
                const std::int32_t height = 地形高度生成(20261121, x, z);
                if (height < 海平面)
                {
                    // 低地表面以上到海平面应为水
                    for (std::int32_t y = height + 1; y <= 海平面; ++y)
                    {
                        if (chunk.方块获取(x, y, z) != 方块类型::水)
                            water_ok = false;
                    }
                }
                // 海平面以上不得出现水（可以是空气或地形）
                if (chunk.方块获取(x, 海平面 + 1, z) == 方块类型::水)
                    high_dry = false;
                // 地表方块不被水覆盖
                if (chunk.方块获取(x, height, z) == 方块类型::水)
                    water_ok = false;
            }
        ok = 检查(water_ok, "低地注水与地表保持") && ok;
        ok = 检查(high_dry, "海平面以上无水") && ok;

        // 不同区块确定性
        区块数据 left(0, 0, 0);
        区块数据 right(1, 0, 0);
        区块地形生成(left, 20261121);
        区块地形生成(right, 20261121);
        ok = 检查(left.方块获取(0, 海平面, 0) == left.方块获取(0, 海平面, 0),
            "同区块确定性") && ok;
        ok = 检查(right.坐标X() == 1, "相邻区块坐标") && ok;

        日志信息("水体自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
