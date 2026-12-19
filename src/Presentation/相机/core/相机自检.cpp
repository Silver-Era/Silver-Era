#include "Presentation/相机/游戏相机.h"

#include <cmath>

#include "Foundation/玩法参数/玩法参数.h"
#include "Foundation/运行日志/运行日志.h"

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
                日志错误("相机自检：{} 失败", name);
            return condition;
        }

        // 浮点近似比较
        bool 近似(float left, float right, float epsilon = 1e-3f)
        {
            return std::fabs(left - right) <= epsilon;
        }
    }

    bool 相机自检运行(void)
    {
        bool ok = true;
        游戏相机 camera;
        //配置中的相机手感参数（未加载时为内置默认值）
        const 玩法参数表& 参数 = 玩法参数获取();

        // 默认模式
        ok = 检查(camera.模式获取() == 相机模式::第一人称, "默认第一人称") && ok;

        // 第一人称：偏航 0、俯仰 0 → 注视方向 -Z
        玩家状态 player{};
        player.position[0] = 0.0f;
        player.position[1] = 1.0f;
        player.position[2] = 0.0f;
        player.yaw = 0.0f;
        player.pitch = 0.0f;
        camera.更新(player, 0.016f);
        const 相机状态& state = camera.状态获取();
        ok = 检查(近似(state.position[1], 1.0f + 参数.相机眼高), "第一人称眼高") && ok;
        ok = 检查(近似(state.target[0], state.position[0])
            && 近似(state.target[2], state.position[2] - 1.0f), "偏航 0 注视 -Z") && ok;

        // 偏航 π/2 → 注视 -X
        player.yaw = 1.57079633f;
        camera.更新(player, 0.016f);
        ok = 检查(近似(state.target[0], state.position[0] - 1.0f)
            && 近似(state.target[2], state.position[2]), "偏航 π/2 注视 -X") && ok;

        // 俯仰上下方向
        player.yaw = 0.0f;
        player.pitch = 1.5533431f;
        camera.更新(player, 0.016f);
        ok = 检查(state.target[1] > state.position[1], "抬头方向向上") && ok;
        player.pitch = -1.5533431f;
        camera.更新(player, 0.016f);
        ok = 检查(state.target[1] < state.position[1], "低头方向向下") && ok;

        // 第三人称：眼点在后再平滑到目标距离
        player.position[0] = 1.0f;
        player.position[1] = 1.0f;
        player.position[2] = 2.0f;
        player.yaw = 0.0f;
        player.pitch = 0.0f;
        camera.模式设置(相机模式::第三人称);
        camera.距离设置(4.0f);
        camera.更新(player, 10.0f);
        const float focus_y = 1.0f + 参数.相机第三人称高度;
        ok = 检查(近似(state.target[1], focus_y), "第三人称注视高度") && ok;
        ok = 检查(state.position[2] > 2.0f, "第三人称眼点在身后") && ok;
        ok = 检查(近似(state.position[2] - 2.0f, 4.0f, 1e-2f), "第三人称距离") && ok;

        // 平滑跟随：小步长只靠近不越界
        camera.状态获取().position[2] = 0.0f;
        camera.更新(player, 0.016f);
        ok = 检查(state.position[2] > 0.0f && state.position[2] < 6.0f, "平滑跟随单步靠近") && ok;

        // 距离与视场角钳制
        camera.距离设置(100.0f);
        ok = 检查(近似(camera.状态获取().distance, 参数.相机距离最大, 1e-4f), "距离上限钳制") && ok;
        camera.距离设置(0.0f);
        ok = 检查(近似(camera.状态获取().distance, 参数.相机距离最小, 1e-4f), "距离下限钳制") && ok;
        camera.视场角设置(0.0f);
        ok = 检查(近似(camera.状态获取().fov, 参数.相机视场角最小, 1e-5f), "视场角下限钳制") && ok;
        camera.视场角设置(3.14159265f);
        ok = 检查(近似(camera.状态获取().fov, 参数.相机视场角最大, 1e-5f), "视场角上限钳制") && ok;

        // 新增视角：越肩 / 正面 / 俯瞰
        player.position[0] = 1.0f;
        player.position[1] = 1.0f;
        player.position[2] = 2.0f;
        player.yaw = 0.0f;
        player.pitch = 0.0f;
        camera.距离设置(4.0f);
        camera.模式设置(相机模式::越肩视角);
        camera.状态获取().position[0] = 0.0f;
        camera.状态获取().position[1] = 0.0f;
        camera.状态获取().position[2] = 0.0f;
        camera.更新(player, 10.0f);
        ok = 检查(state.position[0] > player.position[0] + 0.3f, "越肩视角眼点偏右") && ok;
        ok = 检查(state.position[2] > player.position[2], "越肩视角眼点在身后") && ok;
        ok = 检查(state.target[0] > player.position[0] + 0.1f, "越肩视角注视点右偏") && ok;

        camera.模式设置(相机模式::正面视角);
        camera.状态获取().position[0] = 0.0f;
        camera.状态获取().position[1] = 0.0f;
        camera.状态获取().position[2] = 0.0f;
        camera.更新(player, 10.0f);
        ok = 检查(state.position[2] < player.position[2] - 1.0f, "正面视角眼点在身前") && ok;
        ok = 检查(近似(state.target[1], focus_y), "正面视角注视胸口") && ok;

        camera.模式设置(相机模式::俯瞰视角);
        camera.状态获取().position[0] = 0.0f;
        camera.状态获取().position[1] = 0.0f;
        camera.状态获取().position[2] = 0.0f;
        camera.更新(player, 10.0f);
        ok = 检查(state.position[1] > focus_y + 3.0f, "俯瞰视角眼点抬高") && ok;
        ok = 检查(state.position[2] > player.position[2], "俯瞰视角眼点在后方") && ok;

        // 模式切换循环：第一人称 → 第三人称 → 越肩 → 正面 → 俯瞰 → 第一人称
        camera.模式设置(相机模式::第一人称);
        camera.模式切换();
        ok = 检查(camera.模式获取() == 相机模式::第三人称, "切换到第三人称") && ok;
        camera.模式切换();
        ok = 检查(camera.模式获取() == 相机模式::越肩视角, "切换到越肩视角") && ok;
        camera.模式切换();
        ok = 检查(camera.模式获取() == 相机模式::正面视角, "切换到正面视角") && ok;
        camera.模式切换();
        ok = 检查(camera.模式获取() == 相机模式::俯瞰视角, "切换到俯瞰视角") && ok;
        camera.模式切换();
        ok = 检查(camera.模式获取() == 相机模式::第一人称, "循环回第一人称") && ok;

        日志信息("相机自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
