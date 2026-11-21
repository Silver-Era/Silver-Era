#pragma once

#include <filesystem>
#include <string>

namespace Sliver_Era
{
    // 可执行文件目录（绝对路径；取失败时回退当前路径）
    std::filesystem::path 可执行文件目录(void);
    // 资产路径：<可执行文件目录>/assets/<相对路径>
    std::filesystem::path 资产路径(const std::filesystem::path& relative);
    // 存档目录：<可执行文件目录>/saves
    std::filesystem::path 存档目录(void);
    // 日志目录：<可执行文件目录>/logs
    std::filesystem::path 日志目录(void);
    // 确保目录存在（失败返回假）
    bool 目录确保(const std::filesystem::path& path);
    // 路径转 UTF-8 文本（日志与界面用）
    std::string 路径文本(const std::filesystem::path& path);
    // UTF-8 文本转路径
    std::filesystem::path 文本路径(const std::string& text);

    // 资产路径自检（exe 目录、资产命中、缺失识别、中文路径往返）
    bool 资产路径自检运行(void);
}
