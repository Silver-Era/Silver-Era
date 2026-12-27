#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "Engine/EngineRenderer/src/render/Renderer/渲染器.h"
#include "World/区块/地形流式.h"
#include "World/地形/地形网格集.h"
#include "World/时间/世界时间.h"
#include "World/光照/光照.h"
#include "World/性能/世界性能.h"
#include "World/实体/实体.h"
#include "World/实体/玩家.h"
#include "World/对象/碰撞关联.h"
#include "System/物理/玩家碰撞.h"
#include "System/输入/游戏输入.h"
#include "Foundation/平台/鼠标捕获.h"
#include "Presentation/相机/游戏相机.h"
#include "Presentation/界面/游戏界面.h"
#include "Presentation/界面/界面字体.h"
#include "Presentation/界面/调试面板.h"
#include "Presentation/界面/设置界面.h"
#include "Presentation/界面/提示界面.h"
#include "Presentation/界面/快捷栏.h"
#include "Presentation/界面/合成界面.h"
#include "Gameplay/存档/存档文件.h"
#include "Gameplay/物品/物品栏.h"
#include "Gameplay/物品/掉落物.h"
#include "Gameplay/物品/合成配方.h"
#include "Gameplay/资源/资源交互.h"
#include "Foundation/应用配置/应用配置.h"
#include "Foundation/配置加载/配置加载.h"
#include "App/模块/模块注册表.h"
#include "Presentation/渲染资源/资源缓存.h"

