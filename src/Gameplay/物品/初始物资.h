#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

#include <nlohmann/json.hpp>

#include "Gameplay/物品/物品栏.h"

namespace SilverEra
{
    /*
    初始物资
    新世界空背包时发放的物品清单；默认值与迁移前常量一致，
    可由 assets/config/初始物资.json 的 items[].{item,count} 整体替换。
    */
    struct 物资项
    {
        //物品类型
        物品类型 物品 = 物品类型::无;
        //数量
        std::uint32_t 数量 = 0;
    };

    //默认初始物资（木材32/纤维32/石料16/砂砾16）
    std::vector<物资项> 默认初始物资获取(void);

    //配置应用（成功且至少一条有效物资时整体替换 receiver；空表或根节点非法返回假）
    bool 初始物资应用(const nlohmann::json& root, std::vector<物资项>& receiver);

    //从配置文件加载（取不到或解析失败时返回默认清单）
    std::vector<物资项> 初始物资加载(const std::filesystem::path& path);

    //按清单装入背包，返回成功入包的件数
    std::size_t 初始物资发放(const std::vector<物资项>& items, 物品栏& bag);

    /*
    初始物资自检
    校验默认清单、配置替换、非法条目跳过、空表拒绝与入包数量。
    */
    bool 初始物资自检运行(void);
}
