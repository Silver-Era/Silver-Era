#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>

#include <nlohmann/json.hpp>

#include "Engine/EngineRenderer/src/render/UI/用户界面.h"

namespace SilverEra
{
    /*
    外观配置
    界面与占位模型的配色、尺寸与布局参数；键名由消费方约定。
    配置缺失或键未命中时，消费方使用自身内置默认值。
    */
    class 外观配置
    {
    public:
        /*
        配置加载
        读取 颜色[键] = [r,g,b,a] 与 数值[键] = 数字；非法项跳过。
        根节点缺少 颜色/数值 任一分组时返回假。
        */
        bool 配置加载(const nlohmann::json& root);

        // 颜色查询（命中返回真并写入 out[4]）
        bool 颜色获取(const char* key, float out[4]) const;
        // 数值查询（命中返回真并写入 out）
        bool 数值获取(const char* key, float& out) const;

        // 是否没有任何有效项
        bool 空(void) const;

    private:
        //颜色项（RGBA）
        struct 颜色项
        {
            float rgba[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
        };

        //键 → 颜色
        std::unordered_map<std::string, 颜色项> 颜色表{};
        //键 → 数值
        std::unordered_map<std::string, float> 数值表{};
    };

    // 全局外观配置（未加载时为空）
    外观配置& 外观配置获取(void);

    // 从配置文件加载（失败保留旧配置并返回假）
    bool 外观配置文件加载(const std::filesystem::path& path);

    // 颜色查询（未命中返回内置默认值）
    SilverEngine::Ui_Color 外观颜色(const char* key, float r, float g, float b, float a);
    // 数值查询（未命中返回内置默认值）
    float 外观数值(const char* key, float fallback);

    /*
    外观配置自检
    校验颜色/数值解析、非法项跳过、未命中回落与空配置判定。
    */
    bool 外观配置自检运行(void);
}
