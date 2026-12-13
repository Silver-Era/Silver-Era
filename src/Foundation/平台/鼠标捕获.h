#pragma once

namespace SilverEra
{
    /*
    鼠标状态
    窗口定位、前台判定与指针边缘回中；指针增量统一取自引擎输入管理器（cursor_get）。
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
        /*
        指针边缘回中
        指针贴近客户区边缘时移回中心，返回是否发生回中；
        位移输出回中造成的客户区像素位移，供调用方从引擎指针增量中扣除，避免视角跳变。
        */
        bool 指针回中(float& 位移x, float& 位移y);

    private:
        //窗口句柄（HWND；空表示不可用）
        void* 窗口 = nullptr;
    };
}
