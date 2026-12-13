#pragma once

namespace Sliver_Era
{
    /*
    鼠标状态
    只做窗口定位与前台判定；指针增量统一取自引擎输入管理器（cursor_get），
    不再裁剪 / 隐藏 / 回中光标。
    */
    class 鼠标捕获
    {
    public:
        // 初始化（UTF-8 窗口标题；失败时保持不可用）
        bool 初始化(const char* window_title);
        // 关闭（释放窗口句柄）
        void 关闭(void);
        // 是否初始化成功
        bool 可用(void) const;
        // 窗口是否为前台
        bool 前台(void) const;

    private:
        //窗口句柄（HWND；空表示不可用）
        void* 窗口 = nullptr;
    };
}
