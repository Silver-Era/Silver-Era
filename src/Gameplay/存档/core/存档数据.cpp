#include "Gameplay/存档/存档数据.h"

#include <utility>

namespace Sliver_Era
{
    存档数据 存档默认创建(std::uint64_t seed)
    {
        存档数据 save{};
        save.版本 = 存档版本;
        save.种子 = seed;
        save.玩家.position[0] = 0.0f;
        save.玩家.position[1] = 1.0f;
        save.玩家.position[2] = 0.0f;
        save.玩家.yaw = 0.0f;
        save.玩家.pitch = 0.0f;
        return save;
    }

    nlohmann::json 存档转JSON(const 存档数据& save)
    {
        using Json = nlohmann::json;

        // 玩家
        Json player = Json::object();
        player["position"] = Json::array({ save.玩家.position[0],
            save.玩家.position[1], save.玩家.position[2] });
        player["yaw"] = save.玩家.yaw;
        player["pitch"] = save.玩家.pitch;

        // 物品栏
        Json inventory = Json::array();
        for (const auto& slot : save.物品栏)
        {
            Json item = Json::object();
            item["item"] = static_cast<std::uint32_t>(slot.物品);
            item["count"] = slot.数量;
            inventory.push_back(item);
        }

        // 根节点
        Json root = Json::object();
        root["version"] = save.版本;
        root["seed"] = save.种子;
        root["player"] = player;
        root["inventory"] = inventory;
        return root;
    }

    bool 存档自JSON(const nlohmann::json& root, 存档数据& out)
    {
        // 根节点必须是对象
        if (!root.is_object())
            return false;
        // 版本必须匹配
        if (!root.contains("version") || !root["version"].is_number_unsigned())
            return false;
        if (root["version"].get<std::uint32_t>() != 存档版本)
            return false;
        // 种子
        if (!root.contains("seed") || !root["seed"].is_number_unsigned())
            return false;

        // 玩家
        if (!root.contains("player") || !root["player"].is_object())
            return false;
        const nlohmann::json& player = root["player"];
        if (!player.contains("position") || !player["position"].is_array()
            || player["position"].size() != 3)
            return false;
        for (const auto& value : player["position"])
        {
            if (!value.is_number())
                return false;
        }
        if (!player.contains("yaw") || !player["yaw"].is_number()
            || !player.contains("pitch") || !player["pitch"].is_number())
            return false;

        // 临时存档，全部通过后提交
        存档数据 loaded{};
        loaded.版本 = 存档版本;
        loaded.种子 = root["seed"].get<std::uint64_t>();
        for (int axis = 0; axis < 3; ++axis)
            loaded.玩家.position[axis] = player["position"][axis].get<float>();
        loaded.玩家.yaw = player["yaw"].get<float>();
        loaded.玩家.pitch = player["pitch"].get<float>();

        // 物品栏（旧档可缺失，按空包处理）
        if (root.contains("inventory"))
        {
            const nlohmann::json& inventory = root["inventory"];
            if (!inventory.is_array() || inventory.size() > 存档物品格数)
                return false;
            std::size_t index = 0;
            for (const auto& item : inventory)
            {
                if (!item.is_object() || !item.contains("item") || !item.contains("count"))
                    return false;
                if (!item["item"].is_number_unsigned() || !item["count"].is_number_unsigned())
                    return false;
                const std::uint32_t id = item["item"].get<std::uint32_t>();
                const std::uint32_t count = item["count"].get<std::uint32_t>();
                // 物品编号与堆叠数量必须合法
                if (id >= 物品类型数量 || count > 物品堆叠上限)
                    return false;
                loaded.物品栏[index].物品 = static_cast<物品类型>(id);
                loaded.物品栏[index].数量 = count;
                ++index;
            }
        }

        out = std::move(loaded);
        return true;
    }
}
