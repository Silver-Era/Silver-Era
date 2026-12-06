#include "游戏应用.h"

#include <chrono>
#include <cmath>
#include <new>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "Engine/EngineFoundation/src/time/Timer/计时器.h"
#include "世界/方块交互.h"
#include "世界/地形生成.h"
#include "世界/生物群系.h"
#include "玩法/掉落规则.h"
#include "框架/资产路径.h"
#include "游戏模块.h"

namespace Sliver_Era
{
    namespace
    {
        //玩家身体颜色（RGBA）
        constexpr float 玩家身体颜色[4] = { 0.20f, 0.42f, 0.70f, 1.0f };
        //玩家头部颜色（RGBA）
        constexpr float 玩家头部颜色[4] = { 0.92f, 0.76f, 0.62f, 1.0f };
        //掉落物颜色（RGBA）
        constexpr float 掉落物颜色[4] = { 0.95f, 0.78f, 0.25f, 1.0f };

        //按群系取区块主色
        void 群系颜色获取(群系类型 biome, float out[4])
        {
            switch (biome)
            {
            case 群系类型::沙漠:
                out[0] = 0.78f; out[1] = 0.70f; out[2] = 0.42f; out[3] = 1.0f;
                break;
            case 群系类型::雪原:
                out[0] = 0.82f; out[1] = 0.86f; out[2] = 0.90f; out[3] = 1.0f;
                break;
            case 群系类型::森林:
                out[0] = 0.18f; out[1] = 0.46f; out[2] = 0.18f; out[3] = 1.0f;
                break;
            case 群系类型::平原:
                out[0] = 0.32f; out[1] = 0.62f; out[2] = 0.26f; out[3] = 1.0f;
                break;
            }
        }
        //固定更新步长（秒）
        constexpr float 固定步长 = 1.0f / 60.0f;
        //单帧最大追赶步数（防止死亡螺旋）
        constexpr int 最大追赶步数 = 5;

        //世界重建耗时计时时钟（引擎时钟别名）
        using 计时时钟 = SilverEngine::Clock;

        //两个时间点之间的毫秒差（引擎计时单位换算）
        double 毫秒差(SilverEngine::TimePoint from, SilverEngine::TimePoint to)
        {
            return SilverEngine::Timer::Milli_units(to - from);
        }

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

        //模块调度追踪开关（仅模块自检开启）
        bool g_模块追踪 = false;
        //模块调度轨迹
        std::vector<std::string> g_模块轨迹;

        //记录一条模块轨迹
        void 轨迹记录(const std::string& entry)
        {
            if (g_模块追踪)
                g_模块轨迹.push_back(entry);
        }

        /*
        空壳模块
        只记录生命周期轨迹，用于验证注册表顺序；后续由真实模块替换。
        */
        class 空壳模块 final : public 游戏模块
        {
        public:
            explicit 空壳模块(const char* name) : name(name) {}

            const char* 名称(void) const override
            {
                return name;
            }

            bool init(void) override
            {
                轨迹记录(std::string(name) + ":init");
                return true;
            }

            void update(float) override
            {
                轨迹记录(std::string(name) + ":update");
            }

            void shutdown(void) override
            {
                轨迹记录(std::string(name) + ":shutdown");
            }

        private:
            //模块名
            const char* name;
        };
    }

    游戏应用::~游戏应用(void)
    {
        //析构兜底关闭
        shutdown();
    }

    bool 游戏应用::init(const 应用配置& config_in)
    {
        //重复初始化直接返回
        if (ready)
            return true;

        //可变启动配置（用户设置可覆盖）
        应用配置 config = config_in;

        //存档：默认新世界 → 尝试读取已有存档
        存档 = 存档默认创建(默认世界种子);
        存档读取(存档文件路径(), 存档);

        //恢复背包
        for (std::size_t index = 0; index < 存档物品格数; ++index)
            背包.格子设置(static_cast<std::int32_t>(index),
                存档.物品栏[index].物品, 存档.物品栏[index].数量);

        //空背包给予初始物资，保证快捷栏与放置可直接验证
        if (背包.已用格数() == 0)
        {
            背包.添加(物品类型::草, 32);
            背包.添加(物品类型::土, 32);
            背包.添加(物品类型::石, 16);
            背包.添加(物品类型::沙, 16);
            SilverEngine::logger.info("玩法：初始物资已发放");
        }

        //用户设置（saves/设置.json）覆盖启动配置
        设置 = 设置默认获取(config);
        if (设置加载(设置文件路径(), 设置))
        {
            config.窗口宽度 = 设置.分辨率宽度;
            config.窗口高度 = 设置.分辨率高度;
            config.多重采样 = 设置.多重采样;
            config.垂直同步 = 设置.垂直同步;
        }
        设置归一(设置);

        //记录最终启动配置
        this->config = config;

#ifdef _WIN32
        //窗口不得超出桌面，否则菜单按钮会落在屏幕外
        const int screen_width = GetSystemMetrics(SM_CXSCREEN);
        const int screen_height = GetSystemMetrics(SM_CYSCREEN);
        const int margin = 80;
        if (screen_width > margin && screen_height > margin
            && (static_cast<int>(config.窗口宽度) > screen_width - margin
                || static_cast<int>(config.窗口高度) > screen_height - margin))
        {
            const float scale_x = static_cast<float>(screen_width - margin)
                / static_cast<float>(config.窗口宽度);
            const float scale_y = static_cast<float>(screen_height - margin)
                / static_cast<float>(config.窗口高度);
            const float scale = scale_x < scale_y ? scale_x : scale_y;
            config.窗口宽度 = static_cast<std::uint32_t>(
                static_cast<float>(config.窗口宽度) * scale);
            config.窗口高度 = static_cast<std::uint32_t>(
                static_cast<float>(config.窗口高度) * scale);
            SilverEngine::logger.info("框架：窗口已适配桌面 {}×{} → {}×{}",
                screen_width, screen_height, config.窗口宽度, config.窗口高度);
        }
#endif

        //渲染器配置
        SilverEngine::Renderer_Config renderer_config{};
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
            SilverEngine::logger.error("框架：渲染器初始化失败");
            return false;
        }
        //渲染器就绪后即置位，后续任一步失败都走统一回收
        ready = true;

        //绑定资源缓存
        if (!缓存.初始化(&renderer))
        {
            SilverEngine::logger.error("框架：资源缓存初始化失败");
            shutdown();
            return false;
        }

        //记录渲染层版本
        SilverEngine::logger.info("框架：渲染器版本 {}", SilverEngine::renderer_version());

        //界面对齐实际绘制区（高 DPI 下窗口逻辑尺寸与像素尺寸可能不一致）
        const std::uint32_t extent_width = renderer.device().extent_width();
        const std::uint32_t extent_height = renderer.device().extent_height();
        if (extent_width > 0 && extent_height > 0)
        {
            if (extent_width != config.窗口宽度 || extent_height != config.窗口高度)
                SilverEngine::logger.info("框架：绘制区 {}×{}，按实际尺寸布局界面",
                    extent_width, extent_height);
            config.窗口宽度 = extent_width;
            config.窗口高度 = extent_height;
            this->config = config;
        }

