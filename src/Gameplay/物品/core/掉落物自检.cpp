#include "Gameplay/物品/掉落物.h"

#include <cmath>

#include "Foundation/玩法参数/玩法参数.h"
#include "Foundation/运行日志/运行日志.h"

namespace SilverEra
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
                日志错误("掉落物自检：{} 失败", name);
            return condition;
        }
    }

    bool 掉落物自检运行(void)
    {
        bool ok = true;

        // 初始状态
        世界掉落物 drops;
        物品栏 bag;
        ok = 检查(drops.活动数量() == 0, "初始为空") && ok;

        // 生成与快照
        ok = 检查(drops.生成(0.0f, 0.5f, 0.0f, 物品类型::木材, 2), "生成掉落物") && ok;
        ok = 检查(drops.活动数量() == 1, "生成后数量") && ok;
        const 掉落实体 snapshot = drops.快照获取(0);
        ok = 检查(snapshot.活动 && snapshot.物品 == 物品类型::木材
            && snapshot.数量 == 2, "快照内容") && ok;

        // 远处不拾取
        const float far_player[3] = { 10.0f, 0.0f, 10.0f };
        drops.更新(1.0f, far_player, bag);
        ok = 检查(drops.活动数量() == 1, "远处不拾取") && ok;
        ok = 检查(drops.快照获取(0).寿命 < 玩法参数获取().掉落物寿命, "寿命递减") && ok;

        // 近处拾取
        const float near_player[3] = { 0.0f, 0.0f, 0.0f };
        drops.更新(0.016f, near_player, bag);
        ok = 检查(drops.活动数量() == 0, "近处拾取移除") && ok;
        ok = 检查(bag.数量获取(物品类型::木材) == 2, "拾取入包数量") && ok;

        // 寿命到期
        世界掉落物 expired;
        expired.生成(10.0f, 0.5f, 10.0f, 物品类型::石料, 1);
        expired.更新(玩法参数获取().掉落物寿命 + 1.0f, far_player, bag);
        ok = 检查(expired.活动数量() == 0, "寿命到期消失") && ok;

        // 容量上限
        世界掉落物 full;
        std::int32_t generated = 0;
        for (std::int32_t index = 0; index < full.容量(); ++index)
        {
            if (full.生成(static_cast<float>(index), 0.5f, 0.0f, 物品类型::纤维, 1))
                ++generated;
        }
        ok = 检查(generated == full.容量(), "填满容量") && ok;
        ok = 检查(!full.生成(0.0f, 0.5f, 0.0f, 物品类型::纤维, 1), "容量满拒绝") && ok;

        // 槽位容量可配置
        世界掉落物 small;
        small.初始化(3);
        ok = 检查(small.容量() == 3, "槽位容量设置") && ok;
        ok = 检查(small.生成(0.0f, 0.5f, 0.0f, 物品类型::木材, 1)
            && small.生成(1.0f, 0.5f, 0.0f, 物品类型::木材, 1)
            && small.生成(2.0f, 0.5f, 0.0f, 物品类型::木材, 1), "三槽填满") && ok;
        ok = 检查(!small.生成(3.0f, 0.5f, 0.0f, 物品类型::木材, 1), "超出槽位拒绝") && ok;
        small.初始化(2);
        ok = 检查(small.容量() == 2 && small.活动数量() == 0, "重新初始化清空") && ok;

        // 无效生成
        世界掉落物 invalid;
        ok = 检查(!invalid.生成(0.0f, 0.0f, 0.0f, 物品类型::无, 1), "无物品不生成") && ok;
        ok = 检查(!invalid.生成(0.0f, 0.0f, 0.0f, 物品类型::木材, 0), "零数量不生成") && ok;

        // 满包时留在原地
        世界掉落物 blocked;
        物品栏 full_bag;
        full_bag.添加(物品类型::木材, 物品堆叠上限 * 物品栏格数);
        blocked.生成(0.0f, 0.5f, 0.0f, 物品类型::纤维, 1);
        blocked.更新(0.016f, near_player, full_bag);
        ok = 检查(blocked.活动数量() == 1, "满包不拾取") && ok;
        // 清包后可拾取
        full_bag.清空();
        blocked.更新(0.016f, near_player, full_bag);
        ok = 检查(blocked.活动数量() == 0, "清包后拾取") && ok;
        ok = 检查(full_bag.数量获取(物品类型::纤维) == 1, "拾取入包") && ok;

        日志信息("掉落物自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
