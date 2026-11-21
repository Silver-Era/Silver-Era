#include "存档/存档文件.h"

#include <exception>
#include <fstream>
#include <system_error>

#include "框架/资产路径.h"
#include "框架/运行日志.h"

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
                日志错误("存档文件自检：{} 失败", name);
            return condition;
        }
    }

    std::filesystem::path 存档文件路径(void)
    {
        return 存档目录() / std::filesystem::path(u8"世界存档.json");
    }

    bool 存档写入(const std::filesystem::path& path, const 存档数据& save)
    {
        // 确保父目录存在
        目录确保(path.parent_path());

        // 临时文件路径
        std::filesystem::path temp_path = path;
        temp_path += std::filesystem::path(u8".tmp");

        // 写入临时文件
        {
            std::ofstream file(temp_path, std::ios::binary | std::ios::trunc);
            if (!file)
            {
                日志错误("存档：无法写入临时文件 {}", 路径文本(temp_path));
                return false;
            }
            file << 存档转JSON(save).dump(2);
            if (!file)
            {
                日志错误("存档：临时文件写入失败 {}", 路径文本(temp_path));
                return false;
            }
        }

        // 替换旧文件（先删除再重命名，失败时清理临时文件）
        std::error_code ec;
        std::filesystem::remove(path, ec);
        ec.clear();
        std::filesystem::rename(temp_path, path, ec);
        if (ec)
        {
            日志错误("存档：替换失败 {}（{}）", 路径文本(path), ec.message());
            std::filesystem::remove(temp_path, ec);
            return false;
        }

        日志信息("存档：已保存 {}", 路径文本(path));
        return true;
    }

    bool 存档读取(const std::filesystem::path& path, 存档数据& out)
    {
        // 打开文件
        std::ifstream file(path, std::ios::binary);
        if (!file)
        {
            日志警告("存档：未找到 {}，将创建新世界", 路径文本(path));
            return false;
        }

        // 解析 JSON
        nlohmann::json root;
        try
        {
            file >> root;
        }
        catch (const std::exception& error)
        {
            日志警告("存档：解析失败 {}（{}），将创建新世界", 路径文本(path), error.what());
            return false;
        }

        // 迁移入口
        if (!存档迁移(root, out))
        {
            日志警告("存档：版本或结构不受支持，将创建新世界");
            return false;
        }

        日志信息("存档：已加载 {}", 路径文本(path));
        return true;
    }

    bool 存档迁移(const nlohmann::json& root, 存档数据& out)
    {
        // 根节点与版本字段
        if (!root.is_object() || !root.contains("version")
            || !root["version"].is_number_unsigned())
            return false;

        const std::uint32_t version = root["version"].get<std::uint32_t>();
        // 当前仅支持版本 1；后续版本在此追加迁移
        if (version != 存档版本)
        {
            日志警告("存档：未知版本 {}（当前 {}）", version, 存档版本);
            return false;
        }
        return 存档自JSON(root, out);
    }

    bool 存档文件自检运行(void)
    {
        bool ok = true;

        // 测试路径
        目录确保(存档目录());
        const std::filesystem::path test_path =
            存档目录() / std::filesystem::path(u8"存档_测试.json");
        const std::filesystem::path temp_path =
            存档目录() / std::filesystem::path(u8"存档_测试.json.tmp");

        // 往返
        存档数据 save = 存档默认创建(4242);
        save.玩家.position[0] = 1.5f;
        save.玩家.yaw = 0.75f;
        区块修改记录 edit{};
        edit.x = 2;
        edit.y = 1;
        edit.z = 3;
        edit.方块 = 方块类型::沙;
        save.修改记录.push_back(edit);
        ok = 检查(存档写入(test_path, save), "存档写入成功") && ok;
        ok = 检查(!std::filesystem::exists(temp_path), "临时文件已清理") && ok;

        存档数据 loaded{};
        ok = 检查(存档读取(test_path, loaded), "存档读取成功") && ok;
        ok = 检查(loaded.种子 == 4242, "往返种子一致") && ok;
        ok = 检查(loaded.玩家.position[0] == 1.5f, "往返玩家位置一致") && ok;
        ok = 检查(loaded.修改记录.size() == 1
            && loaded.修改记录[0].方块 == 方块类型::沙, "往返修改记录一致") && ok;

        // 缺失文件
        存档数据 missing{};
        ok = 检查(!存档读取(存档目录() / std::filesystem::path(u8"不存在存档.json"), missing),
            "缺失文件读取失败") && ok;

        // 非法 JSON
        const std::filesystem::path invalid_path =
            存档目录() / std::filesystem::path(u8"存档_非法.json");
        {
            std::ofstream file(invalid_path, std::ios::binary | std::ios::trunc);
            file << "{ 非法";
        }
        存档数据 invalid{};
        ok = 检查(!存档读取(invalid_path, invalid), "非法 JSON 读取失败") && ok;

        // 未知版本
        const std::filesystem::path version_path =
            存档目录() / std::filesystem::path(u8"存档_版本.json");
        {
            nlohmann::json root = 存档转JSON(存档默认创建(1));
            root["version"] = 99;
            std::ofstream file(version_path, std::ios::binary | std::ios::trunc);
            file << root.dump(2);
        }
        存档数据 unknown{};
        ok = 检查(!存档读取(version_path, unknown), "未知版本读取失败") && ok;

        // 清理
        std::filesystem::remove(test_path);
        std::filesystem::remove(invalid_path);
        std::filesystem::remove(version_path);

        日志信息("存档文件自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
