#include "System/输入/输入映射配置.h"

#include <filesystem>

#include "Foundation/资产路径/资产路径.h"
#include "Foundation/运行日志/运行日志.h"

namespace Sliver_Era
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
                日志错误("映射配置自检：{} 失败", name);
            return condition;
        }
    }

    bool 映射配置自检运行(void)
    {
        bool ok = true;

        // 默认值
        输入映射配置 config;
        config.默认填充();
        ok = 检查(config.映射.size() == 6, "默认键位为六条") && ok;
        ok = 检查(config.轴表.size() == 2, "默认轴为两条") && ok;

        // 缺失文件：返回假且保留原值
        输入映射配置 missing;
        missing.默认填充();
        const std::size_t missing_count = missing.映射.size();
        ok = 检查(!映射配置加载(资产路径(std::filesystem::path(u8"config/不存在的输入映射.json")), missing),
            "缺失文件加载失败") && ok;
        ok = 检查(missing.映射.size() == missing_count, "缺失文件保留原值") && ok;

        // 合法夹具：覆盖默认值
        输入映射配置 loaded;
        loaded.默认填充();
        ok = 检查(映射配置加载(资产路径(std::filesystem::path(u8"config/输入映射_测试.json")), loaded),
            "合法夹具加载成功") && ok;
        ok = 检查(loaded.映射.size() == 1 && loaded.映射[0].键 == "X", "合法夹具覆盖键位") && ok;
        ok = 检查(loaded.轴表.size() == 1 && loaded.轴表[0].轴 == "测试轴", "合法夹具覆盖轴") && ok;

        // JSON 转换与配置数量一致
        const nlohmann::json json = 映射配置转JSON(loaded);
        ok = 检查(json.contains("mapping") && json["mapping"].size() == loaded.映射.size(),
            "JSON 键位数量一致") && ok;
        ok = 检查(json.contains("axes") && json["axes"].size() == loaded.轴表.size(),
            "JSON 轴数量一致") && ok;

        // 非法夹具：返回假且保留旧值
        const std::size_t before = loaded.映射.size();
        ok = 检查(!映射配置加载(资产路径(std::filesystem::path(u8"config/输入映射_非法.json")), loaded),
            "非法夹具加载失败") && ok;
        ok = 检查(loaded.映射.size() == before, "非法夹具保留旧值") && ok;

        日志信息("映射配置自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
