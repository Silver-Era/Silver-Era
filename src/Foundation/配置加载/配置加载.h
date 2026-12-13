#pragma once

#include <filesystem>

#include <nlohmann/json.hpp>

#include "Engine/EngineFoundation/src/event/Event_Broker/事件中转器.h"

namespace Sliver_Era
{
    /*
    配置模块接线
    把配置接收终端与引擎配置加载器终端的端口接到主循环持有的总线上；
    须在 配置模块初始化 之前调用一次，本模块不保存总线引用。
    */
    void 配置模块接线(SilverEngine::Event_Broker& broker);

    /*
    配置模块初始化
    建立接收终端与引擎配置加载器（终端端口由 配置模块接线 预先接好）；
    此后 配置读取 经「可信根目录 → 路由文件 → 配置投递」链路取配置。
    */
    bool 配置模块初始化(void);

    //配置模块关闭
    void 配置模块关闭(void);

    /*
    配置读取
    为指定配置文件生成临时路由并经引擎配置加载器投递，取回其配置根对象。
    配置文件缺失、格式非法或投递未达时返回假，结果保持空值。
    */
    bool 配置读取(const std::filesystem::path& path, nlohmann::json& receiver);
}
