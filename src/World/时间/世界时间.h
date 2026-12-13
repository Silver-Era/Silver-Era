#pragma once

namespace Sliver_Era
{
    /*
    天气类型
    当前仅影响光照与天空色，不改变地形与玩法。
    */
    enum class 天气类型
    {
        晴,
        阴,
        雨
    };

    /*
    光照参数
    世界时间与天气推导出的场景光照，供渲染层直接使用。
    */
    struct 光照参数
    {
        //方向光方向（单位向量，指向光线传播方向）
        float 方向[3] = { 0.0f, -1.0f, 0.0f };
        //方向光颜色（RGB）
        float 颜色[3] = { 1.0f, 1.0f, 1.0f };
        //方向光强度
        float 强度 = 1.0f;
        //环境光强度
        float 环境光 = 0.2f;
        //清屏色（RGBA）
        float 清屏色[4] = { 0.53f, 0.72f, 0.92f, 1.0f };
    };

    /*
    世界时间
    推进昼夜时刻，并按时刻与天气给出光照参数；纯数据，不依赖渲染器。
    */
    class 世界时间
    {
    public:
        // 初始化：一天现实秒数与起始时刻
        void 初始化(float day_seconds, float start_hour);
        // 推进时间
        void 推进(float dt);
        // 时刻获取（0..24 小时）
        float 时刻获取(void) const;
        // 时刻设置（越界按 24 小时回绕）
        void 时刻设置(float hour);
        // 一天现实秒数设置（下限 1 s）
        void 一天秒数设置(float seconds);
        // 一天现实秒数获取
        float 一天秒数获取(void) const;

        // 天气设置
        void 天气设置(天气类型 weather);
        // 天气获取
        天气类型 天气获取(void) const;
        // 天气名称
        const char* 天气名称获取(void) const;

        // 光照参数获取
        光照参数 光照获取(void) const;

    private:
        //一天对应的现实秒数
        float day_seconds = 1200.0f;
        //当前时刻（小时）
        float hour = 8.0f;
        //当前天气
        天气类型 weather = 天气类型::晴;
    };

    /*
    世界时间自检
    校验推进换算、回绕、昼夜光照与天气影响。
    */
    bool 世界时间自检运行(void);
}
