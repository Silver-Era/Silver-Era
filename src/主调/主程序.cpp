#include <cstdio>
#include <filesystem>

#ifdef _WIN32
#include <windows.h>
#endif

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "框架/资产路径.h"
#include "框架/游戏应用.h"
#include "框架/运行日志.h"
#include "世界/区块数据.h"
#include "世界/区块管理器.h"
#include "世界/区块网格生成.h"
#include "世界/区块流式加载.h"
#include "世界/地形生成.h"
#include "世界/世界时间.h"
#include "世界/世界性能.h"
#include "世界/生物群系.h"
#include "世界/洞穴生成.h"
#include "世界/水体生成.h"
#include "玩法/物品栏.h"
#include "玩法/掉落规则.h"
#include "玩法/掉落物.h"
#include "玩法/合成配方.h"
#include "玩法/采集规则.h"
#include "玩法/玩法闭环.h"
#include "实体/实体注册表.h"
#include "实体/玩家.h"
#include "相机/游戏相机.h"
#include "世界/方块交互.h"
#include "输入/输入映射配置.h"
#include "框架/游戏设置.h"
#include "存档/存档数据.h"
#include "存档/存档文件.h"

/*
主程序
<1>解析配置路径与命令行（默认值 → JSON → 命令行）
<2>初始化运行日志并执行配置/路径/日志自检
<3>构造游戏应用并执行初始化、主循环与关闭
*/
int main(int argc, char** argv)
{
#ifdef _WIN32
    //控制台统一 UTF-8，避免中文日志乱码
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    //声明进程 DPI 感知，避免客户区尺寸与绘制区尺寸不一致导致界面偏移
    SetProcessDPIAware();
#endif

    //设置日志根目录（空串表示整个项目）
    SilverEngine::logger.root_set("");

    //确保存档与日志目录存在（失败只警告，不阻断启动）
    Sliver_Era::目录确保(Sliver_Era::存档目录());
    Sliver_Era::目录确保(Sliver_Era::日志目录());

    //默认配置路径：<exe 目录>/assets/config/游戏配置.json
    std::filesystem::path config_path = Sliver_Era::资产路径(
        std::filesystem::path(u8"config/游戏配置.json"));

    //预扫描 --config
    Sliver_Era::配置路径解析(argc, argv, config_path);

    //默认值 → JSON
    Sliver_Era::应用配置 config{};
    Sliver_Era::配置加载(config, config_path);

    //JSON → 命令行
    if (!Sliver_Era::配置解析(config, argc, argv))
    {
        SilverEngine::logger.error("框架：命令行参数非法");
        return 2;
    }

    //日志自检不写运行日志
    if (config.日志自检)
        return Sliver_Era::运行日志自检运行() ? 0 : 1;

    //初始化运行日志（失败时退回控制台日志）
    const std::filesystem::path log_path = Sliver_Era::运行日志默认路径();
    if (!Sliver_Era::运行日志初始化(Sliver_Era::日志级别解析(config.日志级别), log_path))
        SilverEngine::logger.warn("框架：运行日志初始化失败，仅输出控制台日志");

    //统一退出入口：关闭运行日志后返回
    auto 退出 = [&](int code)
    {
        Sliver_Era::运行日志关闭();
        return code;
    };

    //启动信息
    Sliver_Era::日志信息("启动：exe 目录 {}", Sliver_Era::路径文本(Sliver_Era::可执行文件目录()));
    Sliver_Era::日志信息("启动：配置 {}", Sliver_Era::路径文本(config_path));
    Sliver_Era::日志信息("启动：日志级别 {}", config.日志级别);

    //路径自检不进入渲染
    if (config.路径自检)
    {
        const bool ok = Sliver_Era::资产路径自检运行();
        Sliver_Era::日志信息("路径自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //配置自检不进入渲染
    if (config.配置自检)
    {
        const bool ok = Sliver_Era::配置自检运行(config_path);
        Sliver_Era::日志信息("配置自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //体素模型自检不进入渲染
    if (config.体素自检)
    {
        const bool ok = Sliver_Era::体素自检运行();
        Sliver_Era::日志信息("体素自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //区块管理器自检不进入渲染
    if (config.区块自检)
    {
        const bool ok = Sliver_Era::区块管理器自检运行();
        Sliver_Era::日志信息("区块管理器自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //区块网格生成自检不进入渲染
    if (config.网格自检)
    {
        const bool ok = Sliver_Era::区块网格自检运行();
        Sliver_Era::日志信息("区块网格自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //实体与组件自检不进入渲染
    if (config.实体自检)
    {
        const bool ok = Sliver_Era::实体自检运行();
        Sliver_Era::日志信息("实体自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //玩家实体自检不进入渲染
    if (config.玩家自检)
    {
        const bool ok = Sliver_Era::玩家自检运行();
        Sliver_Era::日志信息("玩家自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //相机自检不进入渲染
    if (config.相机自检)
    {
        const bool ok = Sliver_Era::相机自检运行();
        Sliver_Era::日志信息("相机自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //方块交互自检不进入渲染
    if (config.交互自检)
    {
        const bool ok = Sliver_Era::交互自检运行();
        Sliver_Era::日志信息("方块交互自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //输入映射配置自检不进入渲染
    if (config.绑定自检)
    {
        const bool ok = Sliver_Era::映射配置自检运行();
        Sliver_Era::日志信息("映射配置自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //设置自检不进入渲染
    if (config.设置自检)
    {
        const bool ok = Sliver_Era::设置自检运行();
        Sliver_Era::日志信息("设置自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //存档数据自检不进入渲染
    if (config.存档自检)
    {
        const bool ok = Sliver_Era::存档自检运行();
        Sliver_Era::日志信息("存档自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //存档文件自检不进入渲染
    if (config.存档文件自检)
    {
        const bool ok = Sliver_Era::存档文件自检运行();
        Sliver_Era::日志信息("存档文件自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //全量纯数据自检（不初始化渲染器）
    if (config.全量自检)
    {
        bool ok = true;
        //逐项运行并输出结果
        const auto report = [&ok](const char* name, bool pass)
        {
            ok = ok && pass;
            Sliver_Era::日志信息("回归：{} {}", name, pass ? "通过" : "失败");
        };
        report("配置", Sliver_Era::配置自检运行(config_path));
        report("资产路径", Sliver_Era::资产路径自检运行());
        report("体素", Sliver_Era::体素自检运行());
        report("区块管理器", Sliver_Era::区块管理器自检运行());
        report("区块流式", Sliver_Era::区块流式自检运行());
        report("地形", Sliver_Era::地形自检运行());
        report("生物群系", Sliver_Era::生物群系自检运行());
        report("洞穴", Sliver_Era::洞穴自检运行());
        report("水体", Sliver_Era::水体自检运行());
        report("世界时间", Sliver_Era::世界时间自检运行());
        report("世界性能", Sliver_Era::世界性能自检运行());
        report("物品栏", Sliver_Era::物品栏自检运行());
        report("掉落规则", Sliver_Era::掉落规则自检运行());
        report("掉落物", Sliver_Era::掉落物自检运行());
        report("合成配方", Sliver_Era::合成自检运行());
        report("采集规则", Sliver_Era::采集规则自检运行());
        report("玩法闭环", Sliver_Era::玩法闭环自检运行());
        report("区块网格", Sliver_Era::区块网格自检运行());
        report("实体", Sliver_Era::实体自检运行());
        report("玩家", Sliver_Era::玩家自检运行());
        report("相机", Sliver_Era::相机自检运行());
        report("方块交互", Sliver_Era::交互自检运行());
        report("映射配置", Sliver_Era::映射配置自检运行());
        report("设置", Sliver_Era::设置自检运行());
        report("存档数据", Sliver_Era::存档自检运行());
        report("存档文件", Sliver_Era::存档文件自检运行());
        Sliver_Era::日志信息("全量自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //区块流式加载自检不进入渲染
    if (config.流式自检)
    {
        const bool ok = Sliver_Era::区块流式自检运行();
        Sliver_Era::日志信息("区块流式自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //地形生成自检不进入渲染
    if (config.地形自检)
    {
        const bool ok = Sliver_Era::地形自检运行();
        Sliver_Era::日志信息("地形自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //生物群系自检不进入渲染
    if (config.群系自检)
    {
        const bool ok = Sliver_Era::生物群系自检运行();
        Sliver_Era::日志信息("生物群系自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //洞穴自检不进入渲染
    if (config.洞穴自检)
    {
        const bool ok = Sliver_Era::洞穴自检运行();
        Sliver_Era::日志信息("洞穴自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //水体自检不进入渲染
    if (config.水体自检)
    {
        const bool ok = Sliver_Era::水体自检运行();
        Sliver_Era::日志信息("水体自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //世界时间自检不进入渲染
    if (config.时间自检)
    {
        const bool ok = Sliver_Era::世界时间自检运行();
        Sliver_Era::日志信息("世界时间自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //世界性能自检不进入渲染
    if (config.性能自检)
    {
        const bool ok = Sliver_Era::世界性能自检运行();
        Sliver_Era::日志信息("世界性能自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //物品栏自检不进入渲染
    if (config.物品栏自检)
    {
        const bool ok = Sliver_Era::物品栏自检运行();
        Sliver_Era::日志信息("物品栏自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //掉落规则自检不进入渲染
    if (config.掉落自检)
    {
        const bool ok = Sliver_Era::掉落规则自检运行();
        Sliver_Era::日志信息("掉落规则自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //掉落物自检不进入渲染
    if (config.掉落物自检)
    {
        const bool ok = Sliver_Era::掉落物自检运行();
        Sliver_Era::日志信息("掉落物自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //合成配方自检不进入渲染
    if (config.合成自检)
    {
        const bool ok = Sliver_Era::合成自检运行();
        Sliver_Era::日志信息("合成配方自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //采集规则自检不进入渲染
    if (config.采集自检)
    {
        const bool ok = Sliver_Era::采集规则自检运行();
        Sliver_Era::日志信息("采集规则自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //玩法闭环自检不进入渲染
    if (config.闭环自检)
    {
        const bool ok = Sliver_Era::玩法闭环自检运行();
        Sliver_Era::日志信息("玩法闭环自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //构造游戏应用
    Sliver_Era::游戏应用 app;
    //初始化
    if (!app.init(config))
    {
        app.shutdown();
        Sliver_Era::日志错误("启动：应用初始化失败");
        return 退出(1);
    }

    //运行主循环
    const int exit_code = app.run();

    //关闭
    Sliver_Era::日志信息("退出：应用返回 {}", exit_code);
    app.shutdown();
    return 退出(exit_code);
}
