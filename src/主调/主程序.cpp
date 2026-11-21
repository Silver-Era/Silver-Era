#include <cstdio>

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "框架/游戏应用.h"

/*
主程序
<1>解析命令行配置（窗口尺寸、最大帧数、隐藏窗口、自检）
<2>构造游戏应用并执行初始化、主循环与关闭
<3>返回进程退出码
*/
int main(int argc, char** argv)
{
    //设置日志根目录（空串表示整个项目）
    engine::logger.root_set("");

    //解析命令行
    Sliver_Era::应用配置 config{};
    if (!Sliver_Era::配置解析(config, argc, argv))
    {
        engine::logger.error("框架：命令行参数非法");
        return 2;
    }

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
