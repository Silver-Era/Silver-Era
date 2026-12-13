#include "World/性能/世界性能.h"

namespace Sliver_Era
{
    void 性能采样器::重置(void)
    {
        次数 = 0;
        总耗时 = 0.0;
        最近 = 0.0;
        峰值 = 0.0;
    }

    void 性能采样器::采样(double milliseconds)
    {
        //负值按 0 处理，避免污染累计
        const double value = milliseconds >= 0.0 ? milliseconds : 0.0;
        ++次数;
        总耗时 += value;
        最近 = value;
        //更新峰值
        if (value > 峰值)
            峰值 = value;
    }

    性能统计 性能采样器::统计获取(void) const
    {
        性能统计 stats{};
        stats.采样次数 = 次数;
        stats.总耗时毫秒 = 总耗时;
        stats.最近耗时毫秒 = 最近;
        stats.峰值耗时毫秒 = 峰值;
        return stats;
    }

    double 性能采样器::平均耗时毫秒(void) const
    {
        //无采样返回 0
        if (次数 == 0)
            return 0.0;
        return 总耗时 / static_cast<double>(次数);
    }
}
