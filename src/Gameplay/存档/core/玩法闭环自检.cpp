#include "Gameplay/存档/玩法闭环.h"

#include "Foundation/运行日志/运行日志.h"
#include "Gameplay/存档/存档数据.h"
#include "Gameplay/物品/合成配方.h"
#include "Gameplay/物品/掉落物.h"
#include "Gameplay/资源/资源交互.h"
#include "Gameplay/资源/资源点.h"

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
            //失败项单独留痕
            if (!condition)
                日志错误("玩法闭环自检：{} 失败", name);
            return condition;
        }
    }

    bool 玩法闭环自检运行(void)
    {
        bool ok = true;
        const std::uint64_t seed = 20261212;

        //寻找一处资源点
        资源点 target;
        bool found = false;
        for (std::int32_t x = -20; x <= 20 && !found; ++x)
            for (std::int32_t z = -20; z <= 20 && !found; ++z)
                found = 资源点生成(seed, x, z, target);
        ok = 检查(found, "区域内存在资源点") && ok;
        if (!found)
        {
            日志信息("玩法闭环自检：{}", "失败");
            return false;
        }

        //采集：自上方向下瞄准并累计进度
        资源交互 interact;
        interact.初始化(seed);
        const float origin[3] = { static_cast<float>(target.列X) + 0.5f, target.高度 + 2.0f,
            static_cast<float>(target.列Z) + 0.5f };
        const float down[3] = { 0.0f, -1.0f, 0.0f };
        资源点 harvested;
        掉落表 drops;
        const bool done = interact.更新(100.0f, origin, down, 推荐工具(target.类型), harvested,
            drops);
        ok = 检查(done && drops.数量 > 0, "采集产出掉落表") && ok;

        //掉落：生成世界掉落物并在玩家靠近时入包
        世界掉落物 drops_world;
        物品栏 bag;
        for (std::int32_t index = 0; index < drops.数量; ++index)
            检查(drops_world.生成(static_cast<float>(target.列X) + 0.5f, target.高度 + 0.5f,
                static_cast<float>(target.列Z) + 0.5f, drops.项[index].物品,
                drops.项[index].数量), "生成掉落物") ;
        ok = 检查(drops_world.活动数量() == drops.数量, "掉落物数量一致") && ok;
        const float player[3] = { static_cast<float>(target.列X) + 0.5f, target.高度,
            static_cast<float>(target.列Z) + 0.5f };
        drops_world.更新(1.0f, player, bag);
        ok = 检查(bag.已用格数() > 0, "掉落物入包") && ok;
        ok = 检查(bag.数量获取(drops.项[0].物品) > 0, "入包物品数量正确") && ok;

        //合成：默认配方可注册且材料不足时拒绝
        配方表 recipes = 默认配方表获取();
        ok = 检查(recipes.数量() > 0, "默认配方表非空") && ok;
        const 合成配方 recipe = recipes.配方获取(0);
        ok = 检查(!配方可合成(recipe, bag) || 配方合成(recipe, bag), "合成判定可用") && ok;

        //存档往返：背包写入并读回
        存档数据 save = 存档默认创建(seed);
        for (std::int32_t index = 0; index < 物品栏格数; ++index)
        {
            const 物品格 slot = bag.格子获取(index);
            save.物品栏[index].物品 = slot.物品;
            save.物品栏[index].数量 = slot.数量;
        }
        存档数据 loaded;
        ok = 检查(存档自JSON(存档转JSON(save), loaded), "存档往返成功") && ok;
        ok = 检查(loaded.物品栏[0].物品 == save.物品栏[0].物品
            && loaded.物品栏[0].数量 == save.物品栏[0].数量, "往返背包一致") && ok;

        日志信息("玩法闭环自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
