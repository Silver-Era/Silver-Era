#include "世界/洞穴生成.h"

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
                日志错误("洞穴自检：{} 失败", name);
            return condition;
        }
    }

    bool 洞穴自检运行(void)
    {
        bool ok = true;

        // 确定性
        ok = 检查(洞穴点判定(20261121, 3, 2, 5) == 洞穴点判定(20261121, 3, 2, 5),
            "同种子同坐标稳定") && ok;

        // 雕刻后地表三层必须保留
        区块数据 chunk(0, 0, 0);
        区块地形生成(chunk, 20261121);
        bool surface_ok = true;
        for (std::int32_t z = 0; z < 区块边长; ++z)
            for (std::int32_t x = 0; x < 区块边长; ++x)
            {
                const std::int32_t height = 地形高度生成(20261121, x, z);
                if (chunk.方块获取(x, height, z) == 方块类型::空气)
                    surface_ok = false;
                if (height >= 1 && chunk.方块获取(x, height - 1, z) == 方块类型::空气)
                    surface_ok = false;
                if (height >= 2 && chunk.方块获取(x, height - 2, z) == 方块类型::空气)
                    surface_ok = false;
                if (height >= 3 && chunk.方块获取(x, height - 3, z) != 方块类型::石)
                    surface_ok = false;
            }
        ok = 检查(surface_ok, "地表三层保持") && ok;

        // 大体积采样存在空腔
        bool carved = false;
        for (std::int32_t cz = 0; cz < 4 && !carved; ++cz)
            for (std::int32_t cx = 0; cx < 4 && !carved; ++cx)
            {
                区块数据 sample(cx, 0, cz);
                区块地形生成(sample, 20261121);
                for (std::int32_t y = 1; y < 5 && !carved; ++y)
                    for (std::int32_t z = 0; z < 区块边长 && !carved; ++z)
                        for (std::int32_t x = 0; x < 区块边长; ++x)
                        {
                            if (sample.方块获取(x, y, z) == 方块类型::空气)
                            {
                                carved = true;
                                break;
                            }
                        }
            }
        ok = 检查(carved, "存在洞穴空腔") && ok;

        // 越界坐标不崩（仅调用判定）
        ok = 检查(!洞穴点判定(1, -1000000, 3, 1000000), "越界坐标安全") && ok;

        日志信息("洞穴自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
