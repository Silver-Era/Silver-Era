#pragma once

#include <cstdint>

#include "World/地形/地形类型.h"

namespace SilverEra
{
    // 地形高度范围（含；实际起伏由玩法参数「世界」组的地貌参数决定）
    inline constexpr std::int32_t 地形高度最小 = -8;
    inline constexpr std::int32_t 地形高度最大 = 160;

    /*
    地形列
    高度为浮点合成值（未取整）；类型由高度与地貌掩膜共同判定。
    */
    struct 地形列
    {
        //合成高度（浮点，未取整）
        float 高度 = 0.0f;
        //地形类型
        地形类型 类型 = 地形类型::平原;
        //河流强度（0..1）
        float 河流 = 0.0f;
        //大陆度（0 深海 .. 1 内陆）
        float 大陆度 = 0.0f;
        //温度（0 严寒 .. 1 炎热，已计入海拔降温）
        float 温度 = 0.5f;
        //湿度（0 干燥 .. 1 湿润，已计入近水增湿）
        float 湿度 = 0.5f;
    };

    // 世界坐标列的地形高度（最高实心层索引；地表顶面为 高度 + 1）
    std::int32_t 地形高度生成(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z);

    // 世界坐标列的地形列（高度 / 类型 / 河流强度 / 大陆度）
    地形列 地形列生成(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z);
}
