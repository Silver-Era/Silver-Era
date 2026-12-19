#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

#include <nlohmann/json.hpp>

namespace SilverEra
{
    /*
    应用配置
    窗口、渲染器与场景基线的启动参数；默认值 → JSON → 命令行。
    */
    struct 应用配置
    {
        //窗口客户区宽度（像素）
        std::uint32_t 窗口宽度 = 1600;
        //窗口客户区高度（像素）
        std::uint32_t 窗口高度 = 900;
        //窗口标题
        std::string 窗口标题 = "白银纪元";
        //垂直同步
        bool 垂直同步 = true;
        //校验层（仅 Debug 有效）
        bool 校验层 = false;
        //隐藏窗口（无头自检用）
        bool 隐藏窗口 = false;
        //多重采样抗锯齿采样数（1 = 关闭）
        std::uint32_t 多重采样 = 4;
        //最大帧数（0 = 不限制；自检用）
        std::uint64_t 最大帧数 = 0;
        /*
        离屏抓图目标（BMP 路径；空 = 关闭）
        非空时强制隐藏窗口，渲染到指定帧后把整帧像素读回写成 BMP 并退出，
        全程不弹出、不抢焦点的桌面窗口，供渲染效果取证。
        */
        std::string 抓图路径;
        //离屏抓图帧序号（从 1 计；达到该帧时读回像素）
        std::uint64_t 抓图帧 = 60;
        /*
        抓图前置模型（仅 --capture 时有效）
        为真时把角色摆到相机正前方近距离取景，用于逐像素核对贴图与材质；
        为假时相机落在玩家正面斜上方，取到与实机一致的光照。
        */
        bool 抓图前置模型 = false;
        //帧率上限（0 = 不限制；垂直同步开启时忽略）
        std::uint32_t 帧率上限 = 0;
        //逻辑帧率（固定更新频率，Hz）
        std::uint64_t 逻辑帧率 = 60;
        //单帧最大追赶步数（防止死亡螺旋）
        std::uint64_t 最大追赶步数 = 5;
        //固定更新次数（0 = 不限制；自检用）
        std::uint64_t 固定更新次数 = 0;
        //状态机自检（暂停/恢复/退出脚本）
        bool 状态自检 = false;
        //模块调度自检（注册/初始化/更新/关闭顺序）
        bool 模块自检 = false;
        //配置加载自检
        bool 配置自检 = false;
        //资产路径自检
        bool 路径自检 = false;
        //资源缓存自检
        bool 资源自检 = false;
        //日志级别（debug / info / warn / error）
        std::string 日志级别 = "info";
        //日志自检
        bool 日志自检 = false;
        //地形网格自检
        bool 地形网格自检 = false;
        //地形流式加载自检
        bool 流式自检 = false;
        //实体与组件自检
        bool 实体自检 = false;
        //玩家实体自检
        bool 玩家自检 = false;
        //玩家碰撞自检
        bool 碰撞自检 = false;
        //输入系统自检
        bool 输入自检 = false;
        //相机自检
        bool 相机自检 = false;
        //资源交互自检
        bool 交互自检 = false;
        //资源交互独立自检
        bool 资源交互自检 = false;
        //地形射线自检
        bool 地形射线自检 = false;
        //输入映射配置自检
        bool 绑定自检 = false;
        //界面自检
        bool 界面自检 = false;
        //调试面板自检
        bool 调试自检 = false;
        //设置自检
        bool 设置自检 = false;
        //提示界面自检
        bool 提示自检 = false;
        //存档数据自检
        bool 存档自检 = false;
        //存档文件自检
        bool 存档文件自检 = false;
        //全量纯数据自检
        bool 全量自检 = false;
        //世界时间自检
        bool 时间自检 = false;
        //世界性能自检
        bool 性能自检 = false;
        //物品栏自检
        bool 物品栏自检 = false;
        //资源点自检
        bool 掉落自检 = false;
        //快捷栏自检
        bool 快捷栏自检 = false;
        //掉落物自检
        bool 掉落物自检 = false;
        //合成配方自检
        bool 合成自检 = false;
        //合成界面自检
        bool 合成界面自检 = false;
        //采集规则自检
        bool 采集自检 = false;
        //玩法闭环自检
        bool 闭环自检 = false;
        //生物群系自检
        bool 群系自检 = false;
        //洞穴自检
        bool 洞穴自检 = false;
        //水体自检
        bool 水体自检 = false;

        //相机位置（世界坐标）
        float 相机位置[3] = { 0.0f, 6.0f, 14.0f };
        //相机注视点（世界坐标）
        float 相机注视[3] = { 0.0f, 1.5f, 0.0f };
        //相机垂直视场角（弧度）
        float 相机视场角 = 60.0f * 0.017453292f;
        //相机近平面
        float 相机近平面 = 0.1f;
        //相机远平面
        float 相机远平面 = 2000.0f;

        //清屏色（RGBA）
        float 清屏色[4] = { 0.53f, 0.72f, 0.92f, 1.0f };
        //方向光方向
        float 光照方向[3] = { -0.42f, -1.0f, -0.35f };
        //方向光颜色
        float 光照颜色[3] = { 1.0f, 0.97f, 0.90f };
        //方向光强度
        float 光照强度 = 0.85f;
        //环境光强度
        float 环境光 = 0.18f;
        //世界起始时刻（小时，0..24）
        float 起始时刻 = 8.0f;
    };

    /*
    配置加载
    经引擎配置加载器投递读取并覆盖配置；文件缺失或投递失败时保留默认值并返回假。
    非法字段回落默认值或钳制到合法区间，并记录警告。
    */
    bool 配置加载(应用配置& config, const std::filesystem::path& path);

    /*
    配置应用
    把已解析的配置根对象写入配置；缺失字段保留原值，非法字段回落默认值并记录警告。
    根节点不是对象时返回假。
    */
    bool 配置应用(应用配置& config, const nlohmann::json& root, const std::string& 来源);

    /*
    配置路径预扫描
    在正式解析前取出 --config 指定的路径；未指定时保持 path 不变。
    */
    void 配置路径解析(int argc, char** argv, std::filesystem::path& path);

    /*
    配置自检
    校验默认配置、缺失文件与非法值配置的加载与归一结果。
    */
    bool 配置自检运行(const std::filesystem::path& default_path);

    /*
    配置解析
    解析命令行覆盖项并写回配置；未知参数忽略。
    支持：--width N、--height N、--frames N、--updates N、--fps N、--msaa N、
          --title TEXT、--vsync on|off、--config PATH、--hidden、--self-test、
          --state-test、--module-test、--config-test、--path-test、--resource-test、
          --log-level LEVEL、--log-test、--voxel-test、--chunk-test、--meshgen-test、--entity-test、
          --player-test、--input-test、--camera-test、--interact-test、--binding-test、--ui-test、
          --debug-test、--settings-test、--overlay-test、--save-test、--savefile-test、--suite-test、
          --stream-test、--terrain-test、--time HOUR、--time-test、--perf-test、--inventory-test、
          --drop-test、--hotbar-test、--dropitem-test、--craft-test、--craftui-test、--mine-test、
          --loop-test、--biome-test、--cave-test、--water-test
    */
    bool 配置解析(应用配置& config, int argc, char** argv);
}
