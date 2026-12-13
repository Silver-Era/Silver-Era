#pragma once

#include <cstdint>
#include <string>

#include "Engine/EngineRenderer/src/render/UI/用户界面.h"

namespace Sliver_Era
{
    /*
    调试数据
    一帧的运行时诊断快照。
    */
    struct 调试数据
    {
        // 主机帧耗时（毫秒）
        float frame_ms = 0.0f;
        // 平滑帧率
        float fps = 0.0f;
        // 累计渲染帧数
        std::uint64_t frames = 0;
        // 累计固定更新次数
        std::uint64_t updates = 0;
        // 绘制项 / 实绘项
        std::uint32_t draw_items = 0;
        std::uint32_t drawn_items = 0;
        // 玩家脚底坐标
        float player[3] = { 0.0f, 0.0f, 0.0f };
        // 已加载区块数 / 可见网格数
        std::int32_t chunks = 0;
        std::int32_t meshes = 0;
    };

    /*
    调试面板
    左上暗色面板 + 多行运行时数据；F3 显隐。
    */
    class 调试面板
    {
    public:
        // 初始化
        bool 初始化(SilverEngine::Ui_Context* ui, float width, float height);
        // 关闭（只清句柄）
        void 关闭(void);
        // 是否可用
        bool 可用(void) const;
        // 控件数量
        std::int32_t 控件数量(void) const;

        // 显隐切换
        void 显隐切换(void);
        // 显示设置
        void 显示设置(bool visible);
        // 是否显示
        bool 是否显示(void) const;

        // 刷新数据
        void 刷新(const 调试数据& data);

    private:
        // UI 上下文
        SilverEngine::Ui_Context* ui = nullptr;
        // 面板
        SilverEngine::Ui_Handle 面板 = 0;
        // 标签（帧率 / 累计 / 绘制 / 玩家 / 区块）
        SilverEngine::Ui_Handle 标签[5] = { 0, 0, 0, 0, 0 };
        // 是否显示
        bool 显示 = false;
    };
}
