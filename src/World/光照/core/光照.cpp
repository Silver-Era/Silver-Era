#include "World/光照/光照.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>

#include "Foundation/配置加载/配置加载.h"
#include "Foundation/资产路径/资产路径.h"
#include "Foundation/游戏设置/游戏设置.h"
#include "Foundation/运行日志/运行日志.h"

namespace SilverEra
{
    namespace
    {
        //圆周率（避免依赖 M_PI）
        constexpr float 圆周率 = 3.14159265358979f;
        //点光源上限（引擎点光/聚光登记容量）
        constexpr std::int32_t 点光源最大数量 = 8;

        //数值钳制
        float 钳制(float value, float low, float high)
        {
            return value < low ? low : (value > high ? high : value);
        }

        //归一化插值系数（0..1）
        float 插值系数(float hour, float begin, float end)
        {
            if (!(end > begin))
                return 0.0f;
            return 钳制((hour - begin) / (end - begin), 0.0f, 1.0f);
        }

        //颜色线性插值
        void 颜色插值(const float from[3], const float to[3], float t, float out[3])
        {
            for (int index = 0; index < 3; ++index)
                out[index] = from[index] + (to[index] - from[index]) * t;
        }

        //分组数值读取（缺失或非数值时保持默认）
        void 数值应用(const nlohmann::json& root, const char* group, const char* field, float& receiver)
        {
            if (!root.contains(group) || !root[group].is_object())
                return;
            const nlohmann::json& section = root[group];
            if (!section.contains(field) || !section[field].is_number())
                return;
            receiver = static_cast<float>(section[field].get<double>());
        }

        //分组颜色读取（须为长度 >= 3 的数值数组）
        void 颜色应用(const nlohmann::json& root, const char* group, const char* field, float receiver[3])
        {
            if (!root.contains(group) || !root[group].is_object())
                return;
            const nlohmann::json& section = root[group];
            if (!section.contains(field) || !section[field].is_array()
                || section[field].size() < 3)
                return;
            for (int index = 0; index < 3; ++index)
            {
                if (!section[field][index].is_number())
                    return;
            }
            for (int index = 0; index < 3; ++index)
                receiver[index] = static_cast<float>(section[field][index].get<double>());
        }

        //分组布尔读取
        void 布尔应用(const nlohmann::json& root, const char* group, const char* field, bool& receiver)
        {
            if (!root.contains(group) || !root[group].is_object())
                return;
            const nlohmann::json& section = root[group];
            if (!section.contains(field) || !section[field].is_boolean())
                return;
            receiver = section[field].get<bool>();
        }

        //分组整数读取（负数忽略）
        void 整数应用(const nlohmann::json& root, const char* group, const char* field, std::int32_t& receiver)
        {
            if (!root.contains(group) || !root[group].is_object())
                return;
            const nlohmann::json& section = root[group];
            if (!section.contains(field) || !section[field].is_number_integer())
                return;
            const std::int64_t raw = section[field].get<std::int64_t>();
            if (raw < 0 || raw > 1000000)
                return;
            receiver = static_cast<std::int32_t>(raw);
        }

        //分组无符号读取（负数忽略）
        void 无符号应用(const nlohmann::json& root, const char* group, const char* field, std::uint32_t& receiver)
        {
            if (!root.contains(group) || !root[group].is_object())
                return;
            const nlohmann::json& section = root[group];
            if (!section.contains(field) || !section[field].is_number_integer())
                return;
            const std::int64_t raw = section[field].get<std::int64_t>();
            if (raw < 0 || raw > 1000000)
                return;
            receiver = static_cast<std::uint32_t>(raw);
        }

        //自检项检查
        bool 检查(bool condition, const char* name)
        {
            if (!condition)
                日志错误("光照自检：{} 失败", name);
            return condition;
        }
    }

    float 天气亮度系数(天气类型 weather)
    {
        //晴天最亮，阴天次之，雨天最暗
        switch (weather)
        {
        case 天气类型::晴:
            return 1.0f;
        case 天气类型::阴:
            return 0.80f;
        case 天气类型::雨:
            return 0.60f;
        }
        return 1.0f;
    }

