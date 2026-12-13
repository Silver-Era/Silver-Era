#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <utility>

#include "Engine/EngineFoundation/src/event/Event_Broker/事件中转器.h"
#include "Engine/EngineFoundation/src/event/Event_Terminal/事件终端.h"
#include "Engine/EngineSystem/src/collision/Collision_Proxy/碰撞代理器.h"
#include "World/实体/玩家.h"
#include "World/区块/区块坐标.h"

namespace SilverEra
{
    //玩家碰撞体半长（水平）
    inline constexpr float 玩家半长 = 0.3f;
    //玩家碰撞体半高
    inline constexpr float 玩家半高 = 0.9f;
    //地形碰撞区块半径（区块）
    inline constexpr std::int32_t 碰撞区块半径 = 1;
    //接触间隙（与表面保持的距离，保证下一次扫掠有自由行程）
    inline constexpr float 接触间隙 = 0.01f;
    //最小探测距离（静止或微动时的扫掠行程下限，否则扫掠探不到接触）
    inline constexpr float 最小探测距离 = 0.05f;
    /*
    可站立法线阈值
    接触法线的竖直分量达到该值即视作可站立地面（约 60 度以内的坡面）。
    */
    inline constexpr float 可站立法线阈值 = 0.5f;
    //贴面滑动轮数
    inline constexpr int 滑动轮数 = 2;

    /*
    玩家碰撞
    以引擎碰撞代理器（Collision_Proxy）承担玩家与地形网格的碰撞：
    碰撞空间固定为 terrain，玩家为扫掠移动盒体，地形为区块三角网格（静态）。

    引擎的检测是「查询式」：登记本帧位移后由碰撞空间推进对象并回报接触，
    扫掠接触给出命中比例、离散接触给出穿透深度，均无推力。
    故命中后由本模块按比例把状态与碰撞体一起退回到接触位置（经 Collider_Set 传送），
    再以去掉法向分量的剩余位移继续贴面滑动。
    */
    class 玩家碰撞
    {
    public:
        玩家碰撞(void) = default;
        ~玩家碰撞(void) = default;
        玩家碰撞(const 玩家碰撞&) = delete;
        玩家碰撞& operator=(const 玩家碰撞&) = delete;

        /*
        端口接线
        把本模块终端与碰撞代理器终端的端口接到主循环持有的总线；
        须在 初始化 之前调用一次，本模块不保存总线引用。
        */
        void 接线(SilverEngine::Event_Broker& broker);

        //初始化（建立事件终端与碰撞空间，构建玩家碰撞体）
        bool 初始化(void);
        //关闭（卸载碰撞空间并清空地形缓存）
        void 关闭(void);
        //可用判定
        bool 可用(void) const;

        //位置同步（瞬移后按新位置重建玩家碰撞体几何）
        bool 位置同步(float x, float y, float z);

        //玩家碰撞体编号（供碰撞体↔演员索引登记；0 表示未构建）
        std::uint64_t 玩家碰撞体编号(void) const;

        /*
        碰撞推进
        按本帧速度推进碰撞体并解析接触：命中后退回接触位置、清除法向速度并给着地标记，
        剩余位移沿接触面滑动；地形按玩家所在区块刷新（周围区块的网格碰撞体）。
        */
        void 推进(float dt, 玩家状态& state, std::uint64_t seed);

    private:
        //碰撞空间名称
        static const char* 空间名称(void);

        //事件发送（碰撞类别，接收方为空表示组播）
        bool 事件发送(const char* tag, const nlohmann::json& payload);
        //玩家碰撞体几何构建（以脚底位置为基准放置盒体）
        bool 玩家几何构建(float x, float y, float z);
        //区块网格碰撞体构建（网格落盘后以 mesh 几何挂载）
        bool 区块几何构建(std::uint64_t collider_ID, const 区块坐标& key, std::uint64_t seed);
        //地形刷新（周围区块的网格碰撞体）
        void 区块刷新(std::int32_t centre_x, std::int32_t centre_z, std::uint64_t seed);
        //位移施加（发送运动事件，碰撞空间在检测时施加）
        bool 位移施加(float dx, float dy, float dz);

        //接触结果
        struct 接触结果
        {
            //扫掠命中比例（1 表示未命中）
            float fraction = 1.0f;
            //离散穿透深度（0 表示未命中）
            float depth = 0.0f;
            //推出法线（世界轴，由碰撞体B指向碰撞体A）
            float normal[3] = { 0.0f, 0.0f, 0.0f };
        };

        //接触解析（扫掠取最早命中，离散取最深穿透）
        void 接触解析(const std::vector<SilverEngine::Collision_Detail>& details, 接触结果& result);
        //法向速度清除（消除朝向碰撞体的速度分量，法线须为单位向量）
        void 法向速度清除(玩家状态& state, const float normal[3]);

        //区块碰撞体缓存（区块列坐标 → 碰撞体编号）
        std::map<std::pair<std::int32_t, std::int32_t>, std::uint64_t> 区块碰撞体;

        //事件终端（接入事件中心）
        SilverEngine::Event_Terminal 事件终端{};
        //碰撞代理器
        SilverEngine::Collision_Proxy 代理{};
        //事件终端密钥
        std::uint64_t 事件密钥 = 0;
        //玩家碰撞体编号（0 表示未构建）
        std::uint64_t 玩家编号 = 0;
        //贴地保持帧数（接触隔帧出现时延续着地标记）
        std::uint32_t 贴地保持 = 0;
        //是否已就绪
        bool 就绪 = false;
    };

    /*
    玩家碰撞自检
    校验地形网格落地、着地与水平推进不穿透。
    */
    bool 玩家碰撞自检运行(void);
}
