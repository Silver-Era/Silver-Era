#include "Foundation/平台/鼠标捕获.h"

#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

namespace Sliver_Era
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
}
