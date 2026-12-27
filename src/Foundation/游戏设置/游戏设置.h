#pragma once

#include <cstdint>
#include <filesystem>

#include "Foundation/应用配置/应用配置.h"

namespace SilverEra
{
    /*
    游戏设置
    画质、垂直同步、视距、分辨率、亮度、帧率上限与视角灵敏度；保存到用户存档目录。
    */
    struct 游戏设置
    {
        // 多重采样（1 / 2 / 4 / 8）
        std::uint32_t 多重采样 = 4;
        // 画质档（0 低 / 1 中 / 2 高；默认高）
        std::uint32_t 画质档 = 2;
        // 垂直同步
        bool 垂直同步 = true;
        // 视距（区块半径，1..8）
        std::uint32_t 视距 = 2;
        // 分辨率宽高
        std::uint32_t 分辨率宽度 = 1600;
        std::uint32_t 分辨率高度 = 900;
        // 亮度倍率（0.5..1.5；1 为原始亮度）
        float 亮度 = 1.0f;
        // 帧率上限（0 = 不限制；垂直同步开启时忽略）
        std::uint32_t 帧率上限 = 60;
        // 视角灵敏度（弧度/像素，0.0005..0.02）
        float 视角灵敏度 = 0.0025f;
    };

    // 从启动配置生成默认设置
    游戏设置 设置默认获取(const 应用配置& config);
    // 归一化：MSAA/视距/分辨率非法值回落
    void 设置归一(游戏设置& settings);
    // 设置文件路径：<exe>/saves/设置.json
    std::filesystem::path 设置文件路径(void);
    // 保存设置（父目录不存在时创建）
    bool 设置保存(const std::filesystem::path& path, const 游戏设置& settings);
    // 加载设置（失败保留原值并返回假）
    bool 设置加载(const std::filesystem::path& path, 游戏设置& settings);

    /*
    设置自检
    校验默认值、归一化、保存/加载往返与非法文件。
    */
    bool 设置自检运行(void);
}