        //加载中文字体并绑定 UI（未绑定字体时所有文字不绘制）
        const std::filesystem::path ui_font_path =
            资产路径(std::filesystem::path(u8"fonts/UI_Font.ttf"));
        //优先系统黑体（路径纯 ASCII，避免窄路径乱码），失败再用随包字体
        if (!renderer.ui().font_load_file(ui_font,
            "C:\\Windows\\Fonts\\simhei.ttf", 20))
        {
            //引擎字体接口使用窄路径，须传系统本地编码而非 UTF-8
            const std::string ui_font_open = ui_font_path.string();
            if (!renderer.ui().font_load_file(ui_font, ui_font_open, 20))
            {
                ui_font = 0;
                SilverEngine::logger.warn("框架：UI 字体加载失败 {}", 路径文本(ui_font_path));
            }
        }
        if (ui_font == 0)
        {
            SilverEngine::logger.warn("框架：UI 字体不可用，文字将不显示");
        }
        else if (renderer.ui().ui_context() == nullptr)
        {
            SilverEngine::logger.warn("框架：UI 上下文为空，文字暂不可用");
        }
        else
        {
            renderer.ui().ui_context()->font_set(ui_font);
            SilverEngine::logger.info("框架：UI 字体已加载（句柄 {}）", ui_font);
        }

        //接入游戏输入（渲染层事件桥 → 焦点 → 输入映射）
        if (!输入.初始化(&renderer))
        {
            SilverEngine::logger.error("框架：游戏输入初始化失败");
            shutdown();
            return false;
        }

        //初始化鼠标捕获（视角旋转不依赖引擎相对鼠标模式）
        if (!鼠标.初始化(config.窗口标题.c_str()))
            SilverEngine::logger.warn("框架：鼠标捕获初始化失败，视角将使用引擎指针增量");
        else
            SilverEngine::logger.info("框架：鼠标捕获已就绪");

        //建立界面（准星、信息标签与主菜单）
        if (!界面.初始化(renderer.ui().ui_context(),
            static_cast<float>(config.窗口宽度), static_cast<float>(config.窗口高度)))
        {
            SilverEngine::logger.error("框架：界面初始化失败");
            shutdown();
            return false;
        }

        //建立快捷栏（底部九格）
        if (!热栏.初始化(renderer.ui().ui_context(),
            static_cast<float>(config.窗口宽度), static_cast<float>(config.窗口高度)))
        {
            SilverEngine::logger.error("框架：快捷栏初始化失败");
            shutdown();
            return false;
        }

        //建立合成界面（默认隐藏）
        if (!合成面板.初始化(renderer.ui().ui_context(),
            static_cast<float>(config.窗口宽度), static_cast<float>(config.窗口高度)))
        {
            SilverEngine::logger.error("框架：合成界面初始化失败");
            shutdown();
            return false;
        }

        //建立调试面板（默认隐藏）
        if (!调试.初始化(renderer.ui().ui_context(),
            static_cast<float>(config.窗口宽度), static_cast<float>(config.窗口高度)))
        {
            SilverEngine::logger.error("框架：调试面板初始化失败");
            shutdown();
            return false;
        }

        //建立设置面板（默认隐藏）
        if (!设置面板.初始化(renderer.ui().ui_context(),
            static_cast<float>(config.窗口宽度), static_cast<float>(config.窗口高度), 设置))
        {
            SilverEngine::logger.error("框架：设置界面初始化失败");
            shutdown();
            return false;
        }

        //建立提示覆盖层（默认隐藏）
        if (!提示.初始化(renderer.ui().ui_context(),
            static_cast<float>(config.窗口宽度), static_cast<float>(config.窗口高度)))
        {
            SilverEngine::logger.error("框架：提示界面初始化失败");
            shutdown();
            return false;
        }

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

        //世界钟：按启动配置的起始时刻建立并应用首帧光照
        世界钟.初始化(1200.0f, config.起始时刻);
        世界光照明应用();
        SilverEngine::logger.info("世界：时间 {:.2f} 时（{}）",
            世界钟.时刻获取(), 世界钟.天气名称获取());

        //配方表：默认转换配方
        配方数据 = 默认配方表获取();
        SilverEngine::logger.info("玩法：配方 {} 条", 配方数据.数量());

        //场景基线资源
        if (!scene_build())
        {
            SilverEngine::logger.error("框架：场景基线构建失败");
            shutdown();
            return false;
        }

        //模块构建与注册
        g_模块追踪 = config.模块自检;
        g_模块轨迹.clear();
        if (!modules_build())
        {
            SilverEngine::logger.error("框架：模块构建失败");
            shutdown();
            return false;
        }

        //世界区块：视距来自用户设置，初始加载按较大预算快速完成
        流式.初始化(&世界区块, static_cast<std::int32_t>(设置.视距));
        const 区块坐标 world_centre{ 0, 0, 0 };
        std::vector<区块坐标> initial_changed;
        for (int round = 0; round < 512 && !流式.是否完成(world_centre); ++round)
            流式.更新(world_centre, 64, initial_changed);
        if (!流式.是否完成(world_centre))
        {
            SilverEngine::logger.error("框架：世界区块初始加载失败");
            shutdown();
            return false;
        }

        //体素地面与区块网格
        提示.加载显示("正在生成世界…");
        if (!world_build())
        {
            提示.隐藏();
            SilverEngine::logger.error("框架：世界构建失败");
            shutdown();
            return false;
        }
        提示.隐藏();

        //玩家实体
        实体* player_entity = 玩家创建(实体表);
        if (player_entity == nullptr)
        {
            SilverEngine::logger.error("框架：玩家实体创建失败");
            shutdown();
            return false;
        }
        玩家 = static_cast<玩家组件*>(player_entity->组件获取("玩家"));

        //应用存档中的玩家状态
        玩家->位置设置(存档.玩家.position[0], 存档.玩家.position[1],
            存档.玩家.position[2]);
        玩家->朝向设置(存档.玩家.yaw, 存档.玩家.pitch);
        //出生点不得埋入地形：按玩家实际所在列取地表高度
        const 玩家状态& spawn_state = 玩家->状态获取();
        const std::int32_t spawn_x = static_cast<std::int32_t>(std::floor(spawn_state.position[0]));
        const std::int32_t spawn_z = static_cast<std::int32_t>(std::floor(spawn_state.position[2]));
        const std::int32_t spawn_top = 地形高度生成(存档.种子, spawn_x, spawn_z);
        if (spawn_state.position[1] < static_cast<float>(spawn_top) + 1.0f)
            玩家->位置设置(spawn_state.position[0], static_cast<float>(spawn_top) + 1.0f,
                spawn_state.position[2]);
        SilverEngine::logger.info("框架：玩家实体 {}（脚底 y {:.2f}）",
            player_entity->编号获取(), 玩家->状态获取().position[1]);

