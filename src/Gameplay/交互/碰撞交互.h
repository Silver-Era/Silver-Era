#pragma once

#include <string>
#include <vector>

#include "Engine/EngineSystem/src/collision/Collision_Proxy/碰撞代理器.h"
#include "Engine/EngineSystem/src/collision/Common/碰撞数据类型.h"
#include "Engine/EngineSystem/src/world/ecs/ECS系统运行包.h"
#include "Gameplay/效应/效应表.h"
#include "Gameplay/效应/效应结算.h"
#include "World/对象/碰撞关联.h"

namespace Sliver_Era
{
    /*
    碰撞效应应用
    碰撞详情 → 碰撞体反查演员 → 双向查询效应表 → 生成并结算效应；
    需要销毁的技能实体只写入命令缓冲，不在此处直接销毁。
    */
    void collision_apply(SilverEngine::ECS_Store& store,
        const std::vector<SilverEngine::Collision_Detail>& details, const Effect_Table& table,
        const Collider_Index& index, const Effect_Dispatcher& dispatcher,
        SilverEngine::Command_Buffer& buffer);

    /*
    碰撞闭环推进
    执行区域碰撞检测 → 应用碰撞效应 → 帧末提交结构变更命令。
    碰撞系统只提供检测结果，演员生命周期由调用者管理。
    */
    void collision_step(SilverEngine::ECS_Store& store, SilverEngine::Collision_Proxy& proxy,
        const std::string& region, const Effect_Table& table, const Collider_Index& index,
        const Effect_Dispatcher& dispatcher, SilverEngine::Command_Buffer& buffer);

    /*
    碰撞交互自检
    校验碰撞体反查演员、效应写入目标、缺演员容错与来源销毁的命令缓冲提交时机。
    */
    bool 碰撞交互自检运行(void);
}
