#include "世界/生物群系.h"

#include <string>

#include "框架/运行日志.h"

namespace Sliver_Era
{
    namespace
    {
        /*
        自检项检查
        条件不成立时记录失败项名称并返回假。
        */
        bool 检查(bool condition, const char* name)
        {
            // 失败项单独留痕
            if (!condition)
                日志错误("生物群系自检：{} 失败", name);
            return condition;
        }
    }

    bool 生物群系自检运行(void)
    {
        bool ok = true;

        // 采样范围与确定性
        bool range_ok = true;
        bool stable_ok = true;
        for (std::int32_t x = -16; x <= 16; ++x)
            for (std::int32_t z = -16; z <= 16; ++z)
            {
                const 群系采样 sample = 生物群系采样(20261121, x, z);
                if (sample.温度 < 0.0f || sample.温度 > 1.0f
                    || sample.湿度 < 0.0f || sample.湿度 > 1.0f)
                    range_ok = false;
                const 群系采样 again = 生物群系采样(20261121, x, z);
                if (again.温度 != sample.温度 || again.湿度 != sample.湿度)
                    stable_ok = false;
            }
        ok = 检查(range_ok, "采样范围") && ok;
        ok = 检查(stable_ok, "同种子同坐标稳定") && ok;

        // 四类群系在大范围采样中均出现
        bool seen_plain = false;
        bool seen_desert = false;
        bool seen_snow = false;
        bool seen_forest = false;
        for (std::int32_t x = 0; x < 96; ++x)
            for (std::int32_t z = 0; z < 96; ++z)
            {
                switch (群系获取(20261121, x, z))
                {
                case 群系类型::平原:
                    seen_plain = true;
                    break;
                case 群系类型::沙漠:
                    seen_desert = true;
                    break;
                case 群系类型::雪原:
                    seen_snow = true;
                    break;
                case 群系类型::森林:
                    seen_forest = true;
                    break;
                }
            }
        ok = 检查(seen_plain, "出现平原") && ok;
        ok = 检查(seen_desert, "出现沙漠") && ok;
        ok = 检查(seen_snow, "出现雪原") && ok;
        ok = 检查(seen_forest, "出现森林") && ok;

        // 阈值分类
        群系采样 hot_dry{};
        hot_dry.温度 = 0.8f;
        hot_dry.湿度 = 0.2f;
        ok = 检查(群系判定(hot_dry) == 群系类型::沙漠, "高温低湿为沙漠") && ok;

        群系采样 cold{};
        cold.温度 = 0.2f;
        cold.湿度 = 0.9f;
        ok = 检查(群系判定(cold) == 群系类型::雪原, "低温为雪原") && ok;

        群系采样 wet{};
        wet.温度 = 0.5f;
        wet.湿度 = 0.8f;
        ok = 检查(群系判定(wet) == 群系类型::森林, "高湿为森林") && ok;

        群系采样 normal{};
        normal.温度 = 0.5f;
        normal.湿度 = 0.5f;
        ok = 检查(群系判定(normal) == 群系类型::平原, "其余为平原") && ok;

        // 名称与地表方块
        ok = 检查(std::string(群系名称(群系类型::沙漠)) == "沙漠", "群系名称") && ok;
        ok = 检查(群系地表方块(群系类型::沙漠) == 方块类型::沙, "沙漠地表为沙") && ok;
        ok = 检查(群系地表方块(群系类型::平原) == 方块类型::草, "平原地表为草") && ok;

        日志信息("生物群系自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
