#include "世界/区块流式加载.h"

#include <vector>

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
                日志错误("区块流式自检：{} 失败", name);
            return condition;
        }
    }

    bool 区块流式自检运行(void)
    {
        bool ok = true;

        // 半径 1，预算 1，多轮收敛
        区块管理器 world;
        区块流式加载 stream;
        stream.初始化(&world, 1);
        const 区块坐标 origin{ 0, 0, 0 };
        std::vector<区块坐标> changed;
        bool budget_ok = true;
        int rounds = 0;
        while (!stream.是否完成(origin) && rounds < 64)
        {
            const std::int32_t processed = stream.更新(origin, 1, changed);
            if (processed > 1 || changed.size() > 1)
                budget_ok = false;
            ++rounds;
        }
        ok = 检查(budget_ok, "单步不超过预算") && ok;
        ok = 检查(stream.是否完成(origin), "半径 1 收敛") && ok;
        ok = 检查(world.区块数量() == 9, "半径 1 区块数为九") && ok;
        ok = 检查(rounds <= 9, "半径 1 收敛轮数") && ok;

        // 中心移动：旧范围卸载、新范围加载
        const 区块坐标 moved{ 2, 0, 0 };
        rounds = 0;
        while (!stream.是否完成(moved) && rounds < 64)
        {
            stream.更新(moved, 1, changed);
            ++rounds;
        }
        ok = 检查(stream.是否完成(moved), "中心移动后收敛") && ok;
        ok = 检查(world.区块数量() == 9, "移动后区块数为九") && ok;
        ok = 检查(world.区块获取(-1, 0, 0) == nullptr, "旧范围已卸载") && ok;
        ok = 检查(world.区块获取(3, 0, 0) != nullptr, "新范围已加载") && ok;

        // 半径 0 只保留中心
        区块流式加载 zero;
        zero.初始化(&world, 0);
        rounds = 0;
        while (!zero.是否完成(moved) && rounds < 64)
        {
            zero.更新(moved, 2, changed);
            ++rounds;
        }
        ok = 检查(zero.是否完成(moved), "半径 0 收敛") && ok;
        ok = 检查(world.区块数量() == 1, "半径 0 仅中心区块") && ok;

        // 最大视距 8：17×17 = 289
        区块管理器 large;
        区块流式加载 wide;
        wide.初始化(&large, 8);
        rounds = 0;
        while (!wide.是否完成(origin) && rounds < 64)
        {
            wide.更新(origin, 64, changed);
            ++rounds;
        }
        ok = 检查(wide.是否完成(origin), "视距 8 收敛") && ok;
        ok = 检查(large.区块数量() == 289, "视距 8 区块数为 289") && ok;

        日志信息("区块流式自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
