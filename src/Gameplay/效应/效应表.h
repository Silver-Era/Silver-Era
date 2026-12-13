#pragma once

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

#include "Gameplay/效应/效应.h"

namespace Sliver_Era
{
    //效应定义（效应表中的单条配置）
    struct Effect_Desc
    {
        //配置中的效应编号
        std::uint32_t effect_id = 0;
        //效应操作
        Effect_Op op = Effect_Op::add;
        //作用属性键
        std::string attribute{};
        //作用数值
        double amount = 0.0;
        //持续时长（秒，零表示瞬时效应）
        double duration = 0.0;
        //结算周期（秒）
        double tick = 0.0;
        //是否销毁效应来源演员
        bool destroy_source = false;
    };

    /*
    效应表
    配置形态：[源演员类型 × 目标演员类型] → 效应定义列表；
    键由两个 32 位类型编号拼成 64 位整数，查询为常数时间。
    */
    class Effect_Table
    {
    public:
        //配置加载（校验后整体替换旧表；缺少 pairs 数组视为失败）
        bool config_load(const nlohmann::json& config);
        //碰撞对效应查询（缺失返回空指针）
        const std::vector<Effect_Desc>* pair_seek(const std::uint32_t& source_type,
            const std::uint32_t& target_type) const;
        //碰撞对数量获取
        std::size_t pair_size(void) const;
        //效应表清空
        void clear(void);

    private:
        //碰撞对键拼装
        static std::uint64_t pair_key(const std::uint32_t& source_type,
            const std::uint32_t& target_type);

    private:
        //碰撞对键 → 效应定义列表
        std::unordered_map<std::uint64_t, std::vector<Effect_Desc>> pairs;
    };
}
