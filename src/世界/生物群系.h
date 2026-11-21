#pragma once

#include <cstdint>

#include "体素类型.h"

namespace Sliver_Era
{
    /*
    群系类型
    首版四类；后续扩群系只能追加。
    */
    enum class 群系类型
    {
        平原,
        沙漠,
        雪原,
        森林
    };

    /*
    群系采样
    温度与湿度均为 0..1。
    */
    struct 群系采样
    {
        //温度
        float 温度 = 0.5f;
        //湿度
        float 湿度 = 0.5f;
    };

    // 群系采样（同种子同坐标稳定）
    群系采样 生物群系采样(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z);
    // 按温湿度阈值判定群系
    群系类型 群系判定(const 群系采样& sample);
    // 采样并判定
    群系类型 群系获取(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z);
    // 群系名称
    const char* 群系名称(群系类型 type);
    // 群系地表方块（占位）
    方块类型 群系地表方块(群系类型 type);

    /*
    生物群系自检
    校验采样范围、确定性、四类出现与阈值分类。
    */
    bool 生物群系自检运行(void);
}
