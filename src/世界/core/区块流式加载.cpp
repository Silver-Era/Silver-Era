#include "世界/区块流式加载.h"

#include <cstdlib>

namespace Sliver_Era
{
    void 区块流式加载::初始化(区块管理器* world, std::int32_t view_distance)
    {
        this->world = world;
        // 视距钳制到 0..8
        if (view_distance < 0)
            view_distance = 0;
        else if (view_distance > 8)
            view_distance = 8;
        视距 = view_distance;
    }

    std::int32_t 区块流式加载::视距获取(void) const
    {
        return 视距;
    }

    std::int32_t 区块流式加载::更新(const 区块坐标& centre, std::int32_t budget,
        std::vector<区块坐标>& changed)
    {
        // 未绑定管理器或预算非正
        if (world == nullptr || budget <= 0)
            return 0;

        changed.clear();
        std::int32_t processed = 0;

        // 先收集范围外区块（避免遍历中删除迭代器）
        std::vector<区块坐标> unload_keys;
        for (const auto& entry : world->区块表获取())
        {
            const 区块坐标& key = entry.first;
            // 不同层或超出方形范围
            if (key.y != centre.y
                || std::abs(key.x - centre.x) > 视距
                || std::abs(key.z - centre.z) > 视距)
                unload_keys.push_back(key);
        }

        // 按预算卸载
        for (const 区块坐标& key : unload_keys)
        {
            if (processed >= budget)
                break;
            if (world->区块卸载(key.x, key.y, key.z))
            {
                changed.push_back(key);
                ++processed;
            }
        }

        // 再按预算加载缺失区块
        for (std::int32_t dz = -视距; dz <= 视距 && processed < budget; ++dz)
            for (std::int32_t dx = -视距; dx <= 视距 && processed < budget; ++dx)
            {
                const std::int32_t x = centre.x + dx;
                const std::int32_t z = centre.z + dz;
                // 已加载则跳过
                if (world->区块获取(x, centre.y, z) != nullptr)
                    continue;
                if (world->区块确保(x, centre.y, z) != nullptr)
                {
                    changed.push_back(区块坐标{ x, centre.y, z });
                    ++processed;
                }
            }

        return processed;
    }

    bool 区块流式加载::是否完成(const 区块坐标& centre) const
    {
        // 未绑定管理器视为未完成
        if (world == nullptr)
            return false;

        // 范围外不应有区块
        for (const auto& entry : world->区块表获取())
        {
            const 区块坐标& key = entry.first;
            if (key.y != centre.y
                || std::abs(key.x - centre.x) > 视距
                || std::abs(key.z - centre.z) > 视距)
                return false;
        }

        // 范围内不能缺失
        for (std::int32_t dz = -视距; dz <= 视距; ++dz)
            for (std::int32_t dx = -视距; dx <= 视距; ++dx)
            {
                if (world->区块获取(centre.x + dx, centre.y, centre.z + dz) == nullptr)
                    return false;
            }
        return true;
    }
}
