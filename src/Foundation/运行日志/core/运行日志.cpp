#include "Foundation/运行日志/运行日志.h"

#include <ctime>
#include <fstream>
#include <string>

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "Foundation/资产路径/资产路径.h"

namespace Sliver_Era
{
    namespace
    {
        //日志文件
        std::ofstream g_file;
        //最低级别
        日志级别 g_minimum = 日志级别::信息;
        //是否已初始化
        bool g_ready = false;

        //级别名称
        const char* 级别名称(日志级别 level)
        {
            switch (level)
            {
            case 日志级别::调试:
                return "调试";
            case 日志级别::信息:
                return "信息";
            case 日志级别::警告:
                return "警告";
            case 日志级别::错误:
                return "错误";
            }
            return "未知";
        }

        //当前时间文本
        std::string 时间文本(void)
        {
            const std::time_t now = std::time(nullptr);
            std::tm local{};
            localtime_s(&local, &now);
            char buffer[16] = {};
            std::strftime(buffer, sizeof(buffer), "%H:%M:%S", &local);
            return buffer;
        }

        //时间戳（文件名用）
        std::string 时间戳文本(void)
        {
            const std::time_t now = std::time(nullptr);
            std::tm local{};
            localtime_s(&local, &now);
            char buffer[24] = {};
            std::strftime(buffer, sizeof(buffer), "%Y%m%d_%H%M%S", &local);
            return buffer;
        }

        //统计文件行数
        std::size_t 文件行数(const std::filesystem::path& path)
        {
            std::ifstream file(path);
            if (!file)
                return 0;

            std::size_t count = 0;
            std::string line;
            while (std::getline(file, line))
                ++count;
            return count;
        }
    }

    日志级别 日志级别解析(const std::string& text)
    {
        if (text == "debug")
            return 日志级别::调试;
        if (text == "warn")
            return 日志级别::警告;
        if (text == "error")
            return 日志级别::错误;
        return 日志级别::信息;
    }

    bool 运行日志初始化(日志级别 minimum, const std::filesystem::path& path)
    {
        //先关闭旧的
        运行日志关闭();

        //确保父目录存在
        目录确保(path.parent_path());

        //追加打开
        g_file.open(path, std::ios::app);
        if (!g_file)
        {
            SilverEngine::logger.error("运行日志：无法打开 {}", 路径文本(path));
            return false;
        }

        g_minimum = minimum;
        g_ready = true;

        //文件头
        g_file << "==== 白银纪元运行日志 " << 时间戳文本() << " ====\n";
        g_file.flush();
        return true;
    }

    void 运行日志关闭(void)
    {
        if (!g_ready)
            return;

        //文件尾
        g_file << "==== 运行日志结束 ====\n";
        g_file.flush();
        g_file.close();
        g_ready = false;
    }

    void 日志写入(日志级别 level, const std::string& text)
    {
        //未初始化或低于最低级别
        if (!g_ready || level < g_minimum)
            return;

        g_file << "[" << 级别名称(level) << "] " << 时间文本() << " " << text << "\n";
        g_file.flush();
    }

    std::filesystem::path 运行日志默认路径(void)
    {
        const std::string name = "运行_" + 时间戳文本() + ".log";
        return 日志目录() / 文本路径(name);
    }

    bool 运行日志自检运行(void)
    {
        bool ok = true;

        //自检文件放在日志目录
        const std::filesystem::path path = 日志目录() / std::filesystem::path(u8"自检.log");
        std::error_code error;
        std::filesystem::remove(path, error);

        //调试级别：四级全部写入
        if (!运行日志初始化(日志级别::调试, path))
            return false;
        日志调试("自检 调试");
        日志信息("自检 信息");
        日志警告("自检 警告");
        日志错误("自检 错误");
        运行日志关闭();
        if (文件行数(path) != 6)
        {
            SilverEngine::logger.error("日志自检：调试级别行数不符");
            ok = false;
        }

        //警告级别：只写警告与错误（追加后总行数 6 + 4 = 10）
        if (!运行日志初始化(日志级别::警告, path))
            return false;
        日志调试("自检 调试");
        日志信息("自检 信息");
        日志警告("自检 警告");
        日志错误("自检 错误");
        运行日志关闭();
        if (文件行数(path) != 10)
        {
            SilverEngine::logger.error("日志自检：级别过滤不符");
            ok = false;
        }

        //清理自检文件
        std::filesystem::remove(path, error);
        SilverEngine::logger.info("日志自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
