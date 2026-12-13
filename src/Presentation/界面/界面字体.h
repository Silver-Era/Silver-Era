#pragma once

#include <cstdint>

#include "Engine/EngineRenderer/src/render/Renderer/渲染器.h"

namespace SilverEra
{
    /*
    界面字体分级
    按绘制区缩放生成四档像素高度的字体句柄，避免「矩形随缩放、字号不随缩放」导致文字
    溢出或过小；各界面控件用 text_font_set 绑定，未显式绑定的控件走全局字体（正文档）。
    */
    struct 界面字体
    {
        //标题档（主菜单标题、面板标题）
        std::uint64_t 标题 = 0;
        //正文档（按钮、说明、信息标签；同时作为 UI 全局字体）
        std::uint64_t 正文 = 0;
        //小字档（快捷栏物品名与数量）
        std::uint64_t 小字 = 0;
        //微字档（快捷栏角标数字键）
        std::uint64_t 微字 = 0;
    };

    /*
    加载四档字体
    缩放为绘制区相对 1600×900 的系数（<=0 按 1）；系统黑体优先，随包字体兜底；
    正文档加载失败视为整体失败。成功后同步绑定 UI 全局字体。
    */
    bool 界面字体加载(SilverEngine::Renderer& renderer, float 缩放, 界面字体& fonts);
    // 卸载四档字体（幂等；重建界面或关闭时调用）
    void 界面字体卸载(SilverEngine::Renderer& renderer, 界面字体& fonts);
    // 当前生效字体（未加载时四档均为 0；界面模块只读）
    const 界面字体& 界面字体获取(void);
}
