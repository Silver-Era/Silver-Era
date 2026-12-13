#include "World/地形/地形网格集.h"

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"

#include "World/地形/地形网格.h"

namespace Sliver_Era
{
    地形网格集::~地形网格集(void)
    {
        //析构兜底释放
        清空();
    }

    bool 地形网格集::初始化(SilverEngine::Renderer* renderer)
    {
        //空渲染器拒绝
        if (renderer == nullptr)
        {
            SilverEngine::logger.error("地形网格集：渲染器为空");
            return false;
        }

        //切换渲染器前先释放旧网格
        清空();
        this->renderer = renderer;
        return true;
    }

    bool 地形网格集::网格重建(const 区块坐标& key, std::uint64_t seed)
    {
        //未绑定渲染器拒绝
        if (renderer == nullptr)
        {
            SilverEngine::logger.error("地形网格集：未初始化");
            return false;
        }

        //先卸载旧网格
        网格释放(key);

        //生成网格数据（资产优先，否则高度场生成）
        SilverEngine::Mesh_Data data;
        地形网格生成(seed, key, data);

        //空网格不建句柄
        if (data.vertices.empty() || data.indices.empty())
            return true;

        //上传网格
        SilverEngine::Mesh_Handle handle = 0;
        if (!renderer->resource().mesh_load(handle, data))
        {
            SilverEngine::logger.error("地形网格集：网格创建失败 ({},{})", key.x, key.z);
            return false;
        }

        网格表[key] = handle;
        return true;
    }

    SilverEngine::Mesh_Handle 地形网格集::网格获取(const 区块坐标& key) const
    {
        //查找网格项
        const auto it = 网格表.find(key);
        //未登记视为无网格
        if (it == 网格表.end())
            return 0;
        return it->second;
    }

    void 地形网格集::网格释放(const 区块坐标& key)
    {
        //查找网格项
        const auto it = 网格表.find(key);
        //未登记无需释放
        if (it == 网格表.end())
            return;

        //卸载非零句柄
        if (it->second != 0 && renderer != nullptr)
            renderer->resource().mesh_unload(it->second);
        网格表.erase(it);
    }

    std::int32_t 地形网格集::网格数量(void) const
    {
        //统计非零句柄
        std::int32_t count = 0;
        for (const auto& entry : 网格表)
        {
            if (entry.second != 0)
                ++count;
        }
        return count;
    }

    void 地形网格集::清空(void)
    {
        //逐个卸载网格
        for (auto& entry : 网格表)
        {
            if (entry.second != 0 && renderer != nullptr)
                renderer->resource().mesh_unload(entry.second);
        }
        网格表.clear();
    }
}
