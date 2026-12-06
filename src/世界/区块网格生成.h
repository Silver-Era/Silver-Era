#pragma once

#include <cstdint>
#include <functional>

#include "Engine/EngineFoundation/src/loader/assets/Mesh_Loader/网格加载器.h"
#include "区块数据.h"

namespace Sliver_Era
{
    /*
    方块查询
    按世界方块坐标返回方块类型；未加载区域应返回空气。
    仅在邻居超出当前区块时调用。
    */
    using 方块查询 = std::function<方块类型(std::int32_t x, std::int32_t y, std::int32_t z)>;

    /*
    区块网格生成
    六向面剔除：邻居为固体方块时不生成该面；区块外邻居由 query 决定。
    data 会先清空；空区块输出空网格。顶点坐标为区块内局部坐标。
    */
    void 区块网格生成(const 区块数据& chunk, const 方块查询& query, SilverEngine::Mesh_Data& data);

    // 无邻接查询版本：区块外一律按空气
    void 区块网格生成(const 区块数据& chunk, SilverEngine::Mesh_Data& data);

    /*
    区块网格生成自检
    校验单方块、相邻剔除、空区块、全实心外表面与索引绕序。
    */
    bool 区块网格自检运行(void);
}
