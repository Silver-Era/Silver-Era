#pragma once

#include "World/实体/玩家.h"

namespace Sliver_Era
{
    // 第一人称眼高（脚底到眼睛）
    inline constexpr float 相机眼高 = 1.6f;
    // 第三人称注视点高度（脚底到胸口）
    inline constexpr float 相机第三人称高度 = 1.4f;
    // 第三人称距离下限 / 上限
    inline constexpr float 相机距离最小 = 1.5f;
    inline constexpr float 相机距离最大 = 8.0f;
    // 视场角下限 / 上限（弧度）
    inline constexpr float 相机视场角最小 = 30.0f * 0.017453292f;
    inline constexpr float 相机视场角最大 = 110.0f * 0.017453292f;
    // 第三人称平滑系数（每秒）
    inline constexpr float 相机平滑系数 = 8.0f;

    /*
    相机模式
    第一人称跟随眼点；第三人称在玩家身后平滑跟随。
    */
    enum class 相机模式
    {
        第一人称,
        第三人称
    };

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
