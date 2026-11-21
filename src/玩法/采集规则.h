#pragma once

#include <cstdint>

#include "物品类型.h"

namespace Sliver_Era
{
    /*
    工具类型
    当前仅影响采集耗时，无耐久与切换。
    */
    enum class 工具类型
    {
        徒手,
        镐,
        斧
    };

    // 工具名称
    const char* 工具类型名称(工具类型 tool);
    // 方块在指定工具下的采集耗时（秒；0 表示不可采集）
    float 采集耗时(方块类型 block, 工具类型 tool);
    // 推荐工具（占位，用于后续提示与掉落加成）
    工具类型 推荐工具(方块类型 block);

    /*
    采集规则自检
    校验耗时为正、工具加速、不可采集与推荐工具。
    */
    bool 采集规则自检运行(void);
}
