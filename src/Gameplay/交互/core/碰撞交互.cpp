#include "Gameplay/交互/碰撞交互.h"

#include <optional>
#include <vector>

#include "Foundation/运行日志/运行日志.h"
#include "World/对象/演员.h"

namespace Sliver_Era
{
    namespace
    {
        //效应入队（瞬时直接结算，持续挂载，来源销毁只记命令）
        void effect_queue(SilverEngine::ECS_Store& store, SilverEngine::Entity source,
            SilverEngine::Entity target, const Effect_Desc& desc,
            const Effect_Dispatcher& dispatcher, SilverEngine::Command_Buffer& buffer,
            std::vector<SilverEngine::Entity>& doomed)
        {
            //构建效应请求
            Effect_Request request{};
            request.source = source;
            request.target = target;
            request.effect_id = desc.effect_id;
            request.op = desc.op;
            request.amount = desc.amount;
            request.attribute = desc.attribute;

            //瞬时效应立即结算，持续效应挂载组件
            if (desc.duration <= 0.0)
                effect_apply(store, request, dispatcher);
            else
                effect_mount(store, request, desc.duration, desc.tick);

            //不要求销毁来源
            if (!desc.destroy_source)
                return;

            //同一来源只销毁一次
            for (const SilverEngine::Entity& item : doomed)
                if (item == source)
                    return;

            doomed.push_back(source);
            buffer.entity_destroy(source);
        }
    }

    void collision_apply(SilverEngine::ECS_Store& store,
        const std::vector<SilverEngine::Collision_Detail>& details, const Effect_Table& table,
        const Collider_Index& index, const Effect_Dispatcher& dispatcher,
        SilverEngine::Command_Buffer& buffer)
    {
        //已登记销毁的来源集合
        std::vector<SilverEngine::Entity> doomed{};

        //逐碰撞对处理
        for (const SilverEngine::Collision_Detail& detail : details)
        {
            //反查两侧碰撞体对应的演员
            const SilverEngine::Entity actor_A = index.actor_find(detail.collider_A);
            const SilverEngine::Entity actor_B = index.actor_find(detail.collider_B);

            //任一碰撞体未关联存活演员则跳过
            if (actor_A.empty() || actor_B.empty()
                || !store.entity_alive(actor_A) || !store.entity_alive(actor_B))
            {
                日志警告("碰撞交互：碰撞对缺少演员 碰撞体A={} 碰撞体B={}",
                    detail.collider_A, detail.collider_B);
                continue;
            }

            //读取双方类型
            const std::uint32_t type_A = actor_type_get(store, actor_A);
            const std::uint32_t type_B = actor_type_get(store, actor_B);

            //A → B 方向
            const std::vector<Effect_Desc>* effects_A = table.pair_seek(type_A, type_B);
            if (effects_A != nullptr)
                for (const Effect_Desc& desc : *effects_A)
                    effect_queue(store, actor_A, actor_B, desc, dispatcher, buffer, doomed);

            //B → A 方向
            const std::vector<Effect_Desc>* effects_B = table.pair_seek(type_B, type_A);
            if (effects_B != nullptr)
                for (const Effect_Desc& desc : *effects_B)
                    effect_queue(store, actor_B, actor_A, desc, dispatcher, buffer, doomed);
        }
    }

    void collision_step(SilverEngine::ECS_Store& store, SilverEngine::Collision_Proxy& proxy,
        const std::string& region, const Effect_Table& table, const Collider_Index& index,
        const Effect_Dispatcher& dispatcher, SilverEngine::Command_Buffer& buffer)
    {
        //执行区域碰撞检测
        const std::optional<std::vector<SilverEngine::Collision_Detail>> details =
            proxy.region_detect(region);

        //检测不可用时只提交遗留命令
        if (!details.has_value())
        {
            buffer.flush(store);
            return;
        }

        //应用碰撞效应
        collision_apply(store, details.value(), table, index, dispatcher, buffer);

        //帧末提交结构变更命令
        buffer.flush(store);
    }
}
