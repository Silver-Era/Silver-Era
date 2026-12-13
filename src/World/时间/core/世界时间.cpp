#include "World/时间/世界时间.h"

#include <cmath>

namespace Sliver_Era
{
    namespace
    {
        //圆周率
        constexpr float 圆周率 = 3.14159265358979f;
        //太阳绕行方向水平分量
        constexpr float 太阳水平分量 = 0.35f;
        //白昼最低光照强度
        constexpr float 夜间强度 = 0.08f;
        //白昼光照强度增量
        constexpr float 白昼强度增量 = 0.80f;
        //夜间环境光
        constexpr float 夜间环境光 = 0.10f;
        //白昼环境光增量
        constexpr float 白昼环境光增量 = 0.12f;

        //数值钳制
        float 钳制(float value, float minimum, float maximum)
        {
            if (value < minimum)
                return minimum;
            if (value > maximum)
                return maximum;
            return value;
        }

        //平滑插值（0..1）
        float 平滑(float value)
        {
            const float t = 钳制(value, 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        }

        //线性混合
        float 混合(float from, float to, float t)
        {
            return from + (to - from) * t;
        }
    }

    void 世界时间::初始化(float day_seconds_in, float start_hour)
    {
        //先设周期再设时刻
        一天秒数设置(day_seconds_in);
        时刻设置(start_hour);
    }

    void 世界时间::推进(float dt)
    {
        //非正步长不推进
        if (!(dt > 0.0f))
            return;

        //按周期换算为小时并回绕
        hour += dt * (24.0f / day_seconds);
        hour = std::fmod(hour, 24.0f);
        if (hour < 0.0f)
            hour += 24.0f;
    }

    float 世界时间::时刻获取(void) const
    {
        return hour;
    }

    void 世界时间::时刻设置(float hour_in)
    {
        //非法值保持原时刻
        if (!std::isfinite(hour_in))
            return;

        hour = std::fmod(hour_in, 24.0f);
        if (hour < 0.0f)
            hour += 24.0f;
    }

    void 世界时间::一天秒数设置(float seconds)
    {
        //下限 1 s，避免除零与过快推进
        day_seconds = seconds >= 1.0f ? seconds : 1.0f;
    }

    float 世界时间::一天秒数获取(void) const
    {
        return day_seconds;
    }

    void 世界时间::天气设置(天气类型 weather_in)
    {
        weather = weather_in;
    }

    天气类型 世界时间::天气获取(void) const
    {
        return weather;
    }

    const char* 世界时间::天气名称获取(void) const
    {
        switch (weather)
        {
        case 天气类型::晴:
            return "晴";
        case 天气类型::阴:
            return "阴";
        case 天气类型::雨:
            return "雨";
        }
        return "未知";
    }

    光照参数 世界时间::光照获取(void) const
    {
        光照参数 light{};

        //太阳角：6 时为 0，12 时为 π/2，18 时为 π
        const float 太阳角 = (hour - 6.0f) / 12.0f * 圆周率;
        //太阳高度（-1..1），负值表示夜间
        const float 太阳高度 = std::sin(太阳角);
        //白昼权重（平滑后 0..1）
        const float 白昼 = 平滑(太阳高度);

        //方向光：水平分量随太阳旋转，垂直分量常向下（夜间视为月光）
        const float direction_x = std::cos(太阳角) * 太阳水平分量;
        const float direction_y = -1.0f;
        const float direction_z = std::sin(太阳角) * 太阳水平分量;
        const float length = std::sqrt(direction_x * direction_x
            + direction_y * direction_y + direction_z * direction_z);
        light.方向[0] = direction_x / length;
        light.方向[1] = direction_y / length;
        light.方向[2] = direction_z / length;

        //方向光颜色：夜间偏冷，白昼偏暖
        light.颜色[0] = 混合(0.45f, 1.00f, 白昼);
        light.颜色[1] = 混合(0.52f, 0.97f, 白昼);
        light.颜色[2] = 混合(0.80f, 0.90f, 白昼);

        //天空色：夜间深蓝，白昼天蓝
        float sky_r = 混合(0.03f, 0.53f, 白昼);
        float sky_g = 混合(0.05f, 0.72f, 白昼);
        float sky_b = 混合(0.12f, 0.92f, 白昼);

        //天气：阴天压暗去饱和，雨天进一步压暗
        float 强度系数 = 1.0f;
        float 环境增量 = 0.0f;
        float 颜色系数 = 1.0f;
        float 天空系数 = 1.0f;
        switch (weather)
        {
        case 天气类型::晴:
            break;
        case 天气类型::阴:
            强度系数 = 0.72f;
            环境增量 = 0.04f;
            颜色系数 = 0.85f;
            天空系数 = 0.78f;
            break;
        case 天气类型::雨:
            强度系数 = 0.48f;
            环境增量 = 0.02f;
            颜色系数 = 0.70f;
            天空系数 = 0.62f;
            break;
        }

        //方向光强度与环境光
        light.强度 = (夜间强度 + 白昼强度增量 * 白昼) * 强度系数;
        light.环境光 = 钳制(夜间环境光 + 白昼环境光增量 * 白昼
            + 环境增量, 0.0f, 1.0f);

        //天气压暗方向光颜色
        light.颜色[0] *= 颜色系数;
        light.颜色[1] *= 颜色系数;
        light.颜色[2] *= 颜色系数;

        //天气压暗天空色
        light.清屏色[0] = 钳制(sky_r * 天空系数, 0.0f, 1.0f);
        light.清屏色[1] = 钳制(sky_g * 天空系数, 0.0f, 1.0f);
        light.清屏色[2] = 钳制(sky_b * 天空系数, 0.0f, 1.0f);
        light.清屏色[3] = 1.0f;

        return light;
    }
}
