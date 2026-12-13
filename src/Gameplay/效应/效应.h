#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "Engine/EngineSystem/src/world/ecs/ECS系统运行包.h"

namespace Sliver_Era
{
    //效应操作
    enum class Effect_Op
    {
        //加算
        add,
        //乘算
        mul,
        //赋值
        set,
        //翻转（非零归零，零归一）
        toggle,
        //结构变更（由玩法层经命令缓冲执行）
        structural
    };

    //效应操作文本解析
    bool effect_op_parse(const std::string& text, Effect_Op& receiver);
    //效应操作文本获取
    const char* effect_op_text(const Effect_Op op);

    //瞬时效应请求
    struct Effect_Request
    {
        //效应来源演员
        SilverEngine::Entity source{};
        //效应目标演员
        SilverEngine::Entity target{};
        //配置中的效应编号
        std::uint32_t effect_id = 0;
        //效应操作
        Effect_Op op = Effect_Op::add;
        //作用数值
        double amount = 0.0;
        //作用属性键（类型化组件或 Attributes 中的键名）
        std::string attribute{};
    };

    //持续效应实例记录
    struct Effect_Record
    {
        //效应来源演员
        SilverEngine::Entity source{};
        //配置中的效应编号
        std::uint32_t effect_id = 0;
        //效应操作
        Effect_Op op = Effect_Op::add;
        //单次作用数值
        double amount = 0.0;
        //作用属性键
        std::string attribute{};
        //剩余时长（秒）
        double remaining = 0.0;
        //结算周期（秒，零表示不按周期结算）
        double tick = 0.0;
        //周期累计时间
        double tick_accum = 0.0;
        //执行阶段（语义归玩法层）
        std::uint32_t phase = 0;
        //执行优先级（数值越大越先执行，语义归玩法层）
        std::uint32_t priority = 0;
    };

    /*
    效应集合组件
    ECS 组件槽对同一类型每实体只允许一份，故用本组件承载同一目标上的多条持续效应。
    */
    struct Effect_Instance
    {
        //归属实体槽位
        std::uint32_t owner = 0;
        //持续效应实例集合
        std::vector<Effect_Record> records{};
    };
}
