#include "世界/方块交互.h"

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
                日志错误("方块交互自检：{} 失败", name);
            return condition;
        }

        // 世界坐标 → 区块坐标（向下取整）
        std::int32_t 区块坐标取(std::int32_t value)
        {
            return value >= 0 ? value / 区块边长 : (value - 区块边长 + 1) / 区块边长;
        }

        // 世界坐标 → 区块内局部坐标
        std::int32_t 局部坐标取(std::int32_t value, std::int32_t chunk)
        {
            return value - chunk * 区块边长;
        }

        // 世界坐标取方块（区块未加载返回空气）
        方块类型 世界方块获取(const 区块管理器& world,
            std::int32_t x, std::int32_t y, std::int32_t z)
        {
            // 区块坐标与局部坐标
            const std::int32_t chunk_x = 区块坐标取(x);
            const std::int32_t chunk_y = 区块坐标取(y);
            const std::int32_t chunk_z = 区块坐标取(z);
            const 区块数据* chunk = world.区块获取(chunk_x, chunk_y, chunk_z);
            // 未加载视为空气
            if (chunk == nullptr)
                return 方块类型::空气;
            return chunk->方块获取(局部坐标取(x, chunk_x),
                局部坐标取(y, chunk_y), 局部坐标取(z, chunk_z));
        }
    }

    bool 方块破坏(区块管理器& world, std::int32_t x, std::int32_t y, std::int32_t z)
    {
        // 定位区块
        const std::int32_t chunk_x = 区块坐标取(x);
        const std::int32_t chunk_y = 区块坐标取(y);
        const std::int32_t chunk_z = 区块坐标取(z);
        区块数据* chunk = world.区块获取(chunk_x, chunk_y, chunk_z);
        // 区块未加载
        if (chunk == nullptr)
            return false;

        // 局部坐标
        const std::int32_t local_x = 局部坐标取(x, chunk_x);
        const std::int32_t local_y = 局部坐标取(y, chunk_y);
        const std::int32_t local_z = 局部坐标取(z, chunk_z);
        // 非固体无需破坏
        if (!方块类型是固体(chunk->方块获取(local_x, local_y, local_z)))
            return false;

        // 改为空气
        return chunk->方块设置(local_x, local_y, local_z, 方块类型::空气);
    }

    bool 方块放置(区块管理器& world, std::int32_t x, std::int32_t y, std::int32_t z,
        方块类型 type)
    {
        // 禁止放置空气
        if (type == 方块类型::空气)
            return false;

        // 定位区块
        const std::int32_t chunk_x = 区块坐标取(x);
        const std::int32_t chunk_y = 区块坐标取(y);
        const std::int32_t chunk_z = 区块坐标取(z);
        区块数据* chunk = world.区块获取(chunk_x, chunk_y, chunk_z);
        // 区块未加载
        if (chunk == nullptr)
            return false;

        // 局部坐标
        const std::int32_t local_x = 局部坐标取(x, chunk_x);
        const std::int32_t local_y = 局部坐标取(y, chunk_y);
        const std::int32_t local_z = 局部坐标取(z, chunk_z);
        // 目标必须为空气或水
        const 方块类型 current = chunk->方块获取(local_x, local_y, local_z);
        if (current != 方块类型::空气 && current != 方块类型::水)
            return false;

        // 写入方块
        return chunk->方块设置(local_x, local_y, local_z, type);
    }

    bool 命中破坏(区块管理器& world, const 射线命中& hit)
    {
        // 未命中不处理
        if (!hit.命中)
            return false;
        return 方块破坏(world, hit.x, hit.y, hit.z);
    }

    bool 命中放置(区块管理器& world, const 射线命中& hit, 方块类型 type)
    {
        // 未命中不处理
        if (!hit.命中)
            return false;
        return 方块放置(world, hit.x + hit.法向[0], hit.y + hit.法向[1],
            hit.z + hit.法向[2], type);
    }

    bool 交互自检运行(void)
    {
        bool ok = true;

        // 单方块世界
        区块管理器 world;
        区块数据* chunk = world.区块确保(0, 0, 0);
        ok = 检查(chunk != nullptr, "创建测试区块") && ok;
        if (chunk != nullptr)
            chunk->方块设置(2, 0, 0, 方块类型::石);

        // 世界查询
        const 方块查询 query = [](std::int32_t x, std::int32_t y, std::int32_t z)
        {
            return x == 2 && y == 0 && z == 0 ? 方块类型::石 : 方块类型::空气;
        };

        // 水平射线命中
        const float origin[3] = { 0.5f, 0.5f, 0.5f };
        const float dir[3] = { 1.0f, 0.0f, 0.0f };
        const 射线命中 hit = 方块射线检测(origin, dir, 10.0f, query);
        ok = 检查(hit.命中 && hit.x == 2 && hit.y == 0 && hit.z == 0, "水平命中坐标") && ok;
        ok = 检查(hit.法向[0] == -1 && hit.法向[1] == 0 && hit.法向[2] == 0, "水平命中法向") && ok;
        ok = 检查(hit.距离 > 1.4f && hit.距离 < 1.6f, "水平命中距离") && ok;

        // 垂直向下命中地面
        const 方块查询 ground_query = [](std::int32_t, std::int32_t y, std::int32_t)
        {
            return y == 0 ? 方块类型::石 : 方块类型::空气;
        };
        const float top[3] = { 0.5f, 3.5f, 0.5f };
        const float down[3] = { 0.0f, -1.0f, 0.0f };
        const 射线命中 ground = 方块射线检测(top, down, 10.0f, ground_query);
        ok = 检查(ground.命中 && ground.y == 0, "垂直命中地面") && ok;
        ok = 检查(ground.法向[1] == 1, "垂直命中法向 +Y") && ok;
        ok = 检查(ground.距离 > 2.4f && ground.距离 < 2.6f, "垂直命中距离") && ok;

        // 最大距离不足
        const 射线命中 short_ray = 方块射线检测(origin, dir, 1.0f, query);
        ok = 检查(!short_ray.命中, "距离不足未命中") && ok;

        // 空世界未命中
        const 方块查询 air_query = [](std::int32_t, std::int32_t, std::int32_t)
        {
            return 方块类型::空气;
        };
        ok = 检查(!方块射线检测(origin, dir, 10.0f, air_query).命中, "空世界未命中") && ok;

        // 负坐标世界
        区块管理器 negative;
        区块数据* left_chunk = negative.区块确保(-1, 0, 0);
        ok = 检查(left_chunk != nullptr, "创建负坐标区块") && ok;
        if (left_chunk != nullptr)
            left_chunk->方块设置(15, 0, 0, 方块类型::石);
        const 方块查询 negative_query = [&negative](std::int32_t x, std::int32_t y, std::int32_t z)
        {
            return 世界方块获取(negative, x, y, z);
        };
        const float negative_origin[3] = { -3.5f, 0.5f, 0.5f };
        const 射线命中 negative_hit = 方块射线检测(negative_origin, dir, 10.0f, negative_query);
        ok = 检查(negative_hit.命中 && negative_hit.x == -1, "负坐标命中") && ok;

        // 破坏与放置
        ok = 检查(命中破坏(world, hit), "破坏命中方块") && ok;
        ok = 检查(世界方块获取(world, 2, 0, 0) == 方块类型::空气, "破坏后为空气") && ok;
        ok = 检查(!命中破坏(world, hit), "重复破坏返回假") && ok;
        ok = 检查(命中放置(world, hit, 方块类型::草), "放置到命中相邻位") && ok;
        ok = 检查(世界方块获取(world, 1, 0, 0) == 方块类型::草, "放置方块存在") && ok;
        ok = 检查(!命中放置(world, hit, 方块类型::石), "重复放置返回假") && ok;

        // 水上放置
        if (chunk != nullptr)
            chunk->方块设置(5, 0, 5, 方块类型::水);
        ok = 检查(方块放置(world, 5, 0, 5, 方块类型::沙), "水中可放置") && ok;
        ok = 检查(世界方块获取(world, 5, 0, 5) == 方块类型::沙, "水中放置生效") && ok;

        // 未加载区块拒绝
        ok = 检查(!方块放置(world, 100, 0, 100, 方块类型::石), "未加载区块拒绝放置") && ok;
        ok = 检查(!方块破坏(world, 100, 0, 100), "未加载区块拒绝破坏") && ok;

        日志信息("方块交互自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
