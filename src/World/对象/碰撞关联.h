#pragma once

#include <cstddef>
#include <cstdint>
#include <unordered_map>

#include "Engine/EngineSystem/src/world/ecs/ECS系统运行包.h"

namespace Sliver_Era
{
    //碰撞体关联组件
    struct Collider_Link
    {
        //归属实体槽位
        std::uint32_t owner = 0;
        //碰撞体编号
        std::uint64_t collider_ID = 0;
    };

    /*
    碰撞体索引
    维护「碰撞体编号 → 演员句柄」的反向映射；正向关联存放在演员的
    Collider_Link 组件里，两者由 link/unlink 同步维护。
    */
    class Collider_Index
    {
    public:
        //碰撞体关联建立（碰撞体已被其他演员占用时拒绝）
        bool link(SilverEngine::ECS_Store& store, SilverEngine::Entity actor,
            const std::uint64_t& collider_ID);
        //碰撞体关联解除
        bool unlink(SilverEngine::ECS_Store& store, SilverEngine::Entity actor);
        //按碰撞体编号反查演员（未登记返回空句柄）
        SilverEngine::Entity actor_find(const std::uint64_t& collider_ID) const;
        //按演员读取碰撞体编号
        bool collider_find(SilverEngine::ECS_Store& store, SilverEngine::Entity actor,
            std::uint64_t& receiver) const;
        //映射数量获取
        std::size_t size(void) const;
        //映射清空
        void clear(void);

    private:
        //碰撞体编号 → 演员句柄
        std::unordered_map<std::uint64_t, SilverEngine::Entity> collider_map;
    };
}
