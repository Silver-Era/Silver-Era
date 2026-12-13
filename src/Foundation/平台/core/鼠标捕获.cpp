#include "Foundation/平台/鼠标捕获.h"

#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

namespace SilverEra
{
#ifdef _WIN32
    namespace
    {
        //UTF-8 转宽字符
        std::wstring 宽文本(const char* text)
        {
            if (text == nullptr || *text == '\0')
                return std::wstring();
            const int length = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
            if (length <= 0)
                return std::wstring();
            std::wstring wide(static_cast<std::size_t>(length), L'\0');
            MultiByteToWideChar(CP_UTF8, 0, text, -1, wide.data(), length);
            //去掉结尾空字符
            if (!wide.empty() && wide.back() == L'\0')
                wide.pop_back();
            return wide;
        }
    }
#endif

    bool 鼠标捕获::初始化(const char* window_title)
    {
#ifdef _WIN32
        const std::wstring wide = 宽文本(window_title);
        HWND hwnd = FindWindowW(nullptr, wide.c_str());
        if (hwnd == nullptr)
            return false;
        窗口 = hwnd;
        return true;
#else
        (void)window_title;
        return false;
#endif
    }

    void 鼠标捕获::关闭(void)
    {
        窗口 = nullptr;
    }

    bool 鼠标捕获::可用(void) const
    {
        return 窗口 != nullptr;
    }

    bool 鼠标捕获::前台(void) const
    {
#ifdef _WIN32
        if (窗口 == nullptr)
            return false;
        return GetForegroundWindow() == static_cast<HWND>(窗口);
#else
        return false;
#endif
    }

    bool 鼠标捕获::指针回中(float& 位移x, float& 位移y)
    {
        位移x = 0.0f;
        位移y = 0.0f;
#ifdef _WIN32
        HWND hwnd = static_cast<HWND>(窗口);
        if (hwnd == nullptr || GetForegroundWindow() != hwnd)
            return false;

        //指针当前客户区坐标
        POINT 指针{};
        if (!GetCursorPos(&指针) || !ScreenToClient(hwnd, &指针))
            return false;

        //客户区尺寸
        RECT 客户区{};
        if (!GetClientRect(hwnd, &客户区))
            return false;
        const int 宽 = 客户区.right - 客户区.left;
        const int 高 = 客户区.bottom - 客户区.top;
        if (宽 <= 0 || 高 <= 0)
            return false;

        //未贴边则保留自由移动
        const int 阈值 = 4;
        if (指针.x > 阈值 && 指针.y > 阈值
            && 指针.x < 宽 - 阈值 && 指针.y < 高 - 阈值)
            return false;

        //回中并换算回中造成的位移
        const int 中心x = 宽 / 2;
        const int 中心y = 高 / 2;
        位移x = static_cast<float>(中心x - static_cast<int>(指针.x));
        位移y = static_cast<float>(中心y - static_cast<int>(指针.y));
        POINT 屏幕中心{ 中心x, 中心y };
        if (!ClientToScreen(hwnd, &屏幕中心))
            return false;
        return SetCursorPos(屏幕中心.x, 屏幕中心.y) != 0;
#else
        (void)位移x;
        (void)位移y;
        return false;
#endif
    }
}