    float 太阳高度采样(float hour)
    {
        //6 时升起、12 时最高、18 时落下
        const float 相位 = (hour - 6.0f) / 12.0f * 圆周率;
        return 钳制(std::sin(相位), 0.0f, 1.0f);
    }

    void 光照采样(const 光照配置& config, float hour, float color_out[3],
        float* intensity_out, float* ambient_out, float sky_out[3])
    {
        //时刻回绕到 0..24
        const float 时刻 = hour - std::floor(hour / 24.0f) * 24.0f;
        const float 高度 = 太阳高度采样(时刻);

        //强度与环境光按太阳高度在夜/昼之间插值
        if (intensity_out != nullptr)
            *intensity_out = config.夜间强度 + (config.白天强度 - config.夜间强度) * 高度;
        if (ambient_out != nullptr)
            *ambient_out = config.夜间环境光 + (config.白天环境光 - config.夜间环境光) * 高度;

        /*
        颜色与天空色：夜 → 日出 → 正午 →（11..16 保持白天高调蓝天）→ 黄昏 → 夜
        白天段保持纯白天色与近白正午光，避免午后过早泛黄、天空发灰。
        */
        if (时刻 < 5.0f || 时刻 >= 19.0f)
        {
            颜色插值(config.夜间光色, config.夜间光色, 0.0f, color_out);
            颜色插值(config.夜空色, config.夜空色, 0.0f, sky_out);
            return;
        }
        if (时刻 < 7.0f)
        {
            const float t = 插值系数(时刻, 5.0f, 7.0f);
            颜色插值(config.夜间光色, config.日出色, t, color_out);
            颜色插值(config.夜空色, config.日出天色, t, sky_out);
            return;
        }
        if (时刻 < 11.0f)
        {
            const float t = 插值系数(时刻, 7.0f, 11.0f);
            颜色插值(config.日出色, config.正午色, t, color_out);
            颜色插值(config.日出天色, config.白天天色, t, sky_out);
            return;
        }
        if (时刻 < 16.0f)
        {
            颜色插值(config.正午色, config.正午色, 0.0f, color_out);
            颜色插值(config.白天天色, config.白天天色, 0.0f, sky_out);
            return;
        }
        const float t = 插值系数(时刻, 16.0f, 19.0f);
        颜色插值(config.正午色, config.黄昏色, t, color_out);
        颜色插值(config.白天天色, config.黄昏天色, t, sky_out);
    }

