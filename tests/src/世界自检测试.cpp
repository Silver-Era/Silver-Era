#include <gtest/gtest.h>

#include "World/地形/地形网格.h"
#include "World/地形/生物群系.h"
#include "World/区块/地形流式.h"
#include "World/时间/世界时间.h"
#include "World/光照/光照.h"
#include "World/性能/世界性能.h"
#include "World/实体/实体.h"
#include "World/实体/玩家.h"
#include "World/对象/演员系统.h"

//地形网格自检
TEST(SilverEra_World, 地形网格)
{
    EXPECT_TRUE(SilverEra::地形网格自检运行());
}

//生物群系自检（温湿度平滑场与四类群系覆盖）
TEST(SilverEra_World, 生物群系)
{
    EXPECT_TRUE(SilverEra::生物群系自检运行());
}

//地形流式加载自检
TEST(SilverEra_World, 地形流式)
{
    EXPECT_TRUE(SilverEra::地形流式自检运行());
}

//世界时间自检
TEST(SilverEra_World, 世界时间)
{
    EXPECT_TRUE(SilverEra::世界时间自检运行());
}

//光照自检
TEST(SilverEra_World, 光照)
{
    EXPECT_TRUE(SilverEra::光照自检运行());
}

//二次元光照默认口径：高环境光低方向光、白天保持蓝天、黄昏偏暖、夜间压暗
TEST(SilverEra_World, 光照二次元曲线)
{
    const SilverEra::光照配置 默认{};
    //高调平涂：白天环境光明显高于方向光
    EXPECT_GT(默认.白天环境光, 默认.白天强度);
    //夜间显著压暗
    EXPECT_LT(默认.夜间环境光, 默认.白天环境光);
    EXPECT_LT(默认.夜间强度, 默认.白天强度);
    //淡雾保持画面明快
    EXPECT_LE(默认.雾密度, 0.0025f);

    float 正午色[3] = {};
    float 正午天[3] = {};
    float 正午强度 = 0.0f;
    float 正午环境 = 0.0f;
    SilverEra::光照采样(默认, 12.0f, 正午色, &正午强度, &正午环境, 正午天);
    //正午蓝天：蓝分量高于红分量
    EXPECT_GT(正午天[2], 正午天[0]);
    //11..16 时保持白天蓝天与正午光（不提前泛黄）
    float 下午色[3] = {};
    float 下午天[3] = {};
    float 下午强度 = 0.0f;
    float 下午环境 = 0.0f;
    SilverEra::光照采样(默认, 14.0f, 下午色, &下午强度, &下午环境, 下午天);
    EXPECT_FLOAT_EQ(下午天[0], 正午天[0]);
    EXPECT_FLOAT_EQ(下午天[1], 正午天[1]);
    EXPECT_FLOAT_EQ(下午天[2], 正午天[2]);
    EXPECT_FLOAT_EQ(下午色[0], 正午色[0]);
    EXPECT_FLOAT_EQ(下午色[1], 正午色[1]);
    EXPECT_FLOAT_EQ(下午色[2], 正午色[2]);
    //太阳高度随时刻下降，强度低于正午但仍保持白天水平
    EXPECT_GT(下午强度, 默认.夜间强度);
    //黄昏暖色：红分量高于蓝分量，强度低于正午
    float 黄昏色[3] = {};
    float 黄昏天[3] = {};
    float 黄昏强度 = 0.0f;
    float 黄昏环境 = 0.0f;
    SilverEra::光照采样(默认, 18.0f, 黄昏色, &黄昏强度, &黄昏环境, 黄昏天);
    EXPECT_GT(黄昏色[0], 黄昏色[2]);
    EXPECT_LT(黄昏强度, 正午强度);
    //夜间：低环境光、夜空偏暗蓝
    float 夜色[3] = {};
    float 夜天[3] = {};
    float 夜强度 = 0.0f;
    float 夜环境 = 0.0f;
    SilverEra::光照采样(默认, 22.0f, 夜色, &夜强度, &夜环境, 夜天);
    EXPECT_LT(夜环境, 正午环境);
    EXPECT_LT(夜天[2], 正午天[2]);
}

//世界性能自检
TEST(SilverEra_World, 世界性能)
{
    EXPECT_TRUE(SilverEra::世界性能自检运行());
}

//实体与组件自检
TEST(SilverEra_World, 实体)
{
    EXPECT_TRUE(SilverEra::实体自检运行());
}

//对象自检
TEST(SilverEra_World, 对象)
{
    EXPECT_TRUE(SilverEra::对象自检运行());
}

//玩家实体自检
TEST(SilverEra_World, 玩家)
{
    EXPECT_TRUE(SilverEra::玩家自检运行());
}
