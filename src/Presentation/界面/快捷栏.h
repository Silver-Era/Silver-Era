#pragma once

#include <cstdint>

#include "Engine/EngineRenderer/src/render/UI/用户界面.h"
#include "Gameplay/物品/物品栏.h"

namespace SilverEra
{
    /*
    快捷栏
    底部居中九格物品栏；选中格高亮，格子显示短名与数量。
    */
    class 快捷栏
    {
    public:
        // 初始化（需 UI 上下文已建立）
        bool 初始化(SilverEngine::Ui_Context* ui, float width, float height);
        // 关闭（只清句柄）
        void 关闭(void);
        // 是否可用
        bool 可用(void) const;
        // 控件数量
        std::int32_t 控件数量(void) const;

        // 刷新背包内容
        void 刷新(const 物品栏& bag);
        // 显隐设置
        void 显隐设置(bool visible);
        // 是否显示
        bool 是否显示(void) const;

    private:
        // UI 上下文
        SilverEngine::Ui_Context* ui = nullptr;
        // 整体背板
        SilverEngine::Ui_Handle 背板 = 0;
        // 格子面板
        SilverEngine::Ui_Handle 格子面板[物品栏格数] = {};
        // 数量标签
        SilverEngine::Ui_Handle 数量标签[物品栏格数] = {};
        // 数字键标签（1..9）
        SilverEngine::Ui_Handle 键位标签[物品栏格数] = {};
        // 是否显示
        bool 显示 = true;
    };
}
