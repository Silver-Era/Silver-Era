#include "Gameplay/资源/资源点.h"

#include <cstdint>

#include "Foundation/玩法参数/玩法参数.h"
#include "Foundation/运行日志/运行日志.h"
#include "World/地形/地形网格.h"

namespace SilverEra
{
    namespace
    {
        //列哈希归一化到 0..1（确定性）
        float 列哈希单位(std::uint64_t seed, std::int32_t x, std::int32_t z)
        {
            std::uint64_t mix = seed ^ 0x2545F4914F6CDD1Dull;
            mix ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(x))
                * 0x9E3779B97F4A7C15ull;
            mix ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(z))
                * 0xC2B2AE3D27D4EB4Full;
            mix ^= mix >> 33;
            mix *= 0xff51afd7ed558ccdull;
            mix ^= mix >> 33;
            return static_cast<float>(mix % 1000003ull) / 1000003.0f;
        }

        /*
        自检项检查
        条件不成立时记录失败项名称并返回假。
        */
        bool 检查(bool condition, const char* name)
        {
            //失败项单独留痕
            if (!condition)
                日志错误("资源点自检：{} 失败", name);
            return condition;
        }
    }

    const char* 资源类型名称(资源类型 type)
    {
        switch (type)
        {
        case 资源类型::树木:
            return "树木";
        case 资源类型::石矿:
            return "石矿";
        case 资源类型::草簇:
            return "草簇";
        }
        return "未知";
    }

    const char* 工具类型名称(工具类型 tool)
    {
        switch (tool)
        {
        case 工具类型::徒手:
            return "徒手";
        case 工具类型::镐:
            return "镐";
        case 工具类型::斧:
            return "斧";
        }
        return "未知";
    }

    float 采集耗时(资源类型 type, 工具类型 tool)
    {
        switch (type)
        {
        case 资源类型::树木:
            //树木仅徒手与斧可采
            if (tool == 工具类型::斧)
                return 0.8f;
            return tool == 工具类型::徒手 ? 2.0f : 0.0f;
        case 资源类型::石矿:
            //石矿仅镐可采
            return tool == 工具类型::镐 ? 1.5f : 0.0f;
        case 资源类型::草簇:
            return tool == 工具类型::斧 ? 0.4f : 0.6f;
        }
        return 0.0f;
    }

    工具类型 推荐工具(资源类型 type)
    {
        switch (type)
        {
        case 资源类型::树木:
            return 工具类型::斧;
        case 资源类型::石矿:
            return 工具类型::镐;
        case 资源类型::草簇:
            return 工具类型::徒手;
        }
        return 工具类型::徒手;
    }

    掉落表 资源掉落获取(资源类型 type)
    {
        //空表
        掉落表 table{};
        switch (type)
        {
        case 资源类型::树木:
            table.项[0] = { 物品类型::木材, 3 };
            table.数量 = 1;
            break;
        case 资源类型::石矿:
            table.项[0] = { 物品类型::石料, 3 };
            table.项[1] = { 物品类型::砂砾, 1 };
            table.数量 = 2;
            break;
        case 资源类型::草簇:
            table.项[0] = { 物品类型::纤维, 2 };
            table.数量 = 1;
            break;
        }
        return table;
    }

    bool 资源点生成(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z, 资源点& out)
    {
        //列哈希决定是否存在与类型（阈值取自玩法参数）
        const 玩法参数表& params = 玩法参数获取();
        const float unit = 列哈希单位(seed, world_x, world_z);
        if (unit >= params.资源点生成概率)
            return false;

        //资源点
        资源点 point;
        if (unit < params.石矿概率上限)
            point.类型 = 资源类型::石矿;
        else if (unit < params.树木概率上限)
            point.类型 = 资源类型::树木;
        else
            point.类型 = 资源类型::草簇;
        point.列X = world_x;
        point.列Z = world_z;
        point.高度 = 地形顶面高度(seed, world_x, world_z);
        //水下与贴水面低滩不生成资源点，避免海底长树
        if (point.高度 <= params.地形海平面 + 0.5f)
            return false;

        out = point;
        return true;
    }

    bool 资源点自检运行(void)
    {
        bool ok = true;
        const std::uint64_t seed = 20261212;

        //确定性：同列结果一致
        资源点 first;
        资源点 second;
        const bool exists = 资源点生成(seed, 5, -3, first);
        ok = 检查(资源点生成(seed, 5, -3, second) == exists && first.类型 == second.类型,
            "同列生成结果确定") && ok;
        ok = 检查(资源点生成(seed, 5, -3, second) == exists
            && first.高度 == second.高度, "同列高度一致") && ok;

        //分布：一段区域内三类型均出现，且存在空列
        std::int32_t counts[3] = { 0, 0, 0 };
        std::int32_t empty = 0;
        for (std::int32_t x = -40; x < 40; ++x)
            for (std::int32_t z = -40; z < 40; ++z)
            {
                资源点 point;
                if (!资源点生成(seed, x, z, point))
                {
                    ++empty;
                    continue;
                }
                counts[static_cast<std::int32_t>(point.类型)]++;
            }
        ok = 检查(counts[0] > 0 && counts[1] > 0 && counts[2] > 0, "三类资源点均出现") && ok;
        ok = 检查(empty > 0, "存在无资源点的列") && ok;

        //掉落表与采集耗时
        const 掉落表 wood = 资源掉落获取(资源类型::树木);
        ok = 检查(wood.数量 == 1 && wood.项[0].物品 == 物品类型::木材 && wood.项[0].数量 == 3,
            "树木掉落木材三") && ok;
        ok = 检查(资源掉落获取(资源类型::石矿).数量 == 2, "石矿掉落两项") && ok;
        ok = 检查(采集耗时(资源类型::树木, 工具类型::镐) == 0.0f, "石料工具不可采木") && ok;
        ok = 检查(采集耗时(资源类型::石矿, 工具类型::镐) > 0.0f, "镐可采石矿") && ok;
        ok = 检查(推荐工具(资源类型::石矿) == 工具类型::镐, "石矿推荐镐") && ok;

        日志信息("资源点自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
