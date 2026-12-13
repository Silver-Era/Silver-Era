#include "Gameplay/物品/物品类型.h"

namespace SilverEra
{
    const char* 物品类型名称(物品类型 type)
    {
        switch (type)
        {
        case 物品类型::无:
            return "无";
        case 物品类型::木材:
            return "木材";
        case 物品类型::纤维:
            return "纤维";
        case 物品类型::石料:
            return "石料";
        case 物品类型::砂砾:
            return "砂砾";
        case 物品类型::清水:
            return "清水";
        }
        return "未知";
    }

    const char* 物品类型短名(物品类型 type)
    {
        switch (type)
        {
        case 物品类型::无:
            return "";
        case 物品类型::木材:
            return "木";
        case 物品类型::纤维:
            return "纤";
        case 物品类型::石料:
            return "石";
        case 物品类型::砂砾:
            return "砂";
        case 物品类型::清水:
            return "水";
        }
        return "?";
    }

    物品类型 物品类型解析(const std::string& name)
    {
        //逐项比对名称
        for (std::uint8_t raw = 1; raw < 物品类型数量; ++raw)
        {
            const 物品类型 type = static_cast<物品类型>(raw);
            if (name == 物品类型名称(type))
                return type;
        }
        //未匹配按空格处理
        return 物品类型::无;
    }
}
