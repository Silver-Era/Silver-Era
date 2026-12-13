#include "Gameplay/物品/物品栏.h"

namespace SilverEra
{
    void 物品栏::清空(void)
    {
        //清空全部物理格，保留当前格数
        for (std::int32_t index = 0; index < 物品栏格数; ++index)
        {
            格子[index].物品 = 物品类型::无;
            格子[index].数量 = 0;
        }
        选中 = 0;
    }

    void 物品栏::格数设置(std::int32_t count)
    {
        //钳制到 1..物品栏格数
        if (count < 1)
            count = 1;
        if (count > 物品栏格数)
            count = 物品栏格数;
        //缩小后超出范围的物品丢弃
        for (std::int32_t index = count; index < 物品栏格数; ++index)
            格子[index] = 物品格{};
        槽数 = count;
        //选中格不得越界
        if (选中 >= 槽数)
            选中 = 0;
    }

    std::int32_t 物品栏::格数(void) const
    {
        return 槽数;
    }

    std::uint32_t 物品栏::添加(物品类型 type, std::uint32_t count)
    {
        //「无」或零数量不处理
        if (type == 物品类型::无 || count == 0)
            return 0;

        std::uint32_t remaining = count;

        //先补同物品未满堆叠
        for (std::int32_t index = 0; index < 槽数 && remaining > 0; ++index)
        {
            if (格子[index].物品 != type || 格子[index].数量 >= 物品堆叠上限)
                continue;
            const std::uint32_t space = 物品堆叠上限 - 格子[index].数量;
            const std::uint32_t move = space < remaining ? space : remaining;
            格子[index].数量 += move;
            remaining -= move;
        }

        //再占用空格
        for (std::int32_t index = 0; index < 槽数 && remaining > 0; ++index)
        {
            if (格子[index].数量 != 0)
                continue;
            const std::uint32_t move = 物品堆叠上限 < remaining ? 物品堆叠上限 : remaining;
            格子[index].物品 = type;
            格子[index].数量 = move;
            remaining -= move;
        }

        return count - remaining;
    }

    std::uint32_t 物品栏::移除(物品类型 type, std::uint32_t count)
    {
        //「无」或零数量不处理
        if (type == 物品类型::无 || count == 0)
            return 0;

        std::uint32_t remaining = count;

        //逐格扣减，归零即清空
        for (std::int32_t index = 0; index < 槽数 && remaining > 0; ++index)
        {
            if (格子[index].物品 != type || 格子[index].数量 == 0)
                continue;
            const std::uint32_t take = 格子[index].数量 < remaining
                ? 格子[index].数量 : remaining;
            格子[index].数量 -= take;
            remaining -= take;
            //该格已空
            if (格子[index].数量 == 0)
                格子[index].物品 = 物品类型::无;
        }

        return count - remaining;
    }

    std::uint32_t 物品栏::数量获取(物品类型 type) const
    {
        //「无」不计数
        if (type == 物品类型::无)
            return 0;

        std::uint32_t total = 0;
        for (std::int32_t index = 0; index < 槽数; ++index)
        {
            if (格子[index].物品 == type)
                total += 格子[index].数量;
        }
        return total;
    }

    物品格 物品栏::格子获取(std::int32_t index) const
    {
        //越界返回空格
        if (index < 0 || index >= 槽数)
            return 物品格{};
        return 格子[index];
    }

    void 物品栏::格子设置(std::int32_t index, 物品类型 item, std::uint32_t count)
    {
        //越界忽略
        if (index < 0 || index >= 槽数)
            return;
        //无效物品或零数量清空
        if (item == 物品类型::无 || count == 0)
        {
            格子[index] = 物品格{};
            return;
        }
        格子[index].物品 = item;
        格子[index].数量 = count > 物品堆叠上限 ? 物品堆叠上限 : count;
    }

    物品格 物品栏::选中格子获取(void) const
    {
        return 格子获取(选中);
    }

    std::int32_t 物品栏::已用格数(void) const
    {
        std::int32_t used = 0;
        for (std::int32_t index = 0; index < 槽数; ++index)
        {
            if (格子[index].数量 > 0)
                ++used;
        }
        return used;
    }

    void 物品栏::选中设置(std::int32_t index)
    {
        //越界忽略
        if (index < 0 || index >= 槽数)
            return;
        选中 = index;
    }

    void 物品栏::选中循环(std::int32_t delta)
    {
        //按格数回绕，负数补正
        std::int32_t next = (选中 + delta) % 槽数;
        if (next < 0)
            next += 槽数;
        选中 = next;
    }

    std::int32_t 物品栏::选中获取(void) const
    {
        return 选中;
    }
}
