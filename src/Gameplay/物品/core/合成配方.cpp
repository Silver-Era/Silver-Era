#include "Gameplay/物品/合成配方.h"

#include <string>

#include "Foundation/资产路径/资产路径.h"
#include "Foundation/运行日志/运行日志.h"
#include "Foundation/配置加载/配置加载.h"
#include "Gameplay/物品/物品类型.h"

namespace SilverEra
{
    namespace
    {
        /*
        单项材料配方构造
        用于默认配方表。
        */
        合成配方 单项配方(物品类型 材料, std::uint32_t 材料数量,
            物品类型 产物, std::uint32_t 产物数量)
        {
            合成配方 recipe{};
            recipe.材料[0].物品 = 材料;
            recipe.材料[0].数量 = 材料数量;
            recipe.材料数 = 1;
            recipe.产物 = 产物;
            recipe.产物数量 = 产物数量;
            return recipe;
        }

        //物品名称解析（缺失、非字符串或未知返回无）
        物品类型 物品解析(const nlohmann::json& object, const char* field)
        {
            //字段缺失或不是字符串
            if (!object.contains(field) || !object[field].is_string())
                return 物品类型::无;
            return 物品类型解析(object[field].get<std::string>());
        }

        //正数数量读取（缺失、非整数或非正返回假）
        bool 数量读取(const nlohmann::json& object, const char* field, std::uint32_t& out)
        {
            //字段缺失或不是整数
            if (!object.contains(field) || !object[field].is_number_integer())
                return false;
            const std::int64_t raw = object[field].get<std::int64_t>();
            if (raw <= 0 || raw > 0xFFFFFFFFLL)
                return false;
            out = static_cast<std::uint32_t>(raw);
            return true;
        }
    }

    void 配方表::清空(void)
    {
        配方.clear();
    }

    void 配方表::容量设置(std::int32_t capacity)
    {
        //钳制到 1..1024
        if (capacity < 1)
            capacity = 1;
        if (capacity > 1024)
            capacity = 1024;
        容量 = capacity;
        //缩小后丢弃超出容量的配方
        if (static_cast<std::int32_t>(配方.size()) > 容量)
            配方.resize(static_cast<std::size_t>(容量));
    }

    std::int32_t 配方表::容量获取(void) const
    {
        return 容量;
    }

    bool 配方表::注册(const 合成配方& recipe)
    {
        //非法配方或已满
        if (!配方合法(recipe) || static_cast<std::int32_t>(配方.size()) >= 容量)
            return false;
        配方.push_back(recipe);
        return true;
    }

    bool 配方表::配置加载(const nlohmann::json& config)
    {
        //总表字段缺失
        if (!config.is_object() || !config.contains("recipes") || !config["recipes"].is_array())
        {
            日志错误("合成配方：配置缺少 recipes 数组");
            return false;
        }

        //在副本上组表，失败时保持旧表
        配方表 loaded;
        loaded.容量设置(容量);
        for (const nlohmann::json& entry : config["recipes"])
        {
            //条目非对象
            if (!entry.is_object())
            {
                日志警告("合成配方：配方条目非对象，已跳过");
                continue;
            }

            //产物与数量
            合成配方 recipe{};
            recipe.产物 = 物品解析(entry, "output");
            数量读取(entry, "count", recipe.产物数量);

            //材料数组
            if (!entry.contains("materials") || !entry["materials"].is_array())
            {
                日志警告("合成配方：配方缺少 materials 数组，已跳过");
                continue;
            }

            //逐项材料（超出材料上限视为非法）
            bool materials_ok = true;
            for (const nlohmann::json& material : entry["materials"])
            {
                if (!material.is_object() || recipe.材料数 >= 配方材料上限)
                {
                    materials_ok = false;
                    break;
                }
                const 物品类型 item = 物品解析(material, "item");
                std::uint32_t count = 0;
                if (item == 物品类型::无 || !数量读取(material, "count", count))
                {
                    materials_ok = false;
                    break;
                }
                recipe.材料[recipe.材料数].物品 = item;
                recipe.材料[recipe.材料数].数量 = count;
                ++recipe.材料数;
            }

            //非法或超容量跳过
            if (!materials_ok || !loaded.注册(recipe))
            {
                日志警告("合成配方：配方字段非法或超出容量，已跳过");
                continue;
            }
        }

        //没有可用配方视为失败
        if (loaded.数量() == 0)
        {
            日志错误("合成配方：没有可用配方，保留旧表");
            return false;
        }

        //整体替换
        *this = loaded;
        return true;
    }

    std::int32_t 配方表::数量(void) const
    {
        return static_cast<std::int32_t>(配方.size());
    }

    合成配方 配方表::配方获取(std::int32_t index) const
    {
        //越界返回空配方
        if (index < 0 || index >= 数量())
            return 合成配方{};
        return 配方[static_cast<std::size_t>(index)];
    }

    bool 配方合法(const 合成配方& recipe)
    {
        //产物必须有效
        if (recipe.产物 == 物品类型::无 || recipe.产物数量 == 0)
            return false;
        //材料数必须在 1..3
        if (recipe.材料数 <= 0 || recipe.材料数 > 配方材料上限)
            return false;
        //逐项材料有效
        for (std::int32_t index = 0; index < recipe.材料数; ++index)
        {
            if (recipe.材料[index].物品 == 物品类型::无
                || recipe.材料[index].数量 == 0)
                return false;
        }
        return true;
    }

    配方表 默认配方表获取(void)
    {
        配方表 table;
        table.注册(单项配方(物品类型::木材, 4, 物品类型::纤维, 1));
        table.注册(单项配方(物品类型::纤维, 4, 物品类型::石料, 1));
        table.注册(单项配方(物品类型::石料, 4, 物品类型::砂砾, 1));
        return table;
    }

    配方表 配方表加载(const std::filesystem::path& path, std::int32_t 容量)
    {
        //默认表兜底（按目标容量截断）
        配方表 table = 默认配方表获取();
        table.容量设置(容量);
        nlohmann::json root{};
        if (!配置读取(path, root))
            return table;
        if (!table.配置加载(root))
            日志警告("合成配方：{} 加载失败，使用默认配方", 路径文本(path));
        return table;
    }

    bool 配方可合成(const 合成配方& recipe, const 物品栏& bag)
    {
        //配方必须合法
        if (!配方合法(recipe))
            return false;
        //逐项校验材料
        for (std::int32_t index = 0; index < recipe.材料数; ++index)
        {
            if (bag.数量获取(recipe.材料[index].物品) < recipe.材料[index].数量)
                return false;
        }
        return true;
    }

    bool 配方合成(const 合成配方& recipe, 物品栏& bag)
    {
        //先校验，失败不动背包
        if (!配方可合成(recipe, bag))
            return false;

        //在副本上执行，保证事务性
        物品栏 copy = bag;
        for (std::int32_t index = 0; index < recipe.材料数; ++index)
        {
            if (copy.移除(recipe.材料[index].物品, recipe.材料[index].数量)
                != recipe.材料[index].数量)
                return false;
        }
        //产物必须完整入包
        if (copy.添加(recipe.产物, recipe.产物数量) != recipe.产物数量)
            return false;

        //提交
        bag = copy;
        return true;
    }
}