    bool 光照配置加载(const std::filesystem::path& path, 光照配置& out)
    {
        //缺失或投递失败即保留调用方给的默认配置
        nlohmann::json root;
        if (!配置读取(path, root))
            return false;
        if (!root.is_object())
        {
            日志警告("光照：根节点不是对象（{}），使用默认值", 路径文本(path));
            return false;
        }

        const 光照配置 默认{};
        光照配置 loaded = out;

        //方向光与半球环境光
        颜色应用(root, "方向光", "夜间色", loaded.夜间光色);
        颜色应用(root, "方向光", "日出色", loaded.日出色);
        颜色应用(root, "方向光", "正午色", loaded.正午色);
        颜色应用(root, "方向光", "黄昏色", loaded.黄昏色);
        数值应用(root, "方向光", "夜间强度", loaded.夜间强度);
        数值应用(root, "方向光", "白天强度", loaded.白天强度);
        数值应用(root, "方向光", "夜间环境光", loaded.夜间环境光);
        数值应用(root, "方向光", "白天环境光", loaded.白天环境光);
        颜色应用(root, "方向光", "半球地面色", loaded.半球地面色);
        数值应用(root, "方向光", "半球强度", loaded.半球强度);

        //天空色
        颜色应用(root, "天空", "夜间色", loaded.夜空色);
        颜色应用(root, "天空", "日出色", loaded.日出天色);
        颜色应用(root, "天空", "白天色", loaded.白天天色);
        颜色应用(root, "天空", "黄昏色", loaded.黄昏天色);

        //雾
        布尔应用(root, "雾", "启用", loaded.雾启用);
        颜色应用(root, "雾", "颜色", loaded.雾色);
        数值应用(root, "雾", "密度", loaded.雾密度);
        数值应用(root, "雾", "起始", loaded.雾起始);
        数值应用(root, "雾", "结束", loaded.雾结束);
        数值应用(root, "雾", "高度衰减", loaded.雾高度衰减);

        //玩家光源
        if (root.contains("点光源") && root["点光源"].is_object())
        {
            const nlohmann::json 点光 = root["点光源"];
            布尔应用(点光, "玩家", "启用", loaded.玩家光启用);
            颜色应用(点光, "玩家", "颜色", loaded.玩家光色);
            数值应用(点光, "玩家", "半径", loaded.玩家光半径);
            数值应用(点光, "玩家", "强度", loaded.玩家光强度);
            数值应用(点光, "玩家", "环境光", loaded.玩家光环境光);
            数值应用(点光, "玩家", "高度偏移", loaded.玩家光高度偏移);
            布尔应用(点光, "掉落物", "启用", loaded.掉落物光启用);
            颜色应用(点光, "掉落物", "颜色", loaded.掉落物光色);
            数值应用(点光, "掉落物", "半径", loaded.掉落物光半径);
            数值应用(点光, "掉落物", "强度", loaded.掉落物光强度);
            数值应用(点光, "掉落物", "环境光", loaded.掉落物光环境光);
            数值应用(点光, "掉落物", "高度偏移", loaded.掉落物光高度偏移);
            整数应用(点光, "掉落物", "上限", loaded.掉落物光上限);
        }

        //方向光阴影
        布尔应用(root, "阴影", "启用", loaded.阴影启用);
        无符号应用(root, "阴影", "分辨率", loaded.阴影分辨率);
        无符号应用(root, "阴影", "级联数", loaded.阴影级联数);
        数值应用(root, "阴影", "级联远缩放", loaded.阴影级联远缩放);
        数值应用(root, "阴影", "级联分界", loaded.阴影级联分界);
        数值应用(root, "阴影", "软度", loaded.阴影软度);
        数值应用(root, "阴影", "强度", loaded.阴影强度);
        数值应用(root, "阴影", "偏置", loaded.阴影偏置);
        数值应用(root, "阴影", "半范围", loaded.阴影半范围);
        数值应用(root, "阴影", "近平面", loaded.阴影近平面);
        数值应用(root, "阴影", "远平面", loaded.阴影远平面);

        //逐项校验：非负强度类、正半径类越界一律回落默认
        if (!(loaded.夜间强度 >= 0.0f))
            loaded.夜间强度 = 默认.夜间强度;
        if (!(loaded.白天强度 >= 0.0f))
            loaded.白天强度 = 默认.白天强度;
        if (!(loaded.夜间环境光 >= 0.0f))
            loaded.夜间环境光 = 默认.夜间环境光;
        if (!(loaded.白天环境光 >= 0.0f))
            loaded.白天环境光 = 默认.白天环境光;
        if (!(loaded.半球强度 >= 0.0f))
            loaded.半球强度 = 默认.半球强度;
        if (!(loaded.雾密度 >= 0.0f))
            loaded.雾密度 = 默认.雾密度;
        if (!(loaded.雾结束 > loaded.雾起始))
        {
            loaded.雾起始 = 默认.雾起始;
            loaded.雾结束 = 默认.雾结束;
        }
        if (!(loaded.雾高度衰减 >= 0.0f))
            loaded.雾高度衰减 = 默认.雾高度衰减;
        if (!(loaded.玩家光半径 > 0.0f))
            loaded.玩家光半径 = 默认.玩家光半径;
        if (!(loaded.玩家光强度 >= 0.0f))
            loaded.玩家光强度 = 默认.玩家光强度;
        if (!(loaded.掉落物光半径 > 0.0f))
            loaded.掉落物光半径 = 默认.掉落物光半径;
        if (!(loaded.掉落物光强度 >= 0.0f))
            loaded.掉落物光强度 = 默认.掉落物光强度;
        loaded.掉落物光上限 = static_cast<std::int32_t>(
            std::max<std::int32_t>(0, std::min<std::int32_t>(点光源最大数量 - 1, loaded.掉落物光上限)));
        if (loaded.阴影分辨率 < 256 || loaded.阴影分辨率 > 8192)
            loaded.阴影分辨率 = 默认.阴影分辨率;
        loaded.阴影级联数 = std::max<std::uint32_t>(1, std::min<std::uint32_t>(4, loaded.阴影级联数));
        //引擎要求远区倍数大于 1（等于 1 视为非法并整次忽略级联配置）
        if (!(loaded.阴影级联远缩放 > 1.0f))
            loaded.阴影级联远缩放 = 默认.阴影级联远缩放;
        if (!(loaded.阴影级联分界 > 0.0f))
            loaded.阴影级联分界 = 默认.阴影级联分界;
        if (!(loaded.阴影软度 >= 0.0f))
            loaded.阴影软度 = 默认.阴影软度;
        if (!(loaded.阴影强度 >= 0.0f))
            loaded.阴影强度 = 默认.阴影强度;
        if (!(loaded.阴影偏置 >= 0.0f))
            loaded.阴影偏置 = 默认.阴影偏置;
        if (!(loaded.阴影半范围 > 0.0f))
            loaded.阴影半范围 = 默认.阴影半范围;
        if (!(loaded.阴影远平面 > loaded.阴影近平面))
            loaded.阴影远平面 = 默认.阴影远平面;

        out = loaded;
        日志信息("光照：配置已应用（雾 {}，阴影 {}）", loaded.雾启用 ? "开" : "关",
            loaded.阴影启用 ? "开" : "关");
        return true;
    }

