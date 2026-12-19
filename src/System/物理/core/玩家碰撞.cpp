#include "System/物理/玩家碰撞.h"

#include <cmath>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "Engine/EngineFoundation/src/event/Common/事件协议.h"
#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "Engine/EngineSystem/src/collision/Common/碰撞事件.h"

#include "Foundation/玩法参数/玩法参数.h"
#include "Foundation/运行日志/运行日志.h"
#include "World/地形/地形网格.h"
#include "World/地形/地形生成.h"

namespace SilverEra
{
    namespace
    {
        //列坐标（脚底位置 → 所在列）
        std::int32_t 列坐标(float value)
        {
            return static_cast<std::int32_t>(std::floor(value));
        }

        //区块坐标（列坐标 → 区块索引，向下取整）
        std::int32_t 区块索引(std::int32_t column)
        {
            return column >= 0 ? column / 区块边长 : (column - 区块边长 + 1) / 区块边长;
        }

        /*
        终端端口绑定
        把终端的接入端口与发送端口接到主循环持有的总线；接收端口由各系统 attach 时自行登记。
        */
        void 端口绑定(SilverEngine::Event_Terminal& terminal, SilverEngine::Event_Broker& broker)
        {
            //中转站接入端口（转交中转站处理并回传接入应答）
            terminal->bind(SilverEngine::Port_ID::Broker_Attacher,
                [&broker](std::shared_ptr<SilverEngine::Event> attach_info,
                    std::function<void(std::shared_ptr<SilverEngine::Event>)> receiver)
                {
                    return broker.attach(std::move(attach_info), std::move(receiver));
                });
            //单事件发送端口
            terminal->bind(SilverEngine::Port_ID::Evt_Sender,
                [&broker](std::shared_ptr<SilverEngine::Event> evt)
                {
                    broker.receive(std::move(evt));
                });
        }

        //检测方式（纯平移扫掠；静态对象间的离散检测不成立，运动全部走扫掠）
        SilverEngine::Detection_Mode 检测方式生成(void)
        {
            SilverEngine::Detection_Mode mode;
            //纯平移扫掠
            mode.is_swept_volume = true;
            //单段扫掠
            mode.step_length = 1;
            return mode;
        }

        //三元数组（JSON）
        nlohmann::json 三元组(float x, float y, float z)
        {
            return nlohmann::json::array({ x, y, z });
        }

        //向量长度
        float 长度(const float vector[3])
        {
            return std::sqrt(vector[0] * vector[0] + vector[1] * vector[1]
                + vector[2] * vector[2]);
        }

        /*
        自检项检查
        条件不成立时记录失败项名称并返回假。
        */
        bool 检查(bool condition, const char* name)
        {
            //失败项单独留痕
            if (!condition)
                日志错误("玩家碰撞自检：{} 失败", name);
            return condition;
        }

        //浮点近似比较
        bool 近似(float left, float right, float epsilon)
        {
            return std::fabs(left - right) <= epsilon;
        }

        /*
        接触修正偏移
        可站立面沿竖直方向抬升（避免沿斜坡法线推出造成水平漂移），
        墙面与顶面沿法线推出。
        */
        void 接触偏移生成(const float normal[3], float distance, float offset[3])
        {
            //可站立面：按法线竖直分量折算抬升高度
            if (normal[1] >= 可站立法线阈值)
            {
                offset[0] = 0.0f;
                offset[1] = distance / normal[1];
                offset[2] = 0.0f;
                return;
            }
            //其余接触面沿法线推出
            offset[0] = normal[0] * distance;
            offset[1] = normal[1] * distance;
            offset[2] = normal[2] * distance;
        }
    }

    const char* 玩家碰撞::空间名称(void)
    {
        static const char* name = "terrain";
        return name;
    }

