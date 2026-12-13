#include "Presentation/相机/游戏相机.h"

#include <cmath>

#include "Foundation/玩法参数/玩法参数.h"

namespace SilverEra
{
    namespace
    {
        // 方向由偏航/俯仰计算：前 = (-sin(yaw)cos(pitch), sin(pitch), -cos(yaw)cos(pitch))
        void 方向计算(const 玩家状态& player, float out[3])
        {
            const float cos_pitch = std::cos(player.pitch);
            out[0] = -std::sin(player.yaw) * cos_pitch;
            out[1] = std::sin(player.pitch);
            out[2] = -std::cos(player.yaw) * cos_pitch;
        }
    }

    相机模式 游戏相机::模式获取(void) const
    {
        return mode;
    }

    void 游戏相机::模式设置(相机模式 mode)
    {
        this->mode = mode;
    }

    void 游戏相机::模式切换(void)
    {
        //第一 ↔ 第三人称
        mode = mode == 相机模式::第一人称 ? 相机模式::第三人称 : 相机模式::第一人称;
    }

    相机状态& 游戏相机::状态获取(void)
    {
        return state;
    }

    const 相机状态& 游戏相机::状态获取(void) const
    {
        return state;
    }

    void 游戏相机::距离设置(float distance)
    {
        //配置中的第三人称距离区间
        const 玩法参数表& 参数 = 玩法参数获取();
        //钳制到合法区间
        if (distance < 参数.相机距离最小)
            distance = 参数.相机距离最小;
        else if (distance > 参数.相机距离最大)
            distance = 参数.相机距离最大;
        state.distance = distance;
    }

    void 游戏相机::视场角设置(float radians)
    {
        //配置中的视场角区间
        const 玩法参数表& 参数 = 玩法参数获取();
        //钳制到合法区间
        if (radians < 参数.相机视场角最小)
            radians = 参数.相机视场角最小;
        else if (radians > 参数.相机视场角最大)
            radians = 参数.相机视场角最大;
        state.fov = radians;
    }

    void 游戏相机::更新(const 玩家状态& player, float dt)
    {
        //配置中的眼高、注视高度与平滑系数
        const 玩法参数表& 参数 = 玩法参数获取();
        //视线方向
        float direction[3] = {};
        方向计算(player, direction);

        //第一人称：眼点在脚底上方，注视点沿视线
        if (mode == 相机模式::第一人称)
        {
            state.position[0] = player.position[0];
            state.position[1] = player.position[1] + 参数.相机眼高;
            state.position[2] = player.position[2];
            state.target[0] = state.position[0] + direction[0];
            state.target[1] = state.position[1] + direction[1];
            state.target[2] = state.position[2] + direction[2];
            return;
        }

        //第三人称：注视点在胸口，眼点在后方
        const float focus[3] = {
            player.position[0],
            player.position[1] + 参数.相机第三人称高度,
            player.position[2] };
        const float desired[3] = {
            focus[0] - direction[0] * state.distance,
            focus[1] - direction[1] * state.distance,
            focus[2] - direction[2] * state.distance };

        //平滑跟随（dt 越大越接近目标）
        float alpha = 1.0f;
        if (dt > 0.0f)
            alpha = 1.0f - std::exp(-参数.相机平滑系数 * dt);
        if (alpha < 0.0f)
            alpha = 0.0f;
        else if (alpha > 1.0f)
            alpha = 1.0f;
        for (int axis = 0; axis < 3; ++axis)
            state.position[axis] += (desired[axis] - state.position[axis]) * alpha;
        state.target[0] = focus[0];
        state.target[1] = focus[1];
        state.target[2] = focus[2];
    }
}
