#pragma once

#include <cstdint>
#include <string>

#include "Engine/EngineRenderer/src/render/UI/用户界面.h"

namespace SilverEra
{
    /*
    提示界面
    加载 / 暂停 / 错误三种覆盖层共用一套面板与按钮。
    */
    class 提示界面
    {
    public:
        // 初始化
        bool 初始化(SilverEngine::Ui_Context* ui, float width, float height);
        // 关闭（只清句柄）
        void 关闭(void);
        // 是否可用
        bool 可用(void) const;
        // 控件数量
        std::int32_t 控件数量(void) const;

        // 加载提示（只显示标题与文本）
        void 加载显示(const std::string& text);
        // 暂停提示（继续 / 设置 / 退出）
        void 暂停显示(void);
        // 错误提示（标题「错误」+ 文本 + 确定）
        void 错误显示(const std::string& text);
        // 隐藏
        void 隐藏(void);
        // 是否显示
        bool 是否显示(void) const;

        // 请求取走（取走即清零）
        bool 继续请求取走(void);
        bool 设置请求取走(void);
        bool 退出请求取走(void);
        bool 确定请求取走(void);

    private:
        // 覆盖层模式
        enum class 模式
        {
            无,
            加载,
            暂停,
            错误
        };

        // 继续
        static void 继续点击(SilverEngine::Ui_Handle handle, void* user);
        // 设置
        static void 设置点击(SilverEngine::Ui_Handle handle, void* user);
        // 退出
        static void 退出点击(SilverEngine::Ui_Handle handle, void* user);
        // 确定
        static void 确定点击(SilverEngine::Ui_Handle handle, void* user);

    private:
        // UI 上下文
        SilverEngine::Ui_Context* ui = nullptr;
        // 覆盖层面板
        SilverEngine::Ui_Handle 面板 = 0;
        // 中央卡片
        SilverEngine::Ui_Handle 卡片 = 0;
        // 标题与文本
        SilverEngine::Ui_Handle 标题 = 0;
        SilverEngine::Ui_Handle 文本 = 0;
        // 按钮
        SilverEngine::Ui_Handle 继续按钮 = 0;
        SilverEngine::Ui_Handle 设置按钮 = 0;
        SilverEngine::Ui_Handle 退出按钮 = 0;
        SilverEngine::Ui_Handle 确定按钮 = 0;
        // 当前模式
        模式 current = 模式::无;
        // 请求
        bool 继续请求 = false;
        bool 设置请求 = false;
        bool 退出请求 = false;
        bool 确定请求 = false;
    };
}
