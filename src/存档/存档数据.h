#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include <nlohmann/json.hpp>

#include "世界/体素类型.h"
#include "玩法/物品类型.h"

namespace Sliver_Era
{
    // 当前存档版本
    inline constexpr std::uint32_t 存档版本 = 1;
    // 区块修改记录上限
    inline constexpr std::size_t 存档修改记录上限 = 100000;
    // 无存档时的默认世界种子
    inline constexpr std::uint64_t 默认世界种子 = 20261121;
    // 存档物品栏格数
    inline constexpr std::size_t 存档物品格数 = 9;

    /*
    玩家存档
    脚底位置、偏航与俯仰。
    */
    struct 玩家存档
    {
        float position[3] = { 0.0f, 1.0f, 0.0f };
        float yaw = 0.0f;
        float pitch = 0.0f;
    };

    /*
    区块修改记录
    世界方块坐标与修改后的方块。
    */
    struct 区块修改记录
    {
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::int32_t z = 0;
        方块类型 方块 = 方块类型::草;
    };

    /*
    存档物品格
    一件物品的类型与数量；空槽为「无」。
    */
    struct 存档物品格
    {
        //物品类型
        物品类型 物品 = 物品类型::无;
        //数量
        std::uint32_t 数量 = 0;
    };

    /*
    存档数据
    版本、世界种子、玩家、方块修改记录与物品栏。
    */
    struct 存档数据
    {
        std::uint32_t 版本 = 存档版本;
        std::uint64_t 种子 = 0;
        玩家存档 玩家{};
        std::vector<区块修改记录> 修改记录;
        存档物品格 物品栏[存档物品格数]{};
    };

    // 默认存档（玩家在地面、朝向零、无修改记录）
    存档数据 存档默认创建(std::uint64_t seed);

    // 存档 → JSON
    nlohmann::json 存档转JSON(const 存档数据& save);
    // JSON → 存档（校验失败返回假且不修改 out）
    bool 存档自JSON(const nlohmann::json& root, 存档数据& out);

    /*
    存档数据自检
    校验默认值、往返、版本、方块编号、记录上限与缺失字段。
    */
    bool 存档自检运行(void);
}
