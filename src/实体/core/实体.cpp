#include "实体/实体.h"

#include <cstring>
#include <utility>

namespace Sliver_Era
{
    实体::实体(std::uint64_t id)
    {
        //记录实体编号
        this->id = id;
    }

    std::uint64_t 实体::编号获取(void) const
    {
        return id;
    }

    void 实体::启用设置(bool enabled)
    {
        this->enabled = enabled;
    }

    bool 实体::启用查询(void) const
    {
        return enabled;
    }

    bool 实体::组件挂载(std::unique_ptr<组件> component)
    {
        //空组件拒绝
        if (!component)
            return false;

        //容量已满拒绝
        if (static_cast<std::int32_t>(组件表.size()) >= 实体组件容量)
            return false;

        //重名拒绝
        const char* name = component->名称();
        for (const auto& entry : 组件表)
        {
            if (std::strcmp(entry.first->名称(), name) == 0)
                return false;
        }

        组件表.emplace_back(std::move(component), true);
        return true;
    }

    组件* 实体::组件获取(const char* name)
    {
        //空名称拒绝
        if (name == nullptr)
            return nullptr;

        //线性查找（上限 8）
        for (auto& entry : 组件表)
        {
            if (std::strcmp(entry.first->名称(), name) == 0)
                return entry.first.get();
        }
        return nullptr;
    }

    bool 实体::组件启用设置(const char* name, bool enabled)
    {
        //空名称拒绝
        if (name == nullptr)
            return false;

        //查找组件并设置
        for (auto& entry : 组件表)
        {
            if (std::strcmp(entry.first->名称(), name) == 0)
            {
                entry.second = enabled;
                return true;
            }
        }
        return false;
    }

    std::int32_t 实体::组件数量(void) const
    {
        return static_cast<std::int32_t>(组件表.size());
    }

    void 实体::更新(float dt)
    {
        //实体未启用则整体跳过
        if (!enabled)
            return;

        //按挂载顺序更新启用组件
        for (auto& entry : 组件表)
        {
            if (entry.second)
                entry.first->更新(dt);
        }
    }
}
