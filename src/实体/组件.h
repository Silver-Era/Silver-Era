#pragma once

namespace Sliver_Era
{
    /*
    组件
    实体行为的最小接口；更新由实体按挂载顺序调度，不直接接触渲染器。
    */
    class 组件
    {
    public:
        virtual ~组件(void) = default;
        // 组件名（同一实体内唯一）
        virtual const char* 名称(void) const = 0;
        // 固定更新
        virtual void 更新(float dt) = 0;
    };
}
