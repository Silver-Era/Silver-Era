#include "World/实体/实体.h"

#include <cstdint>
#include <string>
#include <vector>

#include "Foundation/运行日志/运行日志.h"

namespace Sliver_Era
{
    namespace
    {
        /*
        自检项检查
        条件不成立时记录失败项名称并返回假。
        */
        bool 检查(bool condition, const char* name)
        {
            // 失败项单独留痕
            if (!condition)
                日志错误("实体自检：{} 失败", name);
            return condition;
        }

        /*
        记录组件
        ECS 组件约束：可移动且带可赋值 owner 字段；名称用于遍历核对。
        */
        class 记录组件 final
        {
        public:
            // 归属实体槽位
            std::uint32_t owner = 0;
            // 组件名
            std::string name{};
        };
    }

    bool 实体自检运行(void)
    {
        bool ok = true;

        // 空世界：无实体，空句柄不可操作
        实体世界 world;
        ok = 检查(world.entity_size() == 0, "空世界实体数为零") && ok;
        ok = 检查(!world.entity_alive(实体{}), "空句柄不存活") && ok;
        ok = 检查(!world.entity_destroy(实体{}), "空句柄销毁被拒绝") && ok;
        ok = 检查(world.component_add<记录组件>(实体{}) == nullptr, "空句柄挂载被拒绝") && ok;

        // 创建：句柄非空、互不相同、槽位不同、均存活
        const 实体 first = world.entity_create();
        const 实体 second = world.entity_create();
        ok = 检查(!first.empty() && !second.empty(), "实体句柄非空") && ok;
        ok = 检查(first != second && first.index() != second.index(), "实体句柄互不相同") && ok;
        ok = 检查(world.entity_alive(first) && world.entity_alive(second), "新实体存活") && ok;
        ok = 检查(world.entity_size() == 2, "创建后实体数为二") && ok;

        // 组件挂载：归属槽位由组件池写入
        记录组件* first_component = world.component_add<记录组件>(first);
        ok = 检查(first_component != nullptr, "挂载记录组件") && ok;
        ok = 检查(first_component != nullptr && first_component->owner == first.index(),
            "组件归属槽位一致") && ok;
        ok = 检查(world.component_has<记录组件>(first), "组件存在性判定") && ok;
        ok = 检查(world.component_get<记录组件>(second) == nullptr, "未挂载实体取组件返回空") && ok;

        // 同类型组件重复挂载被拒绝
        ok = 检查(world.component_add<记录组件>(first) == nullptr, "同类型组件重复挂载被拒绝") && ok;
        ok = 检查(world.component_size<记录组件>() == 1, "组件数量为一") && ok;

        // 单组件遍历：逐实体回调，归属句柄可还原
        world.component_add<记录组件>(second);
        std::vector<std::uint32_t> owners;
        world.component_each<记录组件>([&owners](实体 owner, 记录组件& component)
        {
            // 回调句柄须与组件归属槽位一致
            if (owner.index() == component.owner)
                owners.push_back(component.owner);
        });
        ok = 检查(owners.size() == 2, "遍历命中两个组件") && ok;
        ok = 检查(owners.size() == 2 && owners[0] != owners[1], "遍历归属槽位互不相同") && ok;

        // 组件删除：影响存在性与数量
        ok = 检查(world.component_remove<记录组件>(second), "删除记录组件") && ok;
        ok = 检查(!world.component_has<记录组件>(second), "删除后不存在该组件") && ok;
        ok = 检查(!world.component_remove<记录组件>(second), "重复删除被拒绝") && ok;
        ok = 检查(world.component_size<记录组件>() == 1, "删除后组件数量为一") && ok;

        // 销毁：级联清理组件，旧句柄失效
        ok = 检查(world.entity_destroy(first), "销毁实体") && ok;
        ok = 检查(!world.entity_alive(first), "销毁后句柄不存活") && ok;
        ok = 检查(!world.component_has<记录组件>(first), "销毁后组件被级联清理") && ok;
        ok = 检查(!world.entity_destroy(first), "重复销毁被拒绝") && ok;
        ok = 检查(world.entity_size() == 1, "销毁后实体数为一") && ok;

        // 槽位复用后代际推进：新句柄不等于旧句柄
        const 实体 reused = world.entity_create();
        ok = 检查(!reused.empty() && reused != first, "槽位复用后句柄不复用") && ok;
        ok = 检查(!world.entity_alive(first), "槽位复用后旧句柄仍失效") && ok;

        // 清空：实体与组件同时归零
        world.clear();
        ok = 检查(world.entity_size() == 0, "清空后实体数为零") && ok;
        ok = 检查(!world.entity_alive(second), "清空后旧句柄不存活") && ok;
        ok = 检查(world.component_size<记录组件>() == 0, "清空后组件数为零") && ok;

        日志信息("实体自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
