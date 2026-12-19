#include "World/地形/地形网格.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <fstream>

#include "Engine/EngineFoundation/src/detail/methods/路径字符串转换.h"
#include "Engine/EngineFoundation/src/log/日志系统运行包.h"

#include "Foundation/资产路径/资产路径.h"
#include "Foundation/运行日志/运行日志.h"
#include "World/地形/地形生成.h"

namespace SilverEra
{
    namespace
    {
        //格点数量（每边比列数多一）
        constexpr std::int32_t 格点数 = 区块边长 + 1;

        /*
        格点表面高度
        取格点周围四列地表顶面高度的平均值，使相邻区块共用同一顶点高度而天然连续。
        */
        float 格点高度(std::uint64_t seed, std::int32_t grid_x, std::int32_t grid_z)
        {
            const float h00 = 地形顶面高度(seed, grid_x - 1, grid_z - 1);
            const float h10 = 地形顶面高度(seed, grid_x, grid_z - 1);
            const float h01 = 地形顶面高度(seed, grid_x - 1, grid_z);
            const float h11 = 地形顶面高度(seed, grid_x, grid_z);
            return (h00 + h10 + h01 + h11) * 0.25f;
        }

        //碰撞网格缓存目录（<exe>/cache/terrain）
        std::filesystem::path 碰撞网格目录(void)
        {
            return 可执行文件目录() / L"cache" / L"terrain";
        }

        //碰撞网格文件名（区块坐标）
        std::string 碰撞网格文件名(const 区块坐标& key)
        {
            return "区块_" + std::to_string(key.x) + "_" + std::to_string(key.z) + ".obj";
        }

        /*
        自检项检查
        条件不成立时记录失败项名称并返回假。
        */
        bool 检查(bool condition, const char* name)
        {
            //失败项单独留痕
            if (!condition)
                日志错误("地形网格自检：{} 失败", name);
            return condition;
        }

        //浮点近似比较
        bool 近似(float left, float right, float epsilon)
        {
            return std::fabs(left - right) <= epsilon;
        }
    }

    std::int32_t 地形列高度(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z)
    {
        return 地形高度生成(seed, world_x, world_z);
    }

    float 地形顶面高度(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z)
    {
        return static_cast<float>(地形列高度(seed, world_x, world_z)) + 1.0f;
    }

    std::filesystem::path 地形网格资产路径(const 区块坐标& key)
    {
        return 资产路径(std::filesystem::path(L"meshes") / L"关卡"
            / SilverEngine::detail::string_to_path(碰撞网格文件名(key)));
    }

