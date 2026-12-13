#include "World/对象/碰撞关联.h"

#include <utility>

#include "Foundation/运行日志/运行日志.h"

namespace Sliver_Era
{
    bool Collider_Index::link(SilverEngine::ECS_Store& store, SilverEngine::Entity actor,
        const std::uint64_t& collider_ID)
    {
        //演员句柄无效
        if (!store.entity_alive(actor))
        {
            日志警告("碰撞关联：演员句柄无效");
            return false;
        }
        //碰撞体编号无效
        if (collider_ID == 0)
        {
            日志警告("碰撞关联：碰撞体编号无效");
            return false;
        }

        //碰撞体已被其他演员占用
        auto it = collider_map.find(collider_ID);
        if (it != collider_map.end() && !(it->second == actor))
        {
            日志警告("碰撞关联：碰撞体 {} 已被其他演员占用", collider_ID);
            return false;
        }

        //清理演员旧关联（保证一个演员只挂一个碰撞体）
        unlink(store, actor);

        //已有组件则更新编号，否则新增
        Collider_Link* linkage = store.component_get<Collider_Link>(actor);
        if (linkage == nullptr)
        {
            Collider_Link link{};
            link.collider_ID = collider_ID;
            linkage = store.component_add<Collider_Link>(actor, std::move(link));
        }
        else
            linkage->collider_ID = collider_ID;

        //组件挂载失败
        if (linkage == nullptr)
        {
            日志错误("碰撞关联：关联组件挂载失败 碰撞体={}", collider_ID);
            return false;
        }

        //登记反向映射
        collider_map.insert_or_assign(collider_ID, actor);
        return true;
    }

    bool Collider_Index::unlink(SilverEngine::ECS_Store& store, SilverEngine::Entity actor)
    {
        //清除演员持有的关联组件
        bool removed = store.component_remove<Collider_Link>(actor);
        //清除指向该演员的全部反向映射
        for (auto it = collider_map.begin(); it != collider_map.end();)
        {
            if (it->second == actor)
                it = collider_map.erase(it);
            else
                ++it;
        }
        return removed;
    }

    SilverEngine::Entity Collider_Index::actor_find(const std::uint64_t& collider_ID) const
    {
        //查找反向映射
        auto it = collider_map.find(collider_ID);
        //未登记返回空句柄
        if (it == collider_map.end())
            return SilverEngine::Entity{};
        return it->second;
    }

    bool Collider_Index::collider_find(SilverEngine::ECS_Store& store,
        SilverEngine::Entity actor, std::uint64_t& receiver) const
    {
        //读取演员关联组件
        const Collider_Link* linkage = store.component_get<Collider_Link>(actor);
        //演员尚未关联碰撞体
        if (linkage == nullptr)
            return false;
        receiver = linkage->collider_ID;
        return true;
    }

    std::size_t Collider_Index::size(void) const
    {
        return collider_map.size();
    }

    void Collider_Index::clear(void)
    {
        collider_map.clear();
    }
}
