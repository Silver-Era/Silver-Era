#include "Foundation/资产路径/资产路径.h"

#include <system_error>

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "Engine/EngineFoundation/src/detail/methods/文件路径获取.h"
#include "Engine/EngineFoundation/src/detail/methods/路径字符串转换.h"

namespace Sliver_Era
{
    std::filesystem::path 可执行文件目录(void)
    {
        //交由引擎获取可执行文件目录（内部已做失败回退）
        return SilverEngine::detail::exe_dir_get();
    }

    std::filesystem::path 资产路径(const std::filesystem::path& relative)
    {
        //以可执行文件目录为根拼接资产相对路径
        return SilverEngine::detail::absolute_path_get(std::filesystem::path(L"assets") / relative);
    }

    std::filesystem::path 存档目录(void)
    {
        return SilverEngine::detail::exe_dir_get() / L"saves";
    }

    std::filesystem::path 日志目录(void)
    {
        return SilverEngine::detail::exe_dir_get() / L"logs";
    }

    bool 目录确保(const std::filesystem::path& path)
    {
        std::error_code error;
        std::filesystem::create_directories(path, error);
        if (error)
        {
            SilverEngine::logger.warn("路径：目录创建失败 {}（{}）", 路径文本(path), error.message());
            return false;
        }
        return std::filesystem::is_directory(path);
    }

    std::string 路径文本(const std::filesystem::path& path)
    {
        //路径转 UTF-8 文本
        return SilverEngine::detail::path_to_string(path);
    }

    std::filesystem::path 文本路径(const std::string& text)
    {
        //UTF-8 文本转路径
        return SilverEngine::detail::string_to_path(text);
    }

    bool 资产路径自检运行(void)
    {
        bool ok = true;

        //可执行文件目录必须为绝对路径且存在
        const std::filesystem::path exe_dir = 可执行文件目录();
        if (!exe_dir.is_absolute())
        {
            SilverEngine::logger.error("路径自检：可执行文件目录不是绝对路径");
            ok = false;
        }
        if (!std::filesystem::is_directory(exe_dir))
        {
            SilverEngine::logger.error("路径自检：可执行文件目录不存在");
            ok = false;
        }

        //默认配置必须能在资产目录命中
        const std::filesystem::path config = 资产路径(std::filesystem::path(u8"config/游戏配置.json"));
        if (!std::filesystem::is_regular_file(config))
        {
            SilverEngine::logger.error("路径自检：默认配置未命中 {}", 路径文本(config));
            ok = false;
        }

        //缺失资产必须明确不存在
        const std::filesystem::path missing = 资产路径(std::filesystem::path(u8"config/不存在的资产.json"));
        if (std::filesystem::exists(missing))
        {
            SilverEngine::logger.error("路径自检：缺失资产被误判存在");
            ok = false;
        }

        //中文路径往返
        const std::string text = 路径文本(config);
        if (文本路径(text) != config)
        {
            SilverEngine::logger.error("路径自检：中文路径往返不一致");
            ok = false;
        }

        //存档 / 日志目录按需创建
        if (!目录确保(存档目录()))
        {
            SilverEngine::logger.error("路径自检：存档目录创建失败");
            ok = false;
        }
        if (!目录确保(日志目录()))
        {
            SilverEngine::logger.error("路径自检：日志目录创建失败");
            ok = false;
        }

        SilverEngine::logger.info("路径自检：{}（exe 目录 {}）", ok ? "通过" : "失败", 路径文本(exe_dir));
        return ok;
    }
}