    void 地形网格生成(std::uint64_t seed, const 区块坐标& key, SilverEngine::Mesh_Data& data)
    {
        //先清空输出
        data.vertices.clear();
        data.indices.clear();

        //资产优先：同名 OBJ 存在即直接使用
        const std::filesystem::path asset = 地形网格资产路径(key);
        std::error_code error;
        if (std::filesystem::is_regular_file(asset, error))
        {
            const std::string asset_text = 路径文本(asset);
            if (SilverEngine::Mesh_Loader::load_obj(asset_text, data) && !data.indices.empty())
                return;
            //资产读取失败则回落生成
            data.vertices.clear();
            data.indices.clear();
            SilverEngine::logger.warn("地形网格：资产加载失败，改为程序生成 {}", asset_text);
        }

        //区块原点（世界列坐标）
        const std::int32_t origin_x = key.x * 区块边长;
        const std::int32_t origin_z = key.z * 区块边长;

        /*
        格点高度缓存（向外扩一圈）
        多算区块外一圈格点，使边界顶点的法线也能取到真实邻域高差，
        相邻区块共享同一世界坐标邻域，接缝处光照不再出现明暗断层。
        */
        constexpr std::int32_t 扩展格点数 = 格点数 + 2;
        float heights[扩展格点数][扩展格点数] = {};
        for (std::int32_t j = 0; j < 扩展格点数; ++j)
            for (std::int32_t i = 0; i < 扩展格点数; ++i)
                heights[i][j] = 格点高度(seed, origin_x + i - 1, origin_z + j - 1);

        //逐格点生成顶点（位置取区块局部坐标，法线由扩展邻域高差求得）
        data.vertices.reserve(格点数 * 格点数);
        for (std::int32_t j = 0; j < 格点数; ++j)
            for (std::int32_t i = 0; i < 格点数; ++i)
            {
                //扩展数组下标（区块格点 i,j 对应扩展下标 i+1,j+1）
                const std::int32_t ei = i + 1;
                const std::int32_t ej = j + 1;
                //相邻格点高度（含区块外一圈，保证接缝法线连续）
                const float left = heights[ei - 1][ej];
                const float right = heights[ei + 1][ej];
                const float back = heights[ei][ej - 1];
                const float front = heights[ei][ej + 1];

                //法线（Y 向上，按高差倾斜后归一）
                float normal[3] = { (left - right) * 0.5f, 1.0f, (back - front) * 0.5f };
                const float length = std::sqrt(normal[0] * normal[0] + normal[1] * normal[1]
                    + normal[2] * normal[2]);
                if (length > 0.0f)
                {
                    normal[0] /= length;
                    normal[1] /= length;
                    normal[2] /= length;
                }

                //顶点
                SilverEngine::Vertex vertex;
                vertex.position[0] = static_cast<float>(i);
                vertex.position[1] = heights[ei][ej];
                vertex.position[2] = static_cast<float>(j);
                vertex.uv[0] = static_cast<float>(i) / static_cast<float>(区块边长);
                vertex.uv[1] = static_cast<float>(j) / static_cast<float>(区块边长);
                vertex.normal[0] = normal[0];
                vertex.normal[1] = normal[1];
                vertex.normal[2] = normal[2];
                data.vertices.push_back(vertex);
            }

        //逐格生成两个三角面（双面索引：不依赖管线剔除方向）
        data.indices.reserve(区块边长 * 区块边长 * 6 * 2);
        for (std::int32_t j = 0; j < 区块边长; ++j)
            for (std::int32_t i = 0; i < 区块边长; ++i)
            {
                const std::uint32_t v00 = static_cast<std::uint32_t>(j * 格点数 + i);
                const std::uint32_t v10 = v00 + 1;
                const std::uint32_t v01 = v00 + 格点数;
                const std::uint32_t v11 = v01 + 1;
                //正向
                data.indices.insert(data.indices.end(), { v00, v01, v11 });
                data.indices.insert(data.indices.end(), { v00, v11, v10 });
                //反向（背面）
                data.indices.insert(data.indices.end(), { v11, v01, v00 });
                data.indices.insert(data.indices.end(), { v10, v11, v00 });
            }
    }

    std::string 碰撞网格落盘(const 区块坐标& key, const SilverEngine::Mesh_Data& data)
    {
        //空网格无需落盘
        if (data.vertices.empty() || data.indices.empty())
            return {};

        //目录确保
        const std::filesystem::path directory = 碰撞网格目录();
        if (!目录确保(directory))
            return {};

        //目标文件
        const std::filesystem::path file = directory
            / SilverEngine::detail::string_to_path(碰撞网格文件名(key));

        //世界坐标偏移（碰撞体无变换，顶点须为世界坐标）
        const float offset_x = static_cast<float>(key.x * 区块边长);
        const float offset_z = static_cast<float>(key.z * 区块边长);

        //写入 OBJ
        std::ofstream stream(file, std::ios::binary);
        if (!stream.is_open())
        {
            SilverEngine::logger.error("地形网格：碰撞网格写入失败 {}", 路径文本(file));
            return {};
        }
        for (const SilverEngine::Vertex& vertex : data.vertices)
            stream << "v " << (vertex.position[0] + offset_x) << ' ' << vertex.position[1]
                << ' ' << (vertex.position[2] + offset_z) << '\n';
        for (const SilverEngine::Vertex& vertex : data.vertices)
            stream << "vn " << vertex.normal[0] << ' ' << vertex.normal[1] << ' '
                << vertex.normal[2] << '\n';
        for (std::size_t index = 0; index + 2 < data.indices.size(); index += 3)
        {
            const std::uint32_t a = data.indices[index] + 1;
            const std::uint32_t b = data.indices[index + 1] + 1;
            const std::uint32_t c = data.indices[index + 2] + 1;
            stream << "f " << a << "//" << a << ' ' << b << "//" << b << ' ' << c << "//" << c
                << '\n';
        }
        if (!stream)
            return {};

        return 路径文本(file);
    }

