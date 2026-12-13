#pragma once

#include <cstdint>
#include <string>

#include "Engine/EngineRenderer/src/render/UI/用户界面.h"

namespace SilverEra
{
    /*
    游戏界面
    引擎原生保留模式 UI：准星、左上信息标签与主菜单。
    */
    class 游戏界面
    {
    public:
        // 初始化（需 UI 上下文已建立）
        bool 初始化(SilverEngine::Ui_Context* ui, float width, float height);
        // 关闭（只清句柄，控件树由渲染器销毁）
        void 关闭(void);
        // 是否可用
        bool 可用(void) const;
        // 已登记的控件数量
        std::int32_t 控件数量(void) const;

        // 刷新左上信息标签
        void 信息刷新(float x, float y, float z, const char* camera_mode, float fps);
        // 菜单显隐（同时反向控制 HUD）
        void 菜单显隐设置(bool visible);
        // 菜单是否显示
        bool 菜单是否显示(void) const;
        // 取走退出请求（取走即清零）
        bool 退出请求取走(void);
        // 取走设置请求（取走即清零）
        bool 设置请求取走(void);

    private:
        // 开始按钮回调
        static void 开始点击(SilverEngine::Ui_Handle handle, void* user);
        // 设置按钮回调
        static void 设置点击(SilverEngine::Ui_Handle handle, void* user);
        // 退出按钮回调
        static void 退出点击(SilverEngine::Ui_Handle handle, void* user);

    private:
        // UI 上下文
        SilverEngine::Ui_Context* ui = nullptr;
        // 准星横条
        SilverEngine::Ui_Handle 准星横 = 0;
        // 准星竖条
        SilverEngine::Ui_Handle 准星竖 = 0;
        // 准星中心点
        SilverEngine::Ui_Handle 准星点 = 0;
        // 信息标签
        SilverEngine::Ui_Handle 信息标签 = 0;
        // 菜单面板
        SilverEngine::Ui_Handle 菜单面板 = 0;
        // 标题标签
        SilverEngine::Ui_Handle 标题标签 = 0;
        // 开始按钮
        SilverEngine::Ui_Handle 开始按钮 = 0;
        // 设置按钮
        SilverEngine::Ui_Handle 设置按钮 = 0;
        // 退出按钮
        SilverEngine::Ui_Handle 退出按钮 = 0;
        // 副标题
        SilverEngine::Ui_Handle 副标题 = 0;
        // 装饰线（左 / 右）
        SilverEngine::Ui_Handle 装饰线左 = 0;
        SilverEngine::Ui_Handle 装饰线右 = 0;
        // 装饰圆点
        SilverEngine::Ui_Handle 装饰点 = 0;
        // 菜单是否显示
        bool 菜单显示 = true;
        // 退出请求
        bool 退出请求 = false;
        // 设置请求
        bool 设置请求 = false;
    };
}
