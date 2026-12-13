#include "Presentation/界面/快捷栏.h"

#include <format>
#include <string>

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "Presentation/外观/外观配置.h"
#include "Presentation/界面/界面字体.h"

namespace SilverEra
{

    bool 快捷栏::初始化(SilverEngine::Ui_Context* ui_in, float width, float height)
    {
        // 空上下文或非法尺寸拒绝
        if (ui_in == nullptr || !(width > 0.0f) || !(height > 0.0f))
        {
            SilverEngine::logger.error("快捷栏：UI 上下文或窗口尺寸非法");
            return false;
        }

        // 重复初始化直接返回
        if (ui != nullptr)
            return true;
        ui = ui_in;

        // 根节点未建立时补建
        if (ui->root_get() == 0)
            ui->build();
        const SilverEngine::Ui_Handle root = ui->root_get();

        // 等比缩放与底部居中（尺寸可配置）
        const float 格子边长 = 外观数值("快捷栏.格子边长", 56.0f);
        const float 格子间距 = 外观数值("快捷栏.格子间距", 8.0f);
        const float 底部留白 = 外观数值("快捷栏.底部留白", 20.0f);
        const float 文字内边距 = 外观数值("快捷栏.文字内边距", 4.0f);
        const float 文字外缩 = 外观数值("快捷栏.文字外缩", 8.0f);
        const SilverEngine::Ui_Color 普通格色 = 外观颜色("快捷栏.普通格",
            0.08f, 0.09f, 0.11f, 0.72f);
        const SilverEngine::Ui_Color 文字色 = 外观颜色("快捷栏.文字",
            0.96f, 0.94f, 0.88f, 1.0f);
        const float scale_x = width / 1600.0f;
        const float scale_y = height / 900.0f;
        const float slot_x = 格子边长 * scale_x;
        const float slot_y = 格子边长 * scale_y;
        const float gap_x = 格子间距 * scale_x;
        const float total = static_cast<float>(物品栏格数) * slot_x
            + static_cast<float>(物品栏格数 - 1) * gap_x;
        const float start_x = (width - total) * 0.5f;
        const float start_y = height - slot_y - 底部留白 * scale_y;

        // 整体背板（半透明圆角衬底）
        const float 背板内边距 = 外观数值("快捷栏.背板内边距", 8.0f);
        const float 格圆角 = 外观数值("快捷栏.格圆角", 8.0f) * scale_x;
        背板 = ui->panel_create(root,
            SilverEngine::Ui_Rect{ start_x - 背板内边距 * scale_x,
                start_y - 背板内边距 * scale_y,
                total + 背板内边距 * 2.0f * scale_x,
                slot_y + 背板内边距 * 2.0f * scale_y },
            外观颜色("快捷栏.背板", 0.03f, 0.04f, 0.06f, 0.55f));
        ui->corner_radius_set(背板, 外观数值("快捷栏.背板圆角", 14.0f) * scale_x);

        // 逐格创建面板、数量标签与数字键标签
        bool created = 背板 != 0;
        for (std::int32_t index = 0; index < 物品栏格数; ++index)
        {
            const float x = start_x + static_cast<float>(index) * (slot_x + gap_x);
            格子面板[index] = ui->panel_create(root,
                SilverEngine::Ui_Rect{ x, start_y, slot_x, slot_y }, 普通格色);
            //格子圆角
            if (格子面板[index] != 0)
                ui->corner_radius_set(格子面板[index], 格圆角);
            数量标签[index] = ui->label_create(root,
                SilverEngine::Ui_Rect{ x + 文字内边距 * scale_x,
                    start_y + 文字内边距 * scale_y,
                    slot_x - 文字外缩 * scale_x, slot_y - 文字外缩 * scale_y },
                "", 文字色);
            //数量用小字档并贴右下，避免与角标数字挤在一起
            if (数量标签[index] != 0)
            {
                ui->text_font_set(数量标签[index], 界面字体获取().小字);
                ui->text_layout_set(数量标签[index], false, 0.0f, SilverEngine::Ui_Align::End);
                ui->text_halign_set(数量标签[index], SilverEngine::Ui_Align::End);
            }
            //左上角数字键（微字档）
            键位标签[index] = ui->label_create(root,
                SilverEngine::Ui_Rect{ x + 4.0f * scale_x, start_y + 1.0f * scale_y,
                    18.0f * scale_x, 16.0f * scale_y },
                std::to_string(index + 1),
                外观颜色("快捷栏.键位文字", 0.72f, 0.76f, 0.82f, 0.85f));
            if (键位标签[index] != 0)
                ui->text_font_set(键位标签[index], 界面字体获取().微字);
            // 任一控件缺失即判失败
            if (格子面板[index] == 0 || 数量标签[index] == 0 || 键位标签[index] == 0)
                created = false;
        }

        // 控件创建失败
        if (!created)
        {
            SilverEngine::logger.error("快捷栏：控件创建失败");
            return false;
        }

        // 默认显示
        显隐设置(true);
        SilverEngine::logger.info("快捷栏：已建立（控件 {} 个）", 控件数量());
        return true;
    }

