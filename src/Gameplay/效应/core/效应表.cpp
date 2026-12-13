#include "Gameplay/效应/效应表.h"

#include <string>
#include <utility>

#include "Foundation/运行日志/运行日志.h"

namespace Sliver_Era
{
    namespace
    {
        //无符号整数读取（兼容有符号整数）
        bool uint_read(const nlohmann::json& container, const std::string& field,
            std::uint32_t& receiver)
        {
            //字段缺失
            if (!container.contains(field))
                return false;
            const nlohmann::json& value = container[field];
            //无符号整数
            if (value.is_number_unsigned())
            {
                const std::uint64_t raw = value.get<std::uint64_t>();
                if (raw > 0xFFFFFFFFULL)
                    return false;
                receiver = static_cast<std::uint32_t>(raw);
                return true;
            }
            //有符号整数
            if (value.is_number_integer())
            {
                const std::int64_t raw = value.get<std::int64_t>();
                if (raw < 0 || raw > 0xFFFFFFFFLL)
                    return false;
                receiver = static_cast<std::uint32_t>(raw);
                return true;
            }
            return false;
        }

        //数值读取
        bool number_read(const nlohmann::json& container, const std::string& field,
            double& receiver)
        {
            //字段缺失或非数值
            if (!container.contains(field) || !container[field].is_number())
                return false;
            receiver = container[field].get<double>();
            return true;
        }

        //字符串读取
        bool string_read(const nlohmann::json& container, const std::string& field,
            std::string& receiver)
        {
            //字段缺失、非字符串或为空
            if (!container.contains(field) || !container[field].is_string())
                return false;
            const std::string& text = container[field].get_ref<const std::string&>();
            if (text.empty())
                return false;
            receiver = text;
            return true;
        }

        //单条效应定义解析
        bool effect_desc_parse(const nlohmann::json& item, Effect_Desc& receiver)
        {
            //条目非对象
            if (!item.is_object())
                return false;
            //必填：效应编号、属性键、操作、数值
            if (!uint_read(item, "effect_id", receiver.effect_id))
                return false;
            if (!string_read(item, "attribute", receiver.attribute))
                return false;
            std::string op_text{};
            if (!string_read(item, "op", op_text) || !effect_op_parse(op_text, receiver.op))
                return false;
            if (!number_read(item, "amount", receiver.amount))
                return false;
            //可选：持续时长、结算周期、来源销毁
            number_read(item, "duration", receiver.duration);
            number_read(item, "tick", receiver.tick);
            if (item.contains("destroy_source") && item["destroy_source"].is_boolean())
                receiver.destroy_source = item["destroy_source"].get<bool>();
            return true;
        }
    }

    std::uint64_t Effect_Table::pair_key(const std::uint32_t& source_type,
        const std::uint32_t& target_type)
    {
        return (static_cast<std::uint64_t>(source_type) << 32)
            | static_cast<std::uint64_t>(target_type);
    }

    bool Effect_Table::config_load(const nlohmann::json& config)
    {
        //总表字段缺失
        if (!config.contains("pairs") || !config["pairs"].is_array())
        {
            日志错误("效应表：配置缺少 pairs 数组");
            return false;
        }

        //清空旧表后整体重建
        pairs.clear();
        for (const nlohmann::json& entry : config["pairs"])
        {
            //条目非对象
            if (!entry.is_object())
            {
                日志警告("效应表：碰撞对条目非对象，已跳过");
                continue;
            }

            //源与目标类型编号
            std::uint32_t source_type = 0;
            std::uint32_t target_type = 0;
            if (!uint_read(entry, "source_type", source_type)
                || !uint_read(entry, "target_type", target_type))
            {
                日志警告("效应表：碰撞对缺少类型编号，已跳过");
                continue;
            }

            //效应定义集合
            if (!entry.contains("effects") || !entry["effects"].is_array())
            {
                日志警告("效应表：碰撞对缺少 effects 数组，已跳过");
                continue;
            }

            //逐条解析效应定义
            std::vector<Effect_Desc> effects{};
            for (const nlohmann::json& item : entry["effects"])
            {
                Effect_Desc desc{};
                if (!effect_desc_parse(item, desc))
                {
                    日志警告("效应表：效应定义字段不全或非法，已跳过");
                    continue;
                }
                effects.push_back(std::move(desc));
            }

            //无有效定义
            if (effects.empty())
            {
                日志警告("效应表：碰撞对无有效效应定义，已跳过");
                continue;
            }

            //登记（同一碰撞对多次出现时追加）
            auto& slot = pairs[pair_key(source_type, target_type)];
            slot.insert(slot.end(), effects.begin(), effects.end());
        }
        return true;
    }

    const std::vector<Effect_Desc>* Effect_Table::pair_seek(const std::uint32_t& source_type,
        const std::uint32_t& target_type) const
    {
        //查找碰撞对
        auto it = pairs.find(pair_key(source_type, target_type));
        if (it == pairs.end())
            return nullptr;
        return &it->second;
    }

    std::size_t Effect_Table::pair_size(void) const
    {
        return pairs.size();
    }

    void Effect_Table::clear(void)
    {
        pairs.clear();
    }
}
