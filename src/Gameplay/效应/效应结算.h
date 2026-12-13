#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>

#include "Engine/EngineSystem/src/world/ecs/ECS系统运行包.h"
#include "Gameplay/效应/效应.h"

namespace Sliver_Era
{
    //类型化属性写入规则
    using Effect_Rule = std::function<bool(SilverEngine::ECS_Store&, SilverEngine::Entity,
        Effect_Op, double)>;

    /*
    效应分派器
    属性键 → 类型化组件写入规则；未登记规则的属性键回落到目标的 Attributes 组件。
    效应叠加、冷却、驱散、优先级等语义归玩法层，本分派器只负责单次写入。
    */
    class Effect_Dispatcher
    {
    public:
        //写入规则绑定（键为空或规则为空时拒绝）
        bool rule_bind(const std::string& attribute, Effect_Rule rule);
        //写入规则存在性判定
        bool rule_has(const std::string& attribute) const;
        //属性写入（规则优先，缺规则回落属性表）
        bool value_write(SilverEngine::ECS_Store& store, SilverEngine::Entity target,
            const std::string& attribute, const Effect_Op op, const double amount) const;

    private:
        //属性键 → 写入规则
        std::unordered_map<std::string, Effect_Rule> rules;
    };

    //瞬时效应结算
    bool effect_apply(SilverEngine::ECS_Store& store, const Effect_Request& request,
        const Effect_Dispatcher& dispatcher);
    //持续效应挂载
    bool effect_mount(SilverEngine::ECS_Store& store, const Effect_Request& request,
        const double duration, const double tick, const std::uint32_t phase = 0,
        const std::uint32_t priority = 0);
    //持续效应推进（每逻辑帧调用一次）
    void effect_step(SilverEngine::ECS_Store& store, const Effect_Dispatcher& dispatcher,
        float dt);

    /*
    效应模块自检
    校验操作文本、效应表加载与查询、类型化规则与属性表回落、持续效应周期结算与清理。
    */
    bool 效应自检运行(void);
}
