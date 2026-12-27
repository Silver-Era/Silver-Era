#pragma once

#include <cstdint>

#include "Engine/EngineRenderer/src/render/Renderer/渲染器.h"

namespace SilverEra
{
    /*
    天空时段
    按世界时刻归并的三套程序化天空贴图：白天 / 黄昏 / 夜晚。
    */
    enum class 天空时段 : std::uint32_t
    {
        白天 = 0,
        黄昏 = 1,
        夜晚 = 2
    };

    // 按小时（0..24）判定天空时段
    天空时段 天空时段判定(float hour);

    /*
    生成/加载天空穹顶贴图（等距柱状投影 2D 纹理）
    优先加载 assets/sky/sky_day.png、sky_dusk.png、sky_night.png（外部离线生成）；
    缺失或解码失败时回退程序化生成：横向 360°、纵向天顶到地面的渐变、fBm 云层、日月光晕与星点。
    成功返回真并写入纹理句柄，失败输出 0 返回假。
    说明：引擎天空盒通道在本版快照中采样方向恒定（整屏只能取到同一方向），
    且雾效会丢弃自发光，故游戏层改用发光材质球体承载本贴图自绘天空穹顶并默认关闭雾效。
    */
    bool 天空穹顶贴图创建(SilverEngine::Renderer& renderer, 天空时段 时段, std::uint64_t& 输出句柄);
}
