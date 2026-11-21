#include "游戏应用.h"

#include <chrono>
#include <cmath>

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

        //主循环：事件泵与呈现由渲染器统一推进
        while (!renderer.close_requested())
        {
            const clock::time_point now = clock::now();
            //帧间隔（限制上限，避免卡顿后跳步）
            float dt = std::chrono::duration<float>(now - last_time).count();
            if (dt > 0.1f)
                dt = 0.1f;
            last_time = now;
            (void)dt;

            //登记本帧绘制项
            frame_draw();

            //推进一帧（事件泵 → 录制 → 提交 → 呈现）
            if (!renderer.frame_render())
            {
                engine::logger.error("框架：第 {} 帧渲染失败", frame_index);
                return 1;
            }

            ++frame_index;

            //达到最大帧数后主动退出（自检）
            if (config.最大帧数 != 0 && frame_index >= config.最大帧数)
                break;
        }

        //退出统计
        const engine::Frame_Stats stats = renderer.frame_stats_get();
        engine::logger.info("框架：退出，累计 {} 帧，最近一帧 {:.2f} ms",
            stats.frames, stats.frame_ms);
        return 0;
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

        //立方体变换（绕 Y 轴缓慢旋转，便于确认主循环在推进）
        float cube_transform[16] = {};
        const float cube_position[3] = { 0.0f, 0.5f, 0.0f };
        const float cube_scale[3] = { 1.0f, 1.0f, 1.0f };
        const float yaw = static_cast<float>(frame_index) * 0.01f;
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
