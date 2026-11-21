#include "实体/玩家.h"

#include <cmath>
#include <new>
#include <utility>

namespace Sliver_Era
{
    namespace
    {
        // 圆周率
        constexpr float 圆周率 = 3.14159265f;
        // 完整圆周
        constexpr float 完整圆周 = 6.28318531f;
    }

    const char* 玩家组件::名称(void) const
    {
        return "玩家";
    }

    void 玩家组件::更新(float dt)
    {
        // 非正步长不推进
        if (!(dt > 0.0f))
            return;

        // 水平速度衰减
        const float damping = 1.0f - 玩家水平阻尼 * dt;
        const float factor = damping > 0.0f ? damping : 0.0f;
        state.velocity[0] *= factor;
        state.velocity[2] *= factor;

        // 重力
        state.velocity[1] -= 玩家重力 * dt;

        // 位置积分
        state.position[0] += state.velocity[0] * dt;
        state.position[1] += state.velocity[1] * dt;
        state.position[2] += state.velocity[2] * dt;

        // 地面钳制
        if (state.position[1] <= ground_height)
        {
            state.position[1] = ground_height;
            state.velocity[1] = 0.0f;
            state.on_ground = true;
        }
        else
            state.on_ground = false;
    }

    玩家状态& 玩家组件::状态获取(void)
    {
        return state;
    }

    const 玩家状态& 玩家组件::状态获取(void) const
    {
        return state;
    }

    void 玩家组件::速度设置(float x, float y, float z)
    {
        state.velocity[0] = x;
        state.velocity[1] = y;
        state.velocity[2] = z;
    }

    void 玩家组件::位置设置(float x, float y, float z)
    {
        state.position[0] = x;
        state.position[1] = y;
        state.position[2] = z;
    }

    void 玩家组件::朝向设置(float yaw, float pitch)
    {
        // 偏航归一到 [-π, π]
        float wrapped = std::fmod(yaw + 圆周率, 完整圆周);
        if (wrapped < 0.0f)
            wrapped += 完整圆周;
        state.yaw = wrapped - 圆周率;

        // 俯仰钳制
        if (pitch > 玩家俯仰上限)
            pitch = 玩家俯仰上限;
        else if (pitch < -玩家俯仰上限)
            pitch = -玩家俯仰上限;
        state.pitch = pitch;
    }

    void 玩家组件::地面高度设置(float height)
    {
        ground_height = height;
    }

    实体* 玩家创建(实体注册表& registry)
    {
        // 创建实体
        const std::uint64_t id = registry.实体创建();
        if (id == 0)
            return nullptr;

        // 获取实体
        实体* entity = registry.实体获取(id);
        if (entity == nullptr)
            return nullptr;

        // 挂载玩家组件（禁用异常）
        std::unique_ptr<组件> component(new (std::nothrow) 玩家组件());
        if (!component || !entity->组件挂载(std::move(component)))
        {
            registry.实体销毁(id);
            return nullptr;
        }
        return entity;
    }
}