    bool 地形网格自检运行(void)
    {
        bool ok = true;

        //列高度范围与确定性
        const std::uint64_t seed = 20261212;
        const std::int32_t height = 地形列高度(seed, 3, -7);
        ok = 检查(height >= 地形高度最小 && height <= 地形高度最大, "列高度在合法区间") && ok;
        ok = 检查(地形列高度(seed, 3, -7) == height, "列高度确定") && ok;
        ok = 检查(近似(地形顶面高度(seed, 3, -7), static_cast<float>(height) + 1.0f, 1e-6f),
            "顶面高度为列高度加一") && ok;

        //地形起伏与类型覆盖：大范围采样（跨多个地貌单元）
        std::int32_t lowest = 地形高度最大;
        std::int32_t highest = 地形高度最小;
        std::int32_t mountain_columns = 0;
        std::int32_t valley_columns = 0;
        std::int32_t type_counts[16] = {};
        std::int32_t plain_low = 地形高度最大;
        std::int32_t plain_high = 地形高度最小;
        std::int32_t peak_x = 0;
        std::int32_t peak_z = 0;
        std::int32_t pit_x = 0;
        std::int32_t pit_z = 0;
        //相邻采样列（步长 4）的高度差统计：衡量地形渐变是否平顺
        double adjacent_sum = 0.0;
        std::int32_t adjacent_count = 0;
        std::int32_t adjacent_max = 0;
        float temp_min = 1.0f;
        float temp_max = 0.0f;
        float moist_min = 1.0f;
        float moist_max = 0.0f;
        for (std::int32_t z = -256; z < 256; z += 4)
            for (std::int32_t x = -256; x < 256; x += 4)
            {
                const 地形列 column = 地形列生成(seed, x, z);
                const std::int32_t sample = static_cast<std::int32_t>(std::lround(column.高度));
                lowest = std::min(lowest, sample);
                highest = std::max(highest, sample);
                if (sample == highest)
                {
                    peak_x = x;
                    peak_z = z;
                }
                if (sample == lowest)
                {
                    pit_x = x;
                    pit_z = z;
                }
                //高山：明显高于丘陵层的列
                if (sample >= 20)
                    ++mountain_columns;
                //谷地：贴近最低层的列
                if (sample <= 6)
                    ++valley_columns;
                ++type_counts[static_cast<std::size_t>(column.类型)];
                temp_min = std::min(temp_min, column.温度);
                temp_max = std::max(temp_max, column.温度);
                moist_min = std::min(moist_min, column.湿度);
                moist_max = std::max(moist_max, column.湿度);
                //平原必须足够平坦（避免全局噪声把平地也做凹凸）
                if (column.类型 == 地形类型::平原)
                {
                    plain_low = std::min(plain_low, sample);
                    plain_high = std::max(plain_high, sample);
                }
                //与左 / 后邻列的高度差（4 格步长）
                const std::int32_t left_sample = static_cast<std::int32_t>(
                    std::lround(地形列生成(seed, x - 4, z).高度));
                const std::int32_t back_sample = static_cast<std::int32_t>(
                    std::lround(地形列生成(seed, x, z - 4).高度));
                for (const std::int32_t diff : { std::abs(sample - left_sample),
                    std::abs(sample - back_sample) })
                {
                    adjacent_sum += static_cast<double>(diff);
                    ++adjacent_count;
                    adjacent_max = std::max(adjacent_max, diff);
                }
            }
        //类型覆盖统计
        std::int32_t covered = 0;
        for (const std::int32_t count : type_counts)
        {
            if (count > 0)
                ++covered;
        }
        const double adjacent_avg = adjacent_count > 0 ? adjacent_sum / adjacent_count : 0.0;
        日志信息("地形网格自检：高度 {}..{}（最高列 {}，{}；最低列 {}，{}），类型覆盖 {}/16，平原高度 {}..{}，相邻高差均值 {:.2f} 最大 {}",
            lowest, highest, peak_x, peak_z, pit_x, pit_z, covered, plain_low, plain_high,
            adjacent_avg, adjacent_max);
        日志信息("地形网格自检：温度 {:.2f}..{:.2f} 湿度 {:.2f}..{:.2f}",
            temp_min, temp_max, moist_min, moist_max);
        日志信息("地形网格自检：海洋 {} 浅海 {} 沙滩 {} 平原 {} 丘陵 {} 山地 {} 高山 {} 雪峰 {} 盆地 {} 深谷 {} 河谷 {} 高原 {} 荒漠 {} 湿地 {} 苔原 {} 冰原 {}",
            type_counts[0], type_counts[1], type_counts[2], type_counts[3], type_counts[4],
            type_counts[5], type_counts[6], type_counts[7], type_counts[8], type_counts[9],
            type_counts[10], type_counts[11], type_counts[12], type_counts[13], type_counts[14],
            type_counts[15]);
        ok = 检查(highest - lowest >= 60, "地形存在明显起伏") && ok;
        ok = 检查(covered >= 14, "覆盖至少 14 种地形") && ok;
        ok = 检查(type_counts[0] > 0 && type_counts[1] > 0, "存在海洋与浅海") && ok;
        ok = 检查(type_counts[12] > 0 && type_counts[13] > 0 && type_counts[14] > 0
            && type_counts[15] > 0, "存在荒漠/湿地/苔原/冰原") && ok;
        ok = 检查(plain_high - plain_low <= 5, "平原足够平坦") && ok;
        ok = 检查(mountain_columns >= 64 && valley_columns >= 64, "存在高山与谷地") && ok;
        ok = 检查(adjacent_avg <= 2.5, "相邻列高度渐变平顺") && ok;

        //网格规模与法线
        const 区块坐标 key{ 0, 0, 0 };
        SilverEngine::Mesh_Data data;
        地形网格生成(seed, key, data);
        ok = 检查(data.vertices.size() == static_cast<std::size_t>(格点数 * 格点数),
            "顶点数为格点数平方") && ok;
        ok = 检查(data.indices.size() == static_cast<std::size_t>(区块边长 * 区块边长 * 12),
            "索引数为双面三角面") && ok;
        //法线归一且朝上
        bool normal_ok = !data.vertices.empty();
        for (const SilverEngine::Vertex& vertex : data.vertices)
        {
            const float length = std::sqrt(vertex.normal[0] * vertex.normal[0]
                + vertex.normal[1] * vertex.normal[1] + vertex.normal[2] * vertex.normal[2]);
            if (!近似(length, 1.0f, 1e-3f) || vertex.normal[1] <= 0.0f)
            {
                normal_ok = false;
                break;
            }
        }
        ok = 检查(normal_ok, "法线归一且朝上") && ok;

        //相邻区块接缝高度一致（实际网格顶点比对）
        const 区块坐标 右邻{ 1, 0, 0 };
        SilverEngine::Mesh_Data 右数据;
        地形网格生成(seed, 右邻, 右数据);
        bool 接缝一致 = !data.vertices.empty() && 右数据.vertices.size() == data.vertices.size();
        if (接缝一致)
        {
            for (std::int32_t j = 0; j < 格点数; ++j)
            {
                const float left_height = data.vertices[static_cast<std::size_t>(j * 格点数 + (格点数 - 1))].position[1];
                const float right_height = 右数据.vertices[static_cast<std::size_t>(j * 格点数)].position[1];
                if (!近似(left_height, right_height, 1e-6f))
                {
                    接缝一致 = false;
                    break;
                }
            }
        }
        ok = 检查(接缝一致, "接缝高度一致") && ok;

        //碰撞网格落盘
        const std::string path = 碰撞网格落盘(key, data);
        ok = 检查(!path.empty() && std::filesystem::is_regular_file(文本路径(path)),
            "碰撞网格落盘") && ok;

        日志信息("地形网格自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
