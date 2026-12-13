#include "Gameplay/资源/采集规则.h"

#include <string>

#include "Foundation/运行日志/运行日志.h"
#include "Foundation/配置加载/配置加载.h"
#include "Gameplay/物品/物品类型.h"

namespace SilverEra
{
    namespace
    {
        //自检项检查
        bool 检查(bool condition, const char* name)
        {
            //失败项单独留痕
            if (!condition)
                日志错误("采集规则自检：{} 失败", name);
            return condition;
        }
    }

    std::uint32_t 工具类型编号(工具类型 tool)
    {
        switch (tool)
        {
        case 工具类型::徒手:
            return 1;
        case 工具类型::镐:
            return 2;
        case 工具类型::斧:
            return 3;
        }
        return 0;
    }

    std::uint32_t 资源类型编号(资源类型 type)
    {
        switch (type)
        {
        case 资源类型::树木:
            return 11;
        case 资源类型::石矿:
            return 12;
        case 资源类型::草簇:
            return 13;
        }
        return 0;
    }

    void 采集规则::默认构建(void)
    {
        //逐工具 × 资源组合装配碰撞对
        nlohmann::json pairs = nlohmann::json::array();
        std::uint32_t effect_id = 1;
        for (const 工具类型 tool : { 工具类型::徒手, 工具类型::镐, 工具类型::斧 })
        {
            for (const 资源类型 type : { 资源类型::树木, 资源类型::石矿, 资源类型::草簇 })
            {
                //该工具不可采集该资源则不登记
                if (!(采集耗时(type, tool) > 0.0f))
                    continue;

                //默认掉落转效应（属性键为物品名称，数量为产出数量）
                const 掉落表 drops = 资源掉落获取(type);
                nlohmann::json effects = nlohmann::json::array();
                for (std::int32_t index = 0; index < drops.数量; ++index)
                {
                    const 掉落项& item = drops.项[index];
                    if (item.物品 == 物品类型::无 || item.数量 == 0)
                        continue;
                    nlohmann::json effect = nlohmann::json::object();
                    effect["effect_id"] = effect_id++;
                    effect["attribute"] = 物品类型名称(item.物品);
                    effect["op"] = "add";
                    effect["amount"] = static_cast<double>(item.数量);
                    //采集耗时随碰撞对写入效应时长
                    effect["duration"] = static_cast<double>(采集耗时(type, tool));
                    effects.push_back(effect);
                }

                //无有效产出则跳过
                if (effects.empty())
                    continue;

                nlohmann::json pair = nlohmann::json::object();
                pair["source_type"] = 工具类型编号(tool);
                pair["target_type"] = 资源类型编号(type);
                pair["effects"] = effects;
                pairs.push_back(pair);
            }
        }

        //整体替换效应表
        nlohmann::json config = nlohmann::json::object();
        config["pairs"] = pairs;
        if (!表.config_load(config))
            日志错误("采集规则：默认表构建失败");
    }

    bool 采集规则::配置加载(const nlohmann::json& config)
    {
        return 表.config_load(config);
    }

    bool 采集规则::规则加载(const std::filesystem::path& path)
    {
        //读取配置文件
        nlohmann::json root{};
        if (!配置读取(path, root))
            return false;
        return 配置加载(root);
    }

    float 采集规则::耗时查询(工具类型 tool, 资源类型 type) const
    {
        //查碰撞对
        const std::vector<Effect_Desc>* effects =
            表.pair_seek(工具类型编号(tool), 资源类型编号(type));
        if (effects == nullptr)
            return 0.0f;

        //取该碰撞对效应时长的最大值
        double duration = 0.0;
        for (const Effect_Desc& desc : *effects)
        {
            if (desc.duration > duration)
                duration = desc.duration;
        }
        return static_cast<float>(duration);
    }

    bool 采集规则::产出查询(工具类型 tool, 资源类型 type, 掉落表& out) const
    {
        //清空结果
        out = 掉落表{};

        //查碰撞对
        const std::vector<Effect_Desc>* effects =
            表.pair_seek(工具类型编号(tool), 资源类型编号(type));
        if (effects == nullptr)
            return false;

        //效应属性键还原为物品
        for (const Effect_Desc& desc : *effects)
        {
            if (out.数量 >= 掉落表上限)
                break;
            if (desc.op != Effect_Op::add || !(desc.amount > 0.0))
                continue;
            const 物品类型 item = 物品类型解析(desc.attribute);
            if (item == 物品类型::无)
                continue;
            out.项[out.数量].物品 = item;
            out.项[out.数量].数量 = static_cast<std::uint32_t>(desc.amount);
            ++out.数量;
        }
        return out.数量 > 0;
    }

    const Effect_Table& 采集规则::表获取(void) const
    {
        return 表;
    }

    bool 采集规则自检运行(void)
    {
        bool ok = true;

        //编号映射互不相同
        ok = 检查(工具类型编号(工具类型::徒手) != 工具类型编号(工具类型::镐), "工具编号唯一") && ok;
        ok = 检查(资源类型编号(资源类型::树木) != 资源类型编号(资源类型::石矿),
            "资源编号唯一") && ok;

        //默认表：镐 × 石矿 → 石料 3 + 砂砾 1
        采集规则 rules{};
        rules.默认构建();
        掉落表 stone{};
        ok = 检查(rules.产出查询(工具类型::镐, 资源类型::石矿, stone), "镐可采石矿") && ok;
        ok = 检查(stone.数量 == 2 && stone.项[0].物品 == 物品类型::石料
            && stone.项[0].数量 == 3, "石矿产出石料三") && ok;

        //默认表：斧 × 树木 → 木材 3
        掉落表 wood{};
        ok = 检查(rules.产出查询(工具类型::斧, 资源类型::树木, wood)
            && wood.项[0].物品 == 物品类型::木材, "斧可采树木") && ok;
        //默认耗时与内置采集耗时一致
        ok = 检查(rules.耗时查询(工具类型::斧, 资源类型::树木)
            == 采集耗时(资源类型::树木, 工具类型::斧), "斧采树木耗时一致") && ok;
        ok = 检查(rules.耗时查询(工具类型::镐, 资源类型::树木) == 0.0f,
            "镐采树木无耗时") && ok;

        //不可采组合拒绝
        掉落表 none{};
        ok = 检查(!rules.产出查询(工具类型::镐, 资源类型::树木, none) && none.数量 == 0,
            "镐不可采树木") && ok;

        //配置替换：徒手 × 树木 → 纤维 1，耗时 1.25 秒
        const nlohmann::json config = nlohmann::json::parse(R"({
            "pairs": [
                { "source_type": 1, "target_type": 11,
                  "effects": [ { "effect_id": 1, "attribute": "纤维", "op": "add",
                                 "amount": 1, "duration": 1.25 } ] }
            ]
        })");
        ok = 检查(rules.配置加载(config), "配置替换加载") && ok;
        ok = 检查(rules.耗时查询(工具类型::徒手, 资源类型::树木) == 1.25f,
            "配置耗时生效") && ok;
        掉落表 fiber{};
        ok = 检查(rules.产出查询(工具类型::徒手, 资源类型::树木, fiber)
            && fiber.项[0].物品 == 物品类型::纤维 && fiber.项[0].数量 == 1,
            "配置替换生效") && ok;
        ok = 检查(!rules.产出查询(工具类型::镐, 资源类型::石矿, stone), "旧表被整体替换") && ok;

        日志信息("采集规则自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
