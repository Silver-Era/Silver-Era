#pragma once

#include <cstdint>
#include <filesystem>

#include <nlohmann/json.hpp>

#include "Gameplay/效应/效应表.h"
#include "Gameplay/资源/资源点.h"

namespace SilverEra
{
    /*
    采集规则
    把「工具 × 资源点」的产出规则表驱动化：内部用效应表承载
    [工具类型编号 × 资源类型编号] → 效应列表，效应属性键即物品名称、数量即产出数量。
    默认表由资源点的默认掉落构建，可被外部配置整体替换。
    */

    //工具类型编号（效应表的源类型）
    std::uint32_t 工具类型编号(工具类型 tool);
    //资源类型编号（效应表的目标类型）
    std::uint32_t 资源类型编号(资源类型 type);

    class 采集规则
    {
    public:
        //默认构建（按资源点的默认掉落生成全部可采集组合）
        void 默认构建(void);
        //配置加载（pairs[].{source_type,target_type,effects[]}；失败保留旧表）
        bool 配置加载(const nlohmann::json& config);
        //从配置文件加载（取不到或非法时保留旧表）
        bool 规则加载(const std::filesystem::path& path);
        //采集耗时查询（取该碰撞对效应时长的最大值；无规则返回 0 表示不可采集）
        float 耗时查询(工具类型 tool, 资源类型 type) const;
        //产出查询（工具 × 资源 → 掉落表；无规则返回假且清空结果）
        bool 产出查询(工具类型 tool, 资源类型 type, 掉落表& out) const;
        //底层效应表
        const Effect_Table& 表获取(void) const;

    private:
        //效应表
        Effect_Table 表{};
    };

    /*
    采集规则自检
    校验编号映射、默认表产出、无效组合拒绝与配置替换。
    */
    bool 采集规则自检运行(void);
}
