#include "游戏应用.h"

#include <chrono>
#include <cmath>
#include <thread>

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"

namespace Sliver_Era
{
    namespace
    {
        //地面缩放（把单位细分网格铺成世界地面）
        constexpr float 地面缩放[3] = { 60.0f, 1.0f, 60.0f };
        //地面颜色（RGBA）
        constexpr float 地面颜色[4] = { 0.33f, 0.46f, 0.24f, 1.0f };
        //基准立方体颜色（RGBA）
        constexpr float 立方体颜色[4] = { 0.85f, 0.56f, 0.30f, 1.0f };
        //固定更新步长（秒）
        constexpr float 固定步长 = 1.0f / 60.0f;
        //单帧最大追赶步数（防止死亡螺旋）
        constexpr int 最大追赶步数 = 5;

        //状态名称（日志用）
        const char* 状态名称(应用状态 state)
        {
            switch (state)
            {
            case 应用状态::启动:
                return "启动";
            case 应用状态::游戏中:
                return "游戏中";
            case 应用状态::暂停:
                return "暂停";
            case 应用状态::退出:
                return "退出";
            }
            return "未知";
        }
    }

    游戏应用::~游戏应用(void)
    {
        //析构兜底关闭
        shutdown();
    }

    bool 游戏应用::init(const 应用配置& config)
    {
        //重复初始化直接返回
        if (ready)
            return true;

        this->config = config;

        //渲染器配置
        engine::Renderer_Config renderer_config{};
        renderer_config.width = config.窗口宽度;
        renderer_config.height = config.窗口高度;
        renderer_config.title = config.窗口标题;
        renderer_config.frame_overlap = 2;
        renderer_config.vsync = config.垂直同步;
        renderer_config.validation = config.校验层;
        renderer_config.hidden = config.隐藏窗口;
        renderer_config.msaa_samples = config.多重采样;
        renderer_config.static_batching = true;

        //初始化渲染器（创建窗口、设备与默认资源）
        if (!renderer.init(renderer_config))
        {
            engine::logger.error("框架：渲染器初始化失败");
            return false;
        }

        //记录渲染层版本
        engine::logger.info("框架：渲染器版本 {}", engine::renderer_version());

        //相机基线
        renderer.scene().camera_position_set(
            config.相机位置[0], config.相机位置[1], config.相机位置[2]);
        renderer.scene().camera_target_set(
            config.相机注视[0], config.相机注视[1], config.相机注视[2]);
        renderer.scene().camera_fov_set(config.相机视场角);
        renderer.scene().camera_near_far_set(config.相机近平面, config.相机远平面);
        //清屏色与方向光
        renderer.scene().clear_color_set(config.清屏色);
        renderer.scene().light_set(config.光照方向, config.光照颜色, config.光照强度, config.环境光);

        //场景基线资源
        if (!scene_build())
        {
            engine::logger.error("框架：场景基线构建失败");
            shutdown();
            return false;
        }

        ready = true;
        //初始化完成即进入游戏中
        if (!state_set(应用状态::游戏中))
        {
            engine::logger.error("框架：进入游戏中状态失败");
            shutdown();
            return false;
        }
        engine::logger.info("框架：初始化完成（{}×{}，MSAA {}×）",
            config.窗口宽度, config.窗口高度, config.多重采样);
        return true;
    }