namespace SilverEra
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
        /*
        初始化
        事件总线由主循环持有并经 broker 传入，仅在初始化期用于把各模块终端接线，应用不保存该引用。
        */
        bool init(const 应用配置& config, SilverEngine::Event_Broker& broker);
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
        // 世界构建（地形区块网格）
        bool world_build(void);
        // 玩家输入驱动（移动、视角与跳跃）
        void player_control(float dt);
        // 视角采样（每渲染帧累计指针增量并处理边缘回中）
        void 视角采样(void);
        // 视角是否可用（前台、非隐藏窗口且无覆盖界面）
        bool 视角可用(void) const;
        // 覆盖层请求处理（暂停 / 错误）
        void overlay_process(void);
        // 模块构建与注册
        bool modules_build(void);
        // 模块调度自检
        bool run_module_test(void);
        // 固定步长更新（累计模拟时间并调度模块）
        void update(float dt);
        // 配置热重载更新（玩法参数 / 采集规则 / 合成配方 / 外观 / 用户设置）
        void 配置热重载更新(float dt);
        // 界面重建（窗口尺寸变化或外观热重载后按新尺寸重排）
        bool 界面重建(void);
        // 绘制区相对 1600×900 的界面缩放（取宽高较小值）
        float 界面缩放获取(void) const;
        // 窗口尺寸应用（与当前绘制区不同才调整，界面随绘制区变化重建）
        void 窗口尺寸应用(std::uint32_t width, std::uint32_t height);
        // 每帧绘制（登记网格项）
        void frame_draw(void);
        // 将世界钟推导的光照与清屏色写入渲染器
        void 世界光照明应用(void);
        // 画质档应用（天空盒 / 描边 / 阴影分辨率按低中高档切换）
        void 画质应用(void);
        // 渲染贴图加载（地形细节/水面/卡通渐变/高光球）
        bool 渲染贴图加载(void);
        // 后处理链（泛光 + 分级调色）：管线登记与链装配
        bool 后处理初始化(void);
        // 后处理链：按当前绘制区重建四个渲染目标（场景 + 3 中间）
        bool 后处理目标重建(void);
        // 后处理链：释放管线与渲染目标
        void 后处理释放(void);
        // 玩家角色模型加载（首次启用时调用，失败保持方块占位）
        bool 玩家模型加载(void);
        // 玩家角色模型绘制（第三人称可见）
        void 玩家模型绘制(const 玩家状态& player_state);
        // 变换矩阵构建（列主序，绕 Y 轴旋转 + 缩放 + 平移）
        void transform_build(float out[16], const float position[3], float yaw,
            const float scale[3]) const;

    private:
        //玩家模型调色板偏移无效标记（演员区间未分配）
        static constexpr std::uint32_t 调色板偏移无效 = 0xFFFFFFFFu;

        //启动配置
        应用配置 config{};
        //渲染器实例
        SilverEngine::Renderer renderer{};
        //界面字体分级（标题/正文/小字/微字，按绘制区缩放）
        界面字体 界面字型{};
        //基准立方体网格句柄
        SilverEngine::Mesh_Handle cube_mesh = 0;
        //玩家角色模型网格句柄（0 = 未加载）
        SilverEngine::Mesh_Handle player_mesh = 0;
        //玩家角色模型材质句柄（0 = 未加载）
        SilverEngine::Material_Handle player_material = 0;
        //玩家角色分段材质列表（按网格材质槽顺序；空 = 单材质回落）
        std::vector<SilverEngine::Material_Handle> player_materials{};
        //玩家模型基础色贴图句柄
        std::uint64_t player_base_texture = 0;
        //玩家模型法线贴图句柄
        std::uint64_t player_normal_texture = 0;
        //玩家模型粗糙度贴图句柄
        std::uint64_t player_roughness_texture = 0;
        //玩家模型环境光遮蔽贴图句柄
        std::uint64_t player_ao_texture = 0;
        //玩家模型是否已尝试加载（避免每帧重复失败）
        bool player_model_tried = false;
        //玩家模型缩放（按目标身高归一）
        float player_model_scale = 1.0f;
        //玩家模型脚底到包围盒底部的偏移
        float player_model_foot_offset = 0.0f;
        //玩家模型是否蒙皮（蒙皮才走蒙皮绘制）
        bool player_skinned = false;
        //玩家模型骨骼数（蒙皮骨骼上限校验用）
        std::uint32_t player_bone_count = 0;
        //玩家角色骨架资产（空 = 未加载或退回静态绘制）
        std::shared_ptr<const SilverEngine::Animation_Skeleton> player_skeleton{};
        //玩家角色动作片段：0 待机 / 1 行走 / 2 慢跑 / 3 快跑 / 4 跳跃（空 = 无该动作）
        std::shared_ptr<const SilverEngine::Animation_Clip> player_clips[5]{};
        //玩家角色当前动作下标（0 待机 / 1 行走 / 2 慢跑 / 3 快跑 / 4 跳跃）
        std::uint32_t player_clip_index = 0;
        //玩家角色演员调色板起始条目（调色板无效标记 = 未分配）
        std::uint32_t player_palette_offset = 调色板偏移无效;
        //玩家当前动作已播放时间（秒，循环播放）
        float player_clip_time = 0.0f;
        //动作源骨架（动作 FBX 自带骨架，用于采样动作姿态；空 = 未加载）
        std::shared_ptr<const SilverEngine::Animation_Skeleton> player_source_skeleton{};
        //动作重定向：目标骨骼 → 源骨骼下标映射（调色板偏移无效标记 = 未映射，保持绑定姿态）
        std::vector<std::uint32_t> player_retarget_source{};
        //动作重定向：源骨架绑定姿态世界旋转（每骨骼 4 项）
        std::vector<float> player_source_rest_world{};
        //动作重定向：目标骨架绑定姿态世界旋转（每骨骼 4 项）
        std::vector<float> player_target_rest_world{};
        //动作重定向是否可用（源骨架与骨骼映射构建成功）
        bool player_retarget_ready = false;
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
        //地形网格集
        地形网格集 世界网格{};
        //地形流式加载
        地形流式加载 流式{};
        //资源交互（瞄准与采集）
        资源交互 资源采集{};
        //本次采集产出的资源点与掉落表
        资源点 采集资源点{};
        掉落表 采集掉落{};
        //实体世界（引擎 ECS 存储）
        实体世界 实体表{};
        //玩家实体句柄
        实体 玩家实体{};
        //玩家组件（随实体世界生命周期）
        玩家组件* 玩家 = nullptr;
        //玩家碰撞（引擎碰撞代理器）
        玩家碰撞 碰撞{};
        //碰撞体↔演员索引（碰撞体编号反查对象）
        Collider_Index 碰撞索引{};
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
        //空格上一帧按住状态（跳跃按下沿判定，避免长按自动连跳）
        bool space_held = false;
        //Shift 上一帧按住状态（双击按下沿判定用）
        bool shift_held = false;
        //距上次 Shift 按下的时间（秒；用于双击窗口判定）
        float shift_tap_timer = 1.0f;
        //快跑进行中（双击 Shift 后按住置位，松开 Shift 清除）
        bool sprint_active = false;
        //跳跃动作进行中（仅主动起跳时置位，落地清除，不再因离地自动播放跳跃）
        bool jump_active = false;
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
        //程序化天空穹顶贴图句柄（白天 / 黄昏 / 夜晚）
        std::uint64_t sky_textures[3] = { 0, 0, 0 };
        //天空穹顶球体网格句柄
        SilverEngine::Mesh_Handle sky_dome_mesh = 0;
        //天空穹顶发光材质句柄（白天 / 黄昏 / 夜晚）
        SilverEngine::Material_Handle sky_dome_materials[3] = { 0, 0, 0 };
        //已应用的画质档（0xFFFFFFFF = 尚未应用）
        std::uint32_t applied_quality = 0xFFFFFFFFu;
        //渲染贴图句柄（地形细节 / 水面 / 卡通渐变 / 高光球）
        std::uint64_t terrain_detail_texture = 0;
        std::uint64_t water_surface_texture = 0;
        std::uint64_t toon_ramp_texture = 0;
        std::uint64_t sphere_map_texture = 0;
        //地形细节材质与水面材质
        SilverEngine::Material_Handle terrain_material = 0;
        SilverEngine::Material_Handle water_material = 0;
        //角色接触阴影贴图句柄（径向渐变 alpha）与材质句柄（Alpha 混合、不写深度）
        std::uint64_t shadow_blob_texture = 0;
        SilverEngine::Material_Handle shadow_blob_material = 0;
        //地貌分区贴图与材质（0 草地 / 1 土壤 / 2 岩石 / 3 沙地 / 4 雪地）
        std::uint64_t biome_textures[5] = { 0, 0, 0, 0, 0 };
        SilverEngine::Material_Handle biome_materials[5] = { 0, 0, 0, 0, 0 };
        //区块地貌材质索引缓存
        std::unordered_map<区块坐标, int, 区块坐标哈希> 区块地貌缓存{};
        //后处理链渲染目标（场景 + 3 个中间目标）
        std::uint64_t post_targets[4] = { 0, 0, 0, 0 };
        //后处理链管线（亮部提取 / 模糊 / 泛光叠加 / 分级调色）
        std::uint64_t post_pipelines[4] = { 0, 0, 0, 0 };
        //后处理链当前目标尺寸
        std::uint32_t post_width = 0;
        std::uint32_t post_height = 0;
        //世界时间与天气
        世界时间 世界钟{};
        //光照系统（昼夜曲线/雾/点光源/方向光阴影）
        光照系统 光照{};
        //光照配置监视
        配置监视 光照监视{};
        //世界重建耗时采样
        性能采样器 世界重建采样{};
        //玩家物品栏
        物品栏 背包{};
        //世界掉落物
        世界掉落物 掉落物{};
        //合成配方表
        配方表 配方数据{};
        //玩法参数配置监视
        配置监视 玩法参数监视{};
        //采集规则配置监视
        配置监视 采集规则监视{};
        //合成配方配置监视
        配置监视 合成配方监视{};
        //外观配置监视
        配置监视 外观监视{};
        //用户设置监视（分辨率热重载）
        配置监视 设置监视{};
        //区块平滑配色缓存（区块坐标 → 4×4 采样平均色）
        std::unordered_map<区块坐标, std::array<float, 4>, 区块坐标哈希> 区块颜色缓存{};
        //界面基准宽高（绘制区尺寸变化时重建）
        float 界面宽 = 0.0f;
        float 界面高 = 0.0f;
        //视角待消费的指针增量（按渲染帧累计，固定更新消费一次）
        float 视角累计X = 0.0f;
        float 视角累计Y = 0.0f;
        //上一帧指针回中造成的位移（从增量中扣除）
        float 回中补偿X = 0.0f;
        float 回中补偿Y = 0.0f;
        //相对鼠标模式当前是否启用（视角可用时锁定指针）
        bool 鼠标相对状态 = false;
        //当前工具
        工具类型 当前工具 = 工具类型::徒手;
        //存档数据
        存档数据 存档{};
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
