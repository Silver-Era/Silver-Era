#include "Gameplay/物品/物品类型.h"

namespace Sliver_Era
{
    const char* 物品类型名称(物品类型 type)
    {
        switch (type)
        {
        case 物品类型::无:
            return "无";
        case 物品类型::木材:
            return "木材";
        case 物品类型::纤维:
            return "纤维";
        case 物品类型::石料:
            return "石料";
        case 物品类型::砂砾:
            return "砂砾";
        case 物品类型::清水:
            return "清水";
        }
        return "未知";
    }

    const char* 物品类型短名(物品类型 type)
    {
        switch (type)
        {
        case 物品类型::无:
            return "";
        case 物品类型::木材:
            return "木";
        case 物品类型::纤维:
            return "纤";
        case 物品类型::石料:
            return "石";
        case 物品类型::砂砾:
            return "砂";
        case 物品类型::清水:
            return "水";
        }
        return "?";
    }
}