    int 游戏应用::run(void)
    {
        //未初始化视为失败
        if (!ready)
        {
            engine::logger.error("框架：未初始化，拒绝进入主循环");
            return 1;
        }

        using clock = std::chrono::steady_clock;
        clock::time_point last_time = clock::now();
        //固定步长累加器（秒）
        double accumulator = 0.0;

        //状态自检脚本状态
        const clock::time_point test_start = clock::now();
        bool paused_once = false;
        bool resumed_once = false;
        std::uint64_t paused_updates = 0;
        bool state_test_ok = false;

        //主循环：事件泵与呈现由渲染器统一推进
        while (state_get() != 应用状态::退出)
        {
            //窗口关闭请求即进入退出
            if (renderer.close_requested())
            {
                state_set(应用状态::退出);
                break;
            }

            const clock::time_point frame_start = clock::now();
            //帧间隔（限制上限，避免卡顿后跳步）
            float dt = std::chrono::duration<float>(frame_start - last_time).count();
            if (dt > 0.1f)
                dt = 0.1f;
            last_time = frame_start;

            //状态自检脚本：0.10 s 暂停、0.30 s 恢复、0.60 s 退出
            if (config.状态自检)
            {
                const double elapsed = std::chrono::duration<double>(frame_start - test_start).count();
                if (!paused_once && elapsed > 0.10)
                {
                    paused_once = true;
                    paused_updates = update_count;
                    state_set(应用状态::暂停);
                }
                else if (paused_once && !resumed_once && elapsed > 0.30)
                {
                    //暂停期间固定更新不得增长
                    if (update_count != paused_updates)
                    {
                        engine::logger.error("框架：暂停期间固定更新仍在推进（{}/{}）",
                            update_count, paused_updates);
                        state_set(应用状态::退出);
                        return 1;
                    }
                    resumed_once = true;
                    state_set(应用状态::游戏中);
                }
                else if (resumed_once && elapsed > 0.60)
                {
                    //恢复后固定更新必须继续增长
                    if (update_count <= paused_updates)
                    {
                        engine::logger.error("框架：恢复后固定更新未推进");
                        state_set(应用状态::退出);
                        return 1;
                    }
                    state_test_ok = true;
                    state_set(应用状态::退出);
                    break;
                }
            }

            //固定步长更新：仅游戏中推进
            if (state_get() == 应用状态::游戏中)
            {
                accumulator += static_cast<double>(dt);
                int steps = 0;
                while (accumulator >= static_cast<double>(固定步长) && steps < 最大追赶步数)
                {
                    update(固定步长);
                    accumulator -= static_cast<double>(固定步长);
                    ++steps;
                }
                if (steps >= 最大追赶步数)
                    accumulator = 0.0;
            }
            else
            {
                //暂停 / 启动不累积，避免恢复时瞬间追赶
                accumulator = 0.0;
            }

            //登记本帧绘制项
            frame_draw();

            //推进一帧（事件泵 → 录制 → 提交 → 呈现）
            if (!renderer.frame_render())
            {
                engine::logger.error("框架：第 {} 帧渲染失败", frame_index);
                return 1;
            }

            ++frame_index;

            //自检时降低空转占用
            if (config.状态自检 || config.最大帧数 != 0)
                std::this_thread::sleep_for(std::chrono::milliseconds(2));

            //帧率上限（垂直同步开启时以垂直同步为准）
            if (config.帧率上限 > 0 && !config.垂直同步)
            {
                const auto target = std::chrono::duration<double>(1.0 / config.帧率上限);
                const auto elapsed = clock::now() - frame_start;
                if (elapsed < target)
                    std::this_thread::sleep_for(target - elapsed);
            }

            //达到固定更新次数后主动退出（自检）
            if (config.固定更新次数 != 0 && update_count >= config.固定更新次数)
            {
                state_set(应用状态::退出);
                break;
            }
            //达到最大帧数后主动退出（自检兜底）
            if (config.最大帧数 != 0 && frame_index >= config.最大帧数)
            {
                state_set(应用状态::退出);
                break;
            }
        }

        //状态自检未闭环视为失败
        if (config.状态自检 && !state_test_ok)
        {
            engine::logger.error("框架：状态自检未完成");
            return 1;
        }

        //自检要求固定更新次数未达标视为失败
        if (config.固定更新次数 != 0 && update_count < config.固定更新次数)
        {
            engine::logger.error("框架：固定更新未达标（{}/{}）", update_count, config.固定更新次数);
            return 1;
        }

        //退出统计
        const engine::Frame_Stats stats = renderer.frame_stats_get();
        engine::logger.info("框架：退出，渲染 {} 帧，固定更新 {} 次（模拟 {:.2f} s）",
            stats.frames, update_count, simulated_seconds);
        engine::logger.info("框架：帧统计 主机 {:.2f} ms，绘制项 {}，实绘 {}，GPU {:.2f} ms",
            stats.frame_ms, stats.draw_items, stats.drawn_items, stats.gpu_frame_ms);
        return 0;
    }

