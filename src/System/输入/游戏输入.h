#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

#include "Engine/EngineFoundation/src/event/Event_Broker/事件中转器.h"
#include "Engine/EngineFoundation/src/event/Event_Terminal/事件终端.h"
#include "Engine/EngineRenderer/src/render/Renderer/渲染器.h"
#include "Engine/EngineSystem/src/input/focus/Focus_Manager/焦点系统.h"
#include "Engine/EngineSystem/src/input/mapping/Input_Manager/输入管理器.h"
#include "System/输入/输入映射配置.h"
#include "Foundation/配置加载/配置加载.h"

namespace SilverEra
{
    // 玩家输入对象名
    inline constexpr const char* 玩家输入对象 = "玩家";

    /*
    手柄状态
    当前仅占位；接入引擎手柄事件后填充。
    */
    struct 手柄状态
    {
        // 是否连接
        bool 是否连接 = false;
        // 左摇杆 X/Y
        float 左摇杆[2] = { 0.0f, 0.0f };
        // 右摇杆 X/Y
        float 右摇杆[2] = { 0.0f, 0.0f };
        // 左右扳机
        float 扳机[2] = { 0.0f, 0.0f };
    };

    /*
    游戏输入
    连接渲染层输入事件桥与 EngineSystem 焦点/映射系统：
    渲染层原始输入 → 焦点系统 → 输入管理器 → 游戏查询。
    */
    class 游戏输入
    {
    public:
        /*
        端口接线
        把渲染层输入事件桥、本模块终端、焦点系统与输入管理器的终端端口
        接到主循环持有的总线；须在 初始化 之前调用，本模块不保存总线引用。
        */
        void 接线(SilverEngine::Renderer* renderer, SilverEngine::Event_Broker& broker);
        // 接入渲染层与系统输入（需渲染器已初始化，且已调用 接线）
        bool 初始化(SilverEngine::Renderer* renderer);
        // 退出系统输入（幂等）
        void 关闭(void);
        // 是否可用
        bool 可用(void) const;
        // 帧首应用焦点转移
        void 帧首(void);
        // 热重载更新（每帧调用，内部限频到每秒一次）
        void 热重载更新(float dt);

        // 物理键按住查询
        bool 键按住(SilverEngine::Input_Key key) const;
        // 指针增量查询（像素；取自引擎输入管理器，未接入返回假）
        bool 指针增量(float& dx, float& dy) const;
        // 轴值查询
        float 轴值(const char* axis) const;
        // 当前主对象名
        const std::string& 主对象获取(void) const;
        // 映射配置是否已从文件加载
        bool 映射配置已加载(void) const;
        // 手柄状态（占位，当前恒未连接）
        手柄状态 手柄状态获取(void) const;
        // 启用 / 禁用玩家输入对象（暂停时关闭）
        bool 输入启用设置(bool enabled);

    private:
        // 创建玩家映射对象
        bool 对象创建(void);
        // 焦点转移到玩家
        bool 焦点转移(void);
        // 应用外部映射配置
        bool 映射重载(void);

    private:
        // 游戏侧事件终端（创建对象与焦点请求）
        SilverEngine::Event_Terminal 事件终端;
        // 焦点系统
        SilverEngine::Focus_System 焦点;
        // 输入管理器
        SilverEngine::Input_Manager 输入管理器;
        // 绑定渲染器
        SilverEngine::Renderer* renderer = nullptr;
        // 游戏侧事件终端权限密钥
        std::int64_t 事件密钥 = 0;
        // 输入映射配置
        输入映射配置 映射配置{};
        // 映射文件监视
        配置监视 映射监视{};
        // 映射配置是否已从文件加载
        bool 映射已加载 = false;
        // 映射缺失是否已告警
        bool 映射缺失告警 = false;
        // 是否可用
        bool ready = false;
    };
}
