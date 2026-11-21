#pragma once

#include <cstdint>
#include <string>

#include "Engine/EngineFoundation/src/event/Event_Broker/事件中转器.h"
#include "Engine/EngineRenderer/src/render/Renderer/渲染器.h"
#include "Engine/EngineSystem/src/input/focus/Focus_Manager/焦点系统.h"
#include "Engine/EngineSystem/src/input/mapping/Input_Manager/输入管理器.h"

namespace Sliver_Era
{
    // 玩家输入对象名
    inline constexpr const char* 玩家输入对象 = "玩家";

    /*
    游戏输入
    连接渲染层输入事件桥与 EngineSystem 焦点/映射系统：
    渲染层原始输入 → 焦点系统 → 输入管理器 → 游戏查询。
    */
    class 游戏输入
    {
    public:
        // 接入渲染层与系统输入（需渲染器已初始化）
        bool 初始化(engine::Renderer* renderer);
        // 退出系统输入（幂等）
        void 关闭(void);
        // 是否可用
        bool 可用(void) const;
        // 帧首应用焦点转移
        void 帧首(void);

        // 物理键按住查询
        bool 键按住(engine::Input_Key key) const;
        // 轴值查询
        float 轴值(const char* axis) const;
        // 当前主对象名
        const std::string& 主对象获取(void) const;

    private:
        // 创建玩家映射对象
        bool 对象创建(void);
        // 焦点转移到玩家
        bool 焦点转移(void);

    private:
        // 事件中转器
        engine::Event_Broker 中转器;
        // 游戏侧事件终端（创建对象与焦点请求）
        engine::Event_Terminal 事件终端;
        // 焦点系统
        engine::Focus_System 焦点;
        // 输入管理器
        engine::Input_Manager 输入管理器;
        // 绑定渲染器
        engine::Renderer* renderer = nullptr;
        // 游戏侧事件终端权限密钥
        std::int64_t 事件密钥 = 0;
        // 是否可用
        bool ready = false;
    };
}
