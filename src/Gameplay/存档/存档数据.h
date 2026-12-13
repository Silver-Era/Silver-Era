#pragma once

#include <cstddef>
#include <cstdint>

#include <nlohmann/json.hpp>

#include "Gameplay/物品/物品类型.h"

namespace Sliver_Era
{
    // 当前存档版本（网格世界：不再保存地形修改）
    inline constexpr std::uint32_t 存档版本 = 2;
    // 无存档时的默认世界种子
    inline constexpr std::uint64_t 默认世界种子 = 20261212;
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
    版本、世界种子、玩家与物品栏（世界由种子重建，不落盘）。
    */
    struct 存档数据
    {
        std::uint32_t 版本 = 存档版本;
        std::uint64_t 种子 = 0;
        玩家存档 玩家{};
        存档物品格 物品栏[存档物品格数]{};
    };

    // 默认存档（玩家在地面、朝向零、空背包）
    存档数据 存档默认创建(std::uint64_t seed);

    // 存档 → JSON
    nlohmann::json 存档转JSON(const 存档数据& save);
    // JSON → 存档（校验失败返回假且不修改 out）
    bool 存档自JSON(const nlohmann::json& root, 存档数据& out);

    /*
    存档数据自检
    校验默认值、往返、版本、物品编号与缺失字段。
    */
    bool 存档自检运行(void);
}
