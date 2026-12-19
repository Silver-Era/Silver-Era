#include <gtest/gtest.h>

#include "System/物理/玩家碰撞.h"
#include "Presentation/相机/游戏相机.h"
#include "System/输入/输入映射配置.h"

//玩家碰撞自检
TEST(SilverEra_System, 玩家碰撞)
{
    EXPECT_TRUE(SilverEra::玩家碰撞自检运行());
}

//相机自检
TEST(SilverEra_System, 相机)
{
    EXPECT_TRUE(SilverEra::相机自检运行());
}

//输入映射配置自检
TEST(SilverEra_System, 映射配置)
{
    EXPECT_TRUE(SilverEra::映射配置自检运行());
}
