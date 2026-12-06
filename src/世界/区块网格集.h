#pragma once

#include <cstdint>
#include <unordered_map>
#include <utility>

#include "Engine/EngineRenderer/src/render/Renderer/渲染器.h"
#include "区块坐标.h"
#include "区块网格生成.h"

namespace Sliver_Era
{
    /*
    区块网格集
    区块坐标 → 网格句柄；负责重建、卸载与脏标记。
    句柄为 0 表示该区块当前无可见几何体（空区块）。
    */
    class 区块网格集
    {
    public:
        区块网格集(void) = default;
        ~区块网格集(void);
        区块网格集(const 区块网格集&) = delete;
        区块网格集& operator=(const 区块网格集&) = delete;

        // 绑定渲染器（空指针拒绝）
        bool 初始化(SilverEngine::Renderer* renderer);
        // 网格重建（旧句柄先卸载；空网格不创建句柄）
        bool 网格重建(const 区块数据& chunk, const 方块查询& query);
        // 网格句柄（无网格返回 0）
        SilverEngine::Mesh_Handle 网格获取(const 区块坐标& key) const;
        // 网格释放（不存在则忽略）
        void 网格释放(const 区块坐标& key);
        // 标记脏（区块数据被修改后调用）
        void 标记脏(const 区块坐标& key);
        // 是否脏（未登记按脏处理）
        bool 是否脏(const 区块坐标& key) const;
        // 有效网格数量（句柄非零）
        std::int32_t 网格数量(void) const;
        // 清空并卸载全部网格
        void 清空(void);
        // 只读网格表
        const std::unordered_map<区块坐标, std::pair<SilverEngine::Mesh_Handle, bool>, 区块坐标哈希>& 网格表获取(void) const;

    private:
        // 渲染器（未绑定为空）
        SilverEngine::Renderer* renderer = nullptr;
        // 区块坐标 → (网格句柄, 脏标记)
        std::unordered_map<区块坐标, std::pair<SilverEngine::Mesh_Handle, bool>, 区块坐标哈希> 网格表;
    };
}