    bool 游戏应用::state_set(应用状态 next)
    {
        const 应用状态 current = state;
        //同态切换视为无效
        if (current == next)
            return false;

        //合法迁移：启动 → 游戏中 / 退出；游戏中 ↔ 暂停；任意 → 退出
        bool valid = false;
        switch (current)
        {
        case 应用状态::启动:
            valid = (next == 应用状态::游戏中 || next == 应用状态::退出);
            break;
        case 应用状态::游戏中:
            valid = (next == 应用状态::暂停 || next == 应用状态::退出);
            break;
        case 应用状态::暂停:
            valid = (next == 应用状态::游戏中 || next == 应用状态::退出);
            break;
        case 应用状态::退出:
            valid = false;
            break;
        }

        //非法迁移拒绝并记录
        if (!valid)
        {
            engine::logger.warn("框架：非法状态切换 {} → {}",
                状态名称(current), 状态名称(next));
            return false;
        }

        state = next;
        engine::logger.info("框架：状态 {} → {}", 状态名称(current), 状态名称(next));
        return true;
    }

    应用状态 游戏应用::state_get(void) const
    {
        return state;
    }

    void 游戏应用::update(float dt)
    {
        //累计模拟时间（本轮无游戏逻辑，仅作为固定步长驱动源）
        simulated_seconds += static_cast<double>(dt);
        ++update_count;
    }

    void 游戏应用::shutdown(void)
    {
        //未初始化无需清理
        if (!ready)
            return;

        //回收基线网格
        if (ground_mesh != 0)
        {
            renderer.resource().mesh_unload(ground_mesh);
            ground_mesh = 0;
        }
        if (cube_mesh != 0)
        {
            renderer.resource().mesh_unload(cube_mesh);
            cube_mesh = 0;
        }

        //关闭渲染器（窗口、设备与默认资源）
        renderer.shutdown();
        //清理完成后进入退出态
        state = 应用状态::退出;
        ready = false;
    }

    bool 游戏应用::scene_build(void)
    {
        //地面：单位细分网格，靠变换铺成 60×60 世界
        if (!renderer.resource().mesh_ground_grid_load(ground_mesh, 1.0f, 1.0f, 16, 16))
        {
            engine::logger.error("框架：地面网格加载失败");
            return false;
        }

        //基准立方体：半边长 0.5（边长 1）
        if (!renderer.resource().mesh_cube_load(cube_mesh, 0.5f))
        {
            engine::logger.error("框架：立方体网格加载失败");
            return false;
        }

        return true;
    }

    void 游戏应用::frame_draw(void)
    {
        //地面变换（无旋转）
        float ground_transform[16] = {};
        const float ground_position[3] = { 0.0f, 0.0f, 0.0f };
        transform_build(ground_transform, ground_position, 0.0f, 地面缩放);

        //立方体变换（绕 Y 轴随固定更新推进旋转，便于确认更新与渲染解耦）
        float cube_transform[16] = {};
        const float cube_position[3] = { 0.0f, 0.5f, 0.0f };
        const float cube_scale[3] = { 1.0f, 1.0f, 1.0f };
        const float yaw = static_cast<float>(simulated_seconds) * 0.6f;
        transform_build(cube_transform, cube_position, yaw, cube_scale);

        //登记绘制项
        renderer.resource().mesh_draw(ground_mesh, ground_transform, 地面颜色);
        renderer.resource().mesh_draw(cube_mesh, cube_transform, 立方体颜色);
    }

    void 游戏应用::transform_build(float out[16], const float position[3], float yaw,
        const float scale[3]) const
    {
        //绕 Y 轴旋转的三角函数
        const float cy = std::cos(yaw);
        const float sy = std::sin(yaw);

        /*
        列主序矩阵：前三列 = 旋转基向量 × 缩放，第四列 = 平移
        Ry = [ cy 0 sy; 0 1 0; -sy 0 cy ]
        */
        out[0] = cy * scale[0];
        out[1] = 0.0f;
        out[2] = -sy * scale[0];
        out[3] = 0.0f;

        out[4] = 0.0f;
        out[5] = scale[1];
        out[6] = 0.0f;
        out[7] = 0.0f;

        out[8] = sy * scale[2];
        out[9] = 0.0f;
        out[10] = cy * scale[2];
        out[11] = 0.0f;

        out[12] = position[0];
        out[13] = position[1];
        out[14] = position[2];
        out[15] = 1.0f;
    }
}
