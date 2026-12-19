#include <gtest/gtest.h>

#include <filesystem>

#include "Foundation/应用配置/应用配置.h"
#include "Foundation/玩法参数/玩法参数.h"
#include "Foundation/配置加载/配置加载.h"
#include "Foundation/资产路径/资产路径.h"
#include "Foundation/游戏设置/游戏设置.h"
#include "Foundation/运行日志/运行日志.h"
#include "Presentation/外观/外观配置.h"

//配置加载与归一自检
TEST(SilverEra_Foundation, 配置)
{
    const std::filesystem::path config_path =
        SilverEra::资产路径(std::filesystem::path(u8"config/游戏配置.json"));
    EXPECT_TRUE(SilverEra::配置自检运行(config_path));
}

//玩法参数自检
TEST(SilverEra_Foundation, 玩法参数)
{
    EXPECT_TRUE(SilverEra::玩法参数自检运行());
}

//配置监视自检
TEST(SilverEra_Foundation, 配置监视)
{
    EXPECT_TRUE(SilverEra::配置监视自检运行());
}

//外观配置自检
TEST(SilverEra_Foundation, 外观)
{
    EXPECT_TRUE(SilverEra::外观配置自检运行());
}

//资产路径自检
TEST(SilverEra_Foundation, 资产路径)
{
    EXPECT_TRUE(SilverEra::资产路径自检运行());
}

//游戏设置自检
TEST(SilverEra_Foundation, 设置)
{
    EXPECT_TRUE(SilverEra::设置自检运行());
}

//运行日志分级与落盘自检
TEST(SilverEra_Foundation, 运行日志)
{
    EXPECT_TRUE(SilverEra::运行日志自检运行());
}