    void 快捷栏::关闭(void)
    {
        // 只清句柄
        ui = nullptr;
        背板 = 0;
        for (std::int32_t index = 0; index < 物品栏格数; ++index)
        {
            格子面板[index] = 0;
            数量标签[index] = 0;
            键位标签[index] = 0;
        }
        显示 = false;
    }

    bool 快捷栏::可用(void) const
    {
        return ui != nullptr && 格子面板[0] != 0;
    }

    std::int32_t 快捷栏::控件数量(void) const
    {
        std::int32_t count = 背板 != 0 ? 1 : 0;
        for (std::int32_t index = 0; index < 物品栏格数; ++index)
        {
            if (格子面板[index] != 0)
                ++count;
            if (数量标签[index] != 0)
                ++count;
            if (键位标签[index] != 0)
                ++count;
        }
        return count;
    }

    void 快捷栏::刷新(const 物品栏& bag)
    {
        // 未初始化忽略
        if (ui == nullptr)
            return;

        const std::int32_t selected = bag.选中获取();
        //颜色取自外观配置
        const SilverEngine::Ui_Color 普通格色 = 外观颜色("快捷栏.普通格",
            0.08f, 0.09f, 0.11f, 0.72f);
        const SilverEngine::Ui_Color 选中格色 = 外观颜色("快捷栏.选中格",
            0.85f, 0.78f, 0.45f, 0.88f);
        const SilverEngine::Ui_Color 选中描边 = 外观颜色("快捷栏.选中描边",
            0.95f, 0.82f, 0.42f, 1.0f);
        const float 选中描边宽 = 外观数值("快捷栏.选中描边宽", 2.0f);
        for (std::int32_t index = 0; index < 物品栏格数; ++index)
        {
            // 格子内容
            const 物品格 slot = bag.格子获取(index);
            // 数量为 0 显示空文本
            const std::string text = slot.数量 == 0
                ? std::string()
                : std::format("{}{}", 物品类型短名(slot.物品), slot.数量);
            if (数量标签[index] != 0)
                ui->text_set(数量标签[index], text);
            // 选中格高亮并加描边
            if (格子面板[index] != 0)
            {
                ui->color_set(格子面板[index],
                    index == selected ? 选中格色 : 普通格色);
                ui->border_set(格子面板[index],
                    index == selected ? 选中描边宽 : 0.0f, 选中描边);
            }
        }
    }

    void 快捷栏::显隐设置(bool visible)
    {
        // 未初始化忽略
        if (ui == nullptr)
            return;
        显示 = visible;
        ui->visible_set(背板, visible);
        for (std::int32_t index = 0; index < 物品栏格数; ++index)
        {
            ui->visible_set(格子面板[index], visible);
            ui->visible_set(数量标签[index], visible);
            ui->visible_set(键位标签[index], visible);
        }
    }

    bool 快捷栏::是否显示(void) const
    {
        return 显示;
    }
}
