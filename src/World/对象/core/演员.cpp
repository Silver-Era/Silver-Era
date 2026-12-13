#include "World/对象/演员.h"

namespace Sliver_Era
{
    Actor_Info* actor_info_get(SilverEngine::ECS_Store& store, SilverEngine::Entity actor)
    {
        return store.component_get<Actor_Info>(actor);
    }

    std::uint32_t actor_type_get(SilverEngine::ECS_Store& store, SilverEngine::Entity actor)
    {
        //获取演员元信息
        const Actor_Info* info = store.component_get<Actor_Info>(actor);
        //无元信息按零类型处理
        if (info == nullptr)
            return 0;
        return info->type_id;
    }
}
