#include "存档/存档数据.h"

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
                日志错误("存档自检：{} 失败", name);
            return condition;
        }
    }

    bool 存档自检运行(void)
    {
        bool ok = true;

        // 默认存档
        存档数据 save = 存档默认创建(12345);
        ok = 检查(save.版本 == 存档版本, "默认版本") && ok;
        ok = 检查(save.种子 == 12345, "默认种子") && ok;
        ok = 检查(save.玩家.position[1] == 1.0f, "玩家默认在地面") && ok;
        ok = 检查(save.修改记录.empty(), "默认无修改记录") && ok;

        // 往返
        save.玩家.position[0] = 3.5f;
        save.玩家.position[1] = 2.0f;
        save.玩家.position[2] = -1.5f;
        save.玩家.yaw = 1.25f;
        save.玩家.pitch = -0.5f;
        区块修改记录 edit{};
        edit.x = 4;
        edit.y = 1;
        edit.z = -2;
        edit.方块 = 方块类型::石;
        save.修改记录.push_back(edit);
        save.物品栏[0].物品 = 物品类型::石;
        save.物品栏[0].数量 = 32;
        save.物品栏[8].物品 = 物品类型::沙;
        save.物品栏[8].数量 = 1;

        const nlohmann::json json = 存档转JSON(save);
        存档数据 loaded{};
        ok = 检查(存档自JSON(json, loaded), "往返解析成功") && ok;
        ok = 检查(loaded.种子 == 12345, "往返种子一致") && ok;
        ok = 检查(loaded.玩家.position[0] == 3.5f, "往返玩家位置一致") && ok;
        ok = 检查(loaded.玩家.yaw == 1.25f && loaded.玩家.pitch == -0.5f, "往返朝向一致") && ok;
        ok = 检查(loaded.修改记录.size() == 1, "往返修改记录数量") && ok;
        ok = 检查(!loaded.修改记录.empty() && loaded.修改记录[0].x == 4
            && loaded.修改记录[0].方块 == 方块类型::石, "往返修改记录内容") && ok;
        ok = 检查(loaded.物品栏[0].物品 == 物品类型::石
            && loaded.物品栏[0].数量 == 32, "往返物品栏首格") && ok;
        ok = 检查(loaded.物品栏[8].物品 == 物品类型::沙
            && loaded.物品栏[8].数量 == 1, "往返物品栏末格") && ok;

        // 旧档缺失 inventory 按空包加载
        nlohmann::json legacy = json;
        legacy.erase("inventory");
        存档数据 legacy_loaded{};
        ok = 检查(存档自JSON(legacy, legacy_loaded), "旧档可加载") && ok;
        ok = 检查(legacy_loaded.物品栏[0].数量 == 0, "旧档空包") && ok;

        // 非法物品编号拒绝
        存档数据 invalid_loaded{};
        nlohmann::json bad_item = json;
        bad_item["inventory"][0]["item"] = 99;
        ok = 检查(!存档自JSON(bad_item, invalid_loaded), "非法物品编号拒绝") && ok;

        // 堆叠超限拒绝
        nlohmann::json bad_count = json;
        bad_count["inventory"][0]["count"] = 物品堆叠上限 + 1;
        ok = 检查(!存档自JSON(bad_count, invalid_loaded), "物品堆叠超限拒绝") && ok;

        // 未知版本拒绝
        nlohmann::json bad_version = json;
        bad_version["version"] = 99;
        存档数据 rejected{};
        ok = 检查(!存档自JSON(bad_version, rejected), "未知版本拒绝") && ok;

        // 非法方块编号拒绝
        nlohmann::json bad_block = json;
        bad_block["edits"][0]["block"] = 99;
        ok = 检查(!存档自JSON(bad_block, rejected), "非法方块编号拒绝") && ok;

        // 缺失字段拒绝
        nlohmann::json missing = json;
        missing.erase("seed");
        ok = 检查(!存档自JSON(missing, rejected), "缺失种子拒绝") && ok;

        // 修改记录超限拒绝
        nlohmann::json too_many = json;
        too_many["edits"] = nlohmann::json::array();
        for (std::size_t index = 0; index <= 存档修改记录上限; ++index)
        {
            nlohmann::json item = nlohmann::json::object();
            item["x"] = 0;
            item["y"] = 0;
            item["z"] = 0;
            item["block"] = 1;
            too_many["edits"].push_back(item);
        }
        ok = 检查(!存档自JSON(too_many, rejected), "修改记录超限拒绝") && ok;

        // 空修改记录往返
        存档数据 empty_save = 存档默认创建(7);
        const nlohmann::json empty_json = 存档转JSON(empty_save);
        存档数据 empty_loaded{};
        ok = 检查(存档自JSON(empty_json, empty_loaded), "空修改记录往返") && ok;
        ok = 检查(empty_loaded.修改记录.empty(), "空修改记录数量为零") && ok;

        日志信息("存档自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
