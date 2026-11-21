#pragma once

#include <cstdint>

#include "区块管理器.h"
#include "方块射线.h"

namespace Sliver_Era
{
    /*
    方块破坏
    世界坐标处为固体时改为空气；区块未加载或目标非固体返回假。
    */
    bool 方块破坏(区块管理器& world, std::int32_t x, std::int32_t y, std::int32_t z);

    /*
    方块放置
    世界坐标处为空气或水时写入 type；区块未加载或目标被占用返回假。
    */
    bool 方块放置(区块管理器& world, std::int32_t x, std::int32_t y, std::int32_t z,
        方块类型 type);

    // 按命中结果破坏
    bool 命中破坏(区块管理器& world, const 射线命中& hit);
    // 按命中结果放置（坐标 = 命中坐标 + 法向）
    bool 命中放置(区块管理器& world, const 射线命中& hit, 方块类型 type);

    /*
    方块交互自检
    校验射线命中、法向、未命中、破坏与放置。
    */
    bool 交互自检运行(void);
}
