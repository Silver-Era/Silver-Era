#pragma once

#include <cstdint>

namespace Sliver_Era
{
    /*
    地形命中
    射线与高度场地表的交点。
    */
    struct 地形命中
    {
        //是否命中
        bool 命中 = false;
        //沿射线方向的距离
        float 距离 = 0.0f;
        //交点世界坐标
        float 位置[3] = { 0.0f, 0.0f, 0.0f };
        //所在列
        std::int32_t 列X = 0;
        std::int32_t 列Z = 0;
    };

    /*
    地形射线命中
    沿方向以固定步长推进并与列顶面求交，命中后用二分细化交点。
    direction 无需预先归一化。
    */
    bool 地形射线命中(const float origin[3], const float direction[3], float max_distance,
        std::uint64_t seed, 地形命中& out);

    /*
    地形射线自检
    校验向下命中、水平不命中与距离上界。
    */
    bool 地形射线自检运行(void);
}
