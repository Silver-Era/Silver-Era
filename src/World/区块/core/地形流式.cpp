#include "World/区块/地形流式.h"

#include <algorithm>
#include <cstdlib>

#include "Foundation/运行日志/运行日志.h"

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
            //失败项单独留痕
            if (!condition)
                日志错误("地形流式自检：{} 失败", name);
            return condition;
        }

        //区块到中心的水平距离平方
        std::int32_t 距离平方(const 区块坐标& left, const 区块坐标& right)
        {
            const std::int32_t dx = left.x - right.x;
            const std::int32_t dz = left.z - right.z;
            return dx * dx + dz * dz;
        }
    }

    void 地形流式加载::初始化(std::int32_t view_distance)
    {
        //视距钳制到 0..8
        if (view_distance < 0)
            视距 = 0;
        else if (view_distance > 8)
            视距 = 8;
        else
            视距 = view_distance;
        区块集.clear();
    }

    std::int32_t 地形流式加载::视距获取(void) const
    {
        return 视距;
    }

    void 地形流式加载::范围收集(const 区块坐标& centre, std::vector<区块坐标>& receiver) const
    {
        receiver.clear();
        for (std::int32_t offset_x = -视距; offset_x <= 视距; ++offset_x)
            for (std::int32_t offset_z = -视距; offset_z <= 视距; ++offset_z)
                receiver.push_back({ centre.x + offset_x, centre.y, centre.z + offset_z });
    }

    std::int32_t 地形流式加载::更新(const 区块坐标& centre, std::int32_t budget,
        std::vector<区块坐标>& created, std::vector<区块坐标>& removed)
    {
        created.clear();
        removed.clear();

        //预算非法回落默认
        if (budget <= 0)
            budget = 地形流式预算默认;

        //目标范围与集合
        std::vector<区块坐标> target;
        范围收集(centre, target);
        const std::unordered_set<区块坐标, 区块坐标哈希> target_set(target.begin(), target.end());

        //剩余预算
        std::int32_t remaining = budget;

        //先卸载移出范围的区块
        for (auto it = 区块集.begin(); it != 区块集.end() && remaining > 0;)
        {
            //仍在范围内则保留
            if (target_set.count(*it))
            {
                ++it;
                continue;
            }
            removed.push_back(*it);
            it = 区块集.erase(it);
            --remaining;
        }

        //目标按距中心由近及远排序后补建
        std::ranges::sort(target, [&centre](const 区块坐标& left, const 区块坐标& right)
            {
                return 距离平方(left, centre) < 距离平方(right, centre);
            });
        for (const 区块坐标& key : target)
        {
            //预算耗尽
            if (remaining <= 0)
                break;
            //已加载则跳过
            if (区块集.count(key))
                continue;
            区块集.insert(key);
            created.push_back(key);
            --remaining;
        }

        return budget - remaining;
    }

    bool 地形流式加载::是否完成(const 区块坐标& centre) const
    {
        //目标范围
        std::vector<区块坐标> target;
        范围收集(centre, target);
        //数量一致且逐个命中
        if (区块集.size() != target.size())
            return false;
        for (const 区块坐标& key : target)
        {
            if (!区块集.count(key))
                return false;
        }
        return true;
    }

    bool 地形流式加载::已加载(const 区块坐标& key) const
    {
        return 区块集.count(key) > 0;
    }

    const std::unordered_set<区块坐标, 区块坐标哈希>& 地形流式加载::区块集获取(void) const
    {
        return 区块集;
    }

    void 地形流式加载::清空(void)
    {
        区块集.clear();
    }

    bool 地形流式自检运行(void)
    {
        bool ok = true;

        //半径 1：目标 3×3
        地形流式加载 stream;
        stream.初始化(1);
        const 区块坐标 centre{ 0, 0, 0 };
        std::vector<区块坐标> created;
        std::vector<区块坐标> removed;
        stream.更新(centre, 64, created, removed);
        ok = 检查(created.size() == 9 && removed.empty(), "初次加载九个区块") && ok;
        ok = 检查(stream.是否完成(centre), "范围已收敛") && ok;

        //中心右移一格：卸载左侧三块、补建右侧三块
        const 区块坐标 moved{ 1, 0, 0 };
        stream.更新(moved, 64, created, removed);
        ok = 检查(created.size() == 3 && removed.size() == 3, "中心移动后增删各三") && ok;
        ok = 检查(stream.是否完成(moved), "移动后重新收敛") && ok;
        ok = 检查(!stream.已加载({ -1, 0, 0 }) && stream.已加载({ 2, 0, 0 }), "集合内容正确") && ok;

        //单步预算：每次最多处理一个
        地形流式加载 limited;
        limited.初始化(1);
        const std::int32_t done = limited.更新(centre, 1, created, removed);
        ok = 检查(done == 1 && created.size() == 1, "单步预算生效") && ok;
        ok = 检查(!limited.是否完成(centre), "预算不足时未收敛") && ok;

        //视距钳制
        地形流式加载 半径零;
        半径零.初始化(0);
        半径零.更新(centre, 8, created, removed);
        ok = 检查(created.size() == 1, "半径零只加载中心区块") && ok;
        地形流式加载 越界;
        越界.初始化(99);
        ok = 检查(越界.视距获取() == 8, "视距上限钳制") && ok;

        //清空
        半径零.清空();
        ok = 检查(!半径零.已加载(centre), "清空后无区块") && ok;

        日志信息("地形流式自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
