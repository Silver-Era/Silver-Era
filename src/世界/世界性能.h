#pragma once

#include <cstdint>

namespace Sliver_Era
{
    /*
    性能统计快照
    单个采样器在某一时刻的累计数据。
    */
    struct 性能统计
    {
        //采样次数
        std::uint64_t 采样次数 = 0;
        //累计耗时（毫秒）
        double 总耗时毫秒 = 0.0;
        //最近一次耗时（毫秒）
        double 最近耗时毫秒 = 0.0;
        //峰值耗时（毫秒）
        double 峰值耗时毫秒 = 0.0;
    };

    /*
    性能采样器
    记录单次耗时并给出平均值与峰值；单线程使用，不做原子操作。
    */
    class 性能采样器
    {
    public:
        // 重置全部统计
        void 重置(void);
        // 记录单次耗时（毫秒；负值按 0 处理）
        void 采样(double milliseconds);
        // 统计快照
        性能统计 统计获取(void) const;
        // 平均耗时（无采样返回 0）
        double 平均耗时毫秒(void) const;

    private:
        //累计采样次数
        std::uint64_t 次数 = 0;
        //累计耗时（毫秒）
        double 总耗时 = 0.0;
        //最近一次耗时（毫秒）
        double 最近 = 0.0;
        //峰值耗时（毫秒）
        double 峰值 = 0.0;
    };

    /*
    世界性能自检
    校验采样器统计与地形/网格生成的实测采样。
    */
    bool 世界性能自检运行(void);
}
