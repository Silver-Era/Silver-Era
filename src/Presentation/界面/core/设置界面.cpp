#include "Presentation/界面/设置界面.h"

#include <cmath>
#include <format>
#include <string>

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
        // 帧率上限预设（0 = 不限制）
        const std::uint32_t 帧率表[5] = { 30, 60, 120, 144, 0 };

        // 帧率文本
        std::string 帧率文本(std::uint32_t 上限)
        {
            //0 表示不限制
            if (上限 == 0)
                return std::string("帧率上限：不限制");
            return std::format("帧率上限：{} FPS", 上限);
        }

        // 画质档文本
        std::string 画质文本(std::uint32_t 档位)
        {
            switch (档位)
            {
            case 0:
                return std::string("画质档：低（关闭天空盒 + 标准阴影）");
            case 1:
                return std::string("画质档：中（天空盒 + 标准阴影）");
            default:
                return std::string("画质档：高（天空盒 + 高清阴影）");
            }
        }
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

        // 等比缩放与居中面板
        const float scale_x = width / 1600.0f;
        const float scale_y = height / 900.0f;
        const float center_x = width * 0.5f;
        const float panel_w = 外观数值("设置.面板宽", 560.0f) * scale_x;
        const float panel_h = 外观数值("设置.面板高", 500.0f) * scale_y;
        const float panel_x = (width - panel_w) * 0.5f;
        const float panel_y = (height - panel_h) * 0.5f;
        const float content_x = center_x - 220.0f * scale_x;
        const float content_w = 440.0f * scale_x;

        // 面板与标题
        const SilverEngine::Ui_Color 面板色 = 外观颜色("设置.面板", 0.06f, 0.07f, 0.10f, 0.92f);
        const SilverEngine::Ui_Color 标题色 = 外观颜色("设置.标题文字", 0.95f, 0.93f, 0.85f, 1.0f);
        const SilverEngine::Ui_Color 状态色 = 外观颜色("设置.状态文字", 0.85f, 0.95f, 0.85f, 1.0f);
        const SilverEngine::Ui_Color 说明色 = 外观颜色("设置.说明文字", 0.68f, 0.72f, 0.78f, 1.0f);
        const SilverEngine::Ui_Color 页签底色 = 外观颜色("设置.页签底色", 0.16f, 0.22f, 0.30f, 0.95f);
        const SilverEngine::Ui_Color 页签选中 = 外观颜色("设置.页签选中", 0.62f, 0.52f, 0.24f, 0.98f);
        面板 = ui->panel_create(root,
            SilverEngine::Ui_Rect{ panel_x, panel_y, panel_w, panel_h }, 面板色);
        ui->corner_radius_set(面板, 外观数值("设置.面板圆角", 12.0f) * scale_x);
        ui->border_set(面板, 外观数值("设置.面板描边宽", 2.0f) * scale_x,
            外观颜色("设置.面板描边", 0.85f, 0.72f, 0.36f, 0.55f));
        标题 = ui->label_create(面板,
            SilverEngine::Ui_Rect{ center_x - 80.0f * scale_x, panel_y + 16.0f * scale_y,
                160.0f * scale_x, 36.0f * scale_y },
            "设置", 标题色);
        ui->text_font_set(标题, 界面字体获取().标题);
        ui->text_halign_set(标题, SilverEngine::Ui_Align::Center);

        // 页签（显示 / 画面 / 操作 / 帧率）
        const char* 页签名[4] = { "显示", "画面", "操作", "帧率" };
        const float tab_w = 118.0f * scale_x;
        const float tab_h = 38.0f * scale_y;
        const float tab_gap = 8.0f * scale_x;
        const float tab_total = 4.0f * tab_w + 3.0f * tab_gap;
        const float tab_y = panel_y + 64.0f * scale_y;
        for (int index = 0; index < 4; ++index)
        {
            const SilverEngine::Ui_Rect rect{ center_x - tab_total * 0.5f
                + static_cast<float>(index) * (tab_w + tab_gap), tab_y, tab_w, tab_h };
            switch (index)
            {
            case 0:
                页签[0] = ui->button_create(面板, rect, 页签名[0],
                    &设置界面::显示页点击, this, 页签底色);
                break;
            case 1:
                页签[1] = ui->button_create(面板, rect, 页签名[1],
                    &设置界面::画面页点击, this, 页签底色);
                break;
            case 2:
                页签[2] = ui->button_create(面板, rect, 页签名[2],
                    &设置界面::操作页点击, this, 页签底色);
                break;
            default:
                页签[3] = ui->button_create(面板, rect, 页签名[3],
                    &设置界面::帧率页点击, this, 页签底色);
                break;
            }
            ui->corner_radius_set(页签[index], 8.0f * scale_x);
        }

        // 显示页：多重采样 / 垂直同步 / 视距 / 分辨率
        const float line_y = panel_y + 120.0f * scale_y;
        显示页[0] = ui->button_create(面板,
            SilverEngine::Ui_Rect{ content_x, line_y, content_w, 42.0f * scale_y },
            "多重采样：4×", &设置界面::多重采样点击, this, 页签底色);
        显示页[1] = ui->checkbox_create(面板,
            SilverEngine::Ui_Rect{ content_x, line_y + 54.0f * scale_y, content_w, 32.0f * scale_y },
            "垂直同步", settings.垂直同步, &设置界面::垂直同步切换, this);
        显示页[2] = ui->label_create(面板,
            SilverEngine::Ui_Rect{ content_x, line_y + 96.0f * scale_y, content_w, 24.0f * scale_y },
            "视距：2 区块", 状态色);
        显示页[3] = ui->slider_create(面板,
            SilverEngine::Ui_Rect{ content_x, line_y + 124.0f * scale_y, content_w, 28.0f * scale_y },
            (static_cast<float>(settings.视距) - 1.0f) / 7.0f, &设置界面::视距变化, this);
        显示页[4] = ui->button_create(面板,
            SilverEngine::Ui_Rect{ content_x, line_y + 170.0f * scale_y, content_w, 42.0f * scale_y },
            "分辨率：1600×900", &设置界面::分辨率点击, this, 页签底色);
        显示页[5] = ui->label_create(面板,
            SilverEngine::Ui_Rect{ content_x, line_y + 226.0f * scale_y, content_w, 22.0f * scale_y },
            "分辨率即时生效；MSAA / 垂直同步重启后生效", 说明色);
        ui->text_halign_set(显示页[5], SilverEngine::Ui_Align::Center);

        // 画面页：亮度
        画面页[0] = ui->label_create(面板,
            SilverEngine::Ui_Rect{ content_x, line_y, content_w, 24.0f * scale_y },
            "亮度：1.00×", 状态色);
        画面页[1] = ui->slider_create(面板,
            SilverEngine::Ui_Rect{ content_x, line_y + 30.0f * scale_y, content_w, 28.0f * scale_y },
            (settings.亮度 - 0.5f) / 1.0f, &设置界面::亮度变化, this);
        画面页[2] = ui->label_create(面板,
            SilverEngine::Ui_Rect{ content_x, line_y + 78.0f * scale_y, content_w, 22.0f * scale_y },
            "拖动即时生效，保存后写入设置文件", 说明色);
        ui->text_halign_set(画面页[2], SilverEngine::Ui_Align::Center);
        画面页[3] = ui->button_create(面板,
            SilverEngine::Ui_Rect{ content_x, line_y + 118.0f * scale_y, content_w, 42.0f * scale_y },
            画质文本(settings.画质档), &设置界面::画质点击, this, 页签底色);
        ui->corner_radius_set(画面页[3], 8.0f * scale_x);

        // 操作页：视角灵敏度
        操作页[0] = ui->label_create(面板,
            SilverEngine::Ui_Rect{ content_x, line_y, content_w, 24.0f * scale_y },
            "视角灵敏度：0.0025", 状态色);
        操作页[1] = ui->slider_create(面板,
            SilverEngine::Ui_Rect{ content_x, line_y + 30.0f * scale_y, content_w, 28.0f * scale_y },
            (settings.视角灵敏度 - 0.0005f) / 0.0095f, &设置界面::灵敏度变化, this);
        操作页[2] = ui->label_create(面板,
            SilverEngine::Ui_Rect{ content_x, line_y + 78.0f * scale_y, content_w, 22.0f * scale_y },
            "数值越大转动越快；即时生效", 说明色);
        ui->text_halign_set(操作页[2], SilverEngine::Ui_Align::Center);

        // 帧率页：帧率上限
        帧率页[0] = ui->button_create(面板,
            SilverEngine::Ui_Rect{ content_x, line_y, content_w, 42.0f * scale_y },
            帧率文本(settings.帧率上限), &设置界面::帧率点击, this, 页签底色);
        帧率页[1] = ui->label_create(面板,
            SilverEngine::Ui_Rect{ content_x, line_y + 62.0f * scale_y, content_w, 22.0f * scale_y },
            "0 = 不限制；垂直同步开启时忽略", 说明色);
        ui->text_halign_set(帧率页[1], SilverEngine::Ui_Align::Center);

        // 保存并返回
        保存按钮 = ui->button_create(面板,
            SilverEngine::Ui_Rect{ center_x - 120.0f * scale_x, panel_y + 420.0f * scale_y,
                240.0f * scale_x, 44.0f * scale_y },
            "保存并返回", &设置界面::保存点击, this);
        ui->corner_radius_set(保存按钮, 8.0f * scale_x);

        // 任一关键控件创建失败
        bool created = 面板 != 0 && 标题 != 0 && 保存按钮 != 0;
        for (const SilverEngine::Ui_Handle handle : 页签)
            created = created && handle != 0;
        for (const SilverEngine::Ui_Handle handle : 显示页)
            created = created && handle != 0;
        if (!created)
        {
            SilverEngine::logger.error("设置界面：控件创建失败");
            return false;
        }

        // 页签回调已在创建时绑定；此处仅提示控件已就绪
        for (int index = 0; index < 4; ++index)
        {
            if (页签[index] == 0)
                SilverEngine::logger.warn("设置界面：页签 {} 创建失败", index);
        }

        // 默认隐藏
        显隐设置(false);
        SilverEngine::logger.info("设置界面：已建立（控件 {} 个）", 控件数量());
        return true;
    }

    void 设置界面::关闭(void)
    {
        // 只清句柄
        ui = nullptr;
        面板 = 0;
        标题 = 0;
        for (SilverEngine::Ui_Handle& handle : 页签)
            handle = 0;
        for (SilverEngine::Ui_Handle& handle : 显示页)
            handle = 0;
        for (SilverEngine::Ui_Handle& handle : 画面页)
            handle = 0;
        for (SilverEngine::Ui_Handle& handle : 操作页)
            handle = 0;
        for (SilverEngine::Ui_Handle& handle : 帧率页)
            handle = 0;
        保存按钮 = 0;
        当前页 = 0;
        显示 = false;
        保存请求 = false;
    }

    bool 设置界面::可用(void) const
    {
        return ui != nullptr && 面板 != 0;
    }

    std::int32_t 设置界面::控件数量(void) const
    {
        // 面板 + 标题 + 4 页签 + 各页控件 + 保存
        std::int32_t count = (面板 != 0 ? 1 : 0) + (标题 != 0 ? 1 : 0)
            + (保存按钮 != 0 ? 1 : 0);
        for (const SilverEngine::Ui_Handle handle : 页签)
        {
            if (handle != 0)
                ++count;
        }
        for (const SilverEngine::Ui_Handle handle : 显示页)
        {
            if (handle != 0)
                ++count;
        }
        for (const SilverEngine::Ui_Handle handle : 画面页)
        {
            if (handle != 0)
                ++count;
        }
        for (const SilverEngine::Ui_Handle handle : 操作页)
        {
            if (handle != 0)
                ++count;
        }
        for (const SilverEngine::Ui_Handle handle : 帧率页)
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
        设置归一(settings);

        // 显示页
        ui->label_set(显示页[0], std::format("多重采样：{}×", settings.多重采样));
        ui->checked_set(显示页[1], settings.垂直同步);
        ui->text_set(显示页[2], std::format("视距：{} 区块", settings.视距));
        ui->value_set(显示页[3], (static_cast<float>(settings.视距) - 1.0f) / 7.0f);
        ui->label_set(显示页[4], std::format("分辨率：{}×{}",
            settings.分辨率宽度, settings.分辨率高度));

        // 画面页
        ui->text_set(画面页[0], std::format("亮度：{:.2f}×", settings.亮度));
        ui->value_set(画面页[1], (settings.亮度 - 0.5f) / 1.0f);
        ui->label_set(画面页[3], 画质文本(settings.画质档));

        // 操作页
        ui->text_set(操作页[0], std::format("视角灵敏度：{:.4f}", settings.视角灵敏度));
        ui->value_set(操作页[1], (settings.视角灵敏度 - 0.0005f) / 0.0095f);

        // 帧率页
        ui->label_set(帧率页[0], 帧率文本(settings.帧率上限));

        // 页签高亮
        const SilverEngine::Ui_Color 页签底色 = 外观颜色("设置.页签底色", 0.16f, 0.22f, 0.30f, 0.95f);
        const SilverEngine::Ui_Color 页签选中 = 外观颜色("设置.页签选中", 0.62f, 0.52f, 0.24f, 0.98f);
        for (int index = 0; index < 4; ++index)
            ui->color_set(页签[index], index == 当前页 ? 页签选中 : 页签底色);
    }

    void 设置界面::页面设置(int 页)
    {
        // 未初始化忽略
        if (ui == nullptr)
            return;
        当前页 = 页 < 0 ? 0 : (页 > 3 ? 3 : 页);

        // 只有当前页的控件可见
        for (int index = 0; index < 6; ++index)
            控件显隐(显示页[index], 当前页 == 0);
        for (int index = 0; index < 4; ++index)
            控件显隐(画面页[index], 当前页 == 1);
        for (int index = 0; index < 3; ++index)
            控件显隐(操作页[index], 当前页 == 2);
        for (int index = 0; index < 2; ++index)
            控件显隐(帧率页[index], 当前页 == 3);

        刷新();
    }

    void 设置界面::控件显隐(SilverEngine::Ui_Handle handle, bool visible)
    {
        // 空句柄忽略
        if (handle != 0)
            ui->visible_set(handle, visible);
    }

    void 设置界面::显隐设置(bool visible)
    {
        // 未初始化忽略
        if (ui == nullptr)
            return;
        显示 = visible;
        控件显隐(面板, visible);
        控件显隐(标题, visible);
        控件显隐(保存按钮, visible);
        for (const SilverEngine::Ui_Handle handle : 页签)
            控件显隐(handle, visible);
        // 页面切换只保留当前页；隐藏时全部收起
        if (visible)
        {
            页面设置(当前页);
        }
        else
        {
            for (const SilverEngine::Ui_Handle handle : 显示页)
                控件显隐(handle, false);
            for (const SilverEngine::Ui_Handle handle : 画面页)
                控件显隐(handle, false);
            //画面页已含画质按钮，逐个隐藏完毕
            for (const SilverEngine::Ui_Handle handle : 操作页)
                控件显隐(handle, false);
            for (const SilverEngine::Ui_Handle handle : 帧率页)
                控件显隐(handle, false);
        }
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

    void 设置界面::显示页点击(SilverEngine::Ui_Handle, void* user)
    {
        设置界面* self = static_cast<设置界面*>(user);
        if (self != nullptr)
            self->页面设置(0);
    }

    void 设置界面::画面页点击(SilverEngine::Ui_Handle, void* user)
    {
        设置界面* self = static_cast<设置界面*>(user);
        if (self != nullptr)
            self->页面设置(1);
    }

    void 设置界面::操作页点击(SilverEngine::Ui_Handle, void* user)
    {
        设置界面* self = static_cast<设置界面*>(user);
        if (self != nullptr)
            self->页面设置(2);
    }

    void 设置界面::帧率页点击(SilverEngine::Ui_Handle, void* user)
    {
        设置界面* self = static_cast<设置界面*>(user);
        if (self != nullptr)
            self->页面设置(3);
    }

    void 设置界面::多重采样点击(SilverEngine::Ui_Handle, void* user)
    {
        // 循环 1 / 2 / 4 / 8
        设置界面* self = static_cast<设置界面*>(user);
        if (self == nullptr)
            return;
        const std::uint32_t 序表[4] = { 1, 2, 4, 8 };
        int 当前 = 2;
        for (int index = 0; index < 4; ++index)
        {
            if (序表[index] == self->settings.多重采样)
                当前 = index;
        }
        self->settings.多重采样 = 序表[(当前 + 1) % 4];
        self->刷新();
    }

    void 设置界面::垂直同步切换(SilverEngine::Ui_Handle, bool checked, void* user)
    {
        设置界面* self = static_cast<设置界面*>(user);
        if (self == nullptr)
            return;
        self->settings.垂直同步 = checked;
        self->刷新();
    }

    void 设置界面::视距变化(SilverEngine::Ui_Handle, float value, void* user)
    {
        设置界面* self = static_cast<设置界面*>(user);
        if (self == nullptr)
            return;
        self->settings.视距 = static_cast<std::uint32_t>(
            std::lround(1.0f + value * 7.0f));
        self->刷新();
    }

    void 设置界面::分辨率点击(SilverEngine::Ui_Handle, void* user)
    {
        设置界面* self = static_cast<设置界面*>(user);
        if (self == nullptr)
            return;
        int 当前 = 0;
        for (int index = 0; index < 3; ++index)
        {
            if (分辨率表[index][0] == self->settings.分辨率宽度
                && 分辨率表[index][1] == self->settings.分辨率高度)
                当前 = index;
        }
        const int next = (当前 + 1) % 3;
        self->settings.分辨率宽度 = 分辨率表[next][0];
        self->settings.分辨率高度 = 分辨率表[next][1];
        self->刷新();
    }

    void 设置界面::亮度变化(SilverEngine::Ui_Handle, float value, void* user)
    {
        设置界面* self = static_cast<设置界面*>(user);
        if (self == nullptr)
            return;
        self->settings.亮度 = 0.5f + value * 1.0f;
        self->刷新();
    }

    void 设置界面::画质点击(SilverEngine::Ui_Handle, void* user)
    {
        // 循环 低(0) → 中(1) → 高(2)
        设置界面* self = static_cast<设置界面*>(user);
        if (self == nullptr)
            return;
        self->settings.画质档 = (self->settings.画质档 + 1u) % 3u;
        self->刷新();
    }

    void 设置界面::灵敏度变化(SilverEngine::Ui_Handle, float value, void* user)
    {
        设置界面* self = static_cast<设置界面*>(user);
        if (self == nullptr)
            return;
        self->settings.视角灵敏度 = 0.0005f + value * 0.0095f;
        self->刷新();
    }

    void 设置界面::帧率点击(SilverEngine::Ui_Handle, void* user)
    {
        设置界面* self = static_cast<设置界面*>(user);
        if (self == nullptr)
            return;
        int 当前 = 4;
        for (int index = 0; index < 5; ++index)
        {
            if (帧率表[index] == self->settings.帧率上限)
                当前 = index;
        }
        self->settings.帧率上限 = 帧率表[(当前 + 1) % 5];
        self->刷新();
    }

    void 设置界面::保存点击(SilverEngine::Ui_Handle, void* user)
    {
        // 置位保存请求（应用层消费后写文件并应用）
        设置界面* self = static_cast<设置界面*>(user);
        if (self == nullptr)
            return;
        self->保存请求 = true;
        self->显隐设置(false);
    }
}