    bool 玩家碰撞::事件发送(const char* tag, const nlohmann::json& payload)
    {
        //构造碰撞类别事件（接收方为空即组播给订阅者）
        auto evt = 事件终端.build(SilverEngine::Event_Identity(
            SilverEngine::collision_event::category, tag));
        if (evt == nullptr)
        {
            SilverEngine::logger.error("玩家碰撞：事件构造失败({})", tag);
            return false;
        }
        //写入事件载荷
        evt->config = payload;
        //发送事件
        if (!事件终端.send(evt, 事件密钥))
        {
            SilverEngine::logger.error("玩家碰撞：事件发送失败({})", tag);
            return false;
        }
        return true;
    }

    bool 玩家碰撞::玩家几何构建(float x, float y, float z)
    {
        //配置中的玩家碰撞体半长与半高
        const 玩法参数表& 参数 = 玩法参数获取();
        //玩家盒体几何（基准位置取盒体中心，脚底位置抬高半高）
        nlohmann::json geometry = nlohmann::json::object();
        geometry["type"] = "box";
        geometry["half_extent"] = 三元组(参数.玩家碰撞半长, 参数.玩家碰撞半高,
            参数.玩家碰撞半长);
        geometry["position"] = 三元组(x, y + 参数.玩家碰撞半高, z);

        //碰撞体设置载荷（含基准位置即同时完成传送）
        nlohmann::json payload = nlohmann::json::object();
        payload[SilverEngine::collision_event::field_region] = 空间名称();
        payload[SilverEngine::collision_event::field_collider_ID] = 玩家编号;
        payload[SilverEngine::collision_event::field_geometry] = geometry;
        return 事件发送(SilverEngine::collision_event::collider_set, payload);
    }

    bool 玩家碰撞::区块几何构建(std::uint64_t collider_ID, const 区块坐标& key,
        std::uint64_t seed)
    {
        //区块地形网格（资产优先，否则高度场生成）
        SilverEngine::Mesh_Data mesh;
        地形网格生成(seed, key, mesh);
        //网格落盘（碰撞体以文件路径引用 mesh 几何）
        const std::string mesh_path = 碰撞网格落盘(key, mesh);
        if (mesh_path.empty())
        {
            SilverEngine::logger.error("玩家碰撞：区块碰撞网格生成失败 ({},{})", key.x, key.z);
            return false;
        }

        //mesh 几何
        nlohmann::json geometry = nlohmann::json::object();
        geometry["type"] = "mesh";
        geometry["mesh_path"] = mesh_path;

        //碰撞体设置载荷
        nlohmann::json payload = nlohmann::json::object();
        payload[SilverEngine::collision_event::field_region] = 空间名称();
        payload[SilverEngine::collision_event::field_collider_ID] = collider_ID;
        payload[SilverEngine::collision_event::field_geometry] = geometry;
        return 事件发送(SilverEngine::collision_event::collider_set, payload);
    }

    bool 玩家碰撞::位移施加(float dx, float dy, float dz)
    {
        //运动事件载荷（纯平移）
        nlohmann::json payload = nlohmann::json::object();
        payload[SilverEngine::collision_event::field_collider_ID] = 玩家编号;
        payload[SilverEngine::collision_event::field_motion] =
            nlohmann::json::object({ { "translation", 三元组(dx, dy, dz) } });
        return 事件发送(SilverEngine::collision_event::collider_motion, payload);
    }

    void 玩家碰撞::区块刷新(std::int32_t centre_x, std::int32_t centre_z, std::uint64_t seed)
    {
        //本次需要的区块集合
        std::set<std::pair<std::int32_t, std::int32_t>> needed;
        for (std::int32_t offset_x = -碰撞区块半径; offset_x <= 碰撞区块半径; ++offset_x)
            for (std::int32_t offset_z = -碰撞区块半径; offset_z <= 碰撞区块半径; ++offset_z)
                needed.insert({ centre_x + offset_x, centre_z + offset_z });

        //卸载已移出范围的区块
        for (auto it = 区块碰撞体.begin(); it != 区块碰撞体.end();)
        {
            //仍在范围内则保留
            if (needed.count(it->first))
            {
                ++it;
                continue;
            }
            代理.collider_unload(it->second, 空间名称());
            it = 区块碰撞体.erase(it);
        }

        //补齐缺失区块
        for (const auto& column : needed)
        {
            //已建则跳过
            if (区块碰撞体.count(column))
                continue;
            //构建碰撞体编号
            const std::optional<std::uint64_t> collider_ID = 代理.collider_build(空间名称());
            if (!collider_ID.has_value())
            {
                SilverEngine::logger.error("玩家碰撞：区块碰撞体构建失败");
                continue;
            }
            //几何构建失败则回收编号
            const 区块坐标 key{ column.first, 0, column.second };
            if (!区块几何构建(collider_ID.value(), key, seed))
            {
                代理.collider_unload(collider_ID.value(), 空间名称());
                continue;
            }
            区块碰撞体[column] = collider_ID.value();
        }
    }

