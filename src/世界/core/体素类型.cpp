#include "世界/体素类型.h"

namespace Sliver_Era
{
    const char* 方块类型名称(方块类型 type)
    {
        switch (type)
        {
        case 方块类型::空气:
            return "空气";
        case 方块类型::草:
            return "草";
        case 方块类型::土:
            return "土";
        case 方块类型::石:
            return "石";
        case 方块类型::沙:
            return "沙";
        case 方块类型::水:
            return "水";
        default:
            return "未知";
        }
    }

    bool 方块类型是固体(方块类型 type)
    {
        // 空气与水不遮挡、不碰撞
        return type != 方块类型::空气 && type != 方块类型::水;
    }
}
