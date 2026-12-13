#include "Gameplay/资源/资源交互.h"

#include "Foundation/玩法参数/玩法参数.h"
#include "Foundation/运行日志/运行日志.h"
#include "Gameplay/资源/地形射线.h"
#include "World/地形/地形网格.h"

namespace SilverEra
{
    namespace
    {
        /*
        自检项检查
        条件不成立时记录失败项名称并返回假。
        */
        bool 检查(bool condition, const char* name)
        {
            //失败项单独留痕
            if (!condition)
                日志错误("资源交互自检：{} 失败", name);
            return condition;
        }
    }

    std::uint64_t 资源交互::列键(std::int32_t world_x, std::int32_t world_z)
    {
        return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(world_x)) << 32)
            | static_cast<std::uint64_t>(static_cast<std::uint32_t>(world_z));
    }

    void 资源交互::初始化(std::uint64_t seed)
    {
        种子 = seed;
        //默认采集规则（工具 × 资源 → 产出）
        规则.默认构建();
        清空();
    }

    bool 资源交互::规则加载(const std::filesystem::path& path)
    {
        return 规则.规则加载(path);
    }

    void 资源交互::清空(void)
    {
        已采集列.clear();
        瞄准 = 资源点{};
        有瞄准 = false;
        进度 = 0.0f;
    }

    bool 资源交互::已采集(std::int32_t world_x, std::int32_t world_z) const
    {
        return 已采集列.count(列键(world_x, world_z)) > 0;
    }

    bool 资源交互::瞄准获取(资源点& out) const
    {
        //未瞄准返回假
        if (!有瞄准)
            return false;
        out = 瞄准;
        return true;
    }

    float 资源交互::进度获取(void) const
    {
        return 进度;
    }

    bool 资源交互::更新(float dt, const float origin[3], const float direction[3],
        工具类型 tool, 资源点& harvested, 掉落表& drops)
    {
        //射线命中地形（长度取自玩法参数）
        地形命中 hit;
        if (!地形射线命中(origin, direction, 玩法参数获取().采集射线长度, 种子, hit))
        {
            有瞄准 = false;
            进度 = 0.0f;
            return false;
        }

        //该列资源点
        资源点 point;
        if (!资源点生成(种子, hit.列X, hit.列Z, point) || 已采集(hit.列X, hit.列Z))
        {
            有瞄准 = false;
            进度 = 0.0f;
            return false;
        }

        //瞄准更新
        瞄准 = point;
        有瞄准 = true;

        //当前工具不可采集则不累积进度
        const float cost = 规则.耗时查询(tool, point.类型);
        if (!(cost > 0.0f))
        {
            进度 = 0.0f;
            return false;
        }

        //累计进度
        进度 += dt / cost;
        if (进度 < 1.0f)
            return false;

        //采集完成
        已采集列.insert(列键(point.列X, point.列Z));
        进度 = 0.0f;
        有瞄准 = false;
        harvested = point;
        //按采集规则表取产出（工具 × 资源）
        if (!规则.产出查询(tool, point.类型, drops))
            drops = 掉落表{};
        return true;
    }

    bool 资源交互自检运行(void)
    {
        bool ok = true;
        const std::uint64_t seed = 20261212;

        //寻找一列有资源点的位置
        资源点 target;
        bool found = false;
        for (std::int32_t x = -20; x <= 20 && !found; ++x)
            for (std::int32_t z = -20; z <= 20 && !found; ++z)
                found = 资源点生成(seed, x, z, target);
        ok = 检查(found, "区域内存在资源点") && ok;
        if (!found)
        {
            日志信息("资源交互自检：{}", "失败");
            return false;
        }

        //从资源点正上方垂直向下瞄准
        资源交互 interact;
        interact.初始化(seed);
        const float origin[3] = { static_cast<float>(target.列X) + 0.5f, target.高度 + 2.0f,
            static_cast<float>(target.列Z) + 0.5f };
        const float down[3] = { 0.0f, -1.0f, 0.0f };

        //一次更新即应瞄准成功
        资源点 aimed;
        掉落表 aimed_drops;
        const bool harvested_now = interact.更新(0.01f, origin, down, 推荐工具(target.类型),
            aimed, aimed_drops);
        ok = 检查(!harvested_now, "单步不完成采集") && ok;
        ok = 检查(interact.瞄准获取(aimed) && aimed.列X == target.列X && aimed.列Z == target.列Z,
            "瞄准目标列") && ok;
        ok = 检查(interact.进度获取() > 0.0f, "采集进度累积") && ok;

        //持续更新直至完成
        资源点 harvested;
        掉落表 drops;
        ok = 检查(interact.更新(100.0f, origin, down, 推荐工具(target.类型), harvested, drops),
            "持续采集完成") && ok;
        ok = 检查(harvested.列X == target.列X && harvested.列Z == target.列Z, "采集目标一致") && ok;
        ok = 检查(drops.数量 > 0, "采集产出掉落") && ok;
        ok = 检查(interact.已采集(target.列X, target.列Z), "记录已采集") && ok;

        //已采集列不再产出
        ok = 检查(!interact.更新(100.0f, origin, down, 推荐工具(target.类型), harvested, drops),
            "重复采集被拒绝") && ok;

        //不可采工具不累积进度
        资源交互 wrong_tool;
        wrong_tool.初始化(seed);
        const 工具类型 wrong = 推荐工具(target.类型) == 工具类型::镐 ? 工具类型::斧 : 工具类型::镐;
        wrong_tool.更新(100.0f, origin, down, wrong, harvested, drops);
        ok = 检查(wrong_tool.进度获取() == 0.0f, "非推荐工具不累积进度或已完成") && ok;

        日志信息("资源交互自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
