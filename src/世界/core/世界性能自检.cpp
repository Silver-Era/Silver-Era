#include "世界/世界性能.h"

#include <cmath>
#include <cstdint>

#include "Engine/EngineFoundation/src/time/Timer/计时器.h"
#include "世界/区块网格生成.h"
#include "世界/地形生成.h"
#include "框架/运行日志.h"

namespace Sliver_Era
{
    namespace
    {
        /*
        自检项检查
        条件不成立时记录失败项名称并返回假。
        */
        bool 检查(bool condition, const char* name)
        {
            // 失败项单独留痕
            if (!condition)
                日志错误("世界性能自检：{} 失败", name);
            return condition;
        }

        // 浮点近似比较
        bool 近似(double value, double expected)
        {
            return std::fabs(value - expected) < 0.001;
        }
    }

    bool 世界性能自检运行(void)
    {
        bool ok = true;

        // 初始状态
        性能采样器 sampler;
        ok = 检查(sampler.统计获取().采样次数 == 0, "初始无采样") && ok;
        ok = 检查(近似(sampler.平均耗时毫秒(), 0.0), "初始平均为 0") && ok;

        // 人工采样：1 / 2 / 3 ms
        sampler.采样(1.0);
        sampler.采样(2.0);
        sampler.采样(3.0);
        const 性能统计 stats = sampler.统计获取();
        ok = 检查(stats.采样次数 == 3, "采样计数") && ok;
        ok = 检查(近似(stats.总耗时毫秒, 6.0), "累计耗时") && ok;
        ok = 检查(近似(stats.最近耗时毫秒, 3.0), "最近耗时") && ok;
        ok = 检查(近似(stats.峰值耗时毫秒, 3.0), "峰值耗时") && ok;
        ok = 检查(近似(sampler.平均耗时毫秒(), 2.0), "平均耗时") && ok;

        // 负值按 0 处理
        sampler.采样(-5.0);
        ok = 检查(sampler.统计获取().采样次数 == 4, "负值仍计数") && ok;
        ok = 检查(近似(sampler.统计获取().最近耗时毫秒, 0.0), "负值归零") && ok;
        ok = 检查(近似(sampler.平均耗时毫秒(), 1.5), "负值不污染平均") && ok;

        // 重置
        sampler.重置();
        ok = 检查(sampler.统计获取().采样次数 == 0, "重置计数") && ok;
        ok = 检查(近似(sampler.统计获取().峰值耗时毫秒, 0.0), "重置峰值") && ok;

        // 实测：地形填充 + 网格生成 16 个区块
        性能采样器 bench;
        for (std::int32_t z = 0; z < 4; ++z)
            for (std::int32_t x = 0; x < 4; ++x)
            {
                区块数据 chunk(x, 0, z);
                区块地形生成(chunk, 20261121);
                SilverEngine::Mesh_Data data;
                //计时使用引擎时钟与单位换算
                const SilverEngine::TimePoint start = SilverEngine::Clock::now();
                区块网格生成(chunk, data);
                const double milliseconds = SilverEngine::Timer::Milli_units(
                    SilverEngine::Clock::now() - start);
                bench.采样(milliseconds);
            }
        const 性能统计 measured = bench.统计获取();
        ok = 检查(measured.采样次数 == 16, "实测采样 16 区块") && ok;
        ok = 检查(measured.总耗时毫秒 >= 0.0 && measured.峰值耗时毫秒 >= 0.0, "实测耗时非负") && ok;
        ok = 检查(bench.平均耗时毫秒() >= 0.0, "实测平均非负") && ok;

        日志信息("世界性能自检：{}（16 区块网格，平均 {:.3f} ms，峰值 {:.3f} ms）",
            ok ? "通过" : "失败", bench.平均耗时毫秒(), measured.峰值耗时毫秒);
        return ok;
    }
}
