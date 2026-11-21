#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace Sliver_Era
{
    /*
    键位映射
    物理键名 → 语义命令。
    */
    struct 键位映射
    {
        // 物理键名（引擎键位名称表）
        std::string 键{};
        // 语义命令
        std::string 命令{};
    };

    /*
    轴映射
    输入源 → 轴名。
    */
    struct 轴映射
    {
        // 轴名
        std::string 轴{};
        // 来源（pointer.dx / pointer.dy / pointer.x / pointer.y）
        std::string 来源{};
        // 缩放系数
        double 缩放 = 1.0;
        // 钳制上限
        double 钳制 = 1.0;
    };

    /*
    输入映射配置
    键位与轴表；缺省使用内置默认值。
    */
    struct 输入映射配置
    {
        // 键位映射
        std::vector<键位映射> 映射;
        // 轴映射
        std::vector<轴映射> 轴表;

        // 填充默认映射（W/S/A/D/SPACE/ESCAPE + 鼠标 X/Y）
        void 默认填充(void);
    };

    /*
    映射配置加载
    从 JSON 文件读取；文件缺失、解析失败或字段非法时保留 config 原值并返回假。
    */
    bool 映射配置加载(const std::filesystem::path& path, 输入映射配置& config);

    // 默认配置文件路径：<exe>/assets/config/输入映射.json
    std::filesystem::path 映射配置默认路径(void);

    // 映射配置转 JSON（供 Input/Create 与 Input/Reload 共用）
    nlohmann::json 映射配置转JSON(const 输入映射配置& config);

    /*
    映射配置自检
    校验默认值、缺失文件、合法夹具、非法夹具与 JSON 转换。
    */
    bool 映射配置自检运行(void);
}
