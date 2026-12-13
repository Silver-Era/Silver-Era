#pragma once

#include <filesystem>

#include <nlohmann/json.hpp>

#include "Engine/EngineFoundation/src/event/Event_Broker/事件中转器.h"

namespace SilverEra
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

    /*
    配置核对
    按 assets/config/配置清单.json 中登记的键清单比对实际配置，
    报告缺失键与未知键（清单未登记的文件静默跳过，不影响配置读取本身）。
    */
    void 配置核对(const std::filesystem::path& config_path, const nlohmann::json& root);

    /*
    配置监视
    按秒级间隔轮询配置文件修改时间，供各配置消费方实现热重载；
    文件缺失后恢复可读时同样视为一次变更。
    */
    class 配置监视
    {
    public:
        //设置监视路径（清空已记录状态）
        void 路径设置(const std::filesystem::path& path);
        //加载成功后记录当前文件时间
        void 记录(void);
        //变更检测（内部限频到每秒一次；变化返回真并更新记录）
        bool 变更检测(float dt);
        //最近一次检测时文件是否可读
        bool 文件存在(void) const;
        //监视路径
        const std::filesystem::path& 路径获取(void) const;

    private:
        //监视路径
        std::filesystem::path 监视路径{};
        //上次记录的文件时间
        std::filesystem::file_time_type 文件时间{};
        //是否已记录文件时间
        bool 已记录 = false;
        //最近一次检测时文件是否可读
        bool 存在 = false;
        //上次检测时文件是否缺失（恢复可读时报告一次变更）
        bool 缺失过 = false;
        //累计检测间隔（秒）
        float 累计 = 0.0f;
    };

    /*
    配置监视自检
    校验首次记录不报告变更、写入后报告变更、缺失不报告变更与恢复后报告变更。
    */
    bool 配置监视自检运行(void);
}
