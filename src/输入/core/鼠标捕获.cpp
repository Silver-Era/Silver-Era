#include "输入/鼠标捕获.h"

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

        RECT client{};
        if (!GetClientRect(hwnd, &client))
            return false;
        POINT center{ (client.right - client.left) / 2, (client.bottom - client.top) / 2 };
        if (!ClientToScreen(hwnd, &center))
            return false;
        中心_x = center.x;
        中心_y = center.y;
        return true;
#else
        (void)window_title;
        return false;
#endif
    }

    void 鼠标捕获::关闭(void)
    {
#ifdef _WIN32
        捕获设置(false);
#endif
        窗口 = nullptr;
        捕获 = false;
    }

    bool 鼠标捕获::可用(void) const
    {
        return 窗口 != nullptr;
    }

    bool 鼠标捕获::捕获中(void) const
    {
        return 捕获;
    }

    void 鼠标捕获::捕获设置(bool captured)
    {
#ifdef _WIN32
        if (窗口 == nullptr)
            return;
        if (捕获 == captured)
            return;
        捕获 = captured;

        HWND hwnd = static_cast<HWND>(窗口);
        if (captured)
        {
            //裁剪到客户区并回中
            RECT client{};
            GetClientRect(hwnd, &client);
            POINT top_left{ 0, 0 };
            ClientToScreen(hwnd, &top_left);
            RECT clip{ top_left.x, top_left.y,
                top_left.x + client.right, top_left.y + client.bottom };
            ClipCursor(&clip);
            SetCursorPos(中心_x, 中心_y);
            //隐藏光标（计数归零）
            while (ShowCursor(FALSE) >= 0)
            {
            }
        }
        else
        {
            ClipCursor(nullptr);
            while (ShowCursor(TRUE) < 0)
            {
            }
        }
#else
        (void)captured;
#endif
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

    bool 鼠标捕获::增量获取(float& dx, float& dy)
    {
        dx = 0.0f;
        dy = 0.0f;
#ifdef _WIN32
        if (!捕获 || 窗口 == nullptr)
            return false;
        POINT current{};
        if (!GetCursorPos(&current))
            return false;
        dx = static_cast<float>(current.x - 中心_x);
        dy = static_cast<float>(current.y - 中心_y);
        //回中，避免撞到裁剪边界后无法继续旋转
        if (dx != 0.0f || dy != 0.0f)
            SetCursorPos(中心_x, 中心_y);
        return true;
#else
        return false;
#endif
    }
}
