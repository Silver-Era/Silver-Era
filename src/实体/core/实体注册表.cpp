#include "实体/实体注册表.h"

#include <new>
#include <utility>

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"

namespace Sliver_Era
{
    实体注册表::实体注册表(std::int32_t capacity)
    {
        // 容量至少为 1，非法值回落默认
        容量上限 = capacity > 0 ? capacity : 实体容量默认;
    }

    std::int32_t 实体注册表::容量获取(void) const
    {
        return 容量上限;
    }

    std::int32_t 实体注册表::实体数量(void) const
    {
        return static_cast<std::int32_t>(实体表.size());
    }

    std::uint64_t 实体注册表::实体创建(void)
    {
        // 达到容量上限则拒绝
        if (实体数量() >= 容量上限)
        {
            SilverEngine::logger.warn("实体注册表：容量已满（{}），拒绝创建实体", 容量上限);
            return 0;
        }

        // 创建实体（禁用异常）
        const std::uint64_t id = 下一个编号++;
        std::unique_ptr<实体> entity(new (std::nothrow) 实体(id));
        // 分配失败
        if (!entity)
        {
            SilverEngine::logger.error("实体注册表：实体分配失败");
            return 0;
        }

        实体表.emplace(id, std::move(entity));
        return id;
    }

    bool 实体注册表::实体销毁(std::uint64_t id)
    {
        return 实体表.erase(id) != 0;
    }

    实体* 实体注册表::实体获取(std::uint64_t id)
    {
        // 查找实体
        const auto it = 实体表.find(id);
        // 不存在返回空
        if (it == 实体表.end())
            return nullptr;
        return it->second.get();
    }

    const 实体* 实体注册表::实体获取(std::uint64_t id) const
    {
        // 查找实体
        const auto it = 实体表.find(id);
        // 不存在返回空
        if (it == 实体表.end())
            return nullptr;
        return it->second.get();
    }

    void 实体注册表::更新(float dt)
    {
        // 按编号升序更新
        for (auto& entry : 实体表)
            entry.second->更新(dt);
    }

    void 实体注册表::清空(void)
    {
        实体表.clear();
    }

    const std::map<std::uint64_t, std::unique_ptr<实体>>& 实体注册表::实体表获取(void) const
    {
        return 实体表;
    }
}
