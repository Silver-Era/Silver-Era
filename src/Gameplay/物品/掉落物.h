#pragma once

#include <cstdint>

#include "Gameplay/物品/物品栏.h"

namespace Sliver_Era
{
    // 掉落物容量
    inline constexpr std::int32_t 掉落物容量 = 64;
    // 拾取半径（格）
    inline constexpr float 掉落物拾取半径 = 1.5f;
    // 掉落物寿命（秒）
    inline constexpr float 掉落物寿命 = 60.0f;

    /*
    掉落实体
    世界中的一件掉落物；活动为假表示空槽。
    */
    struct 掉落实体
    {
        //世界坐标
        float position[3] = { 0.0f, 0.0f, 0.0f };
        //掉落物类型
        物品类型 物品 = 物品类型::无;
        //数量
        std::uint32_t 数量 = 0;
        //剩余寿命（秒）
        float 寿命 = 0.0f;
        //是否活动
        bool 活动 = false;
    };

    /*
    世界掉落物
    固定容量列表；靠近自动入包，寿命到期消失。
    */
    class 世界掉落物
    {
    public:
        // 清空全部槽位
        void 清空(void);
        // 生成一件掉落物（满或无效返回假）
        bool 生成(float x, float y, float z, 物品类型 item, std::uint32_t count);
        // 推进寿命并处理拾取
        void 更新(float dt, const float player[3], 物品栏& bag);
        // 活动掉落物数量
        std::int32_t 活动数量(void) const;
        // 指定槽位快照（越界返回空）
        掉落实体 快照获取(std::int32_t index) const;

    private:
        //固定槽位
        掉落实体 实体[掉落物容量]{};
    };

    /*
    掉落物自检
    校验生成、容量、拾取、寿命与满包保持。
    */
    bool 掉落物自检运行(void);
}
