#include "Presentation/界面/设置界面.h"

#include <cmath>
#include <format>

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "Presentation/外观/外观配置.h"
#include "Presentation/界面/界面字体.h"

namespace SilverEra
{
    namespace
    {
        // 分辨率预设
        const std::uint32_t 分辨率表[3][2] = {
            { 1600, 900 },
            { 1280, 720 },
            { 1920, 1080 } };
    }

    bool 设置界面::初始化(SilverEngine::Ui_Context* ui, float width, float height,
        const 游戏设置& settings)
    {
        // 空上下文或非法尺寸拒绝
        if (ui == nullptr || !(width > 0.0f) || !(height > 0.0f))
        {
            SilverEngine::logger.error("设置界面：UI 上下文或窗口尺寸非法");
            return false;
        }

        // 重复初始化直接返回
        if (this->ui != nullptr)
            return true;
        this->ui = ui;
        this->settings = settings;
        设置归一(this->settings);

        // 根节点未建立时补建
        if (ui->root_get() == 0)
            ui->build();
        const SilverEngine::Ui_Handle root = ui->root_get();

        // 等比缩放
        const float scale_x = width / 1600.0f;
        const float scale_y = height / 900.0f;
        const float center_x = width * 0.5f;
        // 布局与配色（可配置）
        const float panel_width = 外观数值("设置.面板宽", 520.0f) * scale_x;
        const float panel_height = 外观数值("设置.面板高", 420.0f) * scale_y;
        const float panel_y = 外观数值("设置.面板Y", 220.0f) * scale_y;
        const float row_x = 外观数值("设置.行X偏移", 220.0f) * scale_x;
        const float row_width = 外观数值("设置.行宽", 440.0f) * scale_x;
        const float row_height = 外观数值("设置.行高", 40.0f) * scale_y;
        const SilverEngine::Ui_Color 面板色 = 外观颜色("设置.面板",
            0.06f, 0.07f, 0.10f, 0.92f);
        const SilverEngine::Ui_Color 标题色 = 外观颜色("设置.标题文字",
            0.95f, 0.93f, 0.85f, 1.0f);
        const SilverEngine::Ui_Color 状态色 = 外观颜色("设置.状态文字",
            0.85f, 0.95f, 0.85f, 1.0f);

        // 面板与标题
        面板 = ui->panel_create(root,
            SilverEngine::Ui_Rect{ center_x - panel_width * 0.5f, panel_y,
                panel_width, panel_height },
            面板色);
        //面板圆角与描边
        ui->corner_radius_set(面板, 外观数值("设置.面板圆角", 12.0f) * scale_x);
        ui->border_set(面板, 外观数值("设置.面板描边宽", 2.0f) * scale_x,
            外观颜色("设置.面板描边", 0.85f, 0.72f, 0.36f, 0.55f));
        标题 = ui->label_create(面板,
            SilverEngine::Ui_Rect{ center_x - 外观数值("设置.标题宽", 160.0f) * 0.5f * scale_x,
                外观数值("设置.标题Y", 240.0f) * scale_y,
                外观数值("设置.标题宽", 160.0f) * scale_x,
                外观数值("设置.标题高", 36.0f) * scale_y },
            "设置", 标题色);
        //面板标题用标题档字号
        ui->text_font_set(标题, 界面字体获取().标题);
        //标题水平居中
        ui->text_halign_set(标题, SilverEngine::Ui_Align::Center);

        // 多重采样按钮
        多重采样按钮 = ui->button_create(面板,
            SilverEngine::Ui_Rect{ center_x - row_x, 300.0f * scale_y,
                row_width, row_height },
            "多重采样：4×", &设置界面::多重采样点击, this);

        // 垂直同步
        垂直同步框 = ui->checkbox_create(面板,
            SilverEngine::Ui_Rect{ center_x - row_x, 356.0f * scale_y,
                row_width, 32.0f * scale_y },
            "垂直同步", settings.垂直同步, &设置界面::垂直同步切换, this);

        // 视距滑动条与标签
        视距标签 = ui->label_create(面板,
            SilverEngine::Ui_Rect{ center_x - row_x, 400.0f * scale_y,
                row_width, 24.0f * scale_y },
            "视距：2 区块", 状态色);
        视距滑动 = ui->slider_create(面板,
            SilverEngine::Ui_Rect{ center_x - row_x, 428.0f * scale_y,
                row_width, 28.0f * scale_y },
            (static_cast<float>(settings.视距) - 1.0f) / 7.0f,
            &设置界面::视距变化, this);

        // 分辨率与保存
        分辨率按钮 = ui->button_create(面板,
            SilverEngine::Ui_Rect{ center_x - row_x, 474.0f * scale_y,
                row_width, row_height },
            "分辨率：1600×900", &设置界面::分辨率点击, this);
        保存按钮 = ui->button_create(面板,
            SilverEngine::Ui_Rect{ center_x - 120.0f * scale_x, 540.0f * scale_y,
                240.0f * scale_x, 44.0f * scale_y },
            "保存并返回", &设置界面::保存点击, this);

        // 任一关键控件创建失败
        if (面板 == 0 || 标题 == 0 || 多重采样按钮 == 0 || 垂直同步框 == 0
            || 视距滑动 == 0 || 视距标签 == 0 || 分辨率按钮 == 0 || 保存按钮 == 0)
        {
            SilverEngine::logger.error("设置界面：控件创建失败");
            return false;
        }

        // 默认隐藏
        刷新();
        显隐设置(false);
        SilverEngine::logger.info("设置界面：已建立");
        return true;
    }

