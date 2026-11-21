#include <cstdint>

#include "存档/存档数据.h"
#include "世界/方块交互.h"
#include "世界/区块管理器.h"
#include "玩法/合成配方.h"
#include "玩法/掉落物.h"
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
                日志错误("玩法闭环自检：{} 失败", name);
            return condition;
        }
    }

    bool 玩法闭环自检运行(void)
    {
        bool ok = true;

        // 世界与目标方块
        区块管理器 world;
        区块数据* chunk = world.区块确保(0, 0, 0);
        ok = 检查(chunk != nullptr, "创建区块") && ok;
        if (chunk == nullptr)
            return false;
        ok = 检查(方块放置(world, 2, 1, 2, 方块类型::石), "放置石方块") && ok;

        // 掉落表生成四个掉落物
        世界掉落物 drops;
        for (std::int32_t index = 0; index < 4; ++index)
            ok = 检查(drops.生成(2.5f, 1.5f, 2.5f, 物品类型::石, 1), "生成掉落物") && ok;

        // 玩家靠近拾取
        物品栏 bag;
        const float player[3] = { 2.5f, 1.0f, 2.5f };
        drops.更新(0.016f, player, bag);
        ok = 检查(drops.活动数量() == 0, "拾取清空掉落") && ok;
        ok = 检查(bag.数量获取(物品类型::石) == 4, "拾取四个石块") && ok;

        // 合成石×4 → 沙
        const 配方表 table = 默认配方表获取();
        const 合成配方 recipe = table.配方获取(2);
        ok = 检查(配方合成(recipe, bag), "合成沙") && ok;
        ok = 检查(bag.数量获取(物品类型::石) == 0, "合成消耗石块") && ok;
        ok = 检查(bag.数量获取(物品类型::沙) == 1, "合成获得沙") && ok;

        // 放置沙并破坏原石
        ok = 检查(方块放置(world, 3, 1, 2, 方块类型::沙), "放置沙方块") && ok;
        ok = 检查(world.区块获取(0, 0, 0) != nullptr
            && world.区块获取(0, 0, 0)->方块获取(3, 1, 2) == 方块类型::沙, "沙已写入") && ok;
        ok = 检查(方块破坏(world, 2, 1, 2), "破坏石方块") && ok;
        ok = 检查(world.区块获取(0, 0, 0)->方块获取(2, 1, 2) == 方块类型::空气,
            "破坏后为空气") && ok;

        // 存档往返恢复背包
        存档数据 save = 存档默认创建(20261121);
        for (std::size_t index = 0; index < 存档物品格数; ++index)
        {
            const 物品格 slot = bag.格子获取(static_cast<std::int32_t>(index));
            save.物品栏[index].物品 = slot.物品;
            save.物品栏[index].数量 = slot.数量;
        }
        存档数据 loaded{};
        ok = 检查(存档自JSON(存档转JSON(save), loaded), "存档往返") && ok;
        物品栏 restored;
        for (std::size_t index = 0; index < 存档物品格数; ++index)
            restored.格子设置(static_cast<std::int32_t>(index),
                loaded.物品栏[index].物品, loaded.物品栏[index].数量);
        ok = 检查(restored.数量获取(物品类型::沙) == 1, "背包恢复") && ok;

        日志信息("玩法闭环自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
