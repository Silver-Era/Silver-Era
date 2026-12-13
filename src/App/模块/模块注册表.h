#pragma once

#include <array>
#include <cstddef>

#include "App/模块/游戏模块.h"

namespace Sliver_Era
{
    /*
    模块注册表
    固定容量、按注册顺序初始化与更新、按逆序关闭；模块所有权在调用方。
    */
    class 模块注册表
    {
    public:
        //最大模块数
        static constexpr std::size_t 容量 = 8;

        // 注册模块（空指针、重名或容量已满返回假）
        bool 注册(游戏模块* module);
        // 正序初始化；失败时逆序关闭已初始化模块
        bool init(void);
        // 正序更新
        void update(float dt);
        // 逆序关闭并清空注册表
        void shutdown(void);
        // 已注册数量
        std::size_t 数量(void) const;
        // 指定序位的模块名称（越界返回空串）
        const char* 名称(std::size_t index) const;

    private:
        //模块指针（注册顺序）
        std::array<游戏模块*, 容量> modules{};
        //已注册数量
        std::size_t count = 0;
        //已初始化数量
        std::size_t initialized = 0;
    };
}
