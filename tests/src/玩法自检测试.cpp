#include <gtest/gtest.h>

#include "Gameplay/物品/物品栏.h"
#include "Gameplay/资源/资源点.h"
#include "Gameplay/资源/地形射线.h"
#include "Gameplay/资源/资源交互.h"
#include "Gameplay/物品/掉落物.h"
#include "Gameplay/物品/合成配方.h"
#include "Gameplay/物品/初始物资.h"
#include "Gameplay/存档/玩法闭环.h"
#include "Gameplay/效应/效应结算.h"
#include "Gameplay/资源/采集规则.h"
#include "Gameplay/交互/碰撞交互.h"
#include "Gameplay/存档/存档数据.h"
#include "Gameplay/存档/存档文件.h"

//物品栏自检
TEST(SilverEra_Gameplay, 物品栏)
{
    EXPECT_TRUE(SilverEra::物品栏自检运行());
}

//资源点自检
TEST(SilverEra_Gameplay, 资源点)
{
    EXPECT_TRUE(SilverEra::资源点自检运行());
}

//地形射线自检
TEST(SilverEra_Gameplay, 地形射线)
{
    EXPECT_TRUE(SilverEra::地形射线自检运行());
}

//资源交互自检
TEST(SilverEra_Gameplay, 资源交互)
{
    EXPECT_TRUE(SilverEra::资源交互自检运行());
}

//掉落物自检
TEST(SilverEra_Gameplay, 掉落物)
{
    EXPECT_TRUE(SilverEra::掉落物自检运行());
}

//合成配方自检
TEST(SilverEra_Gameplay, 合成配方)
{
    EXPECT_TRUE(SilverEra::合成自检运行());
}

//初始物资自检
TEST(SilverEra_Gameplay, 初始物资)
{
    EXPECT_TRUE(SilverEra::初始物资自检运行());
}

//玩法闭环自检
TEST(SilverEra_Gameplay, 玩法闭环)
{
    EXPECT_TRUE(SilverEra::玩法闭环自检运行());
}

//效应自检
TEST(SilverEra_Gameplay, 效应)
{
    EXPECT_TRUE(SilverEra::效应自检运行());
}

//采集规则自检
TEST(SilverEra_Gameplay, 采集规则)
{
    EXPECT_TRUE(SilverEra::采集规则自检运行());
}

//碰撞交互自检
TEST(SilverEra_Gameplay, 碰撞交互)
{
    EXPECT_TRUE(SilverEra::碰撞交互自检运行());
}

//存档数据自检
TEST(SilverEra_Gameplay, 存档数据)
{
    EXPECT_TRUE(SilverEra::存档自检运行());
}

//存档文件自检
TEST(SilverEra_Gameplay, 存档文件)
{
    EXPECT_TRUE(SilverEra::存档文件自检运行());
}
