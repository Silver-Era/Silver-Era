#include <gtest/gtest.h>

#include "Engine/EngineFoundation/src/event/Event_Broker/事件中转器.h"
#include "Foundation/应用配置/应用配置.h"
#include "App/游戏应用/游戏应用.h"

namespace
{
    //与测试入口共用的全进程唯一事件总线
    SilverEngine::Event_Broker 测试总线{};

    //以隐藏窗口运行一次游戏应用自检模式，返回是否通过
    bool 运行应用自检(SilverEra::应用配置 config)
    {
        //隐藏窗口小分辨率，避免抢占桌面与无谓开销
        config.隐藏窗口 = true;
        config.垂直同步 = false;
        config.多重采样 = 1;
        config.窗口宽度 = 640;
        config.窗口高度 = 360;

        SilverEra::游戏应用 app;
        if (!app.init(config, 测试总线))
            return false;
        const int 退出码 = app.run();
        app.shutdown();
        return 退出码 == 0;
    }
}

//模块注册、初始化正序、更新正序与关闭逆序
TEST(SilverEra_Runtime, 模块调度)
{
    SilverEra::应用配置 config{};
    config.模块自检 = true;
    EXPECT_TRUE(运行应用自检(config));
}

//资源缓存引用计数与缺失资产
TEST(SilverEra_Runtime, 资源缓存)
{
    SilverEra::应用配置 config{};
    config.资源自检 = true;
    EXPECT_TRUE(运行应用自检(config));
}

//输入系统接入与主对象
TEST(SilverEra_Runtime, 输入系统)
{
    SilverEra::应用配置 config{};
    config.输入自检 = true;
    EXPECT_TRUE(运行应用自检(config));
}

//游戏界面控件与菜单显隐
TEST(SilverEra_Runtime, 游戏界面)
{
    SilverEra::应用配置 config{};
    config.界面自检 = true;
    EXPECT_TRUE(运行应用自检(config));
}

//快捷栏控件与显隐
TEST(SilverEra_Runtime, 快捷栏)
{
    SilverEra::应用配置 config{};
    config.快捷栏自检 = true;
    EXPECT_TRUE(运行应用自检(config));
}

//合成界面控件与显隐
TEST(SilverEra_Runtime, 合成界面)
{
    SilverEra::应用配置 config{};
    config.合成界面自检 = true;
    EXPECT_TRUE(运行应用自检(config));
}

//调试面板控件与显隐
TEST(SilverEra_Runtime, 调试面板)
{
    SilverEra::应用配置 config{};
    config.调试自检 = true;
    EXPECT_TRUE(运行应用自检(config));
}

//提示界面控件与暂停/错误显隐
TEST(SilverEra_Runtime, 提示界面)
{
    SilverEra::应用配置 config{};
    config.提示自检 = true;
    EXPECT_TRUE(运行应用自检(config));
}

//应用状态机：暂停不推进更新、恢复后继续、退出收敛
TEST(SilverEra_Runtime, 应用状态机)
{
    SilverEra::应用配置 config{};
    config.状态自检 = true;
    EXPECT_TRUE(运行应用自检(config));
}

//隐藏窗口启动冒烟：初始化、固定更新与主循环收敛
TEST(SilverEra_Runtime, 启动冒烟)
{
    SilverEra::应用配置 config{};
    config.固定更新次数 = 3;
    config.最大帧数 = 600;
    EXPECT_TRUE(运行应用自检(config));
}
