#pragma once

#include <filesystem>
#include <format>
#include <string>
#include <utility>

namespace Sliver_Era
{
    /*
    运行日志级别
    数值越大越严重；低于当前最低级别的日志被丢弃。
    */
    enum class 日志级别
    {
        调试 = 0,
        信息 = 1,
        警告 = 2,
        错误 = 3
    };

    // 解析级别文本（debug / info / warn / error；未知按 info）
    日志级别 日志级别解析(const std::string& text);
    // 初始化日志文件（追加写）
    bool 运行日志初始化(日志级别 minimum, const std::filesystem::path& path);
    // 关闭日志文件
    void 运行日志关闭(void);
    // 写入一条日志（按最低级别过滤）
    void 日志写入(日志级别 level, const std::string& text);
    // 默认日志路径：<exe>/logs/运行_YYYYMMDD_HHMMSS.log
    std::filesystem::path 运行日志默认路径(void);
    // 日志自检（四级写入、级别过滤、行数校验）
    bool 运行日志自检运行(void);

    // 便捷写入（格式串在编译期校验）
    template<typename... Args>
    void 日志调试(std::format_string<Args...> fmt, Args&&... args)
    {
        日志写入(日志级别::调试, std::format(fmt, std::forward<Args>(args)...));
    }

    template<typename... Args>
    void 日志信息(std::format_string<Args...> fmt, Args&&... args)
    {
        日志写入(日志级别::信息, std::format(fmt, std::forward<Args>(args)...));
    }

    template<typename... Args>
    void 日志警告(std::format_string<Args...> fmt, Args&&... args)
    {
        日志写入(日志级别::警告, std::format(fmt, std::forward<Args>(args)...));
    }

    template<typename... Args>
    void 日志错误(std::format_string<Args...> fmt, Args&&... args)
    {
        日志写入(日志级别::错误, std::format(fmt, std::forward<Args>(args)...));
    }
}
