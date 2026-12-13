#include "Gameplay/交互/碰撞交互.h"

#include <cmath>
#include <vector>

#include "Foundation/运行日志/运行日志.h"
#include "World/对象/演员系统.h"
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
                日志错误("碰撞交互自检：{} 失败", name);
            return condition;
        }
    }

    bool 碰撞交互自检运行(void)
    {
        bool ok = true;

        //演员与碰撞体关联
        SilverEngine::ECS_Store store{};
        Collider_Index index{};
        const SilverEngine::Entity player = actor_build(store, Actor_Desc{ 1, "玩家" });
        const SilverEngine::Entity resource = actor_build(store, Actor_Desc{ 2, "矿石" });
        ok = 检查(index.link(store, player, 11) && index.link(store, resource, 22),
            "演员与碰撞体关联") && ok;

        //效应表：玩家 × 矿石 → 矿石属性减值
        const nlohmann::json config = nlohmann::json::parse(R"({
            "pairs": [
                { "source_type": 1, "target_type": 2,
                  "effects": [ { "effect_id": 1, "attribute": "储量", "op": "add", "amount": -3 } ] }
            ]
        })");
        Effect_Table table{};
        ok = 检查(table.config_load(config), "效应表加载") && ok;

        //碰撞详情 → 应用效应（无类型化规则时回落属性表）
        Effect_Dispatcher dispatcher{};
        SilverEngine::Command_Buffer buffer{};
        std::vector<SilverEngine::Collision_Detail> details(1);
        details[0].collider_A = 11;
        details[0].collider_B = 22;
        collision_apply(store, details, table, index, dispatcher, buffer);
        buffer.flush(store);

        const Attributes* sheet = store.component_get<Attributes>(resource);
        bool found = false;
        double amount = 0.0;
        if (sheet != nullptr)
        {
            const auto it = sheet->values.find("储量");
            if (it != sheet->values.end())
            {
                found = true;
                amount = it->second;
            }
        }
        ok = 检查(found && std::fabs(amount + 3.0) < 1e-9, "碰撞效应写入目标") && ok;
        ok = 检查(!store.component_has<Attributes>(player), "未误写来源") && ok;

        //缺演员的碰撞对只告警不崩溃
        details[0].collider_B = 99;
        collision_apply(store, details, table, index, dispatcher, buffer);
        buffer.flush(store);
        ok = 检查(true, "缺演员碰撞对容错") && ok;

        //来源销毁经命令缓冲在帧末提交
        const nlohmann::json doomed_config = nlohmann::json::parse(R"({
            "pairs": [
                { "source_type": 1, "target_type": 2,
                  "effects": [ { "effect_id": 2, "attribute": "储量", "op": "add", "amount": -1,
                                 "destroy_source": true } ] }
            ]
        })");
        ok = 检查(table.config_load(doomed_config), "销毁型效应表加载") && ok;
        details[0].collider_B = 22;
        collision_apply(store, details, table, index, dispatcher, buffer);
        ok = 检查(store.entity_alive(player), "提交前来源仍存活") && ok;
        buffer.flush(store);
        ok = 检查(!store.entity_alive(player), "帧末提交后来源销毁") && ok;

        日志信息("碰撞交互自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
