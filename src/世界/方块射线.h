#pragma once

#include <cstdint>

#include "区块网格生成.h"

namespace Sliver_Era
{
    /*
    射线命中
    命中方块的世界坐标、进入面法向与沿射线的距离。
    */
    struct 射线命中
    {
        // 是否命中
        bool 命中 = false;
        // 命中方块世界坐标
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::int32_t z = 0;
        // 进入面法向（指向射线来源一侧）
        std::int32_t 法向[3] = { 0, 0, 0 };
        // 沿射线距离
        float 距离 = 0.0f;
    };

    /*
    体素射线检测
    DDA 步进，跳过非固体方块；起点所在方块优先检测。
    direction 不需预先归一化，内部会归一；零向量返回未命中。
    */
    射线命中 方块射线检测(const float origin[3], const float direction[3],
        float max_distance, const 方块查询& query);
}
