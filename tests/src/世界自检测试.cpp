#include <gtest/gtest.h>

#include "World/地形/地形网格.h"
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