    void 光照系统::配置设置(const 光照配置& config_in)
    {
        config = config_in;
    }

    const 光照配置& 光照系统::配置获取(void) const
    {
        return config;
    }

    void 光照系统::亮度倍率设置(float brightness)
    {
        //越界钳制，避免全黑或过曝
        亮度倍率 = 钳制(brightness, 0.2f, 3.0f);
    }

    float 光照系统::亮度倍率获取(void) const
    {
        return 亮度倍率;
    }

    void 光照系统::静态设置应用(SilverEngine::Renderer& renderer)
    {
        //阴影开关
        renderer.scene().shadow_enable_set(config.阴影启用);
        if (!config.阴影启用)
            return;

        //级联/软度/强度/偏置与覆盖范围（初始化与配置变更后各下发一次）
        renderer.scene().shadow_resolution_set(config.阴影分辨率);
        renderer.scene().shadow_cascade_set(config.阴影级联数, config.阴影级联远缩放, config.阴影级联分界);
        renderer.scene().shadow_softness_set(config.阴影软度);
        renderer.scene().shadow_strength_set(config.阴影强度);
        renderer.scene().shadow_bias_set(config.阴影偏置);
        renderer.scene().shadow_range_set(config.阴影半范围, config.阴影近平面, config.阴影远平面);
    }

