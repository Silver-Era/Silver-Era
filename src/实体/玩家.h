#pragma once

#include <cstdint>

#include "实体注册表.h"

namespace Sliver_Era
{
    /*
    玩家状态
    脚底位置、朝向、速度与着地标记；坐标单位为方块。
    */
    struct 玩家状态
    {
        // 脚底位置
        float position[3] = { 0.0f, 1.0f, 0.0f };
        // 偏航（弧度）
        float yaw = 0.0f;
        // 俯仰（弧度，钳制到 ±89°）
        float pitch = 0.0f;
        // 速度（方块/秒）
        float velocity[3] = { 0.0f, 0.0f, 0.0f };
        // 是否着地
        bool on_ground = true;
    };

    // 地面高度（脚底最低 y；当前体素地面顶面）
    inline constexpr float 玩家地面高度 = 1.0f;
    // 重力加速度
    inline constexpr float 玩家重力 = 9.8f;
    // 水平速度衰减率（每秒）
    inline constexpr float 玩家水平阻尼 = 10.0f;
    // 俯仰上限（89°）
    inline constexpr float 玩家俯仰上限 = 1.5533431f;

    /*
    玩家组件
    负责位置积分、朝向归一与地面钳制；碰撞为占位实现。
    */
    class 玩家组件 final : public 组件
    {
    public:
        // 组件名
        const char* 名称(void) const override;
        // 固定更新
        void 更新(float dt) override;

        // 状态访问
        玩家状态& 状态获取(void);
        const 玩家状态& 状态获取(void) const;

        // 速度设置
        void 速度设置(float x, float y, float z);
        // 位置设置
        void 位置设置(float x, float y, float z);
        // 朝向设置（偏航归一，俯仰钳制）
        void 朝向设置(float yaw, float pitch);
        // 地面高度设置（脚底最低 y）
        void 地面高度设置(float height);

    private:
        // 玩家状态
        玩家状态 state{};
        // 当前地面高度
        float ground_height = 玩家地面高度;
    };

    // 创建玩家实体（失败返回空）
    实体* 玩家创建(实体注册表& registry);

    /*
    玩家自检
    校验创建、初始状态、水平移动、重力落地、朝向归一与实体禁用。
    */
    bool 玩家自检运行(void);
}
