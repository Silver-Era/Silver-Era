#include "世界/区块管理器.h"

#include <cstdlib>
#include <new>
#include <utility>

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"

namespace Sliver_Era
{
    区块管理器::区块管理器(std::int32_t capacity)
    {
        // 容量至少为 1，非法值回落默认
        容量上限 = capacity > 0 ? capacity : 区块容量默认;
    }

    std::int32_t 区块管理器::容量获取(void) const
    {
        return 容量上限;
    }

    std::int32_t 区块管理器::区块数量(void) const
    {
        return static_cast<std::int32_t>(区块表.size());
    }

    区块数据* 区块管理器::区块获取(std::int32_t x, std::int32_t y, std::int32_t z)
    {
        // 查找区块
        const auto it = 区块表.find(区块坐标{ x, y, z });
        // 未加载返回空
        if (it == 区块表.end())
            return nullptr;
        return it->second.get();
    }

    const 区块数据* 区块管理器::区块获取(std::int32_t x, std::int32_t y, std::int32_t z) const
    {
        // 查找区块
        const auto it = 区块表.find(区块坐标{ x, y, z });
        // 未加载返回空
        if (it == 区块表.end())
            return nullptr;
        return it->second.get();
    }

    区块数据* 区块管理器::区块确保(std::int32_t x, std::int32_t y, std::int32_t z)
    {
        // 命中直接返回
        区块数据* existing = 区块获取(x, y, z);
        if (existing != nullptr)
            return existing;

        // 达到容量上限则拒绝
        if (区块数量() >= 容量上限)
        {
            SilverEngine::logger.warn("区块管理器：容量已满（{}），拒绝区块 ({},{},{})",
                容量上限, x, y, z);
            return nullptr;
        }

        // 创建区块（禁用异常）
        std::unique_ptr<区块数据> chunk(new (std::nothrow) 区块数据(x, y, z));
        // 分配失败
        if (!chunk)
        {
            SilverEngine::logger.error("区块管理器：区块分配失败 ({},{},{})", x, y, z);
            return nullptr;
        }

        // 记录裸指针后移交所有权
        区块数据* raw = chunk.get();
        区块表.emplace(区块坐标{ x, y, z }, std::move(chunk));
        return raw;
    }

    bool 区块管理器::区块卸载(std::int32_t x, std::int32_t y, std::int32_t z)
    {
        // 未加载视为卸载失败
        if (区块表.erase(区块坐标{ x, y, z }) == 0)
            return false;
        return true;
    }

    bool 区块管理器::半径更新(const 区块坐标& centre, std::int32_t radius)
    {
        // 负半径非法
        if (radius < 0)
            return false;

        // 先卸载中心层以外的区块
        for (auto it = 区块表.begin(); it != 区块表.end();)
        {
            const 区块坐标& key = it->first;
            // 不同层或超出方形范围
            if (key.y != centre.y
                || std::abs(key.x - centre.x) > radius
                || std::abs(key.z - centre.z) > radius)
                it = 区块表.erase(it);
            else
                ++it;
        }

        // 再补齐半径内区块
        bool ok = true;
        for (std::int32_t dz = -radius; dz <= radius; ++dz)
            for (std::int32_t dx = -radius; dx <= radius; ++dx)
            {
                // 创建失败不中断，继续尝试其余位置
                if (区块确保(centre.x + dx, centre.y, centre.z + dz) == nullptr)
                    ok = false;
            }
        return ok;
    }

    void 区块管理器::清空(void)
    {
        区块表.clear();
    }

    const std::unordered_map<区块坐标, std::unique_ptr<区块数据>, 区块坐标哈希>&
        区块管理器::区块表获取(void) const
    {
        return 区块表;
    }
}
