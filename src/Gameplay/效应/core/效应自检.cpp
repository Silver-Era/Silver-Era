#include "Gameplay/效应/效应表.h"
#include "Gameplay/效应/效应结算.h"

#include <cmath>

#include "Engine/EngineSystem/src/world/ecs/ECS系统运行包.h"
#include "Foundation/运行日志/运行日志.h"
#include "World/对象/组件集.h"

namespace Sliver_Era
{
    namespace
    {
        //自检项检查
        bool 检查(bool condition, const char* name)
        {
            //失败项单独留痕
            if (!condition)
                日志错误("效应自检：{} 失败", name);
            return condition;
        }
    }

    bool 效应自检运行(void)
    {
        bool ok = true;

        //操作文本往返
        Effect_Op op = Effect_Op::set;
        ok = 检查(effect_op_parse("add", op) && op == Effect_Op::add, "操作文本解析") && ok;
        ok = 检查(std::string(effect_op_text(Effect_Op::toggle)) == "toggle",
            "操作文本输出") && ok;

        //效应表加载
        const nlohmann::json config = nlohmann::json::parse(R"({
            "pairs": [
                { "source_type": 1, "target_type": 2,
                  "effects": [ { "effect_id": 1, "attribute": "生命", "op": "add", "amount": -10 } ] }
            ]
        })");
        Effect_Table table{};
        ok = 检查(table.config_load(config), "效应表加载") && ok;
        ok = 检查(table.pair_size() == 1, "碰撞对数量") && ok;
        ok = 检查(table.pair_seek(1, 2) != nullptr, "碰撞对查询") && ok;
        ok = 检查(table.pair_seek(2, 1) == nullptr, "反向碰撞对未登记") && ok;

        //分派器：类型化规则优先
        SilverEngine::ECS_Store store{};
        const SilverEngine::Entity target = store.entity_create();
        Effect_Dispatcher dispatcher{};
        ok = 检查(dispatcher.rule_bind("生命", [](SilverEngine::ECS_Store& ecs,
            SilverEngine::Entity entity, const Effect_Op rule_op, const double amount)
            {
                //规则内自行保证组件存在
                Health* health = ecs.component_get<Health>(entity);
                if (health == nullptr)
                    health = ecs.component_add<Health>(entity, Health{});
                if (health == nullptr)
                    return false;
                switch (rule_op)
                {
                case Effect_Op::add: health->value += amount; break;
                case Effect_Op::set: health->value = amount; break;
                default: return false;
                }
                return true;
            }), "写入规则绑定") && ok;

        //瞬时效应命中规则
        Effect_Request request{};
        request.target = target;
        request.effect_id = 1;
        request.op = Effect_Op::add;
        request.amount = -10.0;
        request.attribute = "生命";
        ok = 检查(effect_apply(store, request, dispatcher), "瞬时效应结算") && ok;
        const Health* health = store.component_get<Health>(target);
        ok = 检查(health != nullptr && std::fabs(health->value + 10.0) < 1e-9,
            "类型化属性写入") && ok;

        //无规则时回落属性表
        ok = 检查(dispatcher.value_write(store, target, "耐久", Effect_Op::add, 5.0),
            "属性表回落写入") && ok;
        const Attributes* sheet = store.component_get<Attributes>(target);
        bool found = false;
        double durability = 0.0;
        if (sheet != nullptr)
        {
            const auto it = sheet->values.find("耐久");
            if (it != sheet->values.end())
            {
                found = true;
                durability = it->second;
            }
        }
        ok = 检查(found && std::fabs(durability - 5.0) < 1e-9, "属性表数值") && ok;

        //持续效应挂载与周期推进
        Effect_Request periodic{};
        periodic.target = target;
        periodic.effect_id = 2;
        periodic.op = Effect_Op::add;
        periodic.amount = 1.0;
        periodic.attribute = "生命";
        ok = 检查(effect_mount(store, periodic, 0.5, 0.2), "持续效应挂载") && ok;
        effect_step(store, dispatcher, 0.15f);
        effect_step(store, dispatcher, 0.15f);
        health = store.component_get<Health>(target);
        ok = 检查(health != nullptr && health->value > -9.5, "周期结算写入") && ok;
        effect_step(store, dispatcher, 1.0f);
        ok = 检查(!store.component_has<Effect_Instance>(target), "到期效应清理") && ok;

        日志信息("效应自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
