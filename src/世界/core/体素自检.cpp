#include "世界/区块数据.h"

#include <cstddef>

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
                日志错误("体素自检：{} 失败", name);
            return condition;
        }
    }

    bool 体素自检运行(void)
    {
        bool ok = true;

        // 默认构造：全空气且区块坐标为零
        区块数据 chunk{};
        ok = 检查(chunk.是否全空(), "默认区块全空气") && ok;
        ok = 检查(chunk.非空气数量() == 0, "默认区块非空气计数为零") && ok;
        ok = 检查(chunk.坐标X() == 0 && chunk.坐标Y() == 0 && chunk.坐标Z() == 0,
            "默认区块坐标为零") && ok;
        ok = 检查(sizeof(区块数据) <= static_cast<std::size_t>(区块体积) + 64,
            "区块内存占用固定") && ok;

        // 区块坐标构造与设置
        区块数据 located(3, -2, 7);
        ok = 检查(located.坐标X() == 3 && located.坐标Y() == -2 && located.坐标Z() == 7,
            "区块坐标构造") && ok;
        located.坐标设置(-1, 4, 0);
        ok = 检查(located.坐标X() == -1 && located.坐标Y() == 4 && located.坐标Z() == 0,
            "区块坐标设置") && ok;

        // 单点写入与读取一致
        ok = 检查(chunk.方块设置(1, 2, 3, 方块类型::石), "单点写入成功") && ok;
        ok = 检查(chunk.方块获取(1, 2, 3) == 方块类型::石, "单点读取一致") && ok;
        ok = 检查(chunk.非空气数量() == 1, "单点写入计数") && ok;
        ok = 检查(!chunk.是否全空(), "单点写入后非全空") && ok;

        // 越界读写安全
        ok = 检查(chunk.方块获取(-1, 0, 0) == 方块类型::空气, "负坐标读取返回空气") && ok;
        ok = 检查(chunk.方块获取(16, 0, 0) == 方块类型::空气, "X 越界读取返回空气") && ok;
        ok = 检查(chunk.方块获取(0, 16, 0) == 方块类型::空气, "Y 越界读取返回空气") && ok;
        ok = 检查(chunk.方块获取(0, 0, 16) == 方块类型::空气, "Z 越界读取返回空气") && ok;
        ok = 检查(!chunk.方块设置(16, 0, 0, 方块类型::草), "X 越界写入被拒绝") && ok;
        ok = 检查(!chunk.方块设置(-1, 0, 0, 方块类型::草), "负坐标写入被拒绝") && ok;
        ok = 检查(chunk.非空气数量() == 1, "越界写入未改动数据") && ok;

        // 填充与计数
        chunk.填充(方块类型::草);
        ok = 检查(chunk.非空气数量() == 区块体积, "填充后非空气计数") && ok;
        ok = 检查(!chunk.是否全空(), "填充后非全空") && ok;
        ok = 检查(chunk.方块获取(15, 15, 15) == 方块类型::草, "填充后边界读取") && ok;
        chunk.填充(方块类型::空气);
        ok = 检查(chunk.是否全空(), "填充空气后全空") && ok;

        // 索引互转：索引唯一且往返一致
        std::array<bool, 区块体积> seen{};
        bool unique = true;
        bool round_trip = true;
        for (std::int32_t y = 0; y < 区块边长 && unique && round_trip; ++y)
            for (std::int32_t z = 0; z < 区块边长 && unique && round_trip; ++z)
                for (std::int32_t x = 0; x < 区块边长; ++x)
                {
                    // 计算期望索引
                    const std::int32_t index = x + z * 区块边长 + y * 区块边长 * 区块边长;
                    const std::int32_t actual = 区块数据::索引获取(x, y, z);
                    // 索引重复或与约定公式不符
                    if (actual != index || index < 0 || index >= 区块体积 || seen[static_cast<std::size_t>(index)])
                    {
                        unique = false;
                        break;
                    }
                    seen[static_cast<std::size_t>(index)] = true;
                    // 反解坐标必须回到原点
                    std::int32_t back_x = -1;
                    std::int32_t back_y = -1;
                    std::int32_t back_z = -1;
                    if (!区块数据::坐标获取(index, back_x, back_y, back_z)
                        || back_x != x || back_y != y || back_z != z)
                    {
                        round_trip = false;
                        break;
                    }
                }
        ok = 检查(unique, "线性索引唯一") && ok;
        ok = 检查(round_trip, "索引与坐标往返一致") && ok;
        ok = 检查(区块数据::索引获取(16, 0, 0) == -1, "越界索引返回 -1") && ok;
        std::int32_t bx = 0;
        std::int32_t by = 0;
        std::int32_t bz = 0;
        ok = 检查(!区块数据::坐标获取(区块体积, bx, by, bz), "越界索引反解被拒绝") && ok;

        日志信息("体素自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
