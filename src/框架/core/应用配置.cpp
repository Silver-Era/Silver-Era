#include "应用配置.h"

#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>

namespace Sliver_Era
{
    namespace
    {
        /*
        读取无符号整数参数
        成功时写入 out 并返回真；缺失或非法返回假。
        */
        bool 参数读取无符号(int argc, char** argv, int& index, std::uint64_t& out)
        {
            //缺少参数值
            if (index + 1 >= argc)
                return false;

            //解析十进制无符号整数
            const char* text = argv[index + 1];
            char* end = nullptr;
            const unsigned long long value = std::strtoull(text, &end, 10);
            //非法或空串
            if (end == text || *end != '\0')
                return false;

            out = static_cast<std::uint64_t>(value);
            ++index;
            return true;
        }

        /*
        读取文本参数
        成功时写入 out 并返回真；缺失返回假。
        */
        bool 参数读取文本(int argc, char** argv, int& index, std::string& out)
        {
            //缺少参数值
            if (index + 1 >= argc)
                return false;

            out = argv[index + 1];
            ++index;
            return !out.empty();
        }
    }

    bool 配置解析(应用配置& config, int argc, char** argv)
    {
        for (int index = 1; index < argc; ++index)
        {
            //当前参数
            const std::string_view argument(argv[index]);

            //窗口宽度
            if (argument == "--width")
            {
                std::uint64_t value = 0;
                if (!参数读取无符号(argc, argv, index, value) || value == 0 || value > 16384)
                    return false;
                config.窗口宽度 = static_cast<std::uint32_t>(value);
            }
            //窗口高度
            else if (argument == "--height")
            {
                std::uint64_t value = 0;
                if (!参数读取无符号(argc, argv, index, value) || value == 0 || value > 16384)
                    return false;
                config.窗口高度 = static_cast<std::uint32_t>(value);
            }
            //最大帧数
            else if (argument == "--frames")
            {
                std::uint64_t value = 0;
                if (!参数读取无符号(argc, argv, index, value))
                    return false;
                config.最大帧数 = value;
            }
            //固定更新次数
            else if (argument == "--updates")
            {
                std::uint64_t value = 0;
                if (!参数读取无符号(argc, argv, index, value))
                    return false;
                config.固定更新次数 = value;
            }
            //帧率上限
            else if (argument == "--fps")
            {
                std::uint64_t value = 0;
                if (!参数读取无符号(argc, argv, index, value) || value > 1000)
                    return false;
                config.帧率上限 = static_cast<std::uint32_t>(value);
            }
            //多重采样
            else if (argument == "--msaa")
            {
                std::uint64_t value = 0;
                if (!参数读取无符号(argc, argv, index, value))
                    return false;
                //仅支持 1 / 2 / 4 / 8
                if (value != 1 && value != 2 && value != 4 && value != 8)
                    return false;
                config.多重采样 = static_cast<std::uint32_t>(value);
            }
            //窗口标题
            else if (argument == "--title")
            {
                std::string value;
                if (!参数读取文本(argc, argv, index, value))
                    return false;
                config.窗口标题 = value;
            }
            //垂直同步
            else if (argument == "--vsync")
            {
                std::string value;
                if (!参数读取文本(argc, argv, index, value))
                    return false;
                if (value == "on")
                    config.垂直同步 = true;
                else if (value == "off")
                    config.垂直同步 = false;
                else
                    return false;
            }
            //隐藏窗口
            else if (argument == "--hidden")
            {
                config.隐藏窗口 = true;
                config.垂直同步 = false;
            }
            /*
            自检模式
            隐藏窗口跑固定更新次数后退出，用于构建后的可用性验证。
            */
            else if (argument == "--self-test")
            {
                config.隐藏窗口 = true;
                config.垂直同步 = false;
                config.多重采样 = 1;
                config.固定更新次数 = 3;
                config.最大帧数 = 600;
            }
            /*
            状态机自检
            隐藏窗口按时间脚本切换 暂停 → 游戏中 → 退出，验证暂停不推进更新。
            */
            else if (argument == "--state-test")
            {
                config.隐藏窗口 = true;
                config.垂直同步 = false;
                config.多重采样 = 1;
                config.状态自检 = true;
            }
            /*
            模块调度自检
            隐藏窗口校验模块注册、初始化正序、更新正序与关闭逆序。
            */
            else if (argument == "--module-test")
            {
                config.隐藏窗口 = true;
                config.垂直同步 = false;
                config.多重采样 = 1;
                config.模块自检 = true;
            }
        }

        return true;
    }
}