    void 设置界面::关闭(void)
    {
        // 只清句柄
        ui = nullptr;
        面板 = 0;
        标题 = 0;
        多重采样按钮 = 0;
        垂直同步框 = 0;
        视距滑动 = 0;
        视距标签 = 0;
        分辨率按钮 = 0;
        保存按钮 = 0;
        显示 = false;
        保存请求 = false;
    }

    bool 设置界面::可用(void) const
    {
        return ui != nullptr && 面板 != 0;
    }

    std::int32_t 设置界面::控件数量(void) const
    {
        // 统计非零句柄
        std::int32_t count = 0;
        const SilverEngine::Ui_Handle handles[] = { 面板, 标题, 多重采样按钮, 垂直同步框,
            视距滑动, 视距标签, 分辨率按钮, 保存按钮 };
        for (const SilverEngine::Ui_Handle handle : handles)
        {
            if (handle != 0)
                ++count;
        }
        return count;
    }

    void 设置界面::刷新(void)
    {
        // 未初始化忽略
        if (ui == nullptr)
            return;

        // 多重采样
        ui->label_set(多重采样按钮, std::format("多重采样：{}×", settings.多重采样));
        // 垂直同步
        ui->checked_set(垂直同步框, settings.垂直同步);
        // 视距
        ui->value_set(视距滑动, (static_cast<float>(settings.视距) - 1.0f) / 7.0f);
        //视距标签为纯文本标签，更新文本须用 text_set
        ui->text_set(视距标签, std::format("视距：{} 区块", settings.视距));
        // 分辨率
        ui->label_set(分辨率按钮, std::format("分辨率：{}×{}",
            settings.分辨率宽度, settings.分辨率高度));
    }

    void 设置界面::显隐设置(bool visible)
    {
        // 未初始化忽略
        if (ui == nullptr)
            return;
        显示 = visible;
        const SilverEngine::Ui_Handle handles[] = { 面板, 标题, 多重采样按钮, 垂直同步框,
            视距滑动, 视距标签, 分辨率按钮, 保存按钮 };
        for (const SilverEngine::Ui_Handle handle : handles)
            ui->visible_set(handle, visible);
    }

    bool 设置界面::是否显示(void) const
    {
        return 显示;
    }

    const 游戏设置& 设置界面::设置获取(void) const
    {
        return settings;
    }

    bool 设置界面::保存请求取走(void)
    {
        // 取走即清零
        const bool requested = 保存请求;
        保存请求 = false;
        return requested;
    }

    void 设置界面::多重采样点击(SilverEngine::Ui_Handle, void* user)
    {
        设置界面* self = static_cast<设置界面*>(user);
        if (self == nullptr)
            return;
        // 1 → 2 → 4 → 8 → 1
        switch (self->settings.多重采样)
        {
        case 1:
            self->settings.多重采样 = 2;
            break;
        case 2:
            self->settings.多重采样 = 4;
            break;
        case 4:
            self->settings.多重采样 = 8;
            break;
        default:
            self->settings.多重采样 = 1;
            break;
        }
        self->刷新();
    }

    void 设置界面::垂直同步切换(SilverEngine::Ui_Handle, bool checked, void* user)
    {
        设置界面* self = static_cast<设置界面*>(user);
        if (self == nullptr)
            return;
        self->settings.垂直同步 = checked;
    }

    void 设置界面::视距变化(SilverEngine::Ui_Handle, float value, void* user)
    {
        设置界面* self = static_cast<设置界面*>(user);
        if (self == nullptr)
            return;
        // 0..1 → 1..8
        if (value < 0.0f)
            value = 0.0f;
        else if (value > 1.0f)
            value = 1.0f;
        self->settings.视距 = 1 + static_cast<std::uint32_t>(std::lround(value * 7.0f));
        self->刷新();
    }

    void 设置界面::分辨率点击(SilverEngine::Ui_Handle, void* user)
    {
        设置界面* self = static_cast<设置界面*>(user);
        if (self == nullptr)
            return;
        // 在三个预设间循环
        int current = 0;
        for (int index = 0; index < 3; ++index)
        {
            if (分辨率表[index][0] == self->settings.分辨率宽度
                && 分辨率表[index][1] == self->settings.分辨率高度)
            {
                current = index;
                break;
            }
        }
        const int next = (current + 1) % 3;
        self->settings.分辨率宽度 = 分辨率表[next][0];
        self->settings.分辨率高度 = 分辨率表[next][1];
        self->刷新();
    }

    void 设置界面::保存点击(SilverEngine::Ui_Handle, void* user)
    {
        设置界面* self = static_cast<设置界面*>(user);
        if (self == nullptr)
            return;
        // 归一后登记保存请求
        设置归一(self->settings);
        self->保存请求 = true;
        self->显隐设置(false);
    }
}
