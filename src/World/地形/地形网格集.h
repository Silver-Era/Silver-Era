#pragma once

#include <cstdint>
#include <unordered_map>

#include "Engine/EngineRenderer/src/render/Renderer/渲染器.h"
#include "World/区块/区块坐标.h"

namespace Sliver_Era
{
    /*
    地形网格集
    区块坐标 → 网格句柄；负责重建与卸载。
    句柄为 0 表示该区块当前无可见几何体。
    */
    class 地形网格集
    {
    public:
        地形网格集(void) = default;
        ~地形网格集(void);
        地形网格集(const 地形网格集&) = delete;
        地形网格集& operator=(const 地形网格集&) = delete;

        // 绑定渲染器（空指针拒绝）
        bool 初始化(SilverEngine::Renderer* renderer);
        // 网格重建（旧句柄先卸载；空网格不创建句柄）
        bool 网格重建(const 区块坐标& key, std::uint64_t seed);
        // 网格句柄（无网格返回 0）
        SilverEngine::Mesh_Handle 网格获取(const 区块坐标& key) const;
        // 网格释放（不存在则忽略）
        void 网格释放(const 区块坐标& key);
        // 有效网格数量（句柄非零）
        std::int32_t 网格数量(void) const;
        // 清空并卸载全部网格
        void 清空(void);

    private:
        // 渲染器（未绑定为空）
        SilverEngine::Renderer* renderer = nullptr;
        // 区块坐标 → 网格句柄
        std::unordered_map<区块坐标, SilverEngine::Mesh_Handle, 区块坐标哈希> 网格表;
    };
}
