#include "World/时间/世界时间.h"

#include <cmath>
#include <string>

#include "Foundation/运行日志/运行日志.h"

namespace Sliver_Era
{
    namespace
    {
        /*
        自检项检查
        条件不成立时记录失败项名称并返回假。
        */
        bool 检查(bool condition, const char* name)
        {
            // 失败项单独留痕
            if (!condition)
                日志错误("世界时间自检：{} 失败", name);
            return condition;
        }

        // 浮点近似比较
        bool 近似(float value, float expected)
        {
            return std::fabs(value - expected) < 0.01f;
        }
    }

    bool 世界时间自检运行(void)
    {
        bool ok = true;

        // 推进换算：240 s 一天，推进 60 s 应走 6 小时
        世界时间 clock;
        clock.初始化(240.0f, 8.0f);
        clock.推进(60.0f);
        ok = 检查(近似(clock.时刻获取(), 14.0f), "推进换算") && ok;

        // 24 小时回绕：23.5 时推进 30 s（3 小时）应回到 2.5 时
        clock.时刻设置(23.5f);
        clock.推进(30.0f);
        ok = 检查(近似(clock.时刻获取(), 2.5f), "时刻回绕") && ok;

        // 时刻设置越界回绕
        clock.时刻设置(25.0f);
        ok = 检查(近似(clock.时刻获取(), 1.0f), "正越界回绕") && ok;
        clock.时刻设置(-1.0f);
        ok = 检查(近似(clock.时刻获取(), 23.0f), "负越界回绕") && ok;

        // 一天秒数下限
        clock.一天秒数设置(0.0f);
        ok = 检查(clock.一天秒数获取() >= 1.0f, "周期下限") && ok;

        // 正午与午夜光照
        clock.初始化(1200.0f, 12.0f);
        const 光照参数 noon = clock.光照获取();
        clock.时刻设置(0.0f);
        const 光照参数 midnight = clock.光照获取();
        ok = 检查(noon.强度 > midnight.强度 + 0.2f, "正午强于午夜") && ok;
        ok = 检查(noon.环境光 > midnight.环境光, "正午环境光更高") && ok;
        ok = 检查(noon.清屏色[2] > midnight.清屏色[2], "白昼天空更亮") && ok;

        // 天气：晴 > 阴 > 雨
        clock.时刻设置(12.0f);
        clock.天气设置(天气类型::晴);
        const 光照参数 sunny = clock.光照获取();
        clock.天气设置(天气类型::阴);
        const 光照参数 cloudy = clock.光照获取();
        clock.天气设置(天气类型::雨);
        const 光照参数 rainy = clock.光照获取();
        ok = 检查(sunny.强度 > cloudy.强度 && cloudy.强度 > rainy.强度, "天气压暗光照") && ok;
        ok = 检查(rainy.清屏色[1] < sunny.清屏色[1], "雨天天空更暗") && ok;
        ok = 检查(std::string(clock.天气名称获取()) == "雨", "天气名称") && ok;

        // 方向向量为单位长度
        const float length = std::sqrt(sunny.方向[0] * sunny.方向[0]
            + sunny.方向[1] * sunny.方向[1] + sunny.方向[2] * sunny.方向[2]);
        ok = 检查(近似(length, 1.0f), "光照方向归一") && ok;

        // 光照通道范围
        bool range_ok = true;
        for (int index = 0; index < 3; ++index)
        {
            if (sunny.颜色[index] < 0.0f || sunny.颜色[index] > 1.0f)
                range_ok = false;
            if (sunny.清屏色[index] < 0.0f || sunny.清屏色[index] > 1.0f)
                range_ok = false;
        }
        ok = 检查(range_ok, "颜色通道范围") && ok;

        日志信息("世界时间自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
