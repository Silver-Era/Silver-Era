#pragma once

#include <cstdint>
#include <memory>

#include "Engine/EngineRenderer/src/render/Renderer/渲染器.h"
#include "世界/区块管理器.h"
#include "世界/区块网格集.h"
#include "世界/区块流式加载.h"
#include "世界/世界时间.h"
#include "世界/世界性能.h"
#include "实体/实体注册表.h"
#include "实体/玩家.h"
#include "输入/游戏输入.h"
#include "输入/鼠标捕获.h"
#include "相机/游戏相机.h"
#include "界面/游戏界面.h"
#include "界面/调试面板.h"
#include "界面/设置界面.h"
#include "界面/提示界面.h"
#include "界面/快捷栏.h"
#include "界面/合成界面.h"
#include "存档/存档文件.h"
#include "玩法/物品栏.h"
#include "玩法/掉落物.h"
#include "玩法/合成配方.h"
#include "玩法/采集规则.h"
#include "应用配置.h"
#include "模块注册表.h"
#include "资源缓存.h"

namespace Sliver_Era
{
    //游戏模块（完整定义见 游戏模块.h；此处仅前置声明）
    class 游戏模块;

    /*
    应用状态
    启动：初始化阶段；游戏中：推进固定更新；暂停：只渲染不更新；退出：终止主循环。
    */
    enum class 应用状态
    {
        启动,
        游戏中,
        暂停,
        退出
    };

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
        // 统一状态切换入口（非法切换拒绝并记录警告）
        bool state_set(应用状态 next);
        // 当前状态查询
        应用状态 state_get(void) const;
        // 关闭（幂等）
        void shutdown(void);

    private:
        // 场景基线构建（基准立方体）
        bool scene_build(void);
        // 世界构建（体素地面、区块网格）
        bool world_build(void);
        // 世界方块查询（未加载返回空气）
        方块类型 world_block_get(std::int32_t x, std::int32_t y, std::int32_t z) const;
        // 玩家输入驱动（移动、视角与跳跃）
        void player_control(float dt);
        // 方块交互（射线拾取、采集、破坏与放置）
        void interaction_process(float dt);
        // 覆盖层请求处理（暂停 / 错误）
        void overlay_process(void);
        // 重建指定世界坐标所在区块及边界相邻区块网格
        void chunk_mesh_refresh(std::int32_t x, std::int32_t y, std::int32_t z);
        // 记录方块修改（同坐标覆盖）
        void 修改记录添加(std::int32_t x, std::int32_t y, std::int32_t z, 方块类型 type);
        // 地形填充并应用存档修改
        void 区块填充(区块数据& chunk);
        // 模块构建与注册
        bool modules_build(void);
        // 模块调度自检
        bool run_module_test(void);
        // 固定步长更新（累计模拟时间并调度模块）
        void update(float dt);
        // 每帧绘制（登记网格项）
        void frame_draw(void);
        // 将世界钟推导的光照与清屏色写入渲染器
        void 世界光照明应用(void);
        // 变换矩阵构建（列主序，绕 Y 轴旋转 + 缩放 + 平移）
        void transform_build(float out[16], const float position[3], float yaw,
            const float scale[3]) const;

    private:
        //启动配置
        应用配置 config{};
        //渲染器实例
        SilverEngine::Renderer renderer{};
        //UI 字体句柄
        std::uint64_t ui_font = 0;
        //基准立方体网格句柄
        SilverEngine::Mesh_Handle cube_mesh = 0;
        //已推进帧数
        std::uint64_t frame_index = 0;
        //固定更新次数
        std::uint64_t update_count = 0;
        //累计模拟时间（秒）
        double simulated_seconds = 0.0;
        //应用状态
        应用状态 state = 应用状态::启动;
        //模块注册表
        模块注册表 registry{};
        //资源缓存
        资源缓存 缓存{};
        //世界区块管理器
        区块管理器 世界区块{};
        //区块网格集
        区块网格集 世界网格{};
        //区块流式加载
        区块流式加载 流式{};
        //实体注册表
        实体注册表 实体表{};
        //玩家组件（随实体表生命周期）
        玩家组件* 玩家 = nullptr;
        //游戏输入
        游戏输入 输入{};
        //鼠标捕获（视角旋转）
        鼠标捕获 鼠标{};
        //游戏相机
        游戏相机 相机{};
        //游戏界面
        游戏界面 界面{};
        //调试面板
        调试面板 调试{};
        //设置界面
        设置界面 设置面板{};
        //提示界面
        提示界面 提示{};
        //快捷栏
        快捷栏 热栏{};
        //合成界面
        合成界面 合成面板{};
        //C 上一帧按住状态（合成界面切换用）
        bool c_held = false;
        //F5 上一帧按住状态（切换用）
        bool f5_held = false;
        //ESC 上一帧按住状态（菜单切换用）
        bool esc_held = false;
        //F3 上一帧按住状态（调试面板切换用）
        bool f3_held = false;
        //F6 上一帧按住状态（天气切换用）
        bool f6_held = false;
        //回车上一帧按住状态（主菜单开始用）
        bool enter_held = false;
        //平滑帧率
        float frame_rate = 0.0f;
        //当前游戏设置
        游戏设置 设置{};
        //世界时间与天气
        世界时间 世界钟{};
        //世界重建耗时采样
        性能采样器 世界重建采样{};
        //玩家物品栏
        物品栏 背包{};
        //世界掉落物
        世界掉落物 掉落物{};
        //合成配方表
        配方表 配方数据{};
        //当前工具
        工具类型 当前工具 = 工具类型::徒手;
        //当前采集目标
        std::int32_t 采集目标[3] = { 0, 0, 0 };
        //采集目标是否有效
        bool 采集目标有效 = false;
        //采集进度（秒）
        float 采集进度 = 0.0f;
        //存档数据
        存档数据 存档{};
        //鼠标左键 / 右键上一帧按住状态（边沿检测）
        bool mouse_left_held = false;
        bool mouse_right_held = false;
        //输入模块
        std::unique_ptr<游戏模块> 模块_输入;
        //世界模块
        std::unique_ptr<游戏模块> 模块_世界;
        //实体模块
        std::unique_ptr<游戏模块> 模块_实体;
        //资源模块
        std::unique_ptr<游戏模块> 模块_资源;
        //是否初始化完成
        bool ready = false;
    };
}
