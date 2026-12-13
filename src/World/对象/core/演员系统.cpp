#include "World/对象/演员系统.h"

#include <utility>

#include "Foundation/运行日志/运行日志.h"
#include "World/对象/演员.h"

namespace Sliver_Era
{
    SilverEngine::Entity actor_build(SilverEngine::ECS_Store& store, const Actor_Desc& desc)
    {
        //创建承载实体
        SilverEngine::Entity actor = store.entity_create();
        //实体创建失败
        if (actor.empty())
        {
            日志错误("演员构建：实体创建失败");
            return SilverEngine::Entity{};
        }

        //装配元信息（事件终端随组件移动，不拷贝）
        Actor_Info info{};
        info.type_id = desc.type_id;
        info.name = desc.name;
        info.acl_key = static_cast<std::int64_t>(info.event_terminal.key().value_or(0));

        //挂载元信息组件
        if (store.component_add<Actor_Info>(actor, std::move(info)) == nullptr)
        {
            日志错误("演员构建：元信息组件挂载失败 类型={} 名称={}", desc.type_id, desc.name);
            store.entity_destroy(actor);
            return SilverEngine::Entity{};
        }
        return actor;
    }

    bool actor_unload(SilverEngine::ECS_Store& store, SilverEngine::Entity actor,
        Collider_Index& index)
    {
        //句柄无效
        if (!store.entity_alive(actor))
            return false;
        //先解除碰撞体映射，避免留下悬空反向映射
        index.unlink(store, actor);
        //销毁实体（组件级联清理）
        return store.entity_destroy(actor);
    }
}
