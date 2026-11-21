#pragma once

#include <array>
#include <cstdint>

#include "体素类型.h"

namespace Sliver_Era
{
    // 区块单轴边长（方块数）
    inline constexpr std::int32_t 区块边长 = 16;
    // 区块方块总数
    inline constexpr std::int32_t 区块体积 = 区块边长 * 区块边长 * 区块边长;

    /*
    区块数据
    16³ 固定体素块；线性索引固定为 index = x + z * 16 + y * 256，写入存档后不得更改。
    只做纯数据与边界校验：不含渲染、文件 IO 与动态分配。
    */
    class 区块数据
    {
    public:
        区块数据(void) = default;
        // 指定区块坐标构造（内部全空气）
        区块数据(std::int32_t chunk_x, std::int32_t chunk_y, std::int32_t chunk_z);

        // 区块坐标设置
        void 坐标设置(std::int32_t chunk_x, std::int32_t chunk_y, std::int32_t chunk_z);
        // 区块 X 坐标
        std::int32_t 坐标X(void) const;
        // 区块 Y 坐标
        std::int32_t 坐标Y(void) const;
        // 区块 Z 坐标
        std::int32_t 坐标Z(void) const;

        // 方块获取（局部坐标越界返回空气）
        方块类型 方块获取(std::int32_t x, std::int32_t y, std::int32_t z) const;
        // 方块设置（局部坐标越界拒绝并返回假）
        bool 方块设置(std::int32_t x, std::int32_t y, std::int32_t z, 方块类型 type);

        // 整块填充
        void 填充(方块类型 type);
        // 是否全为空气
        bool 是否全空(void) const;
        // 非空气方块数量
        std::int32_t 非空气数量(void) const;

        // 局部坐标 → 线性索引（越界返回 -1）
        static std::int32_t 索引获取(std::int32_t x, std::int32_t y, std::int32_t z);
        // 线性索引 → 局部坐标（越界返回假）
        static bool 坐标获取(std::int32_t index, std::int32_t& x, std::int32_t& y, std::int32_t& z);

        // 原始方块数组（存档与网格生成只读访问）
        const std::array<方块类型, 区块体积>& 方块数组(void) const;

    private:
        // 区块坐标（以区块为单位）
        std::int32_t 区块坐标[3] = { 0, 0, 0 };
        // 方块存储（值初始化后全为空气）
        std::array<方块类型, 区块体积> 方块{};
    };

    /*
    体素模型自检
    校验默认全空、单点读写、越界安全、填充计数与索引互转。
    */
    bool 体素自检运行(void);
}