    void 光照系统::应用(SilverEngine::Renderer& renderer, const 世界时间& clock,
        const float player_position[3], const 点光源输入* lights, std::uint32_t count,
        const float fill_direction[3])
    {
        const float 时刻 = clock.时刻获取();
        const float 亮度系数 = 天气亮度系数(clock.天气获取());
        const float 高度 = 太阳高度采样(时刻);

        //四段曲线采样
        float 光色[3] = { 1.0f, 1.0f, 1.0f };
        float 天空色[3] = { 0.53f, 0.72f, 0.92f };
        float 强度 = 1.0f;
        float 环境光 = 0.2f;
        光照采样(config, 时刻, 光色, &强度, &环境光, 天空色);

        //天气压暗方向光与环境光（环境光衰减更缓，避免全黑）
        强度 *= 亮度系数;
        环境光 *= 0.80f + 0.20f * 亮度系数;
        //用户亮度倍率（设置页）
        强度 *= 亮度倍率;
        环境光 *= 亮度倍率;

        //方向沿用世界钟的太阳方位，保持既有昼夜旋转
        const 光照参数 基础 = clock.光照获取();
        renderer.scene().lights_clear();
        renderer.scene().light_set(基础.方向, 光色, 强度, 环境光);
        //环境光颜色：冷蓝天光（二次元通透蓝紫阴影），按环境光强度缩放后下发
        {
            const float 天光色[3] = { 0.72f * 环境光, 0.84f * 环境光, 1.00f * 环境光 };
            renderer.scene().ambient_color_set(天光色);
        }
        /*
        二次元补光（fill）
        头灯式柔和补光：方向取相机前向（由调用方传入），始终照亮镜头可见面，
        抬亮背光侧暗部，配合 toon 色阶形成通透的明暗层次；未提供方向时回落内置固定方向。
        强度随太阳高度缩放，夜间减弱但不熄灭。
        */
        const float 默认补光方向[3] = { 0.18f, -0.42f, 0.89f };
        const float* 补光方向 = fill_direction != nullptr ? fill_direction : 默认补光方向;
        const float 补光色[3] = { 0.78f, 0.86f, 1.00f };
        renderer.scene().light_fill_set(补光方向, 补光色,
            0.14f * (0.20f + 0.80f * 高度) * 亮度倍率, 0.25f);

        //天空色充作清屏色（亮度倍率一起作用于天空）
        const float 天空压暗 = (0.45f + 0.55f * 亮度系数) * 亮度倍率;
        const float 清屏色[4] = { 钳制(天空色[0] * 天空压暗, 0.0f, 1.0f),
            钳制(天空色[1] * 天空压暗, 0.0f, 1.0f),
            钳制(天空色[2] * 天空压暗, 0.0f, 1.0f), 1.0f };
        renderer.scene().clear_color_set(清屏色);

        //半球环境光：白昼增强，夜间只保留地面反照
        renderer.scene().ambient_ground_set(config.半球地面色,
            config.半球强度 * (0.25f + 0.75f * 高度) * 亮度倍率);

        //距离雾：雨雪天加浓
        if (config.雾启用)
        {
            const float 雾密度 = config.雾密度 * (1.0f + (1.0f - 亮度系数) * 1.6f);
            const float 雾色[3] = { 钳制(config.雾色[0] * 亮度倍率, 0.0f, 1.0f),
                钳制(config.雾色[1] * 亮度倍率, 0.0f, 1.0f),
                钳制(config.雾色[2] * 亮度倍率, 0.0f, 1.0f) };
            renderer.scene().fog_set(雾色, 雾密度, config.雾起始, config.雾结束);
            renderer.scene().fog_height_set(config.雾高度衰减);
        }
        else
        {
            renderer.scene().fog_clear();
        }

        //点光源：夜间增益让火光在暗处更显著
        const float 夜间增益 = 0.30f + 0.70f * (1.0f - 高度);
        std::uint32_t 登记数量 = 0;
        if (config.玩家光启用 && player_position != nullptr)
        {
            const float 位置[3] = { player_position[0], player_position[1] + config.玩家光高度偏移,
                player_position[2] };
            const float 颜色[3] = { config.玩家光色[0] * 夜间增益, config.玩家光色[1] * 夜间增益,
                config.玩家光色[2] * 夜间增益 };
            //关闭点光高光，避免二次元风格下在雪地 / 地面出现大片镜面光斑
            if (renderer.scene().light_add_point(位置, 颜色, config.玩家光半径,
                config.玩家光强度 * 夜间增益, config.玩家光环境光, 1, 0.0f))
                ++登记数量;
        }
        if (config.掉落物光启用 && lights != nullptr && config.掉落物光上限 > 0)
        {
            const std::uint32_t 上限 = static_cast<std::uint32_t>(config.掉落物光上限);
            const float 颜色[3] = { config.掉落物光色[0] * 夜间增益, config.掉落物光色[1] * 夜间增益,
                config.掉落物光色[2] * 夜间增益 };
            for (std::uint32_t index = 0; index < count && 登记数量 < 上限; ++index)
            {
                const float 位置[3] = { lights[index].位置[0],
                    lights[index].位置[1] + config.掉落物光高度偏移, lights[index].位置[2] };
                if (renderer.scene().light_add_point(位置, 颜色, config.掉落物光半径,
                    config.掉落物光强度 * 夜间增益, config.掉落物光环境光, 1, 0.0f))
                    ++登记数量;
            }
        }

        最近强度 = 强度;
        最近环境光 = 环境光;
        最近点光源数量 = 登记数量;
    }

