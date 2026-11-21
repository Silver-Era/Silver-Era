#pragma once

#include <cstdint>
#include <vector>

#include "区块坐标.h"
#include "区块管理器.h"

namespace Sliver_Era
{
    // 单次更新默认预算（创建/卸载合计）
    inline constexpr std::int32_t 区块流式预算默认 = 2;

    /*
    区块流式加载
    按中心与视距维护水平单层方形范围；每次更新最多处理预算个区块。
    */
    class 区块流式加载
    {
    public:
        // 绑定区块管理器与视距（0..8）
        void 初始化(区块管理器* world, std::int32_t view_distance);
        // 当前视距
        std::int32_t 视距获取(void) const;

        // 更新一次；changed 输出本次创建/卸载的区块坐标
        std::int32_t 更新(const 区块坐标& centre, std::int32_t budget,
            std::vector<区块坐标>& changed);
        // 是否已与目标范围一致
        bool 是否完成(const 区块坐标& centre) const;

    private:
        // 区块管理器
        区块管理器* world = nullptr;
        // 视距（区块半径）
        std::int32_t 视距 = 1;
    };

    /*
    区块流式加载自检
    校验单步预算、收敛数量、中心移动、半径 0 与最大视距。
    */
    bool 区块流式自检运行(void);
}