        //相机初始状态（配置提供首帧基线）
        相机.状态获取().position[0] = config.相机位置[0];
        相机.状态获取().position[1] = config.相机位置[1];
        相机.状态获取().position[2] = config.相机位置[2];
        相机.状态获取().target[0] = config.相机注视[0];
        相机.状态获取().target[1] = config.相机注视[1];
        相机.状态获取().target[2] = config.相机注视[2];
        相机.视场角设置(config.相机视场角);

        //初始化完成即进入游戏中
        if (!state_set(应用状态::游戏中))
        {
            SilverEngine::logger.error("框架：进入游戏中状态失败");
            shutdown();
            return false;
        }
        SilverEngine::logger.info("框架：初始化完成（{}×{}，MSAA {}×，模块 {} 个）",
            config.窗口宽度, config.窗口高度, config.多重采样, registry.数量());
        return true;
    }

    int 游戏应用::run(void)
    {
        //未初始化视为失败
        if (!ready)
        {
            SilverEngine::logger.error("框架：未初始化，拒绝进入主循环");
            return 1;
        }

        //模块调度自检不进入渲染主循环
        if (config.模块自检)
            return run_module_test() ? 0 : 1;

        //资源缓存自检不进入渲染主循环
        if (config.资源自检)
        {
            const bool ok = 缓存.自检();
            state_set(应用状态::退出);
            return ok ? 0 : 1;
        }

        //输入系统自检不进入渲染主循环
        if (config.输入自检)
        {
            const bool ok = 输入.可用() && 输入.主对象获取() == 玩家输入对象
                && !输入.键按住(SilverEngine::INPUT_KEY_W);
            SilverEngine::logger.info("输入自检：{}（主对象 {}）", ok ? "通过" : "失败",
                输入.主对象获取());
            state_set(应用状态::退出);
            return ok ? 0 : 1;
        }

        //界面自检不进入渲染主循环
        if (config.界面自检)
        {
            bool ok = 界面.可用() && 界面.控件数量() >= 8
                && renderer.ui().ui_context() != nullptr
                && renderer.ui().ui_context()->font_get() != 0;
            const bool menu_shown = 界面.菜单是否显示();
            界面.菜单显隐设置(!menu_shown);
            ok = ok && 界面.菜单是否显示() == !menu_shown;
            界面.信息刷新(1.0f, 2.0f, 3.0f, "第一人称", 60.0f);
            ok = ok && !界面.退出请求取走();
            界面.菜单显隐设置(menu_shown);
            SilverEngine::logger.info("界面自检：{}（控件 {} 个）", ok ? "通过" : "失败",
                界面.控件数量());
            state_set(应用状态::退出);
            return ok ? 0 : 1;
        }

        //快捷栏自检不进入渲染主循环
        if (config.快捷栏自检)
        {
            bool ok = 热栏.可用() && 热栏.控件数量() >= 18;
            物品栏 bag;
            bag.添加(物品类型::草, 12);
            bag.选中设置(3);
            热栏.刷新(bag);
            热栏.显隐设置(false);
            ok = ok && !热栏.是否显示();
            热栏.显隐设置(true);
            ok = ok && 热栏.是否显示();
            SilverEngine::logger.info("快捷栏自检：{}（控件 {} 个）", ok ? "通过" : "失败",
                热栏.控件数量());
            state_set(应用状态::退出);
            return ok ? 0 : 1;
        }

        //合成界面自检不进入渲染主循环
        if (config.合成界面自检)
        {
            bool ok = 合成面板.可用() && 合成面板.控件数量() >= 14;
            合成面板.刷新(配方数据);
            合成面板.显隐设置(true);
            ok = ok && 合成面板.是否显示();
            合成面板.显隐设置(false);
            ok = ok && !合成面板.是否显示();
            SilverEngine::logger.info("合成界面自检：{}（控件 {} 个）", ok ? "通过" : "失败",
                合成面板.控件数量());
            state_set(应用状态::退出);
            return ok ? 0 : 1;
        }

        //调试面板自检不进入渲染主循环
        if (config.调试自检)
        {
            bool ok = 调试.可用() && 调试.控件数量() >= 6 && !调试.是否显示();
            调试.显隐切换();
            ok = ok && 调试.是否显示();
            调试数据 data{};
            data.fps = 60.0f;
            data.frame_ms = 16.6f;
            data.player[0] = 1.0f;
            data.player[1] = 2.0f;
            data.player[2] = 3.0f;
            data.chunks = 9;
            data.meshes = 9;
            调试.刷新(data);
            调试.显隐切换();
            ok = ok && !调试.是否显示();
            SilverEngine::logger.info("调试面板自检：{}（控件 {} 个）", ok ? "通过" : "失败",
                调试.控件数量());
            state_set(应用状态::退出);
            return ok ? 0 : 1;
        }

        //提示界面自检不进入渲染主循环
        if (config.提示自检)
        {
            bool ok = 提示.可用() && 提示.控件数量() >= 7;
            提示.暂停显示();
            ok = ok && 提示.是否显示();
            提示.隐藏();
            ok = ok && !提示.是否显示();
            提示.错误显示("测试错误");
            ok = ok && 提示.是否显示();
            提示.隐藏();
            SilverEngine::logger.info("提示界面自检：{}（控件 {} 个）", ok ? "通过" : "失败",
                提示.控件数量());
            state_set(应用状态::退出);
            return ok ? 0 : 1;
        }

        using clock = SilverEngine::Clock;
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
                        SilverEngine::logger.error("框架：暂停期间固定更新仍在推进（{}/{}）",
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
                        SilverEngine::logger.error("框架：恢复后固定更新未推进");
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
                SilverEngine::logger.error("框架：第 {} 帧渲染失败", frame_index);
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
            SilverEngine::logger.error("框架：状态自检未完成");
            return 1;
        }

        //自检要求固定更新次数未达标视为失败
        if (config.固定更新次数 != 0 && update_count < config.固定更新次数)
        {
            SilverEngine::logger.error("框架：固定更新未达标（{}/{}）", update_count, config.固定更新次数);
            return 1;
        }

        //退出统计
        const SilverEngine::Frame_Stats stats = renderer.frame_stats_get();
        SilverEngine::logger.info("框架：退出，渲染 {} 帧，固定更新 {} 次（模拟 {:.2f} s）",
            stats.frames, update_count, simulated_seconds);
        SilverEngine::logger.info("框架：帧统计 主机 {:.2f} ms，绘制项 {}，实绘 {}，GPU {:.2f} ms",
            stats.frame_ms, stats.draw_items, stats.drawn_items, stats.gpu_frame_ms);
        //世界重建耗时汇总
        const 性能统计 perf = 世界重建采样.统计获取();
        SilverEngine::logger.info("世界性能：区块 {}，网格 {}，重建 {} 次，平均 {:.3f} ms，峰值 {:.3f} ms",
            世界区块.区块数量(), 世界网格.网格数量(), perf.采样次数,
            世界重建采样.平均耗时毫秒(), perf.峰值耗时毫秒);
        //UI 字体诊断：跳过码点应保持 0
        if (ui_font != 0)
            SilverEngine::logger.info("框架：UI 字体跳过码点 {}",
                renderer.ui().font_skipped_codepoints(ui_font));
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
            SilverEngine::logger.warn("框架：非法状态切换 {} → {}",
                状态名称(current), 状态名称(next));
            return false;
        }

        state = next;
        SilverEngine::logger.info("框架：状态 {} → {}", 状态名称(current), 状态名称(next));
        return true;
    }

    应用状态 游戏应用::state_get(void) const
    {
        return state;
    }

    void 游戏应用::update(float dt)
    {
        //累计模拟时间
        simulated_seconds += static_cast<double>(dt);
        ++update_count;
        //推进世界时间并同步光照与天空色
        世界钟.推进(dt);
        世界光照明应用();
        //按注册顺序调度模块
        registry.update(dt);
        //输入帧首（应用焦点转移）并驱动玩家
        输入.热重载更新(dt);
        输入.帧首();
        player_control(dt);
        //按玩家所在列更新地面高度
        if (玩家 != nullptr)
        {
            const 玩家状态& player_state = 玩家->状态获取();
            const std::int32_t block_x = static_cast<std::int32_t>(
                std::floor(player_state.position[0]));
            const std::int32_t block_z = static_cast<std::int32_t>(
                std::floor(player_state.position[2]));
            玩家->地面高度设置(
                static_cast<float>(地形高度生成(存档.种子, block_x, block_z)) + 1.0f);
        }
        //更新全部实体组件（编号升序）
        实体表.更新(dt);
        //掉落物推进与拾取
        if (玩家 != nullptr)
            掉落物.更新(dt, 玩家->状态获取().position, 背包);
        //F5 按下沿切换相机模式
        const bool f5 = 输入.键按住(SilverEngine::INPUT_KEY_F5);
        if (f5 && !f5_held)
            相机.模式切换();
        f5_held = f5;
        //F6 按下沿循环切换天气（晴 → 阴 → 雨）
        const bool f6 = 输入.键按住(SilverEngine::INPUT_KEY_F6);
        if (f6 && !f6_held)
        {
            天气类型 next = 天气类型::晴;
            switch (世界钟.天气获取())
            {
            case 天气类型::晴:
                next = 天气类型::阴;
                break;
            case 天气类型::阴:
                next = 天气类型::雨;
                break;
            case 天气类型::雨:
                next = 天气类型::晴;
                break;
            }
            世界钟.天气设置(next);
            世界光照明应用();
            SilverEngine::logger.info("世界：天气切换为 {}（时刻 {:.2f} 时）",
                世界钟.天气名称获取(), 世界钟.时刻获取());
        }
        f6_held = f6;
        //主菜单下按回车直接开始（鼠标点击之外的备用入口）
        const bool enter = 输入.键按住(SilverEngine::INPUT_KEY_ENTER);
        if (enter && !enter_held && 界面.菜单是否显示())
        {
            界面.菜单显隐设置(false);
            SilverEngine::logger.info("界面：回车开始游戏");
        }
        enter_held = enter;
        //C 按下沿切换合成界面
        const bool c = 输入.键按住(SilverEngine::INPUT_KEY_C);
        if (c && !c_held)
        {
            合成面板.显隐设置(!合成面板.是否显示());
            //打开时刷新配方摘要
            if (合成面板.是否显示())
                合成面板.刷新(配方数据);
        }
        c_held = c;
        //滚轮循环切换快捷栏选中格
        const std::int32_t selected_before = 背包.选中获取();
        if (输入.键按住(SilverEngine::INPUT_KEY_WHEEL_UP))
            背包.选中循环(-1);
        if (输入.键按住(SilverEngine::INPUT_KEY_WHEEL_DOWN))
            背包.选中循环(1);
        //数字键直选快捷栏
        const SilverEngine::Input_Key 数字键[9] = {
            SilverEngine::INPUT_KEY_1, SilverEngine::INPUT_KEY_2, SilverEngine::INPUT_KEY_3,
            SilverEngine::INPUT_KEY_4, SilverEngine::INPUT_KEY_5, SilverEngine::INPUT_KEY_6,
            SilverEngine::INPUT_KEY_7, SilverEngine::INPUT_KEY_8, SilverEngine::INPUT_KEY_9 };
        for (std::int32_t index = 0; index < 9; ++index)
        {
            if (输入.键按住(数字键[index]))
            {
                背包.选中设置(index);
                break;
            }
        }
        //选中变化时给出日志反馈
        if (背包.选中获取() != selected_before)
        {
            const 物品格 selected = 背包.选中格子获取();
            SilverEngine::logger.info("玩法：快捷栏选中 {} 号格（{}）", 背包.选中获取() + 1,
                selected.数量 > 0 ? 物品类型名称(selected.物品) : "空");
        }
        //相机跟随玩家
        if (玩家 != nullptr)
            相机.更新(玩家->状态获取(), dt);

        //区块流式加载（每次预算 2）
        if (玩家 != nullptr)
        {
            const 玩家状态& player_state = 玩家->状态获取();
            const std::int32_t block_x = static_cast<std::int32_t>(
                std::floor(player_state.position[0]));
            const std::int32_t block_z = static_cast<std::int32_t>(
                std::floor(player_state.position[2]));
            const std::int32_t centre_x = block_x >= 0 ? block_x / 区块边长
                : (block_x - 区块边长 + 1) / 区块边长;
            const std::int32_t centre_z = block_z >= 0 ? block_z / 区块边长
                : (block_z - 区块边长 + 1) / 区块边长;
            const 区块坐标 centre{ centre_x, 0, centre_z };
            std::vector<区块坐标> changed;
            流式.更新(centre, 2, changed);
            if (!changed.empty())
            {
                const 方块查询 query = [this](std::int32_t x, std::int32_t y, std::int32_t z)
                {
                    return world_block_get(x, y, z);
                };
                for (const 区块坐标& key : changed)
                {
                    const 计时时钟::time_point start = 计时时钟::now();
                    区块数据* chunk = 世界区块.区块获取(key.x, key.y, key.z);
                    // 新加载区块先填地形与存档修改，再重建网格；已卸载则释放网格
                    if (chunk != nullptr)
                    {
                        区块填充(*chunk);
                        世界网格.网格重建(*chunk, query);
                    }
                    else
                        世界网格.网格释放(key);
                    世界重建采样.采样(毫秒差(start, 计时时钟::now()));
                }
            }
        }

        //方块交互
        interaction_process(dt);

        //平滑帧率
        if (dt > 0.0f)
            frame_rate = frame_rate * 0.9f + (1.0f / dt) * 0.1f;

        //主菜单设置请求
        if (界面.设置请求取走())
        {
            SilverEngine::logger.info("界面：打开设置面板");
            界面.菜单显隐设置(false);
            设置面板.刷新();
            设置面板.显隐设置(true);
        }

        //刷新 HUD 信息
        if (玩家 != nullptr)
        {
            const 玩家状态& player_state = 玩家->状态获取();
            const char* mode_name = 相机.模式获取() == 相机模式::第一人称
                ? "第一人称" : "第三人称";
            界面.信息刷新(player_state.position[0], player_state.position[1],
                player_state.position[2], mode_name, frame_rate);
        }
        //刷新快捷栏
        热栏.刷新(背包);

        //F3 按下沿切换调试面板（菜单打开时隐藏）
        const bool f3 = 输入.键按住(SilverEngine::INPUT_KEY_F3);
        if (f3 && !f3_held)
            调试.显隐切换();
        f3_held = f3;
        if (界面.菜单是否显示() || 设置面板.是否显示())
            调试.显示设置(false);

        //刷新调试数据
        const SilverEngine::Frame_Stats stats = renderer.frame_stats_get();
        调试数据 debug_data{};
        debug_data.frame_ms = stats.frame_ms;
        debug_data.fps = frame_rate;
        debug_data.frames = stats.frames;
        debug_data.updates = update_count;
        debug_data.draw_items = stats.draw_items;
        debug_data.drawn_items = stats.drawn_items;
        debug_data.chunks = 世界区块.区块数量();
        debug_data.meshes = 世界网格.网格数量();
        if (玩家 != nullptr)
        {
            const 玩家状态& player_state = 玩家->状态获取();
            debug_data.player[0] = player_state.position[0];
            debug_data.player[1] = player_state.position[1];
            debug_data.player[2] = player_state.position[2];
        }
        调试.刷新(debug_data);

        //界面退出请求
        if (界面.退出请求取走())
            state_set(应用状态::退出);
    }

    bool 游戏应用::modules_build(void)
    {
        //创建四个空壳模块（内存分配禁用异常）
        模块_输入.reset(new (std::nothrow) 空壳模块("输入"));
        模块_世界.reset(new (std::nothrow) 空壳模块("世界"));
        模块_实体.reset(new (std::nothrow) 空壳模块("实体"));
        模块_资源.reset(new (std::nothrow) 空壳模块("资源"));

        //任一分配失败即中止
        if (!模块_输入 || !模块_世界 || !模块_实体 || !模块_资源)
        {
            SilverEngine::logger.error("框架：模块分配失败");
            return false;
        }

        //固定注册顺序：输入 → 世界 → 实体 → 资源
        if (!registry.注册(模块_输入.get())
            || !registry.注册(模块_世界.get())
            || !registry.注册(模块_实体.get())
            || !registry.注册(模块_资源.get()))
        {
            SilverEngine::logger.error("框架：模块注册失败");
            return false;
        }

        //正序初始化
        if (!registry.init())
        {
            SilverEngine::logger.error("框架：模块初始化失败");
            return false;
        }

        return true;
    }

    bool 游戏应用::run_module_test(void)
    {
        //初始化轨迹必须为注册正序
        const std::vector<std::string> 期望初始化 = {
            "输入:init", "世界:init", "实体:init", "资源:init" };
        if (g_模块轨迹 != 期望初始化)
        {
            SilverEngine::logger.error("框架：模块初始化顺序不符（{} 条）", g_模块轨迹.size());
            return false;
        }

        //重名注册必须被拒绝
        if (registry.注册(模块_输入.get()))
        {
            SilverEngine::logger.error("框架：重名模块未被拒绝");
            return false;
        }

        //更新轨迹必须为注册正序（两轮）
        g_模块轨迹.clear();
        update(固定步长);
        update(固定步长);
        const std::vector<std::string> 期望更新 = {
            "输入:update", "世界:update", "实体:update", "资源:update",
            "输入:update", "世界:update", "实体:update", "资源:update" };
        if (g_模块轨迹 != 期望更新)
        {
            SilverEngine::logger.error("框架：模块更新顺序不符（{} 条）", g_模块轨迹.size());
            return false;
        }

        //关闭轨迹必须为注册逆序
        g_模块轨迹.clear();
        registry.shutdown();
        const std::vector<std::string> 期望关闭 = {
            "资源:shutdown", "实体:shutdown", "世界:shutdown", "输入:shutdown" };
        if (g_模块轨迹 != 期望关闭)
        {
            SilverEngine::logger.error("框架：模块关闭顺序不符（{} 条）", g_模块轨迹.size());
            return false;
        }

        //自检结束
        g_模块追踪 = false;
        state_set(应用状态::退出);
        SilverEngine::logger.info("框架：模块自检通过（4 模块，顺序 输入→世界→实体→资源）");
        return true;
    }

    void 游戏应用::shutdown(void)
    {
        //未初始化无需清理
        if (!ready)
            return;

        //先逆序关闭模块（模块可能持有渲染资源）
        registry.shutdown();
        模块_输入.reset();
        模块_世界.reset();
        模块_实体.reset();
        模块_资源.reset();

        //保存玩家状态并写盘（失败只记录错误）
        if (玩家 != nullptr)
        {
            const 玩家状态& player_state = 玩家->状态获取();
            存档.玩家.position[0] = player_state.position[0];
            存档.玩家.position[1] = player_state.position[1];
            存档.玩家.position[2] = player_state.position[2];
            存档.玩家.yaw = player_state.yaw;
            存档.玩家.pitch = player_state.pitch;
            //保存背包
            for (std::size_t index = 0; index < 存档物品格数; ++index)
            {
                const 物品格 slot = 背包.格子获取(static_cast<std::int32_t>(index));
                存档.物品栏[index].物品 = slot.物品;
                存档.物品栏[index].数量 = slot.数量;
            }
            存档写入(存档文件路径(), 存档);
        }

        //清空世界区块
        世界区块.清空();
        //清空掉落物
        掉落物.清空();
        //卸载全部区块网格
        世界网格.清空();
        //清空实体（玩家组件指针先失效）
        玩家 = nullptr;
        实体表.清空();

        //回收基线网格（释放缓存引用）
        if (cube_mesh != 0)
        {
            缓存.网格释放("@立方体");
            cube_mesh = 0;
        }
        //关闭缓存（兜底卸载剩余条目）
        缓存.关闭();

        //退出系统输入
        输入.关闭();

        //清空界面句柄
        界面.关闭();

        //清空调试面板句柄
        调试.关闭();

        //清空设置面板句柄
        设置面板.关闭();

        //清空提示界面句柄
        提示.关闭();

        //清空快捷栏句柄
        热栏.关闭();

        //清空合成界面句柄
        合成面板.关闭();

        //释放鼠标捕获
        鼠标.关闭();

        //卸载 UI 字体（须在渲染器关闭前）
        if (ui_font != 0)
        {
            renderer.ui().font_unload(ui_font);
            ui_font = 0;
        }

        //关闭渲染器（窗口、设备与默认资源）
        renderer.shutdown();
        //清理完成后进入退出态
        state = 应用状态::退出;
        ready = false;
    }

    bool 游戏应用::scene_build(void)
    {
        //基准立方体：半边长 0.5（边长 1）
        cube_mesh = 缓存.网格获取("@立方体");
        if (cube_mesh == 0)
        {
            SilverEngine::logger.error("框架：立方体网格加载失败");
            return false;
        }

        return true;
    }

    bool 游戏应用::world_build(void)
    {
        //体素地形：按种子生成高度图，再应用存档修改
        for (const auto& entry : 世界区块.区块表获取())
            区块填充(*entry.second.get());

        //绑定渲染器
        if (!世界网格.初始化(&renderer))
        {
            SilverEngine::logger.error("框架：区块网格集初始化失败");
            return false;
        }

        //逐区块生成网格（跨区块邻居通过世界查询补全）
        const 方块查询 query = [this](std::int32_t x, std::int32_t y, std::int32_t z)
        {
            return world_block_get(x, y, z);
        };
        for (const auto& entry : 世界区块.区块表获取())
        {
            const 计时时钟::time_point start = 计时时钟::now();
            if (!世界网格.网格重建(*entry.second, query))
            {
                SilverEngine::logger.error("框架：区块网格生成失败 ({},{},{})",
                    entry.first.x, entry.first.y, entry.first.z);
                return false;
            }
            世界重建采样.采样(毫秒差(start, 计时时钟::now()));
        }

        SilverEngine::logger.info("框架：世界区块 {} 个，可见网格 {} 个（视距 {}）",
            世界区块.区块数量(), 世界网格.网格数量(), 流式.视距获取());
        return true;
    }

    方块类型 游戏应用::world_block_get(std::int32_t x, std::int32_t y, std::int32_t z) const
    {
        // 世界坐标 → 区块坐标（向下取整）
        const std::int32_t chunk_x = x >= 0 ? x / 区块边长 : (x - 区块边长 + 1) / 区块边长;
        const std::int32_t chunk_y = y >= 0 ? y / 区块边长 : (y - 区块边长 + 1) / 区块边长;
        const std::int32_t chunk_z = z >= 0 ? z / 区块边长 : (z - 区块边长 + 1) / 区块边长;
        // 区块坐标 → 局部坐标
        const std::int32_t local_x = x - chunk_x * 区块边长;
        const std::int32_t local_y = y - chunk_y * 区块边长;
        const std::int32_t local_z = z - chunk_z * 区块边长;

        // 查询区块；未加载视为空气
        const 区块数据* chunk = 世界区块.区块获取(chunk_x, chunk_y, chunk_z);
        if (chunk == nullptr)
            return 方块类型::空气;
        return chunk->方块获取(local_x, local_y, local_z);
    }

    void 游戏应用::player_control(float)
    {        //玩家或输入不可用则不驱动
        if (玩家 == nullptr || !输入.可用())
            return;

        玩家状态& state = 玩家->状态获取();

        //鼠标视角：优先使用 Win32 捕获增量，回退引擎轴值
        float look_x = 0.0f;
        float look_y = 0.0f;
        bool captured = false;
        if (鼠标.捕获中())
            captured = 鼠标.增量获取(look_x, look_y);
        if (captured)
        {
            //像素增量转弧度
            const float sensitivity = 0.0025f;
            if (look_x != 0.0f || look_y != 0.0f)
                玩家->朝向设置(state.yaw - look_x * sensitivity,
                    state.pitch - look_y * sensitivity);
        }
        else
        {
            const float mouse_x = 输入.轴值("鼠标X");
            const float mouse_y = 输入.轴值("鼠标Y");
            if (mouse_x != 0.0f || mouse_y != 0.0f)
                玩家->朝向设置(state.yaw - mouse_x, state.pitch - mouse_y);
        }

        //前后左右输入
        const float forward = (输入.键按住(SilverEngine::INPUT_KEY_W) ? 1.0f : 0.0f)
            - (输入.键按住(SilverEngine::INPUT_KEY_S) ? 1.0f : 0.0f);
        const float right = (输入.键按住(SilverEngine::INPUT_KEY_D) ? 1.0f : 0.0f)
            - (输入.键按住(SilverEngine::INPUT_KEY_A) ? 1.0f : 0.0f);

        //存在移动输入时按朝向合成水平速度
        if (forward != 0.0f || right != 0.0f)
        {
            //对角输入归一化
            const float length = std::sqrt(forward * forward + right * right);
            const float norm_forward = forward / length;
            const float norm_right = right / length;
            const float sin_yaw = std::sin(state.yaw);
            const float cos_yaw = std::cos(state.yaw);
            //前 = (-sin, 0, -cos)，右 = (cos, 0, -sin)
            const float speed = 5.0f;
            const float velocity_x = (-sin_yaw * norm_forward + cos_yaw * norm_right) * speed;
            const float velocity_z = (-cos_yaw * norm_forward - sin_yaw * norm_right) * speed;
            玩家->速度设置(velocity_x, state.velocity[1], velocity_z);
        }

        //着地时跳跃
        if (输入.键按住(SilverEngine::INPUT_KEY_SPACE) && state.on_ground)
            玩家->速度设置(state.velocity[0], 5.0f, state.velocity[2]);
    }

    void 游戏应用::interaction_process(float dt)
    {
        //输入或玩家不可用则不处理
        if (!输入.可用() || 玩家 == nullptr)
            return;

        //鼠标按键状态与按下沿
        const bool left = 输入.键按住(SilverEngine::INPUT_KEY_MOUSE_LEFT);
        const bool right = 输入.键按住(SilverEngine::INPUT_KEY_MOUSE_RIGHT);
        const bool right_edge = right && !mouse_right_held;
        mouse_left_held = left;
        mouse_right_held = right;

        // 射线起点为相机眼点，方向为注视 - 眼点
        const 相机状态& camera_state = 相机.状态获取();
        const float direction[3] = {
            camera_state.target[0] - camera_state.position[0],
            camera_state.target[1] - camera_state.position[1],
            camera_state.target[2] - camera_state.position[2] };
        const 方块查询 query = [this](std::int32_t x, std::int32_t y, std::int32_t z)
        {
            return world_block_get(x, y, z);
        };
        const 射线命中 hit = 方块射线检测(camera_state.position, direction, 6.0f, query);

        // 左键按住采集：达到耗时才破坏
        if (left && hit.命中)
        {
            // 目标变化或首次采集，重置进度
            if (!采集目标有效 || 采集目标[0] != hit.x
                || 采集目标[1] != hit.y || 采集目标[2] != hit.z)
            {
                采集目标[0] = hit.x;
                采集目标[1] = hit.y;
                采集目标[2] = hit.z;
                采集目标有效 = true;
                采集进度 = 0.0f;
            }

            // 目标方块与所需耗时
            const 方块类型 target_block = world_block_get(hit.x, hit.y, hit.z);
            const float required = 采集耗时(target_block, 当前工具);
            // 可采集目标才累积进度
            if (required > 0.0f)
            {
                采集进度 += dt;
                if (采集进度 >= required)
                {
                    // 达到耗时，执行破坏
                    if (命中破坏(世界区块, hit))
                    {
                        修改记录添加(hit.x, hit.y, hit.z, 方块类型::空气);
                        // 按掉落表生成世界掉落物（方块中心）
                        const 掉落表 drops = 方块掉落获取(target_block);
                        const float drop_x = static_cast<float>(hit.x) + 0.5f;
                        const float drop_y = static_cast<float>(hit.y) + 0.5f;
                        const float drop_z = static_cast<float>(hit.z) + 0.5f;
                        for (std::int32_t index = 0; index < drops.数量; ++index)
                        {
                            const 掉落项& drop = drops.项[index];
                            if (掉落物.生成(drop_x, drop_y, drop_z, drop.物品, drop.数量))
                                SilverEngine::logger.info("玩法：掉落 {}", 物品类型名称(drop.物品));
                            else
                                SilverEngine::logger.warn("玩法：掉落物容量已满，丢弃 {}",
                                    物品类型名称(drop.物品));
                        }
                        chunk_mesh_refresh(hit.x, hit.y, hit.z);
                    }
                    采集进度 = 0.0f;
                    采集目标有效 = false;
                }
            }
        }
        else
        {
            // 松键或未命中，重置采集
            采集进度 = 0.0f;
            采集目标有效 = false;
        }

        // 右键放置选中方块
        if (right_edge && hit.命中)
        {
            // 读取选中格；空手不放置
            const 物品格 selected = 背包.选中格子获取();
            if (selected.数量 > 0)
            {
                // 物品映射为方块（水与空气暂不放置）
                const 方块类型 place_type = 方块从物品(selected.物品);
                if (place_type != 方块类型::空气 && place_type != 方块类型::水
                    && 命中放置(世界区块, hit, place_type))
                {
                    // 记录放置并扣减一个物品
                    const std::int32_t place_x = hit.x + hit.法向[0];
                    const std::int32_t place_y = hit.y + hit.法向[1];
                    const std::int32_t place_z = hit.z + hit.法向[2];
                    修改记录添加(place_x, place_y, place_z, place_type);
                    背包.移除(selected.物品, 1);
                    SilverEngine::logger.info("玩法：放置 {}（剩余 {}）",
                        方块类型名称(place_type), 背包.数量获取(selected.物品));
                    chunk_mesh_refresh(hit.x, hit.y, hit.z);
                }
            }
        }
    }

    void 游戏应用::chunk_mesh_refresh(std::int32_t x, std::int32_t y, std::int32_t z)
    {
        // 世界坐标 → 区块坐标（向下取整）
        const std::int32_t chunk_x = x >= 0 ? x / 区块边长 : (x - 区块边长 + 1) / 区块边长;
        const std::int32_t chunk_y = y >= 0 ? y / 区块边长 : (y - 区块边长 + 1) / 区块边长;
        const std::int32_t chunk_z = z >= 0 ? z / 区块边长 : (z - 区块边长 + 1) / 区块边长;
        // 局部坐标用于判断是否在区块边界
        const std::int32_t local_x = x - chunk_x * 区块边长;
        const std::int32_t local_y = y - chunk_y * 区块边长;
        const std::int32_t local_z = z - chunk_z * 区块边长;

        // 跨区块邻居查询
        const 方块查询 query = [this](std::int32_t bx, std::int32_t by, std::int32_t bz)
        {
            return world_block_get(bx, by, bz);
        };

        // 重建单个区块网格
        const auto rebuild = [this, &query](std::int32_t cx, std::int32_t cy, std::int32_t cz)
        {
            区块数据* chunk = 世界区块.区块获取(cx, cy, cz);
            // 未加载区块跳过
            if (chunk == nullptr)
                return;
            const 计时时钟::time_point start = 计时时钟::now();
            if (!世界网格.网格重建(*chunk, query))
            {
                SilverEngine::logger.error("框架：区块网格重建失败 ({},{},{})", cx, cy, cz);
                提示.错误显示("区块网格重建失败");
            }
            世界重建采样.采样(毫秒差(start, 计时时钟::now()));
        };

        // 目标区块
        rebuild(chunk_x, chunk_y, chunk_z);
        // 边界修改需要同步相邻区块的面剔除
        if (local_x == 0)
            rebuild(chunk_x - 1, chunk_y, chunk_z);
        else if (local_x == 区块边长 - 1)
            rebuild(chunk_x + 1, chunk_y, chunk_z);
        if (local_y == 0)
            rebuild(chunk_x, chunk_y - 1, chunk_z);
        else if (local_y == 区块边长 - 1)
            rebuild(chunk_x, chunk_y + 1, chunk_z);
        if (local_z == 0)
            rebuild(chunk_x, chunk_y, chunk_z - 1);
        else if (local_z == 区块边长 - 1)
            rebuild(chunk_x, chunk_y, chunk_z + 1);
    }

    void 游戏应用::overlay_process(void)
    {
        //输入不可用则不处理
        if (!输入.可用())
            return;

        //ESC 按下沿：设置 → 暂停层 → 主菜单 → 暂停
        const bool esc = 输入.键按住(SilverEngine::INPUT_KEY_ESCAPE);
        const bool esc_edge = esc && !esc_held;
        esc_held = esc;
        //合成界面优先关闭
        if (esc_edge && 合成面板.是否显示())
        {
            合成面板.显隐设置(false);
            return;
        }
        if (esc_edge)
        {
            if (设置面板.是否显示())
            {
                设置面板.显隐设置(false);
                if (state_get() == 应用状态::暂停)
                    提示.暂停显示();
            }
            else if (提示.是否显示())
            {
                if (state_get() == 应用状态::暂停)
                {
                    提示.隐藏();
                    state_set(应用状态::游戏中);
                    输入.输入启用设置(true);
                }
                else
                    提示.隐藏();
            }
            else if (界面.菜单是否显示())
                界面.菜单显隐设置(false);
            else
            {
                state_set(应用状态::暂停);
                提示.暂停显示();
                输入.输入启用设置(false);
            }
        }

        //暂停层按钮
        if (提示.是否显示())
        {
            if (提示.继续请求取走())
            {
                提示.隐藏();
                state_set(应用状态::游戏中);
                输入.输入启用设置(true);
            }
            if (提示.设置请求取走())
            {
                提示.隐藏();
                设置面板.刷新();
                设置面板.显隐设置(true);
            }
            if (提示.退出请求取走())
                state_set(应用状态::退出);
            if (提示.确定请求取走())
                提示.隐藏();
        }

        //设置保存请求（重启后生效）
        if (设置面板.保存请求取走())
        {
            设置 = 设置面板.设置获取();
            if (设置保存(设置文件路径(), 设置))
                SilverEngine::logger.info("设置：已保存，重启后生效");
            if (state_get() == 应用状态::暂停)
                提示.暂停显示();
        }
    }

    void 游戏应用::区块填充(区块数据& chunk)
    {
        // 地形高度图
        区块地形生成(chunk, 存档.种子);

        // 应用属于该区块的存档修改
        const std::int32_t chunk_x = chunk.坐标X();
        const std::int32_t chunk_y = chunk.坐标Y();
        const std::int32_t chunk_z = chunk.坐标Z();
        for (const auto& edit : 存档.修改记录)
        {
            // 世界坐标 → 区块坐标
            const std::int32_t edit_chunk_x = edit.x >= 0 ? edit.x / 区块边长
                : (edit.x - 区块边长 + 1) / 区块边长;
            const std::int32_t edit_chunk_y = edit.y >= 0 ? edit.y / 区块边长
                : (edit.y - 区块边长 + 1) / 区块边长;
            const std::int32_t edit_chunk_z = edit.z >= 0 ? edit.z / 区块边长
                : (edit.z - 区块边长 + 1) / 区块边长;
            if (edit_chunk_x != chunk_x || edit_chunk_y != chunk_y
                || edit_chunk_z != chunk_z)
                continue;
            chunk.方块设置(edit.x - chunk_x * 区块边长,
                edit.y - chunk_y * 区块边长, edit.z - chunk_z * 区块边长, edit.方块);
        }
    }

    void 游戏应用::修改记录添加(std::int32_t x, std::int32_t y, std::int32_t z,
        方块类型 type)
    {
        // 同坐标覆盖
        for (auto& edit : 存档.修改记录)
        {
            if (edit.x == x && edit.y == y && edit.z == z)
            {
                edit.方块 = type;
                return;
            }
        }

        // 超过上限拒绝新增
        if (存档.修改记录.size() >= 存档修改记录上限)
        {
            SilverEngine::logger.warn("存档：修改记录已达上限，忽略新修改");
            return;
        }

        // 新增记录
        区块修改记录 edit{};
        edit.x = x;
        edit.y = y;
        edit.z = z;
        edit.方块 = type;
        存档.修改记录.push_back(edit);
    }

    void 游戏应用::frame_draw(void)
    {
        //覆盖层请求（暂停 / 错误）每帧处理，保证暂停时仍可操作
        overlay_process();

        //菜单或设置面板打开时隐藏快捷栏
        热栏.显隐设置(!界面.菜单是否显示() && !设置面板.是否显示()
            && !合成面板.是否显示());

        //仅在游戏内且无覆盖界面、窗口前台时捕获鼠标
        const bool want_capture = !config.隐藏窗口 && state_get() == 应用状态::游戏中
            && !界面.菜单是否显示() && !设置面板.是否显示()
            && !合成面板.是否显示() && !提示.是否显示() && 鼠标.前台();
        const bool was_captured = 鼠标.捕获中();
        鼠标.捕获设置(want_capture);
        if (was_captured != 鼠标.捕获中())
            SilverEngine::logger.info("框架：鼠标捕获 {}", 鼠标.捕获中() ? "开启" : "关闭");

        //相机状态写入渲染器
        const 相机状态& camera_state = 相机.状态获取();
        renderer.scene().camera_position_set(
            camera_state.position[0], camera_state.position[1], camera_state.position[2]);
        renderer.scene().camera_target_set(
            camera_state.target[0], camera_state.target[1], camera_state.target[2]);
        renderer.scene().camera_fov_set(camera_state.fov);

        //区块网格：按区块原点平移绘制
        const float unit_scale[3] = { 1.0f, 1.0f, 1.0f };
        for (const auto& entry : 世界网格.网格表获取())
        {
            //跳过无几何体的区块
            if (entry.second.first == 0)
                continue;

            float chunk_transform[16] = {};
            const float chunk_position[3] = {
                static_cast<float>(entry.first.x * 区块边长),
                static_cast<float>(entry.first.y * 区块边长),
                static_cast<float>(entry.first.z * 区块边长) };
            transform_build(chunk_transform, chunk_position, 0.0f, unit_scale);
            //按区块原点群系着色，区分沙漠/雪原/森林/平原
            const 群系类型 biome = 群系获取(存档.种子,
                entry.first.x * 区块边长, entry.first.z * 区块边长);
            float chunk_color[4] = {};
            群系颜色获取(biome, chunk_color);
            renderer.resource().mesh_draw(entry.second.first, chunk_transform, chunk_color);
        }

        //世界掉落物：小型旋转立方体
        if (cube_mesh != 0)
        {
            for (std::int32_t index = 0; index < 掉落物容量; ++index)
            {
                const 掉落实体 drop = 掉落物.快照获取(index);
                //跳过空槽
                if (!drop.活动)
                    continue;
                float drop_transform[16] = {};
                const float drop_scale[3] = { 0.25f, 0.25f, 0.25f };
                transform_build(drop_transform, drop.position,
                    simulated_seconds * 2.0f + static_cast<float>(index), drop_scale);
                renderer.resource().mesh_draw(cube_mesh, drop_transform, 掉落物颜色);
            }
        }

        //玩家角色占位：仅第三人称可见（身体 + 头），第一人称不绘制自身
        if (玩家 != nullptr && 相机.模式获取() == 相机模式::第三人称 && cube_mesh != 0)
        {
            const 玩家状态& player_state = 玩家->状态获取();
            //身体
            float body_transform[16] = {};
            const float body_position[3] = { player_state.position[0],
                player_state.position[1] + 0.9f, player_state.position[2] };
            const float body_scale[3] = { 0.6f, 1.8f, 0.6f };
            transform_build(body_transform, body_position, player_state.yaw, body_scale);
            renderer.resource().mesh_draw(cube_mesh, body_transform, 玩家身体颜色);
            //头部
            float head_transform[16] = {};
            const float head_position[3] = { player_state.position[0],
                player_state.position[1] + 2.1f, player_state.position[2] };
            const float head_scale[3] = { 0.42f, 0.42f, 0.42f };
            transform_build(head_transform, head_position, player_state.yaw, head_scale);
            renderer.resource().mesh_draw(cube_mesh, head_transform, 玩家头部颜色);
        }
    }

    void 游戏应用::世界光照明应用(void)
    {
        //世界钟推导的光照参数
        const 光照参数 light = 世界钟.光照获取();
        //写入场景光照与清屏色
        renderer.scene().light_set(light.方向, light.颜色, light.强度, light.环境光);
        renderer.scene().clear_color_set(light.清屏色);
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