    float 光照系统::最近强度获取(void) const
    {
        return 最近强度;
    }

    float 光照系统::最近环境光获取(void) const
    {
        return 最近环境光;
    }

    std::uint32_t 光照系统::最近点光源数量获取(void) const
    {
        return 最近点光源数量;
    }

    bool 光照自检运行(void)
    {
        bool ok = true;
        const 光照配置 默认{};

        //昼夜曲线：正午强度与环境光高于午夜
        float 午夜色[3] = {};
        float 正午色[3] = {};
        float 午夜天[3] = {};
        float 正午天[3] = {};
        float 午夜强度 = 0.0f;
        float 正午强度 = 0.0f;
        float 午夜环境 = 0.0f;
        float 正午环境 = 0.0f;
        光照采样(默认, 0.0f, 午夜色, &午夜强度, &午夜环境, 午夜天);
        光照采样(默认, 12.0f, 正午色, &正午强度, &正午环境, 正午天);
        ok = 检查(正午强度 > 午夜强度, "正午方向光更强") && ok;
        ok = 检查(正午环境 > 午夜环境, "正午环境光更高") && ok;
        ok = 检查(太阳高度采样(12.0f) > 太阳高度采样(7.0f), "太阳高度正午最高") && ok;
        ok = 检查(太阳高度采样(0.0f) == 0.0f && 太阳高度采样(23.0f) == 0.0f, "夜间太阳高度为零") && ok;

        //日出与黄昏偏暖（红高于蓝），正午接近白色
        float 日出色[3] = {};
        float 黄昏色[3] = {};
        float 日出环境 = 0.0f;
        float 黄昏环境 = 0.0f;
        float 日出强度 = 0.0f;
        float 黄昏强度 = 0.0f;
        float 日出天[3] = {};
        float 黄昏天[3] = {};
        光照采样(默认, 6.0f, 日出色, &日出强度, &日出环境, 日出天);
        光照采样(默认, 18.0f, 黄昏色, &黄昏强度, &黄昏环境, 黄昏天);
        ok = 检查(日出色[0] > 日出色[2], "日出偏暖") && ok;
        ok = 检查(黄昏色[0] > 黄昏色[2], "黄昏偏暖") && ok;
        ok = 检查(正午色[0] >= 0.9f && 正午色[2] >= 0.8f, "正午接近白") && ok;
        ok = 检查(正午天[2] > 午夜天[2], "白天天空更蓝亮") && ok;

        //天气压暗：晴 > 阴 > 雨
        ok = 检查(天气亮度系数(天气类型::晴) > 天气亮度系数(天气类型::阴), "阴天更暗") && ok;
        ok = 检查(天气亮度系数(天气类型::阴) > 天气亮度系数(天气类型::雨), "雨天更暗") && ok;

        //缺失文件：保留调用方默认配置并返回假
        光照配置 缺失 = 默认;
        缺失.白天强度 = 1.0f;
        const std::filesystem::path 缺失路径 = 存档目录() / std::filesystem::path(u8"不存在光照.json");
        ok = 检查(!光照配置加载(缺失路径, 缺失), "缺失文件返回假") && ok;
        ok = 检查(缺失.白天强度 == 1.0f, "缺失文件保留原配置") && ok;

        //配置覆盖生效（临时文件写入后加载；须落在有父目录的位置，配置读取按目录登记可信根）
        const std::filesystem::path 临时路径 = 存档目录() / std::filesystem::path(u8"光照自检临时.json");
        //确保父目录存在（配置读取要求目录可登记）
        {
            std::error_code 目录错误;
            std::filesystem::create_directories(临时路径.parent_path(), 目录错误);
        }
        {
            std::FILE* file = std::fopen(临时路径.string().c_str(), "wb");
            ok = 检查(file != nullptr, "临时配置创建") && ok;
            if (file != nullptr)
            {
                const char* 内容 = R"({
                    "方向光": { "白天强度": 2.0, "夜间环境光": 0.05 },
                    "雾": { "启用": false },
                    "点光源": { "掉落物": { "上限": 99 } },
                    "阴影": { "分辨率": 4096, "级联数": 3 }
                })";
                std::fwrite(内容, 1, std::strlen(内容), file);
                std::fclose(file);
            }
            if (std::filesystem::exists(临时路径))
            {
                光照配置 覆盖 = 默认;
                const bool 已加载 = 光照配置加载(临时路径, 覆盖);
                ok = 检查(已加载, "配置覆盖加载成功") && ok;
                ok = 检查(覆盖.白天强度 == 2.0f, "白天强度覆盖生效") && ok;
                ok = 检查(覆盖.夜间环境光 == 0.05f, "夜间环境光覆盖生效") && ok;
                ok = 检查(!覆盖.雾启用, "雾开关覆盖生效") && ok;
                ok = 检查(覆盖.掉落物光上限 == 7, "点光上限夹到 7") && ok;
                ok = 检查(覆盖.阴影分辨率 == 4096, "阴影分辨率覆盖生效") && ok;
                ok = 检查(覆盖.阴影级联数 == 3, "阴影级联覆盖生效") && ok;
                std::error_code 删除错误;
                std::filesystem::remove(临时路径, 删除错误);
            }
        }

        //非法值回落默认
        const nlohmann::json 非法 = nlohmann::json::parse(R"({
            "方向光": { "白天强度": -1.0, "夜间环境光": -3.0 },
            "雾": { "密度": -0.5, "起始": 100.0, "结束": 10.0 },
            "点光源": { "玩家": { "半径": 0.0 } },
            "阴影": { "分辨率": 8 }
        })");
        const nlohmann::json 非法根 = 非法;
        //直接校验解析路径：写入临时文件后加载
        {
            std::FILE* file = std::fopen(临时路径.string().c_str(), "wb");
            if (file != nullptr)
            {
                const std::string 文本 = 非法根.dump();
                std::fwrite(文本.data(), 1, 文本.size(), file);
                std::fclose(file);
                光照配置 回落 = 默认;
                const bool 已加载 = 光照配置加载(临时路径, 回落);
                ok = 检查(已加载, "非法配置仍可加载") && ok;
                ok = 检查(回落.白天强度 == 默认.白天强度, "非法强度回落") && ok;
                ok = 检查(回落.夜间环境光 == 默认.夜间环境光, "非法环境光回落") && ok;
                ok = 检查(回落.雾密度 == 默认.雾密度, "非法雾密度回落") && ok;
                ok = 检查(回落.雾起始 == 默认.雾起始 && 回落.雾结束 == 默认.雾结束,
                    "雾区间逆序回落") && ok;
                ok = 检查(回落.玩家光半径 == 默认.玩家光半径, "非法点光半径回落") && ok;
                ok = 检查(回落.阴影分辨率 == 默认.阴影分辨率, "非法阴影分辨率回落") && ok;
                std::error_code 删除错误;
                std::filesystem::remove(临时路径, 删除错误);
            }
        }

        日志信息("光照自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
