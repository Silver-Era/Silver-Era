#include <gtest/gtest.h>

#ifdef _WIN32
#include <windows.h>
#endif

#include "Engine/EngineFoundation/src/event/Event_Broker/事件中转器.h"
#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "Foundation/资产路径/资产路径.h"
#include "Foundation/配置加载/配置加载.h"

/*
运行时 GTest 测试入口
需要渲染器与主循环的用例共用本入口：按主程序同口径初始化事件总线、配置模块与目录，
再交给 gtest 运行；测试进程使用隐藏窗口，不抢占桌面。
*/
int main(int argc, char** argv)
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    SilverEngine::logger.root_set("");

    SilverEngine::Event_Broker 事件总线{};
    SilverEra::配置模块接线(事件总线);
    if (!SilverEra::配置模块初始化())
        SilverEngine::logger.warn("测试：配置模块初始化失败，配置将保留默认值");

    SilverEra::目录确保(SilverEra::存档目录());
    SilverEra::目录确保(SilverEra::日志目录());

    ::testing::InitGoogleTest(&argc, argv);
    const int 结果 = RUN_ALL_TESTS();
    SilverEra::配置模块关闭();
    return 结果;
}
