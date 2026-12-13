#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

#include "Engine/EngineRenderer/src/render/Renderer/渲染器.h"

namespace Sliver_Era
{
    /*
    资源缓存
    键 → 网格句柄 + 引用计数；获取即加引用，释放即减引用，归零才卸载。
    不拥有渲染器，渲染器关闭前必须先调用 关闭()。
    */
    class 资源缓存
    {
    public:
        // 初始化（绑定渲染器）
        bool 初始化(SilverEngine::Renderer* renderer);
        // 获取网格（键命中则引用 +1；未命中则加载）
        SilverEngine::Mesh_Handle 网格获取(const std::string& key);
        // 释放网格（引用 -1；归零卸载）
        bool 网格释放(const std::string& key);
        // 当前网格条目数
        std::uint32_t 网格条目数(void) const;
        // 指定键的引用计数（不存在返回 0）
        std::uint32_t 网格引用(const std::string& key) const;
        // 关闭（卸载全部网格并解绑渲染器）
        void 关闭(void);
        // 资源缓存自检（引用计数、条目数、资产路径、缺失资产）
        bool 自检(void);

    private:
        //网格条目
        struct 网格条目
        {
            //网格句柄
            SilverEngine::Mesh_Handle handle = 0;
            //引用计数
            std::uint32_t refs = 0;
        };

        //键规范化（分隔符统一为 '/'，拒绝绝对路径与上跳）
        bool 键规范化(const std::string& key, std::string& normalized) const;

    private:
        //渲染器（不拥有）
        SilverEngine::Renderer* renderer = nullptr;
        //网格条目表
        std::unordered_map<std::string, 网格条目> meshes;
    };
}
