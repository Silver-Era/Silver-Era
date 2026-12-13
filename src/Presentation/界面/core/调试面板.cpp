#include "Presentation/界面/调试面板.h"

#include <format>

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "Presentation/外观/外观配置.h"

namespace SilverEra
{
    bool 调试面板::初始化(SilverEngine::Ui_Context* ui, float width, float height)
    {
        // 空上下文或非法尺寸拒绝
        if (ui == nullptr || !(width > 0.0f) || !(height > 0.0f))
        {
            SilverEngine::logger.error("调试面板：UI 上下文或窗口尺寸非法");
            return false;
        }

        // 重复初始化直接返回
        if (this->ui != nullptr)
            return true;
        this->ui = ui;

        // 根节点未建立时补建
        if (ui->root_get() == 0)
            ui->build();
        const SilverEngine::Ui_Handle root = ui->root_get();

        // 等比缩放
        const float scale_x = width / 1600.0f;
        const float scale_y = height / 900.0f;

        // 面板背景（位置与尺寸可配置）
        面板 = ui->panel_create(root,
            SilverEngine::Ui_Rect{ 外观数值("调试.面板X", 16.0f) * scale_x,
                外观数值("调试.面板Y", 56.0f) * scale_y,
                外观数值("调试.面板宽", 380.0f) * scale_x,
                外观数值("调试.面板高", 160.0f) * scale_y },
            外观颜色("调试.背景", 0.04f, 0.05f, 0.07f, 0.78f));
        //面板圆角与描边
        ui->corner_radius_set(面板, 外观数值("调试.圆角", 8.0f) * scale_x);
        ui->border_set(面板, 外观数值("调试.描边宽", 1.0f) * scale_x,
            外观颜色("调试.描边", 0.35f, 0.55f, 0.40f, 0.8f));

        // 五行标签
        const SilverEngine::Ui_Color text_color = 外观颜色("调试.文字",
            0.85f, 0.95f, 0.85f, 1.0f);
        const float label_x = 外观数值("调试.标签X", 28.0f);
        const float label_y = 外观数值("调试.标签Y", 64.0f);
        const float label_width = 外观数值("调试.标签宽", 356.0f);
        const float label_height = 外观数值("调试.标签高", 24.0f);
        const float label_gap = 外观数值("调试.标签行距", 28.0f);
        for (int index = 0; index < 5; ++index)
        {
            标签[index] = ui->label_create(面板,
                SilverEngine::Ui_Rect{ label_x * scale_x,
                    (label_y + label_gap * static_cast<float>(index)) * scale_y,
                    label_width * scale_x, label_height * scale_y },
                "—", text_color);
        }

        // 任一控件创建失败
        if (面板 == 0)
        {
            SilverEngine::logger.error("调试面板：控件创建失败");
            return false;
        }
        for (const SilverEngine::Ui_Handle handle : 标签)
        {
            // 标签缺失不阻断面板
            if (handle == 0)
                SilverEngine::logger.warn("调试面板：部分标签创建失败");
        }

        // 默认隐藏
        显示设置(false);
        SilverEngine::logger.info("调试面板：已建立");
        return true;
    }

    void 调试面板::关闭(void)
    {
        // 只清句柄
        ui = nullptr;
        面板 = 0;
        for (SilverEngine::Ui_Handle& handle : 标签)
            handle = 0;
        显示 = false;
    }

    bool 调试面板::可用(void) const
    {
        return ui != nullptr && 面板 != 0;
    }

    std::int32_t 调试面板::控件数量(void) const
    {
        // 面板 + 有效标签
        std::int32_t count = 面板 != 0 ? 1 : 0;
        for (const SilverEngine::Ui_Handle handle : 标签)
        {
            if (handle != 0)
                ++count;
        }
        return count;
    }

    void 调试面板::显隐切换(void)
    {
        显示设置(!显示);
    }

    void 调试面板::显示设置(bool visible)
    {
        // 未初始化忽略
        if (ui == nullptr)
            return;
        显示 = visible;
        ui->visible_set(面板, visible);
        for (const SilverEngine::Ui_Handle handle : 标签)
            ui->visible_set(handle, visible);
    }

    bool 调试面板::是否显示(void) const
    {
        return 显示;
    }

    void 调试面板::刷新(const 调试数据& data)
    {
        // 未初始化或隐藏时不写文本
        if (ui == nullptr || 面板 == 0 || !显示)
            return;

        // 逐行刷新
        //标签控件绘制 text 字段，更新文本须用 text_set
        if (标签[0] != 0)
            ui->text_set(标签[0], std::format("帧率 {:.0f} FPS ｜ 主机 {:.2f} ms",
                data.fps, data.frame_ms));
        if (标签[1] != 0)
            ui->text_set(标签[1], std::format("累计 帧 {} ｜ 更新 {}", data.frames, data.updates));
        if (标签[2] != 0)
            ui->text_set(标签[2], std::format("绘制项 {} ｜ 实绘 {}", data.draw_items, data.drawn_items));
        if (标签[3] != 0)
            ui->text_set(标签[3], std::format("玩家 ({:.1f}, {:.1f}, {:.1f})",
                data.player[0], data.player[1], data.player[2]));
        if (标签[4] != 0)
            ui->text_set(标签[4], std::format("区块 {} ｜ 网格 {}", data.chunks, data.meshes));
    }
}
