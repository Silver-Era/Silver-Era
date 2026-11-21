#include "世界/区块数据.h"

namespace Sliver_Era
{
    namespace
    {
        // 单轴局部坐标是否落在区块内
        bool 局部坐标合法(std::int32_t value)
        {
            return value >= 0 && value < 区块边长;
        }
    }

    区块数据::区块数据(std::int32_t chunk_x, std::int32_t chunk_y, std::int32_t chunk_z)
    {
        // 记录区块坐标，方块数组由默认成员初始化保持全空气
        区块坐标[0] = chunk_x;
        区块坐标[1] = chunk_y;
        区块坐标[2] = chunk_z;
    }

    void 区块数据::坐标设置(std::int32_t chunk_x, std::int32_t chunk_y, std::int32_t chunk_z)
    {
        区块坐标[0] = chunk_x;
        区块坐标[1] = chunk_y;
        区块坐标[2] = chunk_z;
    }

    std::int32_t 区块数据::坐标X(void) const
    {
        return 区块坐标[0];
    }

    std::int32_t 区块数据::坐标Y(void) const
    {
        return 区块坐标[1];
    }

    std::int32_t 区块数据::坐标Z(void) const
    {
        return 区块坐标[2];
    }

    方块类型 区块数据::方块获取(std::int32_t x, std::int32_t y, std::int32_t z) const
    {
        // 计算线性索引
        const std::int32_t index = 索引获取(x, y, z);
        // 越界按空气处理
        if (index < 0)
            return 方块类型::空气;
        return 方块[static_cast<std::size_t>(index)];
    }

    bool 区块数据::方块设置(std::int32_t x, std::int32_t y, std::int32_t z, 方块类型 type)
    {
        // 计算线性索引
        const std::int32_t index = 索引获取(x, y, z);
        // 越界拒绝写入
        if (index < 0)
            return false;
        方块[static_cast<std::size_t>(index)] = type;
        return true;
    }

    void 区块数据::填充(方块类型 type)
    {
        方块.fill(type);
    }

    bool 区块数据::是否全空(void) const
    {
        // 逐个比对，遇到非空气即可判定
        for (const 方块类型 type : 方块)
        {
            // 存在非空气方块
            if (type != 方块类型::空气)
                return false;
        }
        return true;
    }

    std::int32_t 区块数据::非空气数量(void) const
    {
        // 累计非空气方块
        std::int32_t count = 0;
        for (const 方块类型 type : 方块)
        {
            // 非空气计入
            if (type != 方块类型::空气)
                ++count;
        }
        return count;
    }

    std::int32_t 区块数据::索引获取(std::int32_t x, std::int32_t y, std::int32_t z)
    {
        // 任一轴越界则无索引
        if (!局部坐标合法(x) || !局部坐标合法(y) || !局部坐标合法(z))
            return -1;
        return x + z * 区块边长 + y * 区块边长 * 区块边长;
    }

    bool 区块数据::坐标获取(std::int32_t index, std::int32_t& x, std::int32_t& y, std::int32_t& z)
    {
        // 索引越界拒绝
        if (index < 0 || index >= 区块体积)
            return false;
        // 低位为 X，其次 Z，高位为 Y
        x = index % 区块边长;
        const std::int32_t rest = index / 区块边长;
        z = rest % 区块边长;
        y = rest / 区块边长;
        return true;
    }

    const std::array<方块类型, 区块体积>& 区块数据::方块数组(void) const
    {
        return 方块;
    }
}
