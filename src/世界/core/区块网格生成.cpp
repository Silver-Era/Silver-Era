#include "世界/区块网格生成.h"

namespace Sliver_Era
{
    namespace
    {
        /*
        方块面
        偏移为邻居方向，角点为相对方块最小角的四角（逆时针，外侧可见）。
        */
        struct 方块面
        {
            // 邻居方向
            std::int32_t 偏移[3];
            // 面法线
            float 法线[3];
            // 四个角点
            float 角点[4][3];
            // 四个角点的 UV
            float 紫外线[4][2];
        };

        // 六个面：+X / -X / +Y / -Y / +Z / -Z
        constexpr 方块面 面表[6] = {
            { { 1, 0, 0 }, { 1.0f, 0.0f, 0.0f },
                { { 1.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f }, { 1.0f, 1.0f, 1.0f }, { 1.0f, 0.0f, 1.0f } },
                { { 0.0f, 1.0f }, { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f } } },
            { { -1, 0, 0 }, { -1.0f, 0.0f, 0.0f },
                { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f, 1.0f }, { 0.0f, 1.0f, 0.0f } },
                { { 0.0f, 1.0f }, { 1.0f, 1.0f }, { 1.0f, 0.0f }, { 0.0f, 0.0f } } },
            { { 0, 1, 0 }, { 0.0f, 1.0f, 0.0f },
                { { 0.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 0.0f } },
                { { 0.0f, 1.0f }, { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f } } },
            { { 0, -1, 0 }, { 0.0f, -1.0f, 0.0f },
                { { 0.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, 1.0f } },
                { { 0.0f, 1.0f }, { 1.0f, 1.0f }, { 1.0f, 0.0f }, { 0.0f, 0.0f } } },
            { { 0, 0, 1 }, { 0.0f, 0.0f, 1.0f },
                { { 0.0f, 0.0f, 1.0f }, { 1.0f, 0.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, { 0.0f, 1.0f, 1.0f } },
                { { 0.0f, 1.0f }, { 1.0f, 1.0f }, { 1.0f, 0.0f }, { 0.0f, 0.0f } } },
            { { 0, 0, -1 }, { 0.0f, 0.0f, -1.0f },
                { { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 1.0f, 1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } },
                { { 1.0f, 1.0f }, { 1.0f, 0.0f }, { 0.0f, 0.0f }, { 0.0f, 1.0f } } }
        };

        // 单轴局部坐标是否落在区块内
        bool 局部坐标合法(std::int32_t value)
        {
            return value >= 0 && value < 区块边长;
        }
    }

    void 区块网格生成(const 区块数据& chunk, const 方块查询& query, SilverEngine::Mesh_Data& data)
    {
        data.vertices.clear();
        data.indices.clear();

        // 区块原点（世界方块坐标）
        const std::int32_t origin_x = chunk.坐标X() * 区块边长;
        const std::int32_t origin_y = chunk.坐标Y() * 区块边长;
        const std::int32_t origin_z = chunk.坐标Z() * 区块边长;

        for (std::int32_t y = 0; y < 区块边长; ++y)
            for (std::int32_t z = 0; z < 区块边长; ++z)
                for (std::int32_t x = 0; x < 区块边长; ++x)
                {
                    // 非固体方块不生成几何体
                    if (!方块类型是固体(chunk.方块获取(x, y, z)))
                        continue;

                    for (const 方块面& face : 面表)
                    {
                        // 邻居局部坐标
                        const std::int32_t nx = x + face.偏移[0];
                        const std::int32_t ny = y + face.偏移[1];
                        const std::int32_t nz = z + face.偏移[2];

                        // 邻居固体则剔除该面
                        方块类型 neighbour = 方块类型::空气;
                        if (局部坐标合法(nx) && 局部坐标合法(ny) && 局部坐标合法(nz))
                            neighbour = chunk.方块获取(nx, ny, nz);
                        else if (query)
                            neighbour = query(origin_x + nx, origin_y + ny, origin_z + nz);
                        if (方块类型是固体(neighbour))
                            continue;

                        // 追加四个角点
                        const std::uint32_t base = static_cast<std::uint32_t>(data.vertices.size());
                        for (int corner = 0; corner < 4; ++corner)
                        {
                            SilverEngine::Vertex vertex{};
                            vertex.position[0] = static_cast<float>(x) + face.角点[corner][0];
                            vertex.position[1] = static_cast<float>(y) + face.角点[corner][1];
                            vertex.position[2] = static_cast<float>(z) + face.角点[corner][2];
                            vertex.uv[0] = face.紫外线[corner][0];
                            vertex.uv[1] = face.紫外线[corner][1];
                            vertex.normal[0] = face.法线[0];
                            vertex.normal[1] = face.法线[1];
                            vertex.normal[2] = face.法线[2];
                            data.vertices.push_back(vertex);
                        }

                        // 两个三角形（逆时针，外侧可见）
                        data.indices.push_back(base);
                        data.indices.push_back(base + 1);
                        data.indices.push_back(base + 2);
                        data.indices.push_back(base);
                        data.indices.push_back(base + 2);
                        data.indices.push_back(base + 3);
                    }
                }
    }

    void 区块网格生成(const 区块数据& chunk, SilverEngine::Mesh_Data& data)
    {
        区块网格生成(chunk, 方块查询{}, data);
    }
}
