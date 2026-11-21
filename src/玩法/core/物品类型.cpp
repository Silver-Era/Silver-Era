#include "玩法/物品类型.h"

namespace Sliver_Era
{
    const char* 物品类型名称(物品类型 type)
    {
        switch (type)
        {
        case 物品类型::无:
            return "无";
        case 物品类型::草:
            return "草方块";
        case 物品类型::土:
            return "土块";
        case 物品类型::石:
            return "石块";
        case 物品类型::沙:
            return "沙块";
        case 物品类型::水:
            return "水";
        }
        return "未知";
    }

    const char* 物品类型短名(物品类型 type)
    {
        switch (type)
        {
        case 物品类型::无:
            return "";
        case 物品类型::草:
            return "草";
        case 物品类型::土:
            return "土";
        case 物品类型::石:
            return "石";
        case 物品类型::沙:
            return "沙";
        case 物品类型::水:
            return "水";
        }
        return "?";
    }

    物品类型 物品从方块(方块类型 type)    {
        switch (type)
        {
        case 方块类型::草:
            return 物品类型::草;
        case 方块类型::土:
            return 物品类型::土;
        case 方块类型::石:
            return 物品类型::石;
        case 方块类型::沙:
            return 物品类型::沙;
        case 方块类型::水:
            return 物品类型::水;
        case 方块类型::空气:
            return 物品类型::无;
        }
        return 物品类型::无;
    }

    方块类型 方块从物品(物品类型 type)
    {
        switch (type)
        {
        case 物品类型::草:
            return 方块类型::草;
        case 物品类型::土:
            return 方块类型::土;
        case 物品类型::石:
            return 方块类型::石;
        case 物品类型::沙:
            return 方块类型::沙;
        case 物品类型::水:
            return 方块类型::水;
        case 物品类型::无:
            return 方块类型::空气;
        }
        return 方块类型::空气;
    }
}
