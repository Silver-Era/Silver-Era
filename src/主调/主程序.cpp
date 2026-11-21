#include <cstdio>
#include <filesystem>

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "框架/资产路径.h"
#include "框架/游戏应用.h"

/*
主程序
<1>解析配置路径与命令行（默认值 → JSON → 命令行）
<2>配置/路径自检模式直接运行校验
<3>构造游戏应用并执行初始化、主循环与关闭
*/
int main(int argc, char** argv)
{
    //设置日志根目录（空串表示整个项目）
    engine::logger.root_set("");

    //确保存档与日志目录存在（失败只警告，不阻断启动）
    Sliver_Era::目录确保(Sliver_Era::存档目录());
    Sliver_Era::目录确保(Sliver_Era::日志目录());

    //默认配置路径：<exe 目录>/assets/config/游戏配置.json
    std::filesystem::path config_path = Sliver_Era::资产路径(
        std::filesystem::path(u8"config/游戏配置.json"));

    //预扫描 --config
    Sliver_Era::配置路径解析(argc, argv, config_path);

    //默认值 → JSON
    Sliver_Era::应用配置 config{};
    Sliver_Era::配置加载(config, config_path);

    //JSON → 命令行
    if (!Sliver_Era::配置解析(config, argc, argv))
    {
        engine::logger.error("框架：命令行参数非法");
        return 2;
    }

    //路径自检不进入渲染
    if (config.路径自检)
        return Sliver_Era::资产路径自检运行() ? 0 : 1;

    //配置自检不进入渲染
    if (config.配置自检)
        return Sliver_Era::配置自检运行(config_path) ? 0 : 1;

    //构造游戏应用
    Sliver_Era::游戏应用 app;
    //初始化
    if (!app.init(config))
    {
        app.shutdown();
        return 1;
    }

    //运行主循环
    const int exit_code = app.run();

    //关闭
    app.shutdown();
    return exit_code;
}
