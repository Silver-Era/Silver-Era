#include "玩法/掉落规则.h"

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
                日志错误("掉落规则自检：{} 失败", name);
            return condition;
        }

        // 校验单方块掉一项对应物品
        bool 单项掉落一致(方块类型 block, 物品类型 item)
        {
            const 掉落表 table = 方块掉落获取(block);
            return table.数量 == 1 && table.项[0].物品 == item && table.项[0].数量 == 1;
        }
    }

    bool 掉落规则自检运行(void)
    {
        bool ok = true;

        // 四类可采集方块
        ok = 检查(单项掉落一致(方块类型::草, 物品类型::草), "草掉落") && ok;
        ok = 检查(单项掉落一致(方块类型::土, 物品类型::土), "土掉落") && ok;
        ok = 检查(单项掉落一致(方块类型::石, 物品类型::石), "石掉落") && ok;
        ok = 检查(单项掉落一致(方块类型::沙, 物品类型::沙), "沙掉落") && ok;

        // 可采集判定
        ok = 检查(方块可采集(方块类型::草) && 方块可采集(方块类型::土)
            && 方块可采集(方块类型::石) && 方块可采集(方块类型::沙), "可采集方块") && ok;

        // 水与空气不可采集
        ok = 检查(方块掉落获取(方块类型::水).数量 == 0, "水无掉落") && ok;
        ok = 检查(方块掉落获取(方块类型::空气).数量 == 0, "空气无掉落") && ok;
        ok = 检查(!方块可采集(方块类型::水), "水不可采集") && ok;
        ok = 检查(!方块可采集(方块类型::空气), "空气不可采集") && ok;

        // 掉落表不超过固定上限
        bool limit_ok = true;
        for (std::uint8_t value = 0; value < 方块类型数量; ++value)
        {
            const 掉落表 table = 方块掉落获取(static_cast<方块类型>(value));
            if (table.数量 < 0 || table.数量 > 掉落表上限)
                limit_ok = false;
        }
        ok = 检查(limit_ok, "掉落表上限") && ok;

        // 越界方块类型按无掉落处理
        ok = 检查(方块掉落获取(static_cast<方块类型>(255)).数量 == 0, "越界类型无掉落") && ok;

        日志信息("掉落规则自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
