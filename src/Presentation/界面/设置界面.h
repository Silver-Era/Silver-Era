#pragma once

#include <cstdint>

#include "Engine/EngineRenderer/src/render/UI/用户界面.h"
#include "Foundation/游戏设置/游戏设置.h"

namespace Sliver_Era
{
    /*
    设置界面
    画质、垂直同步、视距与分辨率；保存后重启生效。
    */
    class 设置界面
    {
    public:
        // 初始化
        bool 初始化(SilverEngine::Ui_Context* ui, float width, float height, const 游戏设置& settings);
        // 关闭（只清句柄）
        void 关闭(void);
        // 是否可用
        bool 可用(void) const;
        // 控件数量
        std::int32_t 控件数量(void) const;

        // 按当前设置刷新标签与控件
        void 刷新(void);
        // 显隐设置
        void 显隐设置(bool visible);
        // 是否显示
        bool 是否显示(void) const;

        // 当前设置
        const 游戏设置& 设置获取(void) const;
        // 取走保存请求
        bool 保存请求取走(void);

    private:
        // 多重采样循环
        static void 多重采样点击(SilverEngine::Ui_Handle handle, void* user);
        // 垂直同步切换
        static void 垂直同步切换(SilverEngine::Ui_Handle handle, bool checked, void* user);
        // 视距滑动
        static void 视距变化(SilverEngine::Ui_Handle handle, float value, void* user);
        // 分辨率循环
        static void 分辨率点击(SilverEngine::Ui_Handle handle, void* user);
        // 保存并返回
        static void 保存点击(SilverEngine::Ui_Handle handle, void* user);

    private:
        // UI 上下文
        SilverEngine::Ui_Context* ui = nullptr;
        // 面板与标题
        SilverEngine::Ui_Handle 面板 = 0;
        SilverEngine::Ui_Handle 标题 = 0;
        // 多重采样按钮
        SilverEngine::Ui_Handle 多重采样按钮 = 0;
        // 垂直同步复选框
        SilverEngine::Ui_Handle 垂直同步框 = 0;
        // 视距滑动条与标签
        SilverEngine::Ui_Handle 视距滑动 = 0;
        SilverEngine::Ui_Handle 视距标签 = 0;
        // 分辨率按钮
        SilverEngine::Ui_Handle 分辨率按钮 = 0;
        // 保存按钮
        SilverEngine::Ui_Handle 保存按钮 = 0;
        // 当前设置
        游戏设置 settings{};
        // 是否显示
        bool 显示 = false;
        // 保存请求
        bool 保存请求 = false;
    };
}
