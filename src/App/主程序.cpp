#include <cstdint>
#include <filesystem>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

#include "Engine/EngineFoundation/src/event/Event_Broker/事件中转器.h"
#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "Foundation/资产路径/资产路径.h"
#include "Foundation/配置加载/配置加载.h"
#include "Foundation/玩法参数/玩法参数.h"
#include "Presentation/外观/外观配置.h"
#include "App/游戏应用/游戏应用.h"
#include "Foundation/运行日志/运行日志.h"
#include "World/地形/地形网格.h"
#include "World/区块/地形流式.h"
#include "World/时间/世界时间.h"
#include "World/光照/光照.h"
#include "World/性能/世界性能.h"
#include "Gameplay/物品/物品栏.h"
#include "Gameplay/资源/资源点.h"
#include "Gameplay/资源/地形射线.h"
#include "Gameplay/资源/资源交互.h"
#include "Gameplay/物品/掉落物.h"
#include "Gameplay/资源/采集规则.h"
#include "Gameplay/效应/效应结算.h"
#include "Gameplay/交互/碰撞交互.h"
#include "World/对象/演员系统.h"
#include "Gameplay/物品/合成配方.h"
#include "Gameplay/物品/初始物资.h"
#include "Gameplay/存档/玩法闭环.h"
#include "World/实体/实体.h"
#include "World/实体/玩家.h"
#include "System/物理/玩家碰撞.h"
#include "Presentation/相机/游戏相机.h"
#include "System/输入/输入映射配置.h"
#include "Foundation/游戏设置/游戏设置.h"
#include "Gameplay/存档/存档数据.h"
#include "Gameplay/存档/存档文件.h"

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

    /*
    事件总线
    全进程唯一的中转站，直接存在于本接线处；各模块只在接线时经端口拿到它，不持有其引用。
    */
    SilverEngine::Event_Broker 事件总线{};

    //配置模块接线（终端端口接到事件总线）
    SilverEra::配置模块接线(事件总线);

    //配置模块初始化（引擎配置加载器，供后续配置投递读取）
    if (!SilverEra::配置模块初始化())
        SilverEngine::logger.warn("框架：配置模块初始化失败，配置将保留默认值");

    //确保存档与日志目录存在（失败只警告，不阻断启动）
    SilverEra::目录确保(SilverEra::存档目录());
    SilverEra::目录确保(SilverEra::日志目录());

    //默认配置路径：<exe 目录>/assets/config/游戏配置.json
    std::filesystem::path config_path = SilverEra::资产路径(
        std::filesystem::path(u8"config/游戏配置.json"));

    //预扫描 --config
    SilverEra::配置路径解析(argc, argv, config_path);

    //默认值 → JSON
    SilverEra::应用配置 config{};
    const bool 应用配置已加载 = SilverEra::配置加载(config, config_path);

    //JSON → 命令行
    if (!SilverEra::配置解析(config, argc, argv))
    {
        SilverEngine::logger.error("框架：命令行参数非法");
        return 2;
    }

    //日志自检不写运行日志
    if (config.日志自检)
        return SilverEra::运行日志自检运行() ? 0 : 1;

    //初始化运行日志（失败时退回控制台日志）
    const std::filesystem::path log_path = SilverEra::运行日志默认路径();
    if (!SilverEra::运行日志初始化(SilverEra::日志级别解析(config.日志级别), log_path))
        SilverEngine::logger.warn("框架：运行日志初始化失败，仅输出控制台日志");

    //统一退出入口：关闭运行日志后返回
    auto 退出 = [&](int code)
    {
        SilverEra::配置模块关闭();
        SilverEra::运行日志关闭();
        return code;
    };

    //启动信息
    SilverEra::日志信息("启动：exe 目录 {}", SilverEra::路径文本(SilverEra::可执行文件目录()));
    SilverEra::日志信息("启动：游戏配置 {}（{}）", 应用配置已加载 ? "已加载" : "默认值",
        SilverEra::路径文本(config_path));
    SilverEra::日志信息("启动：日志级别 {}", config.日志级别);

    //路径自检不进入渲染
    if (config.路径自检)
    {
        const bool ok = SilverEra::资产路径自检运行();
        SilverEra::日志信息("路径自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //配置自检不进入渲染
    if (config.配置自检)
    {
        const bool ok = SilverEra::配置自检运行(config_path);
        SilverEra::日志信息("配置自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //地形网格自检不进入渲染
    if (config.地形网格自检)
    {
        const bool ok = SilverEra::地形网格自检运行();
        SilverEra::日志信息("地形网格自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //地形流式加载自检不进入渲染
    if (config.流式自检)
    {
        const bool ok = SilverEra::地形流式自检运行();
        SilverEra::日志信息("地形流式自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //实体与组件自检不进入渲染
    if (config.实体自检)
    {
        const bool ok = SilverEra::实体自检运行();
        SilverEra::日志信息("实体自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //玩家实体自检不进入渲染
    if (config.玩家自检)
    {
        const bool ok = SilverEra::玩家自检运行();
        SilverEra::日志信息("玩家自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //玩家碰撞自检不进入渲染
    if (config.碰撞自检)
    {
        const bool ok = SilverEra::玩家碰撞自检运行();
        SilverEra::日志信息("玩家碰撞自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //相机自检不进入渲染
    if (config.相机自检)
    {
        const bool ok = SilverEra::相机自检运行();
        SilverEra::日志信息("相机自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //资源点自检不进入渲染
    if (config.掉落自检)
    {
        const bool ok = SilverEra::资源点自检运行();
        SilverEra::日志信息("资源点自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //地形射线自检不进入渲染
    if (config.地形射线自检)
    {
        const bool ok = SilverEra::地形射线自检运行();
        SilverEra::日志信息("地形射线自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //资源交互自检不进入渲染
    if (config.资源交互自检)
    {
        const bool ok = SilverEra::资源交互自检运行();
        SilverEra::日志信息("资源交互自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //输入映射配置自检不进入渲染
    if (config.绑定自检)
    {
        const bool ok = SilverEra::映射配置自检运行();
        SilverEra::日志信息("映射配置自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //设置自检不进入渲染
    if (config.设置自检)
    {
        const bool ok = SilverEra::设置自检运行();
        SilverEra::日志信息("设置自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //存档数据自检不进入渲染
    if (config.存档自检)
    {
        const bool ok = SilverEra::存档自检运行();
        SilverEra::日志信息("存档自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //存档文件自检不进入渲染
    if (config.存档文件自检)
    {
        const bool ok = SilverEra::存档文件自检运行();
        SilverEra::日志信息("存档文件自检：{}", ok ? "通过" : "失败");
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
            SilverEra::日志信息("回归：{} {}", name, pass ? "通过" : "失败");
        };
        report("配置", SilverEra::配置自检运行(config_path));
        report("玩法参数", SilverEra::玩法参数自检运行());
        report("配置监视", SilverEra::配置监视自检运行());
        report("外观", SilverEra::外观配置自检运行());
        report("资产路径", SilverEra::资产路径自检运行());
        report("地形网格", SilverEra::地形网格自检运行());
        report("地形流式", SilverEra::地形流式自检运行());
        report("世界时间", SilverEra::世界时间自检运行());
        report("光照", SilverEra::光照自检运行());
        report("世界性能", SilverEra::世界性能自检运行());
        report("物品栏", SilverEra::物品栏自检运行());
        report("资源点", SilverEra::资源点自检运行());
        report("地形射线", SilverEra::地形射线自检运行());
        report("资源交互", SilverEra::资源交互自检运行());
        report("掉落物", SilverEra::掉落物自检运行());
        report("合成配方", SilverEra::合成自检运行());
        report("初始物资", SilverEra::初始物资自检运行());
        report("玩法闭环", SilverEra::玩法闭环自检运行());
        report("实体", SilverEra::实体自检运行());
        report("对象", SilverEra::对象自检运行());
        report("效应", SilverEra::效应自检运行());
        report("采集规则", SilverEra::采集规则自检运行());
        report("碰撞交互", SilverEra::碰撞交互自检运行());
        report("玩家", SilverEra::玩家自检运行());
        report("玩家碰撞", SilverEra::玩家碰撞自检运行());
        report("相机", SilverEra::相机自检运行());
        report("映射配置", SilverEra::映射配置自检运行());
        report("设置", SilverEra::设置自检运行());
        report("存档数据", SilverEra::存档自检运行());
        report("存档文件", SilverEra::存档文件自检运行());
        SilverEra::日志信息("全量自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //世界时间自检不进入渲染
    if (config.时间自检)
    {
        const bool ok = SilverEra::世界时间自检运行();
        SilverEra::日志信息("世界时间自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //世界性能自检不进入渲染
    if (config.性能自检)
    {
        const bool ok = SilverEra::世界性能自检运行();
        SilverEra::日志信息("世界性能自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //物品栏自检不进入渲染
    if (config.物品栏自检)
    {
        const bool ok = SilverEra::物品栏自检运行();
        SilverEra::日志信息("物品栏自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //掉落物自检不进入渲染
    if (config.掉落物自检)
    {
        const bool ok = SilverEra::掉落物自检运行();
        SilverEra::日志信息("掉落物自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //合成配方自检不进入渲染
    if (config.合成自检)
    {
        const bool ok = SilverEra::合成自检运行();
        SilverEra::日志信息("合成配方自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //玩法闭环自检不进入渲染
    if (config.闭环自检)
    {
        const bool ok = SilverEra::玩法闭环自检运行();
        SilverEra::日志信息("玩法闭环自检：{}", ok ? "通过" : "失败");
        return 退出(ok ? 0 : 1);
    }

    //构造游戏应用
    SilverEra::游戏应用 app;
    //初始化
    if (!app.init(config, 事件总线))
    {
        app.shutdown();
        SilverEra::日志错误("启动：应用初始化失败");
        return 退出(1);
    }

    //运行主循环
    const int exit_code = app.run();

    //关闭
    SilverEra::日志信息("退出：应用返回 {}", exit_code);
    app.shutdown();
    return 退出(exit_code);
}
