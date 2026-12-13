#include "Presentation/界面/界面字体.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "Engine/EngineRenderer/src/render/UI/用户界面.h"
#include "Foundation/资产路径/资产路径.h"
#include "Foundation/运行日志/运行日志.h"
#include "Presentation/外观/外观配置.h"

namespace SilverEra
{
    namespace
    {
        //系统黑体（路径纯 ASCII，避免窄路径编码问题）
        constexpr const char* 系统字体路径 = "C:\\Windows\\Fonts\\simhei.ttf";
        //最小像素高度（防止极小窗口下退化为 0）
        constexpr float 最小像素 = 8.0f;

        //当前登记字体（进程级单例）
        界面字体& 当前字体(void)
        {
            static 界面字体 fonts{};
            return fonts;
        }

        //缩放后的像素高度
        std::uint32_t 像素高度(float 基准, float 缩放)
        {
            const float 值 = 基准 * 缩放;
            return static_cast<std::uint32_t>(std::max(最小像素, std::round(值)));
        }

        //加载单档字体（系统字体优先，失败用随包字体）
        bool 加载一档(SilverEngine::Renderer& renderer, std::uint32_t 高度, std::uint64_t& out)
        {
            out = 0;
            if (renderer.ui().font_load_file(out, 系统字体路径, 高度))
                return true;
            //引擎字体接口使用窄路径，须传系统本地编码而非 UTF-8
            const std::filesystem::path 随包路径 =
                资产路径(std::filesystem::path(u8"fonts/UI_Font.ttf"));
            const std::string 窄路径 = 随包路径.string();
            if (renderer.ui().font_load_file(out, 窄路径, 高度))
                return true;
            out = 0;
            return false;
        }
    }

    bool 界面字体加载(SilverEngine::Renderer& renderer, float 缩放, 界面字体& fonts)
    {
        //非法缩放按 1
        const float 有效缩放 = 缩放 > 0.0f ? 缩放 : 1.0f;

        //四档基准像素高度（外观可配，缺省为 1600×900 下的默认档位）
        const float 标题基准 = 外观数值("界面.字号.标题", 34.0f);
        const float 正文基准 = 外观数值("界面.字号.正文", 22.0f);
        const float 小字基准 = 外观数值("界面.字号.小字", 17.0f);
        const float 微字基准 = 外观数值("界面.字号.微字", 13.0f);

        //旧句柄先释放，避免重建时累积
        界面字体卸载(renderer, fonts);

        //正文档为全局字体，失败即整体失败
        if (!加载一档(renderer, 像素高度(正文基准, 有效缩放), fonts.正文))
        {
            SilverEngine::logger.warn("界面字体：正文档加载失败，文字将不显示");
            return false;
        }
        //其余档失败退化为正文档
        if (!加载一档(renderer, 像素高度(标题基准, 有效缩放), fonts.标题))
            fonts.标题 = fonts.正文;
        if (!加载一档(renderer, 像素高度(小字基准, 有效缩放), fonts.小字))
            fonts.小字 = fonts.正文;
        if (!加载一档(renderer, 像素高度(微字基准, 有效缩放), fonts.微字))
            fonts.微字 = fonts.正文;

        //绑定 UI 全局字体
        if (renderer.ui().ui_context() != nullptr)
            renderer.ui().ui_context()->font_set(fonts.正文);
        当前字体() = fonts;
        SilverEngine::logger.info("界面字体：已加载（缩放 {:.2f}，标题 {} / 正文 {} / 小字 {} / 微字 {}）",
            有效缩放, fonts.标题, fonts.正文, fonts.小字, fonts.微字);
        return true;
    }

    void 界面字体卸载(SilverEngine::Renderer& renderer, 界面字体& fonts)
    {
        //四档可能是同一句柄（退化情形），去重后再释放
        const std::uint64_t handles[4] = { fonts.标题, fonts.正文, fonts.小字, fonts.微字 };
        for (int index = 0; index < 4; ++index)
        {
            const std::uint64_t handle = handles[index];
            //跳过空句柄与已释放的重复句柄
            if (handle == 0)
                continue;
            bool 已释放 = false;
            for (int prev = 0; prev < index; ++prev)
            {
                if (handles[prev] == handle)
                {
                    已释放 = true;
                    break;
                }
            }
            if (已释放)
                continue;
            renderer.ui().font_unload(handle);
        }
        fonts = 界面字体{};
        if (当前字体().正文 == handles[1])
            当前字体() = 界面字体{};
    }

    const 界面字体& 界面字体获取(void)
    {
        return 当前字体();
    }
}
