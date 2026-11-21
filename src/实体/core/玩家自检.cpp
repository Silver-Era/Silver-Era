#include "实体/玩家.h"

#include <cmath>

#include "框架/运行日志.h"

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

        // 创建玩家
        实体注册表 registry;
        实体* entity = 玩家创建(registry);
        ok = 检查(entity != nullptr, "创建玩家实体") && ok;
        ok = 检查(entity != nullptr && entity->编号获取() != 0, "玩家编号有效") && ok;
        ok = 检查(entity != nullptr && entity->组件获取("玩家") != nullptr, "挂载玩家组件") && ok;
        ok = 检查(entity != nullptr && entity->组件数量() == 1, "玩家组件数量为一") && ok;

        // 初始状态
        const 玩家状态* state = entity != nullptr && entity->组件获取("玩家") != nullptr
            ? &static_cast<玩家组件*>(entity->组件获取("玩家"))->状态获取()
            : nullptr;
        ok = 检查(state != nullptr, "获取玩家状态") && ok;
        if (state != nullptr)
        {
            ok = 检查(近似(state->position[0], 0.0f)
                && 近似(state->position[1], 玩家地面高度)
                && 近似(state->position[2], 0.0f), "初始位置在地面") && ok;
            ok = 检查(近似(state->velocity[0], 0.0f) && 近似(state->velocity[1], 0.0f)
                && 近似(state->velocity[2], 0.0f), "初始速度为零") && ok;
            ok = 检查(state->on_ground, "初始着地") && ok;
        }

        // 水平移动与阻尼
        if (entity != nullptr)
        {
            玩家组件* player = static_cast<玩家组件*>(entity->组件获取("玩家"));
            if (player != nullptr)
            {
                player->速度设置(2.0f, 0.0f, 0.0f);
                player->更新(0.01f);
                ok = 检查(player->状态获取().position[0] > 0.0f, "水平速度推进位置") && ok;
                ok = 检查(player->状态获取().velocity[0] < 2.0f, "水平速度衰减") && ok;
                // 继续推进直至速度趋近零
                for (int step = 0; step < 200; ++step)
                    player->更新(0.01f);
                ok = 检查(近似(player->状态获取().velocity[0], 0.0f, 1e-3f), "水平速度趋于零") && ok;

                // 重力与落地
                player->位置设置(0.0f, 3.0f, 0.0f);
                player->速度设置(0.0f, 0.0f, 0.0f);
                player->更新(0.1f);
                ok = 检查(player->状态获取().position[1] < 3.0f, "重力推进下落") && ok;
                ok = 检查(!player->状态获取().on_ground, "下落中未着地") && ok;
                for (int step = 0; step < 100; ++step)
                    player->更新(0.1f);
                ok = 检查(近似(player->状态获取().position[1], 玩家地面高度), "落地后脚底在地面") && ok;
                ok = 检查(近似(player->状态获取().velocity[1], 0.0f), "落地后垂直速度为零") && ok;
                ok = 检查(player->状态获取().on_ground, "落地后着地标记") && ok;

                // 朝向归一与俯仰钳制
                player->朝向设置(4.71238898f, 2.0f);
                ok = 检查(近似(player->状态获取().yaw, -1.57079633f), "偏航归一化") && ok;
                ok = 检查(近似(player->状态获取().pitch, 玩家俯仰上限), "俯仰上限钳制") && ok;
                player->朝向设置(0.0f, -2.0f);
                ok = 检查(近似(player->状态获取().pitch, -玩家俯仰上限), "俯仰下限钳制") && ok;
            }
        }

        // 禁用实体后不更新
        if (entity != nullptr)
        {
            玩家组件* player = static_cast<玩家组件*>(entity->组件获取("玩家"));
            if (player != nullptr)
            {
                player->位置设置(0.0f, 玩家地面高度, 0.0f);
                player->速度设置(5.0f, 0.0f, 0.0f);
                entity->启用设置(false);
                registry.更新(0.1f);
                ok = 检查(近似(player->状态获取().position[0], 0.0f), "禁用实体不推进玩家") && ok;
                entity->启用设置(true);
            }
        }

        // 未挂载玩家组件的实体
        const std::uint64_t plain_id = registry.实体创建();
        实体* plain = registry.实体获取(plain_id);
        ok = 检查(plain != nullptr && plain->组件获取("玩家") == nullptr, "未挂载玩家组件返回空") && ok;

        日志信息("玩家自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
