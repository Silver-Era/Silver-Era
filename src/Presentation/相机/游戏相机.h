#pragma once

#include "World/实体/玩家.h"

namespace SilverEra
{
    /*
    相机模式
    第一人称：眼点跟随；第三人称：身后平滑跟随；越肩视角：右肩后方近景；
    正面视角：角色正前方回望；俯瞰视角：高空俯视。
    */
    enum class 相机模式
    {
        第一人称,
        第三人称,
        越肩视角,
        正面视角,
        俯瞰视角
    };

    // 相机模式名称（界面显示与日志用）
    const char* 相机模式名称(相机模式 mode);
    // 下一相机模式（F5 循环顺序）
    相机模式 相机模式下一个(相机模式 mode);

    /*
    相机状态
    眼点、注视点、视场角与第三人称距离。
    */
    struct 相机状态
    {
        // 眼点位置
        float position[3] = { 0.0f, 6.0f, 14.0f };
        // 注视点
        float target[3] = { 0.0f, 1.5f, 0.0f };
        // 视场角（弧度）
        float fov = 60.0f * 0.017453292f;
        // 第三人称距离
        float distance = 4.0f;
    };

    /*
    游戏相机
    根据玩家状态计算眼点与注视点；不直接接触渲染器。
    */
    class 游戏相机
    {
    public:
        游戏相机(void) = default;

        // 当前模式
        相机模式 模式获取(void) const;
        // 设置模式
        void 模式设置(相机模式 mode);
        // 切换模式
        void 模式切换(void);
        // 状态访问
        相机状态& 状态获取(void);
        const 相机状态& 状态获取(void) const;
        // 距离设置（钳制）
        void 距离设置(float distance);
        // 视场角设置（弧度，钳制）
        void 视场角设置(float radians);

        // 按玩家状态更新相机
        void 更新(const 玩家状态& player, float dt);

    private:
        // 相机状态
        相机状态 state{};
        // 当前模式
        相机模式 mode = 相机模式::第一人称;
    };

    /*
    相机自检
    校验方向约定、眼点/注视点、第三人称距离、钳制与平滑。
    */
    bool 相机自检运行(void);
}
