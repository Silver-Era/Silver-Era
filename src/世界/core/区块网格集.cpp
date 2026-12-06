#include "世界/区块网格集.h"

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"

namespace Sliver_Era
{
    区块网格集::~区块网格集(void)
    {
        //析构兜底释放
        清空();
    }

    bool 区块网格集::初始化(SilverEngine::Renderer* renderer)
    {
        //空渲染器拒绝
        if (renderer == nullptr)
        {
            SilverEngine::logger.error("区块网格集：渲染器为空");
            return false;
        }

        //切换渲染器前先释放旧网格
        清空();
        this->renderer = renderer;
        return true;
    }

    bool 区块网格集::网格重建(const 区块数据& chunk, const 方块查询& query)
    {
        //未绑定渲染器拒绝
        if (renderer == nullptr)
        {
            SilverEngine::logger.error("区块网格集：未初始化");
            return false;
        }

        //区块键
        const 区块坐标 key{ chunk.坐标X(), chunk.坐标Y(), chunk.坐标Z() };
        //先卸载旧网格
        网格释放(key);

        //生成网格数据
        SilverEngine::Mesh_Data data;
        区块网格生成(chunk, query, data);

        //空网格只登记零句柄
        if (data.vertices.empty() || data.indices.empty())
        {
            网格表[key] = { 0, false };
            return true;
        }

        //上传网格
        SilverEngine::Mesh_Handle handle = 0;
        if (!renderer->resource().mesh_load(handle, data))
        {
            SilverEngine::logger.error("区块网格集：网格创建失败 ({},{},{})", key.x, key.y, key.z);
            return false;
        }

        网格表[key] = { handle, false };
        return true;
    }

    SilverEngine::Mesh_Handle 区块网格集::网格获取(const 区块坐标& key) const
    {
        //查找网格项
        const auto it = 网格表.find(key);
        //未登记视为无网格
        if (it == 网格表.end())
            return 0;
        return it->second.first;
    }

    void 区块网格集::网格释放(const 区块坐标& key)
    {
        //查找网格项
        const auto it = 网格表.find(key);
        //未登记无需释放
        if (it == 网格表.end())
            return;

        //卸载非零句柄
        if (it->second.first != 0 && renderer != nullptr)
            renderer->resource().mesh_unload(it->second.first);
        网格表.erase(it);
    }

    void 区块网格集::标记脏(const 区块坐标& key)
    {
        网格表[key].second = true;
    }

    bool 区块网格集::是否脏(const 区块坐标& key) const
    {
        //查找网格项
        const auto it = 网格表.find(key);
        //未登记按脏处理
        if (it == 网格表.end())
            return true;
        return it->second.second;
    }

    std::int32_t 区块网格集::网格数量(void) const
    {
        //统计非零句柄
        std::int32_t count = 0;
        for (const auto& entry : 网格表)
        {
            if (entry.second.first != 0)
                ++count;
        }
        return count;
    }

    void 区块网格集::清空(void)
    {
        //逐个卸载网格
        for (auto& entry : 网格表)
        {
            if (entry.second.first != 0 && renderer != nullptr)
                renderer->resource().mesh_unload(entry.second.first);
        }
        网格表.clear();
    }

    const std::unordered_map<区块坐标, std::pair<SilverEngine::Mesh_Handle, bool>, 区块坐标哈希>&
        区块网格集::网格表获取(void) const
    {
        return 网格表;
    }
}
