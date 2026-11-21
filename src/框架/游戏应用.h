#pragma once

#include <cstdint>

#include "Engine/EngineRenderer/src/render/Renderer/渲染器.h"
#include "应用配置.h"

namespace Sliver_Era
{
    /*
    游戏应用
    持有渲染器与场景基线资源，负责初始化、主循环与关闭。
    */
    class 游戏应用
    {
    public:
        游戏应用(void) = default;
        ~游戏应用(void);
        游戏应用(const 游戏应用&) = delete;
        游戏应用& operator=(const 游戏应用&) = delete;

        // 初始化：渲染器、场景基线与基线网格
        bool init(const 应用配置& config);
        // 运行主循环，返回进程退出码
        int run(void);
        // 关闭（幂等）
        void shutdown(void);

    private:
        // 场景基线构建（地面与基准立方体）
        bool scene_build(void);
        // 固定步长更新（本轮仅累计模拟时间）
        void update(float dt);
        // 每帧绘制（登记网格项）
        void frame_draw(void);
        // 变换矩阵构建（列主序，绕 Y 轴旋转 + 缩放 + 平移）
        void transform_build(float out[16], const float position[3], float yaw,
            const float scale[3]) const;

    private:
        //启动配置
        应用配置 config{};
        //渲染器实例
        engine::Renderer renderer{};
        //地面网格句柄
        engine::Mesh_Handle ground_mesh = 0;
        //基准立方体网格句柄
        engine::Mesh_Handle cube_mesh = 0;
        //已推进帧数
        std::uint64_t frame_index = 0;
        //固定更新次数
        std::uint64_t update_count = 0;
        //累计模拟时间（秒）
        double simulated_seconds = 0.0;
        //是否初始化完成
        bool ready = false;
    };
}
