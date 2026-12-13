#include "Gameplay/资源/地形射线.h"

#include <cmath>

#include "Foundation/运行日志/运行日志.h"
#include "World/地形/地形网格.h"

namespace Sliver_Era
{
    namespace
    {
        //步进步长（方块）
        constexpr float 射线步长 = 0.1f;
        //二分细化次数
        constexpr int 细化次数 = 12;

        //列坐标
        std::int32_t 列坐标(float value)
        {
            return static_cast<std::int32_t>(std::floor(value));
        }

        //采样点是否已在地表以下
        bool 地表以下(std::uint64_t seed, const float point[3])
        {
            return point[1] <= 地形顶面高度(seed, 列坐标(point[0]), 列坐标(point[2]));
        }

        /*
        自检项检查
        条件不成立时记录失败项名称并返回假。
        */
        bool 检查(bool condition, const char* name)
        {
            //失败项单独留痕
            if (!condition)
                日志错误("地形射线自检：{} 失败", name);
            return condition;
        }
    }

    bool 地形射线命中(const float origin[3], const float direction[3], float max_distance,
        std::uint64_t seed, 地形命中& out)
    {
        out = 地形命中{};

        //方向归一（零方向直接失败）
        const float length = std::sqrt(direction[0] * direction[0]
            + direction[1] * direction[1] + direction[2] * direction[2]);
        if (!(length > 0.0f) || !(max_distance > 0.0f))
            return false;
        const float unit[3] = { direction[0] / length, direction[1] / length,
            direction[2] / length };

        //起点已在地表以下视为无命中（避免退化）
        float point[3] = { origin[0], origin[1], origin[2] };
        if (地表以下(seed, point))
            return false;

        //逐段步进
        float previous = 0.0f;
        for (float travelled = 射线步长; travelled <= max_distance; travelled += 射线步长)
        {
            point[0] = origin[0] + unit[0] * travelled;
            point[1] = origin[1] + unit[1] * travelled;
            point[2] = origin[2] + unit[2] * travelled;
            //未进入地表继续前进
            if (!地表以下(seed, point))
            {
                previous = travelled;
                continue;
            }

            //二分细化交点
            float low = previous;
            float high = travelled;
            for (int step = 0; step < 细化次数; ++step)
            {
                const float middle = (low + high) * 0.5f;
                point[0] = origin[0] + unit[0] * middle;
                point[1] = origin[1] + unit[1] * middle;
                point[2] = origin[2] + unit[2] * middle;
                if (地表以下(seed, point))
                    high = middle;
                else
                    low = middle;
            }

            //写入命中结果
            out.命中 = true;
            out.距离 = high;
            out.位置[0] = origin[0] + unit[0] * high;
            out.位置[1] = origin[1] + unit[1] * high;
            out.位置[2] = origin[2] + unit[2] * high;
            out.列X = 列坐标(out.位置[0]);
            out.列Z = 列坐标(out.位置[2]);
            return true;
        }

        return false;
    }

    bool 地形射线自检运行(void)
    {
        bool ok = true;
        const std::uint64_t seed = 20261212;

        //自高处垂直向下必然命中，距离约等于离地高度
        const float origin[3] = { 0.5f, 30.0f, 0.5f };
        const float down[3] = { 0.0f, -1.0f, 0.0f };
        地形命中 hit;
        ok = 检查(地形射线命中(origin, down, 100.0f, seed, hit), "垂直向下命中") && ok;
        if (hit.命中)
        {
            const float surface = 地形顶面高度(seed, 0, 0);
            ok = 检查(std::fabs(hit.位置[1] - surface) <= 0.05f, "交点落在地表") && ok;
            ok = 检查(std::fabs(hit.距离 - (30.0f - surface)) <= 0.05f, "命中距离正确") && ok;
        }

        //水平射线在地表之上不命中
        const float level[3] = { 0.5f, 40.0f, 0.5f };
        const float flat[3] = { 1.0f, 0.0f, 0.0f };
        ok = 检查(!地形射线命中(level, flat, 20.0f, seed, hit), "高空水平射线不命中") && ok;

        //距离上界：过短则不命中
        const float short_origin[3] = { 0.5f, 100.0f, 0.5f };
        ok = 检查(!地形射线命中(short_origin, down, 10.0f, seed, hit), "超出距离不命中") && ok;

        //零方向拒绝
        const float zero[3] = { 0.0f, 0.0f, 0.0f };
        ok = 检查(!地形射线命中(origin, zero, 100.0f, seed, hit), "零方向被拒绝") && ok;

        日志信息("地形射线自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
