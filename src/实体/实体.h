#pragma once

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "组件.h"

namespace Sliver_Era
{
    // 单实体组件容量
    inline constexpr std::int32_t 实体组件容量 = 8;

    /*
    实体
    编号 + 启用标记 + 组件集合；组件按挂载顺序更新。
    */
    class 实体
    {
    public:
        explicit 实体(std::uint64_t id);

        // 实体编号
        std::uint64_t 编号获取(void) const;
        // 启用设置（禁用后不更新组件）
        void 启用设置(bool enabled);
        // 是否启用
        bool 启用查询(void) const;

        // 挂载组件（空指针 / 重名 / 容量满拒绝）
        bool 组件挂载(std::unique_ptr<组件> component);
        // 按名称取组件（不存在返回空）
        组件* 组件获取(const char* name);
        // 组件启用设置（组件不存在返回假）
        bool 组件启用设置(const char* name, bool enabled);
        // 组件数量
        std::int32_t 组件数量(void) const;
        // 更新全部启用组件
        void 更新(float dt);

    private:
        // 实体编号
        std::uint64_t id = 0;
        // 是否启用
        bool enabled = true;
        // 组件集合（组件, 是否启用）
        std::vector<std::pair<std::unique_ptr<组件>, bool>> 组件表;
    };
}
