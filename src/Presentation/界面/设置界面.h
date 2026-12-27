#pragma once

#include <cstdint>

#include "Engine/EngineRenderer/src/render/UI/用户界面.h"
#include "Foundation/游戏设置/游戏设置.h"

namespace SilverEra
{
    /*
    设置界面
    分页承载显示（分辨率/MSAA/垂直同步/视距）、画面（亮度）、操作（视角灵敏度）
    与帧率（帧率上限）四类设置；保存后写入设置文件并即时应用可热更新的项。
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

        // 按当前设置刷新标签、滑条与页签高亮
        void 刷新(void);
        // 显隐设置（显示时按当前页展示）
        void 显隐设置(bool visible);
        // 是否显示
        bool 是否显示(void) const;

        // 当前设置
        const 游戏设置& 设置获取(void) const;
        // 取走保存请求
        bool 保存请求取走(void);

    private:
        // 切页（0 显示 / 1 画面 / 2 操作 / 3 帧率）
        void 页面设置(int 页);
        // 单控件显隐（句柄为 0 时忽略）
        void 控件显隐(SilverEngine::Ui_Handle handle, bool visible);

        // 页签点击（四页各一个入口）
        static void 显示页点击(SilverEngine::Ui_Handle handle, void* user);
        static void 画面页点击(SilverEngine::Ui_Handle handle, void* user);
        static void 操作页点击(SilverEngine::Ui_Handle handle, void* user);
        static void 帧率页点击(SilverEngine::Ui_Handle handle, void* user);
        // 多重采样循环
        static void 多重采样点击(SilverEngine::Ui_Handle handle, void* user);
        // 垂直同步切换
        static void 垂直同步切换(SilverEngine::Ui_Handle handle, bool checked, void* user);
        // 视距滑动
        static void 视距变化(SilverEngine::Ui_Handle handle, float value, void* user);
        // 分辨率循环
        static void 分辨率点击(SilverEngine::Ui_Handle handle, void* user);
        // 亮度滑动
        static void 亮度变化(SilverEngine::Ui_Handle handle, float value, void* user);
        // 画质档循环（低 / 中 / 高）
        static void 画质点击(SilverEngine::Ui_Handle handle, void* user);
        // 灵敏度滑动
        static void 灵敏度变化(SilverEngine::Ui_Handle handle, float value, void* user);
        // 帧率上限循环
        static void 帧率点击(SilverEngine::Ui_Handle handle, void* user);
        // 保存并返回
        static void 保存点击(SilverEngine::Ui_Handle handle, void* user);

    private:
        // UI 上下文
        SilverEngine::Ui_Context* ui = nullptr;
        // 面板与标题
        SilverEngine::Ui_Handle 面板 = 0;
        SilverEngine::Ui_Handle 标题 = 0;
        // 页签（显示 / 画面 / 操作 / 帧率）
        SilverEngine::Ui_Handle 页签[4] = {};
        // 显示页控件
        SilverEngine::Ui_Handle 显示页[6] = {};
        // 画面页控件（亮度标签/滑条/提示/画质档）
        SilverEngine::Ui_Handle 画面页[4] = {};
        // 操作页控件
        SilverEngine::Ui_Handle 操作页[3] = {};
        // 帧率页控件
        SilverEngine::Ui_Handle 帧率页[2] = {};
        // 保存按钮
        SilverEngine::Ui_Handle 保存按钮 = 0;
        // 当前页
        int 当前页 = 0;
        // 当前设置
        游戏设置 settings{};
        // 是否显示
        bool 显示 = false;
        // 保存请求
        bool 保存请求 = false;
    };
}
