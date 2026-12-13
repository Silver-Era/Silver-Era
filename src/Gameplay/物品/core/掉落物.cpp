#include "Gameplay/物品/掉落物.h"

#include <cmath>

#include "Foundation/玩法参数/玩法参数.h"

namespace SilverEra
{
    世界掉落物::世界掉落物(void)
    {
        //默认容量
        实体.resize(static_cast<std::size_t>(掉落物容量));
    }

    void 世界掉落物::初始化(std::int32_t capacity)
    {
        //钳制到 1..4096
        if (capacity < 1)
            capacity = 1;
        if (capacity > 4096)
            capacity = 4096;
        实体.assign(static_cast<std::size_t>(capacity), 掉落实体{});
    }

    std::int32_t 世界掉落物::容量(void) const
    {
        return static_cast<std::int32_t>(实体.size());
    }

    void 世界掉落物::清空(void)
    {
        for (掉落实体& slot : 实体)
            slot = 掉落实体{};
    }

    bool 世界掉落物::生成(float x, float y, float z, 物品类型 item, std::uint32_t count)
    {
        //无效物品或零数量
        if (item == 物品类型::无 || count == 0)
            return false;

        //寻找空槽
        for (std::int32_t index = 0; index < 容量(); ++index)
        {
            if (实体[index].活动)
                continue;
            实体[index].position[0] = x;
            实体[index].position[1] = y;
            实体[index].position[2] = z;
            实体[index].物品 = item;
            实体[index].数量 = count;
            实体[index].寿命 = 玩法参数获取().掉落物寿命;
            实体[index].活动 = true;
            return true;
        }

        //容量已满
        return false;
    }

    void 世界掉落物::更新(float dt, const float player[3], 物品栏& bag)
    {
        //非正步长不推进
        if (!(dt > 0.0f))
            return;

        //拾取半径平方
        const float radius = 玩法参数获取().掉落物拾取半径;
        const float radius_sq = radius * radius;

        for (std::int32_t index = 0; index < 容量(); ++index)
        {
            if (!实体[index].活动)
                continue;

            //寿命递减
            实体[index].寿命 -= dt;
            //寿命到期消失
            if (实体[index].寿命 <= 0.0f)
            {
                实体[index] = 掉落实体{};
                continue;
            }

            //与玩家（脚底 + 半身）的距离
            const float dx = 实体[index].position[0] - player[0];
            const float dy = 实体[index].position[1] - (player[1] + 0.5f);
            const float dz = 实体[index].position[2] - player[2];
            if (dx * dx + dy * dy + dz * dz > radius_sq)
                continue;

            //入包，余量留在原地
            const std::uint32_t added = bag.添加(实体[index].物品, 实体[index].数量);
            if (added >= 实体[index].数量)
            {
                实体[index] = 掉落实体{};
                continue;
            }
            实体[index].数量 -= added;
        }
    }

    std::int32_t 世界掉落物::活动数量(void) const
    {
        std::int32_t count = 0;
        for (std::int32_t index = 0; index < 容量(); ++index)
        {
            if (实体[index].活动)
                ++count;
        }
        return count;
    }

    掉落实体 世界掉落物::快照获取(std::int32_t index) const
    {
        //越界返回空
        if (index < 0 || index >= 容量())
            return 掉落实体{};
        return 实体[index];
    }
}
