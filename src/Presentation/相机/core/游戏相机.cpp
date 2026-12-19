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

    const char* 相机模式名称(相机模式 mode)
    {
        switch (mode)
        {
        case 相机模式::第一人称:
            return "第一人称";
        case 相机模式::第三人称:
            return "第三人称";
        case 相机模式::越肩视角:
            return "越肩视角";
        case 相机模式::正面视角:
            return "正面视角";
        case 相机模式::俯瞰视角:
            return "俯瞰视角";
        }
        return "第三人称";
    }

    相机模式 相机模式下一个(相机模式 mode)
    {
        switch (mode)
        {
        case 相机模式::第一人称:
            return 相机模式::第三人称;
        case 相机模式::第三人称:
            return 相机模式::越肩视角;
        case 相机模式::越肩视角:
            return 相机模式::正面视角;
        case 相机模式::正面视角:
            return 相机模式::俯瞰视角;
        case 相机模式::俯瞰视角:
            return 相机模式::第一人称;
        }
        return 相机模式::第一人称;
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
        //按固定顺序循环切换全部视角
        mode = 相机模式下一个(mode);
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

        //第三人称及其余环绕视角：注视点在胸口
        const float focus[3] = {
            player.position[0],
            player.position[1] + 参数.相机第三人称高度,
            player.position[2] };
        //玩家朝向的水平右向量（yaw = 0 时为 +X），供越肩视角偏移使用
        const float right_x = std::cos(player.yaw);
        const float right_z = -std::sin(player.yaw);
        //各模式的目标眼点与注视点
        float desired[3] = { focus[0] - direction[0] * state.distance,
            focus[1] - direction[1] * state.distance,
            focus[2] - direction[2] * state.distance };
        float target[3] = { focus[0], focus[1], focus[2] };
        if (mode == 相机模式::越肩视角)
        {
            /*
            越肩视角：右肩后上方近景
            距离缩短到第三人称的 0.62 倍，并向玩家右侧偏移 0.55；注视点右移 0.25 让角色位于画面左侧。
            */
            const float 越肩距离 = state.distance * 0.62f;
            desired[0] = focus[0] - direction[0] * 越肩距离 + right_x * 0.55f;
            desired[1] = focus[1] - direction[1] * 越肩距离 + 0.12f;
            desired[2] = focus[2] - direction[2] * 越肩距离 + right_z * 0.55f;
            target[0] = focus[0] + right_x * 0.25f;
            target[1] = focus[1] + 0.05f;
            target[2] = focus[2] + right_z * 0.25f;
        }
        else if (mode == 相机模式::正面视角)
        {
            //正面视角：相机落在玩家视线前方回望角色
            desired[0] = focus[0] + direction[0] * state.distance;
            desired[1] = focus[1] + direction[1] * state.distance;
            desired[2] = focus[2] + direction[2] * state.distance;
        }
        else if (mode == 相机模式::俯瞰视角)
        {
            //俯瞰视角：沿水平后方向后退，同时抬高到高空俯视
            const float 水平前向x = -std::sin(player.yaw);
            const float 水平前向z = -std::cos(player.yaw);
            const float 高度 = state.distance * 1.8f + 4.0f;
            const float 后退 = state.distance * 0.9f;
            desired[0] = focus[0] - 水平前向x * 后退;
            desired[1] = focus[1] + 高度;
            desired[2] = focus[2] - 水平前向z * 后退;
        }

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
        state.target[0] = target[0];
        state.target[1] = target[1];
        state.target[2] = target[2];
    }
}
