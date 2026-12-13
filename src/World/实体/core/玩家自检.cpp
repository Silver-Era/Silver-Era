#include "World/实体/玩家.h"

#include <cmath>

#include "Foundation/运行日志/运行日志.h"
#include "Foundation/玩法参数/玩法参数.h"

namespace SilverEra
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
                日志错误("玩家自检：{} 失败", name);
            return condition;
        }

        // 浮点近似比较
        bool 近似(float left, float right, float epsilon = 1e-4f)
        {
            return std::fabs(left - right) <= epsilon;
        }
    }

    bool 玩家自检运行(void)
    {
        bool ok = true;

        // 初始状态（位置积分由碰撞推进负责，组件本身只维护速度与朝向）
        玩家组件 component;
        ok = 检查(近似(component.状态获取().velocity[0], 0.0f)
            && 近似(component.状态获取().velocity[1], 0.0f)
            && 近似(component.状态获取().velocity[2], 0.0f), "初始速度为零") && ok;
        ok = 检查(component.状态获取().on_ground, "初始着地") && ok;

        // 水平阻尼：非正步长不推进，正步长衰减水平速度
        component.速度设置(2.0f, 0.0f, 0.0f);
        component.更新(0.0f);
        ok = 检查(近似(component.状态获取().velocity[0], 2.0f), "非正步长不推进") && ok;
        component.更新(0.01f);
        ok = 检查(component.状态获取().velocity[0] < 2.0f, "水平速度衰减") && ok;
        for (int step = 0; step < 200; ++step)
            component.更新(0.01f);
        ok = 检查(近似(component.状态获取().velocity[0], 0.0f, 1e-3f), "水平速度趋于零") && ok;

        // 重力：垂直速度按步长累减
        component.速度设置(0.0f, 0.0f, 0.0f);
        component.更新(0.1f);
        ok = 检查(近似(component.状态获取().velocity[1],
            -玩法参数获取().玩家重力 * 0.1f, 1e-3f), "重力推进垂直速度") && ok;

        // 朝向归一与俯仰钳制
        const float 俯仰上限 = 玩法参数获取().玩家俯仰上限;
        component.朝向设置(4.71238898f, 2.0f);
        ok = 检查(近似(component.状态获取().yaw, -1.57079633f), "偏航归一化") && ok;
        ok = 检查(近似(component.状态获取().pitch, 俯仰上限), "俯仰上限钳制") && ok;
        component.朝向设置(0.0f, -2.0f);
        ok = 检查(近似(component.状态获取().pitch, -俯仰上限), "俯仰下限钳制") && ok;

        // 创建玩家：实体存活且挂载唯一组件
        实体世界 world;
        const 实体 entity = 玩家创建(world);
        ok = 检查(!entity.empty(), "创建玩家实体") && ok;
        ok = 检查(world.entity_alive(entity), "玩家实体存活") && ok;
        ok = 检查(world.component_has<玩家组件>(entity), "挂载玩家组件") && ok;
        ok = 检查(world.component_size<玩家组件>() == 1, "玩家组件数量为一") && ok;

        // 组件归属与实体槽位一致
        玩家组件* player = world.component_get<玩家组件>(entity);
        ok = 检查(player != nullptr && player->owner == entity.index(), "组件归属槽位一致") && ok;

        // 未挂载玩家组件的实体
        const 实体 plain = world.entity_create();
        ok = 检查(!plain.empty() && world.component_get<玩家组件>(plain) == nullptr,
            "未挂载玩家组件返回空") && ok;

        // 销毁玩家实体：句柄失效且组件被级联清理
        ok = 检查(world.entity_destroy(entity), "销毁玩家实体") && ok;
        ok = 检查(!world.entity_alive(entity), "销毁后玩家句柄不存活") && ok;
        ok = 检查(world.component_get<玩家组件>(entity) == nullptr, "销毁后玩家组件不可取") && ok;
        ok = 检查(world.entity_size() == 1, "销毁后仅余空实体") && ok;

        日志信息("玩家自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
