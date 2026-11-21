#pragma once

namespace Sliver_Era
{
    /*
    鼠标捕获
    基于 Win32 的窗口内鼠标锁定：裁剪光标到客户区、隐藏光标、每帧读取并回中增量。
    不依赖渲染层内部对象；窗口按标题查找。
    */
    class 鼠标捕获
    {
    public:
        // 初始化（UTF-8 窗口标题；失败时保持不可用）
        bool 初始化(const char* window_title);
        // 关闭（释放裁剪与光标显示）
        void 关闭(void);
        // 是否初始化成功
        bool 可用(void) const;
        // 是否处于捕获状态
        bool 捕获中(void) const;
        // 捕获开关（幂等）
        void 捕获设置(bool captured);
        // 窗口是否为前台
        bool 前台(void) const;
        // 读取并清零鼠标增量（像素）；未捕获返回假
        bool 增量获取(float& dx, float& dy);

    private:
        //窗口句柄（HWND；空表示不可用）
        void* 窗口 = nullptr;
        //屏幕中心点
        long 中心_x = 0;
        long 中心_y = 0;
        //是否捕获
        bool 捕获 = false;
    };
}
