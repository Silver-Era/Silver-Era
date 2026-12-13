#include "Presentation/界面/游戏界面.h"

#include <format>

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "Presentation/外观/外观配置.h"

namespace SilverEra
{
    bool 游戏界面::初始化(SilverEngine::Ui_Context* ui, float width, float height)
    {
        // 空上下文或非法尺寸拒绝
        if (ui == nullptr || !(width > 0.0f) || !(height > 0.0f))
        {
            SilverEngine::logger.error("游戏界面：UI 上下文或窗口尺寸非法");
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

        // 准星（横 / 竖，尺寸可配置）
        const SilverEngine::Ui_Color crosshair = 外观颜色("界面.准星", 1.0f, 1.0f, 1.0f, 0.9f);
        const float crosshair_length = 外观数值("界面.准星长", 18.0f);
        const float crosshair_thick = 外观数值("界面.准星厚", 2.0f);
        准星横 = ui->panel_create(root,
            SilverEngine::Ui_Rect{ center_x - crosshair_length * 0.5f * scale_x,
                center_y - crosshair_thick * 0.5f * scale_y,
                crosshair_length * scale_x, crosshair_thick * scale_y }, crosshair);
        准星竖 = ui->panel_create(root,
            SilverEngine::Ui_Rect{ center_x - crosshair_thick * 0.5f * scale_x,
                center_y - crosshair_length * 0.5f * scale_y,
                crosshair_thick * scale_x, crosshair_length * scale_y }, crosshair);

        // 左上信息标签
        信息标签 = ui->label_create(root,
            SilverEngine::Ui_Rect{ 外观数值("界面.信息标签X", 16.0f) * scale_x,
                外观数值("界面.信息标签Y", 12.0f) * scale_y,
                外观数值("界面.信息标签宽", 920.0f) * scale_x,
                外观数值("界面.信息标签高", 28.0f) * scale_y },
            "坐标 (0.0, 0.0, 0.0) ｜ 相机 第一人称 ｜ FPS 0",
            外观颜色("界面.信息文字", 1.0f, 1.0f, 1.0f, 1.0f));

        // 主菜单暗层与标题
        菜单面板 = ui->panel_create(root,
            SilverEngine::Ui_Rect{ 0.0f, 0.0f, width, height },
            外观颜色("界面.菜单背景", 0.05f, 0.06f, 0.08f, 0.72f));
        const float title_width = 外观数值("界面.菜单标题宽", 400.0f);
        const float title_height = 外观数值("界面.菜单标题高", 64.0f);
        标题标签 = ui->label_create(菜单面板,
            SilverEngine::Ui_Rect{ center_x - title_width * 0.5f * scale_x,
                外观数值("界面.菜单标题Y", 300.0f) * scale_y,
                title_width * scale_x, title_height * scale_y },
            "白银纪元",
            外观颜色("界面.标题文字", 0.95f, 0.93f, 0.85f, 1.0f));

        // 开始 / 设置 / 退出按钮
        const float menu_button_width = 外观数值("界面.菜单按钮宽", 220.0f);
        const float menu_button_height = 外观数值("界面.菜单按钮高", 56.0f);
        const float menu_button_x = center_x - menu_button_width * 0.5f * scale_x;
        开始按钮 = ui->button_create(菜单面板,
            SilverEngine::Ui_Rect{ menu_button_x,
                外观数值("界面.菜单按钮1Y", 420.0f) * scale_y,
                menu_button_width * scale_x, menu_button_height * scale_y },
            "开始游戏", &游戏界面::开始点击, this);
        设置按钮 = ui->button_create(菜单面板,
            SilverEngine::Ui_Rect{ menu_button_x,
                外观数值("界面.菜单按钮2Y", 490.0f) * scale_y,
                menu_button_width * scale_x, menu_button_height * scale_y },
            "设置", &游戏界面::设置点击, this);
        退出按钮 = ui->button_create(菜单面板,
            SilverEngine::Ui_Rect{ menu_button_x,
                外观数值("界面.菜单按钮3Y", 560.0f) * scale_y,
                menu_button_width * scale_x, menu_button_height * scale_y },
            "退出", &游戏界面::退出点击, this);

        // 任一控件创建失败
        if (准星横 == 0 || 准星竖 == 0 || 信息标签 == 0
            || 菜单面板 == 0 || 标题标签 == 0 || 开始按钮 == 0 || 设置按钮 == 0
            || 退出按钮 == 0)
        {
            SilverEngine::logger.error("游戏界面：控件创建失败");
            return false;
        }

        // 初始显示菜单，隐藏 HUD
        菜单显隐设置(true);
        SilverEngine::logger.info("游戏界面：已建立（控件 8 个）");
        return true;
    }

    void 游戏界面::关闭(void)
    {
        // 只清句柄，控件随渲染器销毁
        ui = nullptr;
        准星横 = 0;
        准星竖 = 0;
        信息标签 = 0;
        菜单面板 = 0;
        标题标签 = 0;
        开始按钮 = 0;
        设置按钮 = 0;
        退出按钮 = 0;
        退出请求 = false;
        设置请求 = false;
    }

    bool 游戏界面::可用(void) const
    {
        return ui != nullptr;
    }

    std::int32_t 游戏界面::控件数量(void) const
    {
        // 统计非零句柄
        std::int32_t count = 0;
        if (准星横 != 0)
            ++count;
        if (准星竖 != 0)
            ++count;
        if (信息标签 != 0)
            ++count;
        if (菜单面板 != 0)
            ++count;
        if (标题标签 != 0)
            ++count;
        if (开始按钮 != 0)
            ++count;
        if (设置按钮 != 0)
            ++count;
        if (退出按钮 != 0)
            ++count;
        return count;
    }

    void 游戏界面::信息刷新(float x, float y, float z, const char* camera_mode, float fps)
    {
        // 未初始化忽略
        if (ui == nullptr || 信息标签 == 0)
            return;
        const std::string text = std::format("坐标 ({:.1f}, {:.1f}, {:.1f}) ｜ 相机 {} ｜ FPS {:.0f}",
            x, y, z, camera_mode != nullptr ? camera_mode : "未知", fps);
        //标签控件绘制 text 字段，更新文本须用 text_set
        ui->text_set(信息标签, text);
    }

    void 游戏界面::菜单显隐设置(bool visible)
    {
        // 未初始化忽略
        if (ui == nullptr)
            return;
        菜单显示 = visible;

        // 菜单层
        ui->visible_set(菜单面板, visible);
        ui->visible_set(标题标签, visible);
        ui->visible_set(开始按钮, visible);
        ui->visible_set(设置按钮, visible);
        ui->visible_set(退出按钮, visible);

        // HUD 与菜单互斥
        ui->visible_set(准星横, !visible);
        ui->visible_set(准星竖, !visible);
        ui->visible_set(信息标签, !visible);
    }

    bool 游戏界面::菜单是否显示(void) const
    {
        return 菜单显示;
    }

    bool 游戏界面::退出请求取走(void)
    {
        // 取走即清零
        const bool requested = 退出请求;
        退出请求 = false;
        return requested;
    }

    bool 游戏界面::设置请求取走(void)
    {
        // 取走即清零
        const bool requested = 设置请求;
        设置请求 = false;
        return requested;
    }

    void 游戏界面::开始点击(SilverEngine::Ui_Handle, void* user)
    {
        // 关闭菜单
        游戏界面* self = static_cast<游戏界面*>(user);
        if (self != nullptr)
            self->菜单显隐设置(false);
    }

    void 游戏界面::设置点击(SilverEngine::Ui_Handle, void* user)
    {
        // 登记设置请求
        游戏界面* self = static_cast<游戏界面*>(user);
        if (self == nullptr)
            return;
        self->菜单显隐设置(false);
        self->设置请求 = true;
    }

    void 游戏界面::退出点击(SilverEngine::Ui_Handle, void* user)
    {
        // 关闭菜单并登记退出请求
        游戏界面* self = static_cast<游戏界面*>(user);
        if (self == nullptr)
            return;
        self->菜单显隐设置(false);
        self->退出请求 = true;
    }
}
