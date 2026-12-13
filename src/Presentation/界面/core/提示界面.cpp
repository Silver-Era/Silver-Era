#include "Presentation/界面/提示界面.h"

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"

namespace Sliver_Era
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

        // 全屏暗层
        面板 = ui->panel_create(root,
            SilverEngine::Ui_Rect{ 0.0f, 0.0f, width, height },
            SilverEngine::Ui_Color{ 0.03f, 0.04f, 0.06f, 0.70f });

        // 标题与文本
        标题 = ui->label_create(面板,
            SilverEngine::Ui_Rect{ center_x - 200.0f * scale_x, 300.0f * scale_y,
                400.0f * scale_x, 48.0f * scale_y },
            "已暂停", SilverEngine::Ui_Color{ 0.95f, 0.93f, 0.85f, 1.0f });
        文本 = ui->label_create(面板,
            SilverEngine::Ui_Rect{ center_x - 300.0f * scale_x, 360.0f * scale_y,
                600.0f * scale_x, 32.0f * scale_y },
            "", SilverEngine::Ui_Color{ 0.85f, 0.90f, 0.95f, 1.0f });

        // 暂停按钮
        继续按钮 = ui->button_create(面板,
            SilverEngine::Ui_Rect{ center_x - 110.0f * scale_x, 420.0f * scale_y,
                220.0f * scale_x, 52.0f * scale_y },
            "继续", &提示界面::继续点击, this);
        设置按钮 = ui->button_create(面板,
            SilverEngine::Ui_Rect{ center_x - 110.0f * scale_x, 486.0f * scale_y,
                220.0f * scale_x, 52.0f * scale_y },
            "设置", &提示界面::设置点击, this);
        退出按钮 = ui->button_create(面板,
            SilverEngine::Ui_Rect{ center_x - 110.0f * scale_x, 552.0f * scale_y,
                220.0f * scale_x, 52.0f * scale_y },
            "退出", &提示界面::退出点击, this);

        // 确定按钮（错误提示）
        确定按钮 = ui->button_create(面板,
            SilverEngine::Ui_Rect{ center_x - 90.0f * scale_x, 430.0f * scale_y,
                180.0f * scale_x, 48.0f * scale_y },
            "确定", &提示界面::确定点击, this);

        // 任一控件创建失败
        if (面板 == 0 || 标题 == 0 || 文本 == 0 || 继续按钮 == 0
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
        const SilverEngine::Ui_Handle handles[控件总数] = { 面板, 标题, 文本,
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
