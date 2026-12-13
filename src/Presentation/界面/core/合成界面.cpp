#include "Presentation/界面/合成界面.h"

#include <format>
#include <string>

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "Presentation/外观/外观配置.h"
#include "Presentation/界面/界面字体.h"

namespace SilverEra
{
    bool 合成界面::初始化(SilverEngine::Ui_Context* ui_in, float width, float height)
    {
        // 空上下文或非法尺寸拒绝
        if (ui_in == nullptr || !(width > 0.0f) || !(height > 0.0f))
        {
            SilverEngine::logger.error("合成界面：UI 上下文或窗口尺寸非法");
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

        // 等比缩放与面板居中（尺寸可配置）
        const SilverEngine::Ui_Color 背景色 = 外观颜色("合成.背景",
            0.03f, 0.04f, 0.06f, 0.62f);
        const SilverEngine::Ui_Color 面板色 = 外观颜色("合成.面板",
            0.09f, 0.10f, 0.13f, 0.96f);
        const SilverEngine::Ui_Color 格子色 = 外观颜色("合成.格子",
            0.16f, 0.18f, 0.22f, 1.0f);
        const SilverEngine::Ui_Color 结果色 = 外观颜色("合成.结果",
            0.30f, 0.26f, 0.12f, 1.0f);
        const SilverEngine::Ui_Color 标题色 = 外观颜色("合成.标题",
            0.95f, 0.92f, 0.82f, 1.0f);
        const SilverEngine::Ui_Color 说明色 = 外观颜色("合成.说明",
            0.78f, 0.82f, 0.88f, 1.0f);
        const float scale_x = width / 1600.0f;
        const float scale_y = height / 900.0f;
        const float panel_w = 外观数值("合成.面板宽", 640.0f) * scale_x;
        const float panel_h = 外观数值("合成.面板高", 440.0f) * scale_y;
        const float panel_x = (width - panel_w) * 0.5f;
        const float panel_y = (height - panel_h) * 0.5f;

        // 背景暗层与主面板
        背景 = ui->panel_create(root, SilverEngine::Ui_Rect{ 0.0f, 0.0f, width, height }, 背景色);
        面板 = ui->panel_create(root,
            SilverEngine::Ui_Rect{ panel_x, panel_y, panel_w, panel_h }, 面板色);
        //面板圆角与描边
        ui->corner_radius_set(面板, 外观数值("合成.面板圆角", 12.0f) * scale_x);
        ui->border_set(面板, 外观数值("合成.面板描边宽", 2.0f) * scale_x,
            外观颜色("合成.面板描边", 0.85f, 0.72f, 0.36f, 0.55f));
        标题 = ui->label_create(面板,
            SilverEngine::Ui_Rect{ panel_x + 28.0f * scale_x, panel_y + 20.0f * scale_y,
                260.0f * scale_x, 36.0f * scale_y },
            "合成", 标题色);
        //面板标题用标题档字号
        ui->text_font_set(标题, 界面字体获取().标题);
        //标题下分隔线
        SilverEngine::Ui_Color 分隔色 = 标题色;
        分隔色.a = 0.35f;
        //标题下分隔线（句柄登记，随面板显隐，避免残留）
        分隔线 = ui->panel_create(面板,
            SilverEngine::Ui_Rect{ panel_x + 28.0f * scale_x, panel_y + 64.0f * scale_y,
                panel_w - 56.0f * scale_x, 2.0f * scale_y }, 分隔色);

        // 3×3 材料格
        const float slot = 外观数值("合成.格子边长", 64.0f) * scale_x;
        const float gap = 外观数值("合成.格子间距", 10.0f) * scale_x;
        const float grid_x = panel_x + 外观数值("合成.网格X偏移", 48.0f) * scale_x;
        const float grid_y = panel_y + 外观数值("合成.网格Y偏移", 96.0f) * scale_y;
        const float 格子圆角 = 外观数值("合成.格子圆角", 6.0f) * scale_x;
        const float 格子描边宽 = 外观数值("合成.格子描边宽", 1.0f) * scale_x;
        const SilverEngine::Ui_Color 格子描边 = 外观颜色("合成.格子描边",
            0.35f, 0.38f, 0.45f, 0.9f);
        for (std::int32_t row = 0; row < 3; ++row)
            for (std::int32_t column = 0; column < 3; ++column)
            {
                const std::int32_t index = row * 3 + column;
                材料格[index] = ui->panel_create(面板,
                    SilverEngine::Ui_Rect{ grid_x + static_cast<float>(column) * (slot + gap),
                        grid_y + static_cast<float>(row) * (slot + gap), slot, slot },
                    格子色);
                //材料格圆角与描边
                if (材料格[index] != 0)
                {
                    ui->corner_radius_set(材料格[index], 格子圆角);
                    ui->border_set(材料格[index], 格子描边宽, 格子描边);
                }
            }

        // 结果格与箭头说明
        const float result_x = panel_x + 外观数值("合成.结果X偏移", 400.0f) * scale_x;
        const float result_y = panel_y + 外观数值("合成.网格Y偏移", 96.0f) * scale_y + slot + gap;
        结果格 = ui->panel_create(面板,
            SilverEngine::Ui_Rect{ result_x, result_y, slot, slot }, 结果色);
        //结果格圆角与金色描边
        if (结果格 != 0)
        {
            ui->corner_radius_set(结果格, 格子圆角);
            ui->border_set(结果格, 外观数值("合成.结果描边宽", 2.0f) * scale_x,
                外观颜色("合成.结果描边", 0.95f, 0.82f, 0.42f, 0.9f));
        }
        结果标签 = ui->label_create(面板,
            SilverEngine::Ui_Rect{ panel_x + 340.0f * scale_x, panel_y + 180.0f * scale_y,
                60.0f * scale_x, 32.0f * scale_y },
            "→", 标题色);
        ui->text_halign_set(结果标签, SilverEngine::Ui_Align::Center);

        // 配方摘要与关闭按钮
        摘要标签 = ui->label_create(面板,
            SilverEngine::Ui_Rect{ panel_x + 48.0f * scale_x, panel_y + 320.0f * scale_y,
                540.0f * scale_x, 28.0f * scale_y },
            "配方：—", 说明色);
        关闭按钮 = ui->button_create(面板,
            SilverEngine::Ui_Rect{ panel_x + 240.0f * scale_x, panel_y + 366.0f * scale_y,
                160.0f * scale_x, 48.0f * scale_y },
            "关闭", &合成界面::关闭点击, this);
        ui->corner_radius_set(关闭按钮, 外观数值("合成.按钮圆角", 8.0f) * scale_x);
        ui->border_set(关闭按钮, 外观数值("合成.按钮描边宽", 1.0f) * scale_x,
            外观颜色("合成.按钮描边", 0.85f, 0.72f, 0.36f, 0.65f));

        // 控件完整性
        if (背景 == 0 || 面板 == 0 || 标题 == 0 || 结果格 == 0 || 结果标签 == 0
            || 摘要标签 == 0 || 关闭按钮 == 0)
        {
            SilverEngine::logger.error("合成界面：控件创建失败");
            return false;
        }
        for (const SilverEngine::Ui_Handle handle : 材料格)
        {
            if (handle == 0)
                SilverEngine::logger.warn("合成界面：部分材料格创建失败");
        }

        // 默认隐藏
        显隐设置(false);
        SilverEngine::logger.info("合成界面：已建立（控件 {} 个）", 控件数量());
        return true;
    }

    void 合成界面::关闭(void)
    {
        // 只清句柄
        ui = nullptr;
        背景 = 0;
        面板 = 0;
        标题 = 0;
        分隔线 = 0;
        for (SilverEngine::Ui_Handle& handle : 材料格)
            handle = 0;
        结果格 = 0;
        结果标签 = 0;
        摘要标签 = 0;
        关闭按钮 = 0;
        显示 = false;
    }

    bool 合成界面::可用(void) const
    {
        return ui != nullptr && 面板 != 0;
    }

    std::int32_t 合成界面::控件数量(void) const
    {
        // 背景 + 面板 + 标题 + 9 材料格 + 结果格 + 结果标签 + 摘要 + 关闭
        std::int32_t count = 0;
        if (背景 != 0)
            ++count;
        if (面板 != 0)
            ++count;
        if (标题 != 0)
            ++count;
        if (分隔线 != 0)
            ++count;
        for (const SilverEngine::Ui_Handle handle : 材料格)
        {
            if (handle != 0)
                ++count;
        }
        if (结果格 != 0)
            ++count;
        if (结果标签 != 0)
            ++count;
        if (摘要标签 != 0)
            ++count;
        if (关闭按钮 != 0)
            ++count;
        return count;
    }

    void 合成界面::显隐切换(void)
    {
        显隐设置(!显示);
    }

    void 合成界面::显隐设置(bool visible)
    {
        // 未初始化忽略
        if (ui == nullptr)
            return;
        显示 = visible;
        ui->visible_set(背景, visible);
        ui->visible_set(面板, visible);
        ui->visible_set(标题, visible);
        ui->visible_set(分隔线, visible);
        for (const SilverEngine::Ui_Handle handle : 材料格)
            ui->visible_set(handle, visible);
        ui->visible_set(结果格, visible);
        ui->visible_set(结果标签, visible);
        ui->visible_set(摘要标签, visible);
        ui->visible_set(关闭按钮, visible);
    }

    bool 合成界面::是否显示(void) const
    {
        return 显示;
    }

    void 合成界面::刷新(const 配方表& table)
    {
        // 未初始化或隐藏不写文本
        if (ui == nullptr || !显示)
            return;

        const std::int32_t count = table.数量();
        // 无配方
        if (count <= 0)
        {
            //标签控件绘制 text 字段，更新文本须用 text_set
            ui->text_set(摘要标签, "配方：—");
            return;
        }

        // 摘要显示首条配方
        const 合成配方 recipe = table.配方获取(0);
        std::string text = "配方：";
        for (std::int32_t index = 0; index < recipe.材料数; ++index)
        {
            if (index > 0)
                text += " + ";
            text += std::format("{}×{}", 物品类型短名(recipe.材料[index].物品),
                recipe.材料[index].数量);
        }
        text += std::format(" → {}×{}", 物品类型短名(recipe.产物), recipe.产物数量);
        if (count > 1)
            text += std::format("（共 {} 条）", count);
        ui->text_set(摘要标签, text);
    }

    void 合成界面::关闭点击(SilverEngine::Ui_Handle, void* user)
    {
        合成界面* self = static_cast<合成界面*>(user);
        if (self != nullptr)
            self->显隐设置(false);
    }
}
