#include "Foundation/游戏设置/游戏设置.h"

#include <filesystem>
#include <fstream>

#include "Foundation/资产路径/资产路径.h"
#include "Foundation/运行日志/运行日志.h"

namespace SilverEra
{
    namespace
    {
        /*
        自检项检查
        条件不成立时记录失败项名称并返回假。
        */
        bool 检查(bool condition, const char* name)
        {
            // 失败项单独留痕
            if (!condition)
                日志错误("设置自检：{} 失败", name);
            return condition;
        }
    }

    bool 设置自检运行(void)
    {
        bool ok = true;

        // 默认值来自应用配置
        应用配置 config{};
        config.窗口宽度 = 1280;
        config.窗口高度 = 720;
        config.多重采样 = 2;
        config.垂直同步 = false;
        游戏设置 settings = 设置默认获取(config);
        ok = 检查(settings.分辨率宽度 == 1280 && settings.分辨率高度 == 720, "默认分辨率来自配置") && ok;
        ok = 检查(settings.多重采样 == 2 && !settings.垂直同步, "默认画质来自配置") && ok;
        //画质档默认高（2），越界归一回落高
        ok = 检查(settings.画质档 == 2, "默认画质档为高") && ok;
        settings.画质档 = 9;
        设置归一(settings);
        ok = 检查(settings.画质档 == 2, "非法画质档回落高") && ok;
        settings.画质档 = 1;
        设置归一(settings);
        ok = 检查(settings.画质档 == 1, "合法画质档保留") && ok;

        // 归一化
        settings.多重采样 = 3;
        settings.视距 = 0;
        设置归一(settings);
        ok = 检查(settings.多重采样 == 4, "非法多重采样回落") && ok;
        ok = 检查(settings.视距 == 1, "视距下限钳制") && ok;
        settings.视距 = 99;
        设置归一(settings);
        ok = 检查(settings.视距 == 8, "视距上限钳制") && ok;
        settings.分辨率宽度 = 800;
        settings.分辨率高度 = 600;
        设置归一(settings);
        ok = 检查(settings.分辨率宽度 == 1600 && settings.分辨率高度 == 900, "非法分辨率回落") && ok;

        // 亮度 / 帧率上限 / 灵敏度归一
        settings.亮度 = 5.0f;
        settings.帧率上限 = 45;
        settings.视角灵敏度 = 0.5f;
        设置归一(settings);
        ok = 检查(settings.亮度 == 1.0f, "非法亮度回落") && ok;
        ok = 检查(settings.帧率上限 == 60, "非法帧率上限回落") && ok;
        ok = 检查(settings.视角灵敏度 == 0.0025f, "非法灵敏度回落") && ok;
        settings.亮度 = 1.3f;
        settings.帧率上限 = 0;
        settings.视角灵敏度 = 0.006f;
        设置归一(settings);
        ok = 检查(settings.亮度 == 1.3f && settings.帧率上限 == 0, "合法亮度与不限帧率保留") && ok;
        ok = 检查(settings.视角灵敏度 == 0.006f, "合法灵敏度保留") && ok;

        // 保存 / 加载往返
        目录确保(存档目录());
        const std::filesystem::path test_path = 存档目录() / std::filesystem::path(u8"设置_测试.json");
        游戏设置 saved{};
        saved.多重采样 = 8;
        saved.垂直同步 = false;
        saved.视距 = 5;
        saved.分辨率宽度 = 1920;
        saved.分辨率高度 = 1080;
        saved.亮度 = 1.3f;
        saved.帧率上限 = 144;
        saved.视角灵敏度 = 0.006f;
        saved.画质档 = 1;
        ok = 检查(设置保存(test_path, saved), "设置保存成功") && ok;

        游戏设置 loaded{};
        loaded.多重采样 = 1;
        loaded.垂直同步 = true;
        loaded.视距 = 1;
        loaded.分辨率宽度 = 1280;
        loaded.分辨率高度 = 720;
        ok = 检查(设置加载(test_path, loaded), "设置加载成功") && ok;
        ok = 检查(loaded.多重采样 == 8 && !loaded.垂直同步, "往返画质一致") && ok;
        ok = 检查(loaded.视距 == 5, "往返视距一致") && ok;
        ok = 检查(loaded.分辨率宽度 == 1920 && loaded.分辨率高度 == 1080, "往返分辨率一致") && ok;
        ok = 检查(loaded.亮度 == 1.3f, "往返亮度一致") && ok;
        ok = 检查(loaded.帧率上限 == 144, "往返帧率上限一致") && ok;
        ok = 检查(loaded.视角灵敏度 == 0.006f, "往返灵敏度一致") && ok;
        ok = 检查(loaded.画质档 == 1, "往返画质档一致") && ok;

        // 缺失文件
        游戏设置 missing{};
        missing.多重采样 = 2;
        ok = 检查(!设置加载(存档目录() / std::filesystem::path(u8"不存在设置.json"), missing),
            "缺失文件加载失败") && ok;
        ok = 检查(missing.多重采样 == 2, "缺失文件保留原值") && ok;

        // 非法文件
        const std::filesystem::path invalid_path = 存档目录() / std::filesystem::path(u8"设置_非法.json");
        {
            std::ofstream file(invalid_path, std::ios::binary | std::ios::trunc);
            file << "{ 非法";
        }
        游戏设置 invalid{};
        invalid.多重采样 = 2;
        ok = 检查(!设置加载(invalid_path, invalid), "非法文件加载失败") && ok;
        ok = 检查(invalid.多重采样 == 2, "非法文件保留原值") && ok;

        // 清理测试夹具
        std::filesystem::remove(test_path);
        std::filesystem::remove(invalid_path);

        日志信息("设置自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
