#pragma once

#include <cstdint>
#include <map>
#include <memory>

#include "实体.h"

namespace Sliver_Era
{
    // 实体容量默认值
    inline constexpr std::int32_t 实体容量默认 = 256;

    /*
    实体注册表
    编号 → 实体；编号只增不减，更新按编号升序。
    */
    class 实体注册表
    {
    public:
        explicit 实体注册表(std::int32_t capacity = 实体容量默认);
        实体注册表(const 实体注册表&) = delete;
        实体注册表& operator=(const 实体注册表&) = delete;

        // 容量上限
        std::int32_t 容量获取(void) const;
        // 实体数量
        std::int32_t 实体数量(void) const;

        // 创建实体（返回编号；容量满或分配失败返回 0）
        std::uint64_t 实体创建(void);
        // 销毁实体（不存在返回假）
        bool 实体销毁(std::uint64_t id);
        // 查询实体（不存在返回空）
        实体* 实体获取(std::uint64_t id);
        const 实体* 实体获取(std::uint64_t id) const;

        // 更新全部实体（编号升序）
        void 更新(float dt);
        // 清空全部实体（编号不回收）
        void 清空(void);

        // 只读实体表
        const std::map<std::uint64_t, std::unique_ptr<实体>>& 实体表获取(void) const;

    private:
        // 编号 → 实体
        std::map<std::uint64_t, std::unique_ptr<实体>> 实体表;
        // 容量上限
        std::int32_t 容量上限 = 实体容量默认;
        // 下一个编号
        std::uint64_t 下一个编号 = 1;
    };

    /*
    实体与组件自检
    校验编号递增、组件顺序、启用开关、容量上限与销毁清空。
    */
    bool 实体自检运行(void);
}
