#pragma once

#include <cstddef>
#include <cstdint>

namespace Sliver_Era
{
    // 区块边长（列数；区块为 16×16 列的水平单位）
    inline constexpr std::int32_t 区块边长 = 16;

    /*
    区块坐标
    以 16 方块区块为单位的整数坐标；Y 轴向上。
    */
    struct 区块坐标
    {
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::int32_t z = 0;
    };

    // 坐标相等比较
    bool operator==(const 区块坐标& left, const 区块坐标& right);
    // 坐标不等比较
    bool operator!=(const 区块坐标& left, const 区块坐标& right);

    /*
    区块坐标哈希
    用于无序容器键；三轴依次混合，避免相邻坐标聚集。
    */
    struct 区块坐标哈希
    {
        std::size_t operator()(const 区块坐标& key) const;
    };
}
