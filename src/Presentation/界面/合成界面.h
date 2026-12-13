#pragma once

#include <cstdint>

#include "Engine/EngineRenderer/src/render/UI/用户界面.h"
#include "Gameplay/物品/合成配方.h"

namespace SilverEra
{
    /*
    合成界面
    3×3 材料格占位与结果格；C 键显隐，ESC 关闭。
    */
    class 合成界面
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

        // 显隐切换
        void 显隐切换(void);
        // 显示设置
        void 显隐设置(bool visible);
        // 是否显示
        bool 是否显示(void) const;

        // 刷新配方摘要
        void 刷新(const 配方表& table);

    private:
        // 关闭按钮回调
        static void 关闭点击(SilverEngine::Ui_Handle handle, void* user);

    private:
        // UI 上下文
        SilverEngine::Ui_Context* ui = nullptr;
        // 背景暗层
        SilverEngine::Ui_Handle 背景 = 0;
        // 主面板
        SilverEngine::Ui_Handle 面板 = 0;
        // 标题
        SilverEngine::Ui_Handle 标题 = 0;
        // 标题下分隔线
        SilverEngine::Ui_Handle 分隔线 = 0;
        // 3×3 材料格
        SilverEngine::Ui_Handle 材料格[9] = {};
        // 结果格
        SilverEngine::Ui_Handle 结果格 = 0;
        // 结果标签
        SilverEngine::Ui_Handle 结果标签 = 0;
        // 配方摘要标签
        SilverEngine::Ui_Handle 摘要标签 = 0;
        // 关闭按钮
        SilverEngine::Ui_Handle 关闭按钮 = 0;
        // 是否显示
        bool 显示 = false;
    };
}
