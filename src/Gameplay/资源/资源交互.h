#pragma once

#include <cstdint>
#include <filesystem>
#include <unordered_set>

#include "Gameplay/资源/采集规则.h"
#include "Gameplay/资源/资源点.h"

namespace SilverEra
{
    // 采集射线长度上限（方块）
    inline constexpr float 采集距离 = 5.0f;

    /*
    资源交互
    瞄准地表资源点并累计采集进度；采完一株产出掉落并记录该列已采集。
    已采集记录只在本进程内有效（世界不落存档）。
    */
    class 资源交互
    {
    public:
        资源交互(void) = default;
        ~资源交互(void) = default;

        // 初始化（世界种子；同时构建默认采集规则）
        void 初始化(std::uint64_t seed);

        // 采集规则外部配置加载（失败保留默认表）
        bool 规则加载(const std::filesystem::path& path);

        /*
        更新
        dt 步长；origin/direction 视点与朝向；tool 当前工具；
        完成一株采集时写入 harvested/drops 并返回真。
        */
        bool 更新(float dt, const float origin[3], const float direction[3], 工具类型 tool,
            资源点& harvested, 掉落表& drops);

        // 当前瞄准的资源点（未瞄准返回假）
        bool 瞄准获取(资源点& out) const;
        // 采集进度 0..1
        float 进度获取(void) const;
        // 该列是否已采集
        bool 已采集(std::int32_t world_x, std::int32_t world_z) const;
        // 清空状态
        void 清空(void);

    private:
        // 列键（两列坐标打包）
        static std::uint64_t 列键(std::int32_t world_x, std::int32_t world_z);

        // 世界种子
        std::uint64_t 种子 = 0;
        // 采集规则（工具 × 资源 → 产出）
        采集规则 规则{};
        // 已采集列
        std::unordered_set<std::uint64_t> 已采集列{};
        // 当前瞄准的资源点
        资源点 瞄准{};
        // 是否瞄准到可采集资源点
        bool 有瞄准 = false;
        // 采集进度（0..1）
        float 进度 = 0.0f;
    };

    /*
    资源交互自检
    校验瞄准、采集进度、产出掉落与已采集记录。
    */
    bool 资源交互自检运行(void);
}