    void 玩家碰撞::接触解析(const std::vector<SilverEngine::Collision_Detail>& details,
        接触结果& result)
    {
        //逐对筛选玩家相关接触：扫掠取最早命中比例，离散取最深穿透
        for (const SilverEngine::Collision_Detail& detail : details)
        {
            //跳过不含玩家碰撞体的碰撞对
            if (detail.collider_A != 玩家编号 && detail.collider_B != 玩家编号)
                continue;
            //法线由碰撞体B指向碰撞体A，玩家为A时即为推出方向
            const float side = detail.collider_A == 玩家编号 ? 1.0f : -1.0f;
            for (const SilverEngine::Collision_Contact& contact : detail.contacts)
            {
                //扫掠命中（无穿透深度）
                if (!(contact.depth > 0.0f))
                {
                    //只保留最早命中
                    if (contact.fraction >= result.fraction)
                        continue;
                    result.fraction = contact.fraction;
                    result.normal[0] = side * contact.normal.x();
                    result.normal[1] = side * contact.normal.y();
                    result.normal[2] = side * contact.normal.z();
                    continue;
                }
                //离散命中（只保留最深穿透）
                if (contact.depth <= result.depth)
                    continue;
                result.depth = contact.depth;
                result.normal[0] = side * contact.normal.x();
                result.normal[1] = side * contact.normal.y();
                result.normal[2] = side * contact.normal.z();
            }
        }
    }

    void 玩家碰撞::法向速度清除(玩家状态& state, const float normal[3])
    {
        //速度在法线上的投影
        const float normal_speed = state.velocity[0] * normal[0]
            + state.velocity[1] * normal[1] + state.velocity[2] * normal[2];
        //只消除朝向碰撞体的分量
        if (!(normal_speed < 0.0f))
            return;
        state.velocity[0] -= normal[0] * normal_speed;
        state.velocity[1] -= normal[1] * normal_speed;
        state.velocity[2] -= normal[2] * normal_speed;
    }

    void 玩家碰撞::接线(SilverEngine::Event_Broker& broker)
    {
        //本模块终端：接入端口与发送端口
        端口绑定(事件终端, broker);
        //碰撞代理器终端：接入端口与发送端口
        端口绑定(代理.event_terminal, broker);
    }

    bool 玩家碰撞::初始化(void)
    {
        //重复初始化直接返回
        if (就绪)
            return true;

        //事件终端密钥生成
        const std::optional<std::int64_t> key = 事件终端.key();
        if (!key.has_value())
        {
            SilverEngine::logger.error("玩家碰撞：终端密钥生成失败");
            return false;
        }
        事件密钥 = static_cast<std::uint64_t>(key.value());
        //事件终端接入中转站（取回中转站分配的用户身份密钥）
        if (!事件终端.attach(事件密钥).has_value())
        {
            SilverEngine::logger.error("玩家碰撞：事件终端接入失败");
            return false;
        }

        //碰撞代理器接入（终端端口已由 接线 接好）
        代理.attach();

        //碰撞空间构建并激活（检测结果事件关闭，避免逐帧事件开销）
        if (!代理.region_build(空间名称()) || !代理.region_state_set(空间名称(), true))
        {
            SilverEngine::logger.error("玩家碰撞：碰撞空间构建失败");
            return false;
        }
        代理.region_event_output_set(空间名称(), false);

        //玩家碰撞体构建
        const std::optional<std::uint64_t> collider_ID = 代理.collider_build(空间名称());
        if (!collider_ID.has_value())
        {
            SilverEngine::logger.error("玩家碰撞：玩家碰撞体构建失败");
            return false;
        }
        玩家编号 = collider_ID.value();
        代理.collider_set(玩家编号, 检测方式生成());

        就绪 = true;
        SilverEngine::logger.info("玩家碰撞：已接入（玩家碰撞体 {}）", 玩家编号);
        return true;
    }

