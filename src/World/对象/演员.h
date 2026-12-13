#pragma once

#include <cstdint>
#include <string>

#include "Engine/EngineFoundation/src/event/Event_Terminal/事件终端.h"
#include "Engine/EngineSystem/src/world/ecs/ECS系统运行包.h"

namespace Sliver_Era
{
    /*
    演员元信息组件
    演员 —— 一切可交互对象的统一身份，由一个实体 + 本组件构成；
    承载类型标识、名称、事件终端与事件发送权限密钥。
    事件终端不可拷贝，故本组件只能移动，禁止写入命令缓冲。
    */
    struct Actor_Info
    {
        //归属实体槽位
        std::uint32_t owner = 0;
        //演员类型编号（效应的源/目标类型键）
        std::uint32_t type_id = 0;
        //演员名称
        std::string name{};
        //事件终端
        SilverEngine::Event_Terminal event_terminal{};
        //事件发送权限密钥
        std::int64_t acl_key = 0;
    };

    //演员元信息获取（缺失返回空指针）
    Actor_Info* actor_info_get(SilverEngine::ECS_Store& store, SilverEngine::Entity actor);
    //演员类型编号获取（缺失按零类型处理）
    std::uint32_t actor_type_get(SilverEngine::ECS_Store& store, SilverEngine::Entity actor);
}
