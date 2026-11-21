#include "应用配置.h"

#include <cstdlib>
#include <cstring>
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
            //隐藏窗口
            else if (argument == "--hidden")
            {
                config.隐藏窗口 = true;
                config.垂直同步 = false;
            }
            /*
            自检模式
            隐藏窗口跑固定帧数后退出，用于构建后的可用性验证。
            */
            else if (argument == "--self-test")
            {
                config.隐藏窗口 = true;
                config.垂直同步 = false;
                config.多重采样 = 1;
                config.最大帧数 = 3;
            }
        }

        return true;
    }
}