    void 玩家碰撞::关闭(void)
    {
        //未就绪无需清理
        if (!就绪)
            return;

        代理.region_unload(空间名称());
        区块碰撞体.clear();
        玩家编号 = 0;
        就绪 = false;
    }

    bool 玩家碰撞::可用(void) const
    {
        return 就绪;
    }

    bool 玩家碰撞::位置同步(float x, float y, float z)
    {
        //未就绪无法同步
        if (!就绪)
            return false;
        return 玩家几何构建(x, y, z);
    }

    std::uint64_t 玩家碰撞::玩家碰撞体编号(void) const
    {
        return 玩家编号;
    }

    void 玩家碰撞::推进(float dt, 玩家状态& state, std::uint64_t seed)
    {
        //未就绪不推进
        if (!就绪)
            return;

        //本帧剩余位移
        float remaining[3] = { state.velocity[0] * dt, state.velocity[1] * dt,
            state.velocity[2] * dt };

        //地形按本帧将要到达的区块刷新
        区块刷新(区块索引(列坐标(state.position[0] + remaining[0])),
            区块索引(列坐标(state.position[2] + remaining[2])), seed);

        //本帧是否获得可站立接触
        bool grounded = false;

        //逐轮推进：命中后退回接触位置，剩余位移沿接触面滑动
        for (int round = 0; round <= 滑动轮数; ++round)
        {
            //本轮真实位移长度
            const float length = 长度(remaining);
            //无剩余位移则结束
            if (!(length > 0.0f))
                break;

            //探测位移：真实位移过短时沿同方向延长，保证扫掠有足够行程
            float probe[3] = { remaining[0], remaining[1], remaining[2] };
            float probe_length = length;
            if (length < 最小探测距离)
            {
                const float scale = 最小探测距离 / length;
                probe[0] *= scale;
                probe[1] *= scale;
                probe[2] *= scale;
                probe_length = 最小探测距离;
            }

            //本轮起点
            const float start[3] = { state.position[0], state.position[1], state.position[2] };

            //递交探测位移（碰撞空间在检测时推进碰撞体）
            if (!位移施加(probe[0], probe[1], probe[2]))
                return;
            state.position[0] += probe[0];
            state.position[1] += probe[1];
            state.position[2] += probe[2];

            //执行检测
            const std::optional<std::vector<SilverEngine::Collision_Detail>> details =
                代理.region_detect(空间名称());

            //检测不可用：按真实位移推进并结束
            if (!details.has_value())
            {
                state.position[0] = start[0] + remaining[0];
                state.position[1] = start[1] + remaining[1];
                state.position[2] = start[2] + remaining[2];
                玩家几何构建(state.position[0], state.position[1], state.position[2]);
                break;
            }

            //解析接触
            接触结果 result;
            接触解析(details.value(), result);

            //未命中：只走真实位移（探测多出的部分退回）
            if (!(result.fraction < 1.0f) && !(result.depth > 0.0f))
            {
                state.position[0] = start[0] + remaining[0];
                state.position[1] = start[1] + remaining[1];
                state.position[2] = start[2] + remaining[2];
                玩家几何构建(state.position[0], state.position[1], state.position[2]);
                break;
            }

            //接触法线单位化（引擎回报的法线未必为单位向量）
            float normal[3] = { result.normal[0], result.normal[1], result.normal[2] };
            const float normal_length = 长度(normal);
            if (!(normal_length > 0.0f))
                break;
            normal[0] /= normal_length;
            normal[1] /= normal_length;
            normal[2] /= normal_length;

            /*
            速度处理
            可站立地面：只清除下沉速度，不做切向投影，避免斜坡上被重力持续带偏而无限下滑；
            墙面与顶面：清除朝向接触面的速度分量。
            */
            if (normal[1] >= 可站立法线阈值)
            {
                grounded = true;
                if (state.velocity[1] < 0.0f)
                    state.velocity[1] = 0.0f;
            }
            else
                法向速度清除(state, normal);

            //---------- 扫掠命中：走到接触位置，剩余位移切向滑动 ----------
            if (result.fraction < 1.0f)
            {
                //实际可走距离（命中比例 × 探测长度，且不超过真实位移）
                float travel = result.fraction * probe_length;
                if (travel > length)
                    travel = length;
                if (travel < 0.0f)
                    travel = 0.0f;

                //回到「起点 + 实际位移」
                const float scale_back = travel / probe_length;
                state.position[0] = start[0] + probe[0] * scale_back;
                state.position[1] = start[1] + probe[1] * scale_back;
                state.position[2] = start[2] + probe[2] * scale_back;

                //留出接触间隙（保证下一次扫掠起点不贴面）
                float offset[3] = { 0.0f, 0.0f, 0.0f };
                接触偏移生成(normal, 接触间隙, offset);
                state.position[0] += offset[0];
                state.position[1] += offset[1];
                state.position[2] += offset[2];

                //碰撞体按修正后的位置重建（等价于传送）
                if (!玩家几何构建(state.position[0], state.position[1], state.position[2]))
                    return;

                //剩余真实位移去掉法向分量后继续滑动
                const float residual = 1.0f - travel / length;
                float slide[3] = { remaining[0] * residual, remaining[1] * residual,
                    remaining[2] * residual };
                const float along = slide[0] * normal[0] + slide[1] * normal[1]
                    + slide[2] * normal[2];
                remaining[0] = slide[0] - normal[0] * along;
                remaining[1] = slide[1] - normal[1] * along;
                remaining[2] = slide[2] - normal[2] * along;
                continue;
            }

            /*
            已穿透（离散接触）
            扫掠只在起点无重叠时才能探到接触，贴面或已陷入时只由离散通道回报，
            故此处必须按穿透深度把碰撞体整体推出，否则穿透会逐帧累积。
            */
            state.position[0] = start[0] + remaining[0];
            state.position[1] = start[1] + remaining[1];
            state.position[2] = start[2] + remaining[2];
            float offset[3] = { 0.0f, 0.0f, 0.0f };
            接触偏移生成(normal, result.depth + 接触间隙, offset);
            state.position[0] += offset[0];
            state.position[1] += offset[1];
            state.position[2] += offset[2];
            if (!玩家几何构建(state.position[0], state.position[1], state.position[2]))
                return;
            break;
        }

        /*
        贴地保持：静止贴地时接触可能隔数帧才出现一次（实测约 3 帧周期），
        延长保持帧数覆盖该周期，避免 on_ground 抖动导致跳跃判定与动作状态机误切。
        */
        if (grounded)
            贴地保持 = 6;
        else if (贴地保持 > 0)
            --贴地保持;
        state.on_ground = grounded || 贴地保持 > 0;

        //清空已登记运动，避免下一帧重复施加
        位移施加(0.0f, 0.0f, 0.0f);
    }

