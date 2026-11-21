#pragma once

#include <cstdint>
#include <memory>
#include <unordered_map>

#include "区块坐标.h"
#include "区块数据.h"

namespace Sliver_Era
{
    // 默认区块容量
    inline constexpr std::int32_t 区块容量默认 = 512;

    /*
    区块管理器
    区块坐标 → 区块数据：按需创建、越界卸载；不依赖渲染与文件 IO。
    区块表遍历顺序不保证稳定，对外只提供只读访问。
    */
    class 区块管理器
    {
    public:
        explicit 区块管理器(std::int32_t capacity = 区块容量默认);
        区块管理器(const 区块管理器&) = delete;
        区块管理器& operator=(const 区块管理器&) = delete;

        // 容量上限
        std::int32_t 容量获取(void) const;
        // 当前区块数量
        std::int32_t 区块数量(void) const;

        // 查询区块（未加载返回空）
        区块数据* 区块获取(std::int32_t x, std::int32_t y, std::int32_t z);
        const 区块数据* 区块获取(std::int32_t x, std::int32_t y, std::int32_t z) const;
        // 确保区块存在（按需创建；达到容量或分配失败返回空）
        区块数据* 区块确保(std::int32_t x, std::int32_t y, std::int32_t z);
        // 卸载区块（不存在返回假）
        bool 区块卸载(std::int32_t x, std::int32_t y, std::int32_t z);

        // 水平方形半径更新：加载中心 Y 层半径内区块，卸载其余区块
        bool 半径更新(const 区块坐标& centre, std::int32_t radius);
        // 清空全部区块
        void 清空(void);

        // 只读区块表
        const std::unordered_map<区块坐标, std::unique_ptr<区块数据>, 区块坐标哈希>& 区块表获取(void) const;

    private:
        // 区块坐标 → 区块数据
        std::unordered_map<区块坐标, std::unique_ptr<区块数据>, 区块坐标哈希> 区块表;
        // 容量上限
        std::int32_t 容量上限 = 区块容量默认;
    };

    /*
    区块管理器自检
    校验空表、确保/获取一致、卸载、半径更新、容量上限与坐标哈希。
    */
    bool 区块管理器自检运行(void);
}
