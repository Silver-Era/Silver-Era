#pragma once

#include <cstdint>

#include "区块数据.h"

namespace Sliver_Era
{
    // 空洞阈值（归一化，越小洞穴越少）
    inline constexpr float 洞穴阈值 = 0.16f;

    // 三维洞穴点判定（同种子同坐标稳定）
    bool 洞穴点判定(std::uint64_t seed, std::int32_t x, std::int32_t y, std::int32_t z);
    /*
    区块洞穴雕刻
    只雕刻地表以下三层以下的实心石，保留地表与两层地下。
    */
    void 区块洞穴雕刻(区块数据& chunk, std::uint64_t seed);

    /*
    洞穴自检
    校验确定性、地表保持、存在空腔与雕刻范围。
    */
    bool 洞穴自检运行(void);
}
