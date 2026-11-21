#pragma once

#include <cstdint>

#include "区块数据.h"

namespace Sliver_Era
{
    // 海平面高度（含）
    inline constexpr std::int32_t 海平面 = 3;

    /*
    区块水体填充
    地形表面以上到海平面之间的空气改为水，不覆盖固体。
    */
    void 区块水体填充(区块数据& chunk, std::uint64_t seed);

    /*
    水体自检
    校验低地水域、海平面以上无水、水面不覆盖固体与确定性。
    */
    bool 水体自检运行(void);
}
