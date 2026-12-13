#include "Gameplay/效应/效应结算.h"

#include <utility>
#include <vector>

#include "Foundation/运行日志/运行日志.h"
#include "World/对象/组件集.h"

namespace Sliver_Era
{
    bool Effect_Dispatcher::rule_bind(const std::string& attribute, Effect_Rule rule)
    {
        //属性键或规则为空
        if (attribute.empty() || !rule)
            return false;
        rules.insert_or_assign(attribute, std::move(rule));
        return true;
    }

    bool Effect_Dispatcher::rule_has(const std::string& attribute) const
    {
        return rules.find(attribute) != rules.end();
    }

    bool Effect_Dispatcher::value_write(SilverEngine::ECS_Store& store,
        SilverEngine::Entity target, const std::string& attribute, const Effect_Op op,
        const double amount) const
    {
        //目标句柄无效
        if (!store.entity_alive(target))
            return false;

        //结构变更不在本分派器内结算
        if (op == Effect_Op::structural)
        {
            日志警告("效应分派：结构变更效应应由玩法层经命令缓冲执行 属性={}", attribute);
            return false;
        }

        //已登记类型化规则则交由规则写入
        auto it = rules.find(attribute);
        if (it != rules.end())
            return it->second(store, target, op, amount);

        //回落属性表（缺失则新建）
        Attributes* sheet = store.component_get<Attributes>(target);
        if (sheet == nullptr)
            sheet = store.component_add<Attributes>(target, Attributes{});
        if (sheet == nullptr)
            return false;

        //当前值（缺失键按零起始）
        double& value = sheet->values[attribute];
        switch (op)
        {
        case Effect_Op::add:
            value += amount;
            break;
        case Effect_Op::mul:
            value *= amount;
            break;
        case Effect_Op::set:
            value = amount;
            break;
        case Effect_Op::toggle:
            value = (value != 0.0) ? 0.0 : 1.0;
            break;
        default:
            return false;
        }
        return true;
    }

    bool effect_apply(SilverEngine::ECS_Store& store, const Effect_Request& request,
        const Effect_Dispatcher& dispatcher)
    {
        //目标不存在
        if (!store.entity_alive(request.target))
        {
            日志警告("效应结算：目标不存在 效应编号={}", request.effect_id);
            return false;
        }
        //瞬时写入
        return dispatcher.value_write(store, request.target, request.attribute,
            request.op, request.amount);
    }

    bool effect_mount(SilverEngine::ECS_Store& store, const Effect_Request& request,
        const double duration, const double tick, const std::uint32_t phase,
        const std::uint32_t priority)
    {
        //目标不存在
        if (!store.entity_alive(request.target))
        {
            日志警告("效应挂载：目标不存在 效应编号={}", request.effect_id);
            return false;
        }

        //效应集合组件（缺失则新建）
        Effect_Instance* instance = store.component_get<Effect_Instance>(request.target);
        if (instance == nullptr)
            instance = store.component_add<Effect_Instance>(request.target, Effect_Instance{});
        if (instance == nullptr)
            return false;

        //装配实例记录
        Effect_Record record{};
        record.source = request.source;
        record.effect_id = request.effect_id;
        record.op = request.op;
        record.amount = request.amount;
        record.attribute = request.attribute;
        record.remaining = duration;
        record.tick = tick;
        record.tick_accum = 0.0;
        record.phase = phase;
        record.priority = priority;
        instance->records.push_back(std::move(record));
        return true;
    }

    void effect_step(SilverEngine::ECS_Store& store, const Effect_Dispatcher& dispatcher,
        float dt)
    {
        //待清除效应集合的目标
        std::vector<SilverEngine::Entity> expired{};

        //逐目标推进持续效应
        store.component_each<Effect_Instance>([&](SilverEngine::Entity target,
            Effect_Instance& instance)
        {
            //逐条扣减时长并按周期结算
            for (Effect_Record& record : instance.records)
            {
                //已到期跳过
                if (record.remaining <= 0.0)
                    continue;

                record.remaining -= static_cast<double>(dt);
                if (record.tick > 0.0)
                {
                    record.tick_accum += static_cast<double>(dt);
                    //周期到点结算（可能一帧跨多个周期）
                    while (record.tick_accum >= record.tick && record.remaining >= 0.0)
                    {
                        dispatcher.value_write(store, target, record.attribute,
                            record.op, record.amount);
                        record.tick_accum -= record.tick;
                    }
                }
            }

            //清除非存活实例
            std::erase_if(instance.records,
                [](const Effect_Record& record) { return record.remaining <= 0.0; });
            //集合已空则登记待清除目标
            if (instance.records.empty())
                expired.push_back(target);
        });

        //清除空的效应集合组件
        for (const SilverEngine::Entity& target : expired)
            store.component_remove<Effect_Instance>(target);
    }
}