    bool 玩家碰撞自检运行(void)
    {
        bool ok = true;
        const std::uint64_t seed = 20261212;

        //初始化碰撞空间（自检自带一条总线，随用例作用域释放）
        SilverEngine::Event_Broker 中转器{};
        玩家碰撞 collision;
        collision.接线(中转器);
        ok = 检查(collision.初始化(), "碰撞空间初始化") && ok;
        //初始化失败无法继续
        if (!collision.可用())
        {
            日志信息("玩家碰撞自检：{}", "失败");
            return false;
        }

        //单步时长
        const float step = 1.0f / 60.0f;
        //目标列的地表高度（新地形含山地与河谷，原点附近未必平坦：优先找一块平原）
        std::int32_t test_x = 0;
        std::int32_t test_z = 0;
        bool found_plain = false;
        bool found_flat = false;
        for (std::int32_t radius = 0; radius <= 96; radius += 4)
            for (std::int32_t dz = -radius; dz <= radius; dz += 4)
                for (std::int32_t dx = -radius; dx <= radius; dx += 4)
                {
                    const 地形列 column = 地形列生成(seed, dx, dz);
                    //平原最平坦，适合验证落地与站立
                    if (column.类型 != 地形类型::平原)
                        continue;
                    if (!found_plain)
                    {
                        test_x = dx;
                        test_z = dz;
                        found_plain = true;
                    }
                    //优先选 2×2 列高完全一致的平地，避免微坡影响着地判定
                    const std::int32_t h00 = 地形高度生成(seed, dx, dz);
                    const std::int32_t h10 = 地形高度生成(seed, dx + 1, dz);
                    const std::int32_t h01 = 地形高度生成(seed, dx, dz + 1);
                    const std::int32_t h11 = 地形高度生成(seed, dx + 1, dz + 1);
                    if (h00 == h10 && h00 == h01 && h00 == h11)
                    {
                        test_x = dx;
                        test_z = dz;
                        found_flat = true;
                        break;
                    }
                }
        if (!found_plain)
            日志警告("玩家碰撞自检：附近未找到平原，退回原点测试");
        const float surface = 地形顶面高度(seed, test_x, test_z);
        const float test_center_x = static_cast<float>(test_x) + 0.5f;
        const float test_center_z = static_cast<float>(test_z) + 0.5f;

        //落地：自高处下落后停在地表附近
        玩家状态 state;
        state.position[0] = test_center_x;
        state.position[1] = surface + 6.0f;
        state.position[2] = test_center_z;
        state.velocity[0] = 0.0f;
        state.velocity[1] = 0.0f;
        state.velocity[2] = 0.0f;
        ok = 检查(collision.位置同步(test_center_x, surface + 6.0f, test_center_z),
            "瞬移同步") && ok;
        for (int index = 0; index < 240; ++index)
        {
            //仅施加重力
            state.velocity[1] -= 玩法参数获取().玩家重力 * step;
            collision.推进(step, state, seed);
        }
        //落地结果留痕（便于对照地表高度与着地状态）
        日志信息("玩家碰撞自检：脚底 y={} 竖直速度 {} 着地 {} 地表 {}", state.position[1],
            state.velocity[1], state.on_ground ? 1 : 0, surface);
        ok = 检查(state.position[1] <= surface + 1.5f, "落地后贴近地表") && ok;
        ok = 检查(state.position[1] >= 0.0f, "落地后未穿透地表") && ok;
        ok = 检查(state.on_ground, "落地后着地标记") && ok;

        //贴地站立：静止不动时不得继续下沉（旧实现在此被间隙钳零而卡住）
        const float stand_height = state.position[1];
        for (int index = 0; index < 60; ++index)
        {
            state.velocity[0] = 0.0f;
            state.velocity[2] = 0.0f;
            state.velocity[1] -= 玩法参数获取().玩家重力 * step;
            collision.推进(step, state, seed);
        }
        ok = 检查(std::fabs(state.position[1] - stand_height) <= 0.05f, "贴地站立不下沉") && ok;
        ok = 检查(state.on_ground, "贴地站立着地标记") && ok;

        //水平推进：不得穿入地形以下
        for (int index = 0; index < 120; ++index)
        {
            state.velocity[0] = 3.0f;
            state.velocity[1] -= 玩法参数获取().玩家重力 * step;
            collision.推进(step, state, seed);
        }
        const float here = 地形顶面高度(seed, 列坐标(state.position[0]),
            列坐标(state.position[2]));
        ok = 检查(state.position[1] >= here - 0.5f, "水平推进未落入地表以下") && ok;

        collision.关闭();
        日志信息("玩家碰撞自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
