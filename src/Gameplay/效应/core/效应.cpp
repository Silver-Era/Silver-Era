#include "Gameplay/效应/效应.h"

namespace Sliver_Era
{
    bool effect_op_parse(const std::string& text, Effect_Op& receiver)
    {
        //逐项匹配操作文本
        if (text == "add")
        {
            receiver = Effect_Op::add;
            return true;
        }
        if (text == "mul")
        {
            receiver = Effect_Op::mul;
            return true;
        }
        if (text == "set")
        {
            receiver = Effect_Op::set;
            return true;
        }
        if (text == "toggle")
        {
            receiver = Effect_Op::toggle;
            return true;
        }
        if (text == "structural")
        {
            receiver = Effect_Op::structural;
            return true;
        }
        //未知操作
        return false;
    }

    const char* effect_op_text(const Effect_Op op)
    {
        //按操作返回文本
        switch (op)
        {
        case Effect_Op::add:
            return "add";
        case Effect_Op::mul:
            return "mul";
        case Effect_Op::set:
            return "set";
        case Effect_Op::toggle:
            return "toggle";
        case Effect_Op::structural:
            return "structural";
        default:
            return "unknown";
        }
    }
}
