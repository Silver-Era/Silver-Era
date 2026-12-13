#include "World/对象/演员.h"
#include "World/对象/演员系统.h"
#include "World/对象/碰撞关联.h"

#include "Engine/EngineSystem/src/world/ecs/ECS系统运行包.h"
#include "Foundation/运行日志/运行日志.h"

namespace Sliver_Era
{
    namespace
    {
        //自检项检查
        bool 检查(bool condition, const char* name)
        {
            //失败项单独留痕
            if (!condition)
                日志错误("对象自检：{} 失败", name);
            return condition;
        }
    }

    bool 对象自检运行(void)
    {
        bool ok = true;

        //演员构建与元信息
        SilverEngine::ECS_Store store{};
        const SilverEngine::Entity player = actor_build(store, Actor_Desc{ 1, "玩家" });
        ok = 检查(!player.empty(), "演员构建") && ok;
        ok = 检查(actor_type_get(store, player) == 1, "演员类型编号") && ok;
        const Actor_Info* info = actor_info_get(store, player);
        ok = 检查(info != nullptr && info->name == "玩家", "演员名称") && ok;

        //碰撞体关联建立与双向查询
        Collider_Index index{};
        ok = 检查(index.link(store, player, 7), "碰撞关联建立") && ok;
        std::uint64_t collider_ID = 0;
        ok = 检查(index.collider_find(store, player, collider_ID) && collider_ID == 7,
            "演员反查碰撞体") && ok;
        ok = 检查(index.actor_find(7) == player, "碰撞体反查演员") && ok;

        //碰撞体被占用时拒绝重复关联
        const SilverEngine::Entity resource = actor_build(store, Actor_Desc{ 2, "矿石" });
        ok = 检查(!resource.empty(), "第二演员构建") && ok;
        ok = 检查(!index.link(store, resource, 7), "碰撞体占用拒绝") && ok;

        //解除关联后反向映射消失
        index.unlink(store, player);
        ok = 检查(index.actor_find(7).empty(), "关联解除后反向映射清除") && ok;

        //重新关联给另一演员并随演员卸载清空
        ok = 检查(index.link(store, resource, 7), "关联改挂") && ok;
        ok = 检查(actor_unload(store, resource, index), "演员卸载") && ok;
        ok = 检查(!store.entity_alive(resource), "卸载后实体不存活") && ok;
        ok = 检查(index.size() == 0, "卸载后映射清空") && ok;

        日志信息("对象自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
