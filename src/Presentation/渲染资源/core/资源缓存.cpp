#include "Presentation/渲染资源/资源缓存.h"

#include <algorithm>
#include <filesystem>

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "Foundation/资产路径/资产路径.h"

namespace Sliver_Era
{
    bool 资源缓存::初始化(SilverEngine::Renderer* renderer)
    {
        //空渲染器拒绝
        if (renderer == nullptr)
        {
            SilverEngine::logger.error("资源缓存：渲染器为空");
            return false;
        }

        //先清理旧状态
        关闭();
        this->renderer = renderer;
        return true;
    }

    SilverEngine::Mesh_Handle 资源缓存::网格获取(const std::string& key)
    {
        //未初始化拒绝
        if (renderer == nullptr)
        {
            SilverEngine::logger.error("资源缓存：未初始化");
            return 0;
        }

        //键规范化
        std::string normalized;
        if (!键规范化(key, normalized))
        {
            SilverEngine::logger.error("资源缓存：非法键 {}", key);
            return 0;
        }

        //命中则引用 +1
        auto it = meshes.find(normalized);
        if (it != meshes.end())
        {
            ++it->second.refs;
            return it->second.handle;
        }

        //未命中：加载
        SilverEngine::Mesh_Handle handle = 0;
        bool loaded = false;
        if (normalized == "@地面")
        {
            loaded = renderer->resource().mesh_ground_grid_load(handle, 1.0f, 1.0f, 16, 16);
        }
        else if (normalized == "@立方体")
        {
            loaded = renderer->resource().mesh_cube_load(handle, 0.5f);
        }
        else
        {
            //资产路径键：<exe>/assets/<键>
            const std::filesystem::path path = 资产路径(文本路径(normalized));
            loaded = renderer->resource().mesh_load_obj(handle, 路径文本(path));
        }

        //加载失败不登记
        if (!loaded || handle == 0)
        {
            SilverEngine::logger.error("资源缓存：加载失败 {}", normalized);
            return 0;
        }

        //登记引用 1
        meshes.emplace(normalized, 网格条目{handle, 1});
        SilverEngine::logger.info("资源缓存：加载 {}（句柄 {}）", normalized, handle);
        return handle;
    }

    bool 资源缓存::网格释放(const std::string& key)
    {
        //键规范化
        std::string normalized;
        if (!键规范化(key, normalized))
            return false;

        //不存在
        auto it = meshes.find(normalized);
        if (it == meshes.end())
        {
            SilverEngine::logger.warn("资源缓存：释放不存在的键 {}", normalized);
            return false;
        }

        //引用下溢
        if (it->second.refs == 0)
        {
            SilverEngine::logger.error("资源缓存：引用计数下溢 {}", normalized);
            return false;
        }

        --it->second.refs;
        //归零卸载
        if (it->second.refs == 0)
        {
            if (renderer != nullptr)
                renderer->resource().mesh_unload(it->second.handle);
            meshes.erase(it);
            SilverEngine::logger.info("资源缓存：卸载 {}", normalized);
        }
        return true;
    }

    std::uint32_t 资源缓存::网格条目数(void) const
    {
        return static_cast<std::uint32_t>(meshes.size());
    }

    std::uint32_t 资源缓存::网格引用(const std::string& key) const
    {
        std::string normalized;
        if (!键规范化(key, normalized))
            return 0;
        const auto it = meshes.find(normalized);
        if (it == meshes.end())
            return 0;
        return it->second.refs;
    }

    void 资源缓存::关闭(void)
    {
        //卸载全部网格
        if (renderer != nullptr)
        {
            for (const auto& pair : meshes)
                renderer->resource().mesh_unload(pair.second.handle);
        }
        meshes.clear();
        renderer = nullptr;
    }

    bool 资源缓存::自检(void)
    {
        //未初始化视为失败
        if (renderer == nullptr)
        {
            SilverEngine::logger.error("资源自检：未初始化");
            return false;
        }

        bool ok = true;
        const std::string cube_key = "@立方体";
        const std::uint32_t base_entries = 网格条目数();
        const std::uint32_t base_refs = 网格引用(cube_key);

        //同键两次获取：句柄一致、条目不增、引用 +2
        const SilverEngine::Mesh_Handle first = 网格获取(cube_key);
        const SilverEngine::Mesh_Handle second = 网格获取(cube_key);
        if (first == 0 || first != second)
        {
            SilverEngine::logger.error("资源自检：同键获取句柄不一致");
            ok = false;
        }
        if (网格条目数() != base_entries)
        {
            SilverEngine::logger.error("资源自检：重复获取新增了条目");
            ok = false;
        }
        if (网格引用(cube_key) != base_refs + 2)
        {
            SilverEngine::logger.error("资源自检：引用计数未按预期增加");
            ok = false;
        }

        //分次释放：第一次保留条目，第二次归零移除
        if (!网格释放(cube_key) || !网格释放(cube_key))
        {
            SilverEngine::logger.error("资源自检：释放失败");
            ok = false;
        }
        if (网格引用(cube_key) != base_refs || 网格条目数() != base_entries)
        {
            SilverEngine::logger.error("资源自检：释放后引用或条目不符");
            ok = false;
        }

        //资产路径键：加载并释放
        const std::string asset_key = "meshes/立方体.obj";
        const SilverEngine::Mesh_Handle asset = 网格获取(asset_key);
        if (asset == 0)
        {
            SilverEngine::logger.error("资源自检：资产键加载失败 {}", asset_key);
            ok = false;
        }
        else
        {
            if (网格条目数() != base_entries + 1)
            {
                SilverEngine::logger.error("资源自检：资产条目未登记");
                ok = false;
            }
            if (!网格释放(asset_key) || 网格条目数() != base_entries)
            {
                SilverEngine::logger.error("资源自检：资产键释放后条目不符");
                ok = false;
            }
        }

        //缺失资产必须返回 0 且不登记
        if (网格获取("meshes/不存在.obj") != 0)
        {
            SilverEngine::logger.error("资源自检：缺失资产被误加载");
            ok = false;
        }
        if (网格条目数() != base_entries)
        {
            SilverEngine::logger.error("资源自检：缺失资产污染了条目表");
            ok = false;
        }

        SilverEngine::logger.info("资源自检：{}", ok ? "通过" : "失败");
        return ok;
    }

    bool 资源缓存::键规范化(const std::string& key, std::string& normalized) const
    {
        //空键非法
        if (key.empty())
            return false;

        normalized = key;
        std::replace(normalized.begin(), normalized.end(), '\\', '/');

        //程序化键直接通过
        if (normalized[0] == '@')
            return true;

        //拒绝绝对路径与上跳
        const std::filesystem::path path = 文本路径(normalized);
        if (path.is_absolute())
            return false;
        for (const auto& part : path)
        {
            if (part == "..")
                return false;
        }
        return true;
    }
}
