#include <gtest/gtest.h>

#ifdef _WIN32
#include <windows.h>
#endif

#include "Engine/EngineFoundation/src/event/Event_Broker/事件中转器.h"
#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "Foundation/资产路径/资产路径.h"
#include "Foundation/配置加载/配置加载.h"

/*
GTest 测试入口
按主程序同口径初始化事件总线与配置模块，再交给 gtest 运行全部用例；
输出为标准 GTest 控制台协议，供 SilverTester 列举、过滤与统计。
*/
int main(int argc, char** argv)
{
#ifdef _WIN32
    //控制台统一 UTF-8，避免中文用例名与日志乱码
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    //日志根目录（空串表示整个项目）
    SilverEngine::logger.root_set("");

    //事件总线与配置模块接线（与主程序全量自检同口径）
    SilverEngine::Event_Broker 事件总线{};
    SilverEra::配置模块接线(事件总线);
    if (!SilverEra::配置模块初始化())
        SilverEngine::logger.warn("测试：配置模块初始化失败，配置将保留默认值");

    //确保存档与日志目录存在
    SilverEra::目录确保(SilverEra::存档目录());
    SilverEra::目录确保(SilverEra::日志目录());

    ::testing::InitGoogleTest(&argc, argv);
    const int 结果 = RUN_ALL_TESTS();
    SilverEra::配置模块关闭();
    return 结果;
}
