#pragma once

#include <cstdint>

#include "Gameplay/物品/物品类型.h"

namespace SilverEra
{
    /*
    物品格
    一格物品的类型与数量；数量为 0 表示空格。
    */
    struct 物品格
    {
        //物品类型
        物品类型 物品 = 物品类型::无;
        //堆叠数量
        std::uint32_t 数量 = 0;
    };

    /*
    物品栏
    默认 9 格，按格堆叠；格数可在 1..物品栏格数 内配置。
    */
    class 物品栏
    {
    public:
        // 清空全部格子并复位选中
        void 清空(void);
        // 格数设置（钳制到 1..物品栏格数；缩小后超出格子的物品丢弃）
        void 格数设置(std::int32_t count);
        // 当前格数
        std::int32_t 格数(void) const;
        // 添加物品，返回实际入包数量
        std::uint32_t 添加(物品类型 type, std::uint32_t count);
        // 移除物品，返回实际移除数量
        std::uint32_t 移除(物品类型 type, std::uint32_t count);
        // 指定物品的总数量
        std::uint32_t 数量获取(物品类型 type) const;
        // 指定格子快照（越界返回空格）
        物品格 格子获取(std::int32_t index) const;
        // 直接设置格子（读档用；越界忽略，零数量清空，超上限钳制）
        void 格子设置(std::int32_t index, 物品类型 item, std::uint32_t count);
        // 选中格快照
        物品格 选中格子获取(void) const;
        // 已用格数（数量大于 0）
        std::int32_t 已用格数(void) const;
        // 选中格设置（越界忽略）
        void 选中设置(std::int32_t index);
        // 选中格循环移动（按格数回绕）
        void 选中循环(std::int32_t delta);
        // 选中格获取
        std::int32_t 选中获取(void) const;

    private:
        //九个物品格（容量上限）
        物品格 格子[物品栏格数]{};
        //当前可用格数
        std::int32_t 槽数 = 物品栏格数;
        //当前选中格
        std::int32_t 选中 = 0;
    };

    /*
    物品栏自检
    校验堆叠拆分、跨格添加、满包溢出、移除归零、选中与映射。
    */
    bool 物品栏自检运行(void);
}
