#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

namespace Sliver_Era
{
    /*
    通用属性组件集
    生命与字符串属性表；二者都是 ECS 组件（公开可赋值 owner、可移动），
    属性表作为类型化组件的补充：效应分派器未登记规则的属性键写入此处。
    */

    //生命组件
    struct Health
    {
        //归属实体槽位
        std::uint32_t owner = 0;
        //生命值
        double value = 0.0;
    };

    //属性表组件（字符串键 → 数值）
    struct Attributes
    {
        //归属实体槽位
        std::uint32_t owner = 0;
        //属性键值集合
        std::unordered_map<std::string, double> values{};
    };
}
