#pragma once

#include <filesystem>

#include <nlohmann/json.hpp>

#include "Gameplay/存档/存档数据.h"

namespace Sliver_Era
{
    // 存档文件路径：<exe>/saves/世界存档.json
    std::filesystem::path 存档文件路径(void);

    // 写入存档（先写临时文件再替换；失败不留半成品）
    bool 存档写入(const std::filesystem::path& path, const 存档数据& save);
    // 读取存档（解析 → 迁移 → 反序列化）
    bool 存档读取(const std::filesystem::path& path, 存档数据& out);
    // 版本迁移入口（当前仅接受版本 1）
    bool 存档迁移(const nlohmann::json& root, 存档数据& out);

    /*
    存档文件自检
    校验往返、缺失文件、非法 JSON、未知版本与临时文件清理。
    */
    bool 存档文件自检运行(void);
}
