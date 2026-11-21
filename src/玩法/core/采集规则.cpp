#include "玩法/采集规则.h"

namespace Sliver_Era
{
    const char* 工具类型名称(工具类型 tool)
    {
        switch (tool)
        {
        case 工具类型::徒手:
            return "徒手";
        case 工具类型::镐:
            return "镐";
        case 工具类型::斧:
            return "斧";
        }
        return "未知";
    }

    float 采集耗时(方块类型 block, 工具类型 tool)
    {
        switch (block)
        {
        case 方块类型::草:
            //斧除草更快
            return tool == 工具类型::斧 ? 0.10f : 0.20f;
        case 方块类型::沙:
            return 0.20f;
        case 方块类型::土:
            //斧松土更快
            return tool == 工具类型::斧 ? 0.12f : 0.25f;
        case 方块类型::石:
            //镐碎石更快
            return tool == 工具类型::镐 ? 0.20f : 0.60f;
        case 方块类型::空气:
        case 方块类型::水:
            return 0.0f;
        }
        return 0.0f;
    }

    工具类型 推荐工具(方块类型 block)
    {
        switch (block)
        {
        case 方块类型::草:
        case 方块类型::土:
            return 工具类型::斧;
        case 方块类型::石:
            return 工具类型::镐;
        case 方块类型::沙:
        case 方块类型::空气:
        case 方块类型::水:
            return 工具类型::徒手;
        }
        return 工具类型::徒手;
    }
}
