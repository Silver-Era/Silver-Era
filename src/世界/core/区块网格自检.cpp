#include "世界/区块网格生成.h"

#include "世界/区块数据.h"
#include "世界/体素类型.h"
#include "框架/运行日志.h"

namespace Sliver_Era
{
    namespace
    {
        /*
        自检项检查
        条件不成立时记录失败项名称并返回假。
        */
        bool 检查(bool condition, const char* name)
        {
            // 失败项单独留痕
            if (!condition)
                日志错误("区块网格自检：{} 失败", name);
            return condition;
        }

        // 面数对应的顶点与索引数量是否匹配
        bool 面数匹配(const SilverEngine::Mesh_Data& data, std::size_t faces)
        {
            return data.vertices.size() == faces * 4 && data.indices.size() == faces * 6;
        }

        // 索引全部落在顶点范围内，且每个三角形绕序与法线一致
        bool 绕序合法(const SilverEngine::Mesh_Data& data)
        {
            for (std::size_t index = 0; index + 2 < data.indices.size(); index += 3)
            {
                // 索引越界
                if (data.indices[index] >= data.vertices.size()
                    || data.indices[index + 1] >= data.vertices.size()
                    || data.indices[index + 2] >= data.vertices.size())
                    return false;

                const SilverEngine::Vertex& a = data.vertices[data.indices[index]];
                const SilverEngine::Vertex& b = data.vertices[data.indices[index + 1]];
                const SilverEngine::Vertex& c = data.vertices[data.indices[index + 2]];

                // 两条边
                const float edge1[3] = {
                    b.position[0] - a.position[0],
                    b.position[1] - a.position[1],
                    b.position[2] - a.position[2] };
                const float edge2[3] = {
                    c.position[0] - a.position[0],
                    c.position[1] - a.position[1],
                    c.position[2] - a.position[2] };

                // 叉积
                const float cross[3] = {
                    edge1[1] * edge2[2] - edge1[2] * edge2[1],
                    edge1[2] * edge2[0] - edge1[0] * edge2[2],
                    edge1[0] * edge2[1] - edge1[1] * edge2[0] };

                // 叉积应与顶点法线同向
                const float dot = cross[0] * a.normal[0] + cross[1] * a.normal[1] + cross[2] * a.normal[2];
                if (!(dot > 0.0f))
                    return false;
            }
            return true;
        }
    }

    bool 区块网格自检运行(void)
    {
        bool ok = true;
        SilverEngine::Mesh_Data data;

        // 空区块：输出空网格
        区块数据 empty{};
        区块网格生成(empty, data);
        ok = 检查(data.vertices.empty() && data.indices.empty(), "空区块输出空网格") && ok;

        // 单方块：六面，24 顶点 / 36 索引
        区块数据 single{};
        single.方块设置(0, 0, 0, 方块类型::石);
        区块网格生成(single, data);
        ok = 检查(面数匹配(data, 6), "单方块六面") && ok;
        ok = 检查(绕序合法(data), "单方块绕序与法线一致") && ok;

        // 相邻两方块：共面剔除，10 面
        区块数据 pair{};
        pair.方块设置(0, 0, 0, 方块类型::石);
        pair.方块设置(1, 0, 0, 方块类型::石);
        区块网格生成(pair, data);
        ok = 检查(面数匹配(data, 10), "相邻方块剔除共面") && ok;
        ok = 检查(绕序合法(data), "相邻方块绕序与法线一致") && ok;

        // 16³ 全实心：仅外表面 6 × 256 面
        区块数据 solid{};
        solid.填充(方块类型::石);
        区块网格生成(solid, data);
        ok = 检查(面数匹配(data, 6 * 256), "全实心仅外表面") && ok;
        ok = 检查(绕序合法(data), "全实心绕序与法线一致") && ok;

        // 邻接查询：区块边界外的邻居为固体时剔除该面（-X 面）
        区块数据 edge{};
        edge.方块设置(0, 5, 5, 方块类型::石);
        const 方块查询 solid_query = [](std::int32_t, std::int32_t, std::int32_t)
        {
            return 方块类型::石;
        };
        区块网格生成(edge, solid_query, data);
        ok = 检查(面数匹配(data, 5), "邻接固体剔除区块外面") && ok;

        // 邻接查询：外部为空气时保留六面
        const 方块查询 air_query = [](std::int32_t, std::int32_t, std::int32_t)
        {
            return 方块类型::空气;
        };
        区块网格生成(edge, air_query, data);
        ok = 检查(面数匹配(data, 6), "邻接空气保留六面") && ok;

        // 水不生成几何体
        区块数据 water{};
        water.填充(方块类型::水);
        区块网格生成(water, data);
        ok = 检查(data.vertices.empty() && data.indices.empty(), "水不生成几何体") && ok;

        日志信息("区块网格自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
