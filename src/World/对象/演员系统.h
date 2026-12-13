#pragma once

#include <cstdint>
#include <string>

#include "Engine/EngineSystem/src/world/ecs/ECS系统运行包.h"
#include "World/对象/碰撞关联.h"

namespace Sliver_Era
{
    //演员描述（构建参数）
    struct Actor_Desc
    {
        //演员类型编号（效应表按此编号配对）
        std::uint32_t type_id = 0;
        //演员名称
        std::string name{};
    };

    //演员构建（创建实体并挂载元信息；失败时回收实体）
    SilverEngine::Entity actor_build(SilverEngine::ECS_Store& store, const Actor_Desc& desc);
    //演员卸载（先解除碰撞体映射，再销毁实体）
    bool actor_unload(SilverEngine::ECS_Store& store, SilverEngine::Entity actor,
        Collider_Index& index);

    /*
    对象模块自检
    校验演员构建/类型编号、碰撞体关联的双向查询、占用拒绝与卸载清理。
    */
    bool 对象自检运行(void);
}
