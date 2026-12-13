#include "Presentation/界面/提示界面.h"

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "Presentation/外观/外观配置.h"
#include "Presentation/界面/界面字体.h"

namespace SilverEra
{
    namespace
    {
        // 覆盖层控件集合
        constexpr int 控件总数 = 8;
    }

    bool 提示界面::初始化(SilverEngine::Ui_Context* ui, float width, float height)
    {
        // 空上下文或非法尺寸拒绝
        if (ui == nullptr || !(width > 0.0f) || !(height > 0.0f))
        {
            SilverEngine::logger.error("提示界面：UI 上下文或窗口尺寸非法");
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
        const float center_x = width * 0.5f;
        const float center_y = height * 0.5f;

        // 全屏暗层与文字配色（可配置）
        const SilverEngine::Ui_Color 背景色 = 外观颜色("提示.背景",
            0.03f, 0.04f, 0.06f, 0.70f);
        const SilverEngine::Ui_Color 标题色 = 外观颜色("提示.标题文字",
            0.95f, 0.93f, 0.85f, 1.0f);
        const SilverEngine::Ui_Color 正文色 = 外观颜色("提示.正文文字",
            0.85f, 0.90f, 0.95f, 1.0f);
        面板 = ui->panel_create(root,
            SilverEngine::Ui_Rect{ 0.0f, 0.0f, width, height }, 背景色);

        // 中央卡片（圆角 + 描边）
        const float card_width = 外观数值("提示.卡片宽", 560.0f) * scale_x;
        const float card_height = 外观数值("提示.卡片高", 360.0f) * scale_y;
        卡片 = ui->panel_create(root,
            SilverEngine::Ui_Rect{ center_x - card_width * 0.5f,
                center_y - card_height * 0.5f, card_width, card_height },
            外观颜色("提示.卡片", 0.08f, 0.09f, 0.12f, 0.96f));
        if (卡片 != 0)
        {
            ui->corner_radius_set(卡片, 外观数值("提示.卡片圆角", 14.0f) * scale_x);
            ui->border_set(卡片, 外观数值("提示.卡片描边宽", 2.0f) * scale_x,
                外观颜色("提示.卡片描边", 0.85f, 0.72f, 0.36f, 0.55f));
        }

        // 标题与文本
        const float title_width = 外观数值("提示.标题宽", 400.0f);
        const float title_height = 外观数值("提示.标题高", 48.0f);
        标题 = ui->label_create(面板,
            SilverEngine::Ui_Rect{ center_x - title_width * 0.5f * scale_x,
                外观数值("提示.标题Y", 300.0f) * scale_y,
                title_width * scale_x, title_height * scale_y },
            "已暂停", 标题色);
        //覆盖层标题用标题档字号
        ui->text_font_set(标题, 界面字体获取().标题);
        ui->text_halign_set(标题, SilverEngine::Ui_Align::Center);
        const float body_width = 外观数值("提示.正文宽", 600.0f);
        const float body_height = 外观数值("提示.正文高", 32.0f);
        文本 = ui->label_create(面板,
            SilverEngine::Ui_Rect{ center_x - body_width * 0.5f * scale_x,
                外观数值("提示.正文Y", 360.0f) * scale_y,
                body_width * scale_x, body_height * scale_y },
            "", 正文色);
        ui->text_halign_set(文本, SilverEngine::Ui_Align::Center);

        // 暂停按钮
        const float pause_button_width = 外观数值("提示.按钮宽", 220.0f);
        const float pause_button_height = 外观数值("提示.按钮高", 52.0f);
        const float pause_button_x = center_x - pause_button_width * 0.5f * scale_x;
        const float pause_button_y = 外观数值("提示.按钮Y", 420.0f);
        const float pause_button_gap = 外观数值("提示.按钮间距", 66.0f);
        继续按钮 = ui->button_create(面板,
            SilverEngine::Ui_Rect{ pause_button_x, pause_button_y * scale_y,
                pause_button_width * scale_x, pause_button_height * scale_y },
            "继续", &提示界面::继续点击, this);
        设置按钮 = ui->button_create(面板,
            SilverEngine::Ui_Rect{ pause_button_x,
                (pause_button_y + pause_button_gap) * scale_y,
                pause_button_width * scale_x, pause_button_height * scale_y },
            "设置", &提示界面::设置点击, this);
        退出按钮 = ui->button_create(面板,
            SilverEngine::Ui_Rect{ pause_button_x,
                (pause_button_y + pause_button_gap * 2.0f) * scale_y,
                pause_button_width * scale_x, pause_button_height * scale_y },
            "退出", &提示界面::退出点击, this);

        // 确定按钮（错误提示）
        确定按钮 = ui->button_create(面板,
            SilverEngine::Ui_Rect{ center_x - 90.0f * scale_x, 430.0f * scale_y,
                180.0f * scale_x, 48.0f * scale_y },
            "确定", &提示界面::确定点击, this);

        // 任一控件创建失败
        if (面板 == 0 || 卡片 == 0 || 标题 == 0 || 文本 == 0 || 继续按钮 == 0
            || 设置按钮 == 0 || 退出按钮 == 0 || 确定按钮 == 0)
        {
            SilverEngine::logger.error("提示界面：控件创建失败");
            return false;
        }

        // 默认隐藏
        隐藏();
        SilverEngine::logger.info("提示界面：已建立");
        return true;
    }

    void 提示界面::关闭(void)
    {
        // 只清句柄
        ui = nullptr;
        面板 = 0;
        卡片 = 0;
        标题 = 0;
        文本 = 0;
        继续按钮 = 0;
        设置按钮 = 0;
        退出按钮 = 0;
        确定按钮 = 0;
        current = 模式::无;
        继续请求 = false;
        设置请求 = false;
        退出请求 = false;
        确定请求 = false;
    }

    bool 提示界面::可用(void) const
    {
        return ui != nullptr && 面板 != 0;
    }

    std::int32_t 提示界面::控件数量(void) const
    {
        // 统计非零句柄
        const SilverEngine::Ui_Handle handles[控件总数] = { 面板, 卡片, 标题, 文本,
            继续按钮, 设置按钮, 退出按钮, 确定按钮 };
        std::int32_t count = 0;
        for (const SilverEngine::Ui_Handle handle : handles)
        {
            if (handle != 0)
                ++count;
        }
        return count;
    }

    void 提示界面::加载显示(const std::string& text)
    {
        // 未初始化忽略
        if (ui == nullptr)
            return;
        current = 模式::加载;
        //标签控件绘制 text 字段，更新文本须用 text_set
        ui->text_set(标题, "加载中");
        ui->text_set(文本, text);
        ui->visible_set(面板, true);
        ui->visible_set(卡片, true);
        ui->visible_set(标题, true);
        ui->visible_set(文本, true);
        ui->visible_set(继续按钮, false);
        ui->visible_set(设置按钮, false);
        ui->visible_set(退出按钮, false);
        ui->visible_set(确定按钮, false);
    }

    void 提示界面::暂停显示(void)
    {
        // 未初始化忽略
        if (ui == nullptr)
            return;
        current = 模式::暂停;
        //标签控件绘制 text 字段，更新文本须用 text_set
        ui->text_set(标题, "已暂停");
        ui->text_set(文本, "");
        ui->visible_set(面板, true);
        ui->visible_set(卡片, true);
        ui->visible_set(标题, true);
        ui->visible_set(文本, false);
        ui->visible_set(继续按钮, true);
        ui->visible_set(设置按钮, true);
        ui->visible_set(退出按钮, true);
        ui->visible_set(确定按钮, false);
    }

    void 提示界面::错误显示(const std::string& text)
    {
        // 未初始化忽略
        if (ui == nullptr)
            return;
        current = 模式::错误;
        //标签控件绘制 text 字段，更新文本须用 text_set
        ui->text_set(标题, "错误");
        ui->text_set(文本, text);
        ui->visible_set(面板, true);
        ui->visible_set(卡片, true);
        ui->visible_set(标题, true);
        ui->visible_set(文本, true);
        ui->visible_set(继续按钮, false);
        ui->visible_set(设置按钮, false);
        ui->visible_set(退出按钮, false);
        ui->visible_set(确定按钮, true);
    }

    void 提示界面::隐藏(void)
    {
        // 未初始化忽略
        if (ui == nullptr)
            return;
        current = 模式::无;
        ui->visible_set(面板, false);
        ui->visible_set(卡片, false);
        ui->visible_set(标题, false);
        ui->visible_set(文本, false);
        ui->visible_set(继续按钮, false);
        ui->visible_set(设置按钮, false);
        ui->visible_set(退出按钮, false);
        ui->visible_set(确定按钮, false);
    }

    bool 提示界面::是否显示(void) const
    {
        return current != 模式::无;
    }

    bool 提示界面::继续请求取走(void)
    {
        const bool requested = 继续请求;
        继续请求 = false;
        return requested;
    }

    bool 提示界面::设置请求取走(void)
    {
        const bool requested = 设置请求;
        设置请求 = false;
        return requested;
    }

    bool 提示界面::退出请求取走(void)
    {
        const bool requested = 退出请求;
        退出请求 = false;
        return requested;
    }

    bool 提示界面::确定请求取走(void)
    {
        const bool requested = 确定请求;
        确定请求 = false;
        return requested;
    }

    void 提示界面::继续点击(SilverEngine::Ui_Handle, void* user)
    {
        提示界面* self = static_cast<提示界面*>(user);
        if (self != nullptr)
            self->继续请求 = true;
    }

    void 提示界面::设置点击(SilverEngine::Ui_Handle, void* user)
    {
        提示界面* self = static_cast<提示界面*>(user);
        if (self != nullptr)
            self->设置请求 = true;
    }

    void 提示界面::退出点击(SilverEngine::Ui_Handle, void* user)
    {
        提示界面* self = static_cast<提示界面*>(user);
        if (self != nullptr)
            self->退出请求 = true;
    }

    void 提示界面::确定点击(SilverEngine::Ui_Handle, void* user)
    {
        提示界面* self = static_cast<提示界面*>(user);
        if (self != nullptr)
            self->确定请求 = true;
    }
}
