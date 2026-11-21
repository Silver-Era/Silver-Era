#include "玩法/掉落规则.h"

namespace Sliver_Era
{
    namespace
    {
        /*
        追加掉落项
        超出上限或无效项直接忽略。
        */
        void 掉落追加(掉落表& table, 物品类型 item, std::uint32_t count)
        {
            //无效项或已满
            if (item == 物品类型::无 || count == 0 || table.数量 >= 掉落表上限)
                return;
            table.项[table.数量].物品 = item;
            table.项[table.数量].数量 = count;
            ++table.数量;
        }
    }

    掉落表 方块掉落获取(方块类型 type)
    {
        掉落表 table{};
        switch (type)
        {
        case 方块类型::草:
            掉落追加(table, 物品类型::草, 1);
            break;
        case 方块类型::土:
            掉落追加(table, 物品类型::土, 1);
            break;
        case 方块类型::石:
            掉落追加(table, 物品类型::石, 1);
            break;
        case 方块类型::沙:
            掉落追加(table, 物品类型::沙, 1);
            break;
        case 方块类型::空气:
        case 方块类型::水:
            break;
        }
        return table;
    }

    bool 方块可采集(方块类型 type)
    {
        return 方块掉落获取(type).数量 > 0;
    }
}
