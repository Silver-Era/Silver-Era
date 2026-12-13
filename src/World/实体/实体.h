#pragma once

//获取引擎 ECS 运行包
#include "Engine/EngineSystem/src/world/ecs/ECS系统运行包.h"

namespace Sliver_Era
{
    /*
    实体世界
    本作实体与组件统一入口：直接使用引擎 ECS 存储（槽位 + 代际 + 组件位掩码）。
    组件须为可移动类型且带可赋值的 owner 字段（引擎组件类型约束）。
    */
    using 实体世界 = SilverEngine::ECS_Store;

    //实体句柄（高 32 位代际，低 32 位槽位；空句柄值为 0）
    using 实体 = SilverEngine::Entity;

    /*
    实体与组件自检
    校验实体创建与代际失效、组件增删与遍历、销毁级联与清空。
    */
    bool 实体自检运行(void);
}
