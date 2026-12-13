#pragma once

#include <cstdint>
#include <unordered_set>
#include <vector>

#include "World/区块/区块坐标.h"

namespace Sliver_Era
{
    // 单次更新默认预算（创建/卸载合计）
    inline constexpr std::int32_t 地形流式预算默认 = 2;

    /*
    地形流式加载
    按中心与视距维护水平单层方形区块集合；每次更新最多处理预算个区块。
    只维护「已加载区块坐标」，不含任何地形数据（地形由种子重建）。
    */
    class 地形流式加载
    {
    public:
        // 初始化视距（0..8）
        void 初始化(std::int32_t view_distance);
        // 当前视距
        std::int32_t 视距获取(void) const;

        // 更新一次；created/removed 输出本次创建与卸载的区块坐标
        std::int32_t 更新(const 区块坐标& centre, std::int32_t budget,
            std::vector<区块坐标>& created, std::vector<区块坐标>& removed);
        // 是否已与目标范围一致
        bool 是否完成(const 区块坐标& centre) const;

        // 已加载判定
        bool 已加载(const 区块坐标& key) const;
        // 已加载集合
        const std::unordered_set<区块坐标, 区块坐标哈希>& 区块集获取(void) const;
        // 清空
        void 清空(void);

    private:
        // 目标范围（以中心为基准的水平方形）
        void 范围收集(const 区块坐标& centre, std::vector<区块坐标>& receiver) const;

        // 已加载区块集合
        std::unordered_set<区块坐标, 区块坐标哈希> 区块集;
        // 视距（区块半径）
        std::int32_t 视距 = 1;
    };

    /*
    地形流式加载自检
    校验单步预算、收敛数量、中心移动、半径 0 与卸载。
    */
    bool 地形流式自检运行(void);
}
