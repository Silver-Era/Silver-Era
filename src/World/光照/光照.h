#pragma once

#include <cstdint>
#include <filesystem>

#include "Engine/EngineRenderer/src/render/Renderer/渲染器.h"
#include "World/时间/世界时间.h"

namespace SilverEra
{
    /*
    点光源输入
    由应用层提供发光物体的世界位置（玩家火把、掉落物等），颜色/半径/强度等由光照配置统一决定，
    光照系统本身不依赖玩法层类型。
    */
    struct 点光源输入
    {
        //世界位置
        float 位置[3] = { 0.0f, 0.0f, 0.0f };
    };

    /*
    光照配置
    驱动方向光的昼夜色温/强度曲线、天空色、雾、点光源与方向光阴影；
    全部字段可由 assets/config/光照.json 覆盖，缺省取内置默认值。
    */
    struct 光照配置
    {
        //方向光四段颜色（夜 / 日出 / 正午 / 黄昏）
        float 夜间光色[3] = { 0.56f, 0.66f, 0.96f };
        float 日出色[3] = { 1.00f, 0.72f, 0.50f };
        float 正午色[3] = { 1.00f, 0.98f, 0.94f };
        float 黄昏色[3] = { 1.00f, 0.62f, 0.40f };
        //夜间 / 白天方向光强度（二次元高调：方向光与环境光共同塑造通透亮部）
        float 夜间强度 = 0.12f;
        float 白天强度 = 0.34f;
        //夜间 / 白天环境光
        float 夜间环境光 = 0.18f;
        float 白天环境光 = 0.26f;
        //半球环境光（地面色与强度）
        float 半球地面色[3] = { 0.55f, 0.58f, 0.66f };
        float 半球强度 = 0.26f;

        //天空/清屏色四段
        float 夜空色[3] = { 0.03f, 0.05f, 0.14f };
        float 日出天色[3] = { 1.00f, 0.70f, 0.52f };
        float 白天天色[3] = { 0.30f, 0.60f, 1.00f };
        float 黄昏天色[3] = { 1.00f, 0.56f, 0.36f };

        /*
        雾（线性距离雾 + 高度衰减）
        默认关闭：本版引擎场景着色器在雾启用时会用 mix(lit, 雾色, 雾因子) 覆盖结果并丢弃自发光项，
        天空穹顶依赖自发光承载贴图，开启雾会使天空整片发暗；关闭雾后天空与自发光表现正常。
        */
        bool 雾启用 = false;
        float 雾色[3] = { 0.68f, 0.84f, 1.00f };
        float 雾密度 = 0.0012f;
        float 雾起始 = 24.0f;
        float 雾结束 = 300.0f;
        float 雾高度衰减 = 0.012f;

        //玩家光源（夜间照亮周围）
        bool 玩家光启用 = true;
        float 玩家光色[3] = { 1.00f, 0.86f, 0.62f };
        float 玩家光半径 = 14.0f;
        float 玩家光强度 = 1.40f;
        float 玩家光环境光 = 0.06f;
        float 玩家光高度偏移 = 0.8f;

        //掉落物发光（点光源，受数量上限约束）
        bool 掉落物光启用 = true;
        float 掉落物光色[3] = { 1.00f, 0.78f, 0.35f };
        float 掉落物光半径 = 7.0f;
        float 掉落物光强度 = 0.70f;
        float 掉落物光环境光 = 0.0f;
        float 掉落物光高度偏移 = 0.3f;
        std::int32_t 掉落物光上限 = 4;

        //方向光阴影
        bool 阴影启用 = true;
        std::uint32_t 阴影分辨率 = 2048;
        std::uint32_t 阴影级联数 = 2;
        float 阴影级联远缩放 = 2.0f;
        float 阴影级联分界 = 40.0f;
        float 阴影软度 = 0.72f;
        float 阴影强度 = 0.50f;
        float 阴影偏置 = 0.0035f;
        float 阴影半范围 = 60.0f;
        float 阴影近平面 = 0.1f;
        float 阴影远平面 = 200.0f;
    };

    // 加载配置（缺失文件或非法项保留默认值；失败时仍保留默认配置）
    bool 光照配置加载(const std::filesystem::path& path, 光照配置& out);

    // 天气对光照的压暗系数（晴 1.0 / 阴 0.8 / 雨 0.6）
    float 天气亮度系数(天气类型 weather);

    // 太阳高度（0..1；6 时与 18 时为 0，12 时为 1）
    float 太阳高度采样(float hour);

    /*
    光照采样
    按时刻对四段颜色/强度/环境光/天空色做线性插值，供运行与自检共用。
    */
    void 光照采样(const 光照配置& config, float hour, float color_out[3],
        float* intensity_out, float* ambient_out, float sky_out[3]);

    /*
    光照系统
    把世界时间、天气、玩家位置与点光源输入换算为渲染器场景光照（方向光/环境光/天空色/雾/点光源）。
    */
    class 光照系统
    {
    public:
        // 配置设置（热重载后调用）
        void 配置设置(const 光照配置& config_in);
        // 配置读取
        const 光照配置& 配置获取(void) const;
        // 亮度倍率（0.2..3.0；用户设置页驱动，1 为原始亮度）
        void 亮度倍率设置(float brightness);
        // 当前亮度倍率
        float 亮度倍率获取(void) const;
        // 静态参数应用（阴影与雾参数；初始化与配置变更后调用一次）
        void 静态设置应用(SilverEngine::Renderer& renderer);
        /*
        逐帧应用（方向光、环境光、天空色、雾与点光源）
        fill_direction：二次元补光的光行进方向（相机前向，头灯式补光）；为空时用内置固定方向。
        */
        void 应用(SilverEngine::Renderer& renderer, const 世界时间& clock,
            const float player_position[3], const 点光源输入* lights, std::uint32_t count,
            const float fill_direction[3] = nullptr);

        //最近一次方向光强度（自检/调试用）
        float 最近强度获取(void) const;
        //最近一次环境光强度
        float 最近环境光获取(void) const;
        //最近一次登记的点光源数量
        std::uint32_t 最近点光源数量获取(void) const;

    private:
        //当前配置
        光照配置 config{};
        //亮度倍率（用户设置）
        float 亮度倍率 = 1.0f;
        //最近一次应用的方向光强度
        float 最近强度 = 0.0f;
        //最近一次应用的环境光强度
        float 最近环境光 = 0.0f;
        //最近一次登记的点光源数量
        std::uint32_t 最近点光源数量 = 0;
    };

    /*
    光照自检
    校验默认配置的昼夜曲线单调性、天气压暗、非法配置回落与点光源上限。
    */
    bool 光照自检运行(void);
}
