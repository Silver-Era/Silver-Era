#include "Foundation/玩法参数/玩法参数.h"

#include <string>

#include "Foundation/资产路径/资产路径.h"
#include "Foundation/运行日志/运行日志.h"
#include "Foundation/配置加载/配置加载.h"

namespace SilverEra
{
    namespace
    {
        //当前玩法参数（进程内唯一）
        玩法参数表& 参数内部获取(void)
        {
            static 玩法参数表 params{};
            return params;
        }

        //分组数值读取（缺失或非数值时保持默认）
        void 数值应用(const nlohmann::json& root, const char* group, const char* field,
            float& receiver)
        {
            //分组不存在或不是对象
            if (!root.contains(group) || !root[group].is_object())
                return;
            const nlohmann::json& section = root[group];
            //字段缺失或不是数值
            if (!section.contains(field) || !section[field].is_number())
                return;
            receiver = static_cast<float>(section[field].get<double>());
        }

        //分组整数读取（缺失、非整数或超出合理范围时保持默认）
        void 整数应用(const nlohmann::json& root, const char* group, const char* field,
            std::int32_t& receiver)
        {
            //分组不存在或不是对象
            if (!root.contains(group) || !root[group].is_object())
                return;
            const nlohmann::json& section = root[group];
            //字段缺失或不是整数
            if (!section.contains(field) || !section[field].is_number_integer())
                return;
            const std::int64_t raw = section[field].get<std::int64_t>();
            if (raw < 0 || raw > 1000000)
                return;
            receiver = static_cast<std::int32_t>(raw);
        }

        /*
        自检项检查
        条件不成立时记录失败项名称并返回假。
        */
        bool 检查(bool condition, const char* name)
        {
            //失败项单独留痕
            if (!condition)
                日志错误("玩法参数自检：{} 失败", name);
            return condition;
        }
    }

    bool 玩法参数应用(const nlohmann::json& root)
    {
        //根节点必须是对象
        if (!root.is_object())
        {
            日志错误("玩法参数：根节点不是对象");
            return false;
        }

        //以默认值为底，逐字段覆盖
        const 玩法参数表 默认{};
        玩法参数表 loaded = 默认;
        数值应用(root, "玩家", "重力", loaded.玩家重力);
        数值应用(root, "玩家", "水平阻尼", loaded.玩家水平阻尼);
        数值应用(root, "玩家", "俯仰上限", loaded.玩家俯仰上限);
        数值应用(root, "玩家", "移动速度", loaded.玩家移动速度);
        数值应用(root, "玩家", "跳跃速度", loaded.玩家跳跃速度);
        数值应用(root, "玩家", "视角灵敏度", loaded.玩家视角灵敏度);
        数值应用(root, "采集", "射线长度", loaded.采集射线长度);
        数值应用(root, "世界", "一天秒数", loaded.世界一天秒数);
        数值应用(root, "世界", "丘陵高度", loaded.地形丘陵高度);
        数值应用(root, "世界", "山脉高度", loaded.地形山脉高度);
        数值应用(root, "世界", "谷底深度", loaded.地形谷底深度);
        数值应用(root, "世界", "山脉密度", loaded.地形山脉密度);
        数值应用(root, "世界", "海平面", loaded.地形海平面);
        数值应用(root, "世界", "海底深度", loaded.地形海底深度);
        数值应用(root, "世界", "平原高度", loaded.地形平原高度);
        数值应用(root, "世界", "高原高度", loaded.地形高原高度);
        数值应用(root, "世界", "盆地深度", loaded.地形盆地深度);
        数值应用(root, "世界", "峡谷深度", loaded.地形峡谷深度);
        数值应用(root, "世界", "河流深度", loaded.地形河流深度);
        数值应用(root, "掉落物", "寿命", loaded.掉落物寿命);
        数值应用(root, "掉落物", "拾取半径", loaded.掉落物拾取半径);
        数值应用(root, "掉落物", "生成高度偏移", loaded.掉落物生成高度偏移);
        数值应用(root, "资源点", "生成概率", loaded.资源点生成概率);
        数值应用(root, "资源点", "石矿上限", loaded.石矿概率上限);
        数值应用(root, "资源点", "树木上限", loaded.树木概率上限);
        整数应用(root, "物品", "背包格数", loaded.背包格数);
        整数应用(root, "物品", "掉落物槽位", loaded.掉落物槽位);
        整数应用(root, "物品", "配方容量", loaded.配方容量);

        //逐项校验，越界回落默认值
        if (!(loaded.玩家重力 > 0.0f))
        {
            日志警告("玩法参数：玩家.重力 非法，保留默认值");
            loaded.玩家重力 = 默认.玩家重力;
        }
        if (!(loaded.玩家水平阻尼 >= 0.0f))
        {
            日志警告("玩法参数：玩家.水平阻尼 非法，保留默认值");
            loaded.玩家水平阻尼 = 默认.玩家水平阻尼;
        }
        if (!(loaded.玩家俯仰上限 > 0.0f && loaded.玩家俯仰上限 <= 1.5707964f))
        {
            日志警告("玩法参数：玩家.俯仰上限 非法，保留默认值");
            loaded.玩家俯仰上限 = 默认.玩家俯仰上限;
        }
        if (!(loaded.玩家移动速度 > 0.0f))
        {
            日志警告("玩法参数：玩家.移动速度 非法，保留默认值");
            loaded.玩家移动速度 = 默认.玩家移动速度;
        }
        if (!(loaded.玩家跳跃速度 > 0.0f))
        {
            日志警告("玩法参数：玩家.跳跃速度 非法，保留默认值");
            loaded.玩家跳跃速度 = 默认.玩家跳跃速度;
        }
        if (!(loaded.玩家视角灵敏度 > 0.0f))
        {
            日志警告("玩法参数：玩家.视角灵敏度 非法，保留默认值");
            loaded.玩家视角灵敏度 = 默认.玩家视角灵敏度;
        }
        if (!(loaded.采集射线长度 > 0.0f))
        {
            日志警告("玩法参数：采集.射线长度 非法，保留默认值");
            loaded.采集射线长度 = 默认.采集射线长度;
        }
        if (!(loaded.世界一天秒数 >= 1.0f))
        {
            日志警告("玩法参数：世界.一天秒数 非法，保留默认值");
            loaded.世界一天秒数 = 默认.世界一天秒数;
        }
        if (!(loaded.地形丘陵高度 >= 0.0f && loaded.地形丘陵高度 <= 40.0f))
        {
            日志警告("玩法参数：世界.丘陵高度 非法，保留默认值");
            loaded.地形丘陵高度 = 默认.地形丘陵高度;
        }
        if (!(loaded.地形山脉高度 >= 0.0f && loaded.地形山脉高度 <= 200.0f))
        {
            日志警告("玩法参数：世界.山脉高度 非法，保留默认值");
            loaded.地形山脉高度 = 默认.地形山脉高度;
        }
        if (!(loaded.地形谷底深度 >= 0.0f && loaded.地形谷底深度 <= 30.0f))
        {
            日志警告("玩法参数：世界.谷底深度 非法，保留默认值");
            loaded.地形谷底深度 = 默认.地形谷底深度;
        }
        if (!(loaded.地形山脉密度 >= 0.0f && loaded.地形山脉密度 <= 1.0f))
        {
            日志警告("玩法参数：世界.山脉密度 非法，保留默认值");
            loaded.地形山脉密度 = 默认.地形山脉密度;
        }
        if (!(loaded.地形海平面 >= 1.0f && loaded.地形海平面 <= 30.0f))
        {
            日志警告("玩法参数：世界.海平面 非法，保留默认值");
            loaded.地形海平面 = 默认.地形海平面;
        }
        if (!(loaded.地形海底深度 >= 0.0f && loaded.地形海底深度 <= 40.0f))
        {
            日志警告("玩法参数：世界.海底深度 非法，保留默认值");
            loaded.地形海底深度 = 默认.地形海底深度;
        }
        if (!(loaded.地形平原高度 >= 0.0f && loaded.地形平原高度 <= 40.0f))
        {
            日志警告("玩法参数：世界.平原高度 非法，保留默认值");
            loaded.地形平原高度 = 默认.地形平原高度;
        }
        if (!(loaded.地形高原高度 >= 0.0f && loaded.地形高原高度 <= 60.0f))
        {
            日志警告("玩法参数：世界.高原高度 非法，保留默认值");
            loaded.地形高原高度 = 默认.地形高原高度;
        }
        if (!(loaded.地形盆地深度 >= 0.0f && loaded.地形盆地深度 <= 30.0f))
        {
            日志警告("玩法参数：世界.盆地深度 非法，保留默认值");
            loaded.地形盆地深度 = 默认.地形盆地深度;
        }
        if (!(loaded.地形峡谷深度 >= 0.0f && loaded.地形峡谷深度 <= 40.0f))
        {
            日志警告("玩法参数：世界.峡谷深度 非法，保留默认值");
            loaded.地形峡谷深度 = 默认.地形峡谷深度;
        }
        if (!(loaded.地形河流深度 >= 0.0f && loaded.地形河流深度 <= 10.0f))
        {
            日志警告("玩法参数：世界.河流深度 非法，保留默认值");
            loaded.地形河流深度 = 默认.地形河流深度;
        }
        if (!(loaded.掉落物寿命 > 0.0f))
        {
            日志警告("玩法参数：掉落物.寿命 非法，保留默认值");
            loaded.掉落物寿命 = 默认.掉落物寿命;
        }
        if (!(loaded.掉落物拾取半径 > 0.0f))
        {
            日志警告("玩法参数：掉落物.拾取半径 非法，保留默认值");
            loaded.掉落物拾取半径 = 默认.掉落物拾取半径;
        }
        if (!(loaded.掉落物生成高度偏移 >= 0.0f))
        {
            日志警告("玩法参数：掉落物.生成高度偏移 非法，保留默认值");
            loaded.掉落物生成高度偏移 = 默认.掉落物生成高度偏移;
        }
        //资源点概率区间：任一项越界或顺序非法时三项一并回落默认
        const bool 概率合法 = loaded.资源点生成概率 > 0.0f && loaded.资源点生成概率 <= 1.0f;
        const bool 石矿合法 = loaded.石矿概率上限 >= 0.0f
            && loaded.石矿概率上限 < loaded.资源点生成概率;
        const bool 树木合法 = loaded.树木概率上限 > loaded.石矿概率上限
            && loaded.树木概率上限 <= loaded.资源点生成概率;
        if (!(概率合法 && 石矿合法 && 树木合法))
        {
            日志警告("玩法参数：资源点概率区间非法，三项一并保留默认值");
            loaded.资源点生成概率 = 默认.资源点生成概率;
            loaded.石矿概率上限 = 默认.石矿概率上限;
            loaded.树木概率上限 = 默认.树木概率上限;
        }
        //背包格数受快捷栏上限约束
        if (!(loaded.背包格数 >= 1 && loaded.背包格数 <= 9))
        {
            日志警告("玩法参数：物品.背包格数 非法，保留默认值");
            loaded.背包格数 = 默认.背包格数;
        }
        if (!(loaded.掉落物槽位 >= 1 && loaded.掉落物槽位 <= 4096))
        {
            日志警告("玩法参数：物品.掉落物槽位 非法，保留默认值");
            loaded.掉落物槽位 = 默认.掉落物槽位;
        }
        if (!(loaded.配方容量 >= 1 && loaded.配方容量 <= 1024))
        {
            日志警告("玩法参数：物品.配方容量 非法，保留默认值");
            loaded.配方容量 = 默认.配方容量;
        }

        //整体替换
        参数内部获取() = loaded;
        return true;
    }

    bool 玩法参数加载(const std::filesystem::path& path)
    {
        //读取配置文件
        nlohmann::json root{};
        if (!配置读取(path, root))
        {
            日志警告("玩法参数：未找到或投递失败 {}，保留当前参数", 路径文本(path));
            return false;
        }
        return 玩法参数应用(root);
    }

    const 玩法参数表& 玩法参数获取(void)
    {
        return 参数内部获取();
    }

    void 玩家视角灵敏度设置(float sensitivity)
    {
        //非正数忽略，避免把视角锁死
        if (!(sensitivity > 0.0f))
            return;
        参数内部获取().玩家视角灵敏度 = sensitivity;
    }

    void 玩法参数重置(void)
    {
        参数内部获取() = 玩法参数表{};
    }

    bool 玩法参数自检运行(void)
    {
        bool ok = true;

        //默认值与迁移前常量一致
        玩法参数重置();
        const 玩法参数表& defaults = 玩法参数获取();
        ok = 检查(defaults.玩家重力 == 9.8f && defaults.玩家水平阻尼 == 10.0f,
            "默认玩家运动参数") && ok;
        ok = 检查(defaults.采集射线长度 == 5.0f, "默认采集射线") && ok;
        ok = 检查(defaults.玩家移动速度 == 5.0f && defaults.玩家跳跃速度 == 5.0f
            && defaults.玩家视角灵敏度 == 0.0025f, "默认玩家操作参数") && ok;
        ok = 检查(defaults.世界一天秒数 == 1200.0f, "默认一天秒数") && ok;
        ok = 检查(defaults.掉落物寿命 == 60.0f && defaults.掉落物拾取半径 == 1.5f
            && defaults.掉落物生成高度偏移 == 0.4f, "默认掉落物参数") && ok;
        ok = 检查(defaults.资源点生成概率 == 0.30f && defaults.石矿概率上限 == 0.06f
            && defaults.树木概率上限 == 0.16f, "默认资源点概率") && ok;
        ok = 检查(defaults.背包格数 == 9 && defaults.掉落物槽位 == 64
            && defaults.配方容量 == 32, "默认容量参数") && ok;

        //合法覆盖
        const nlohmann::json valid = nlohmann::json::parse(R"({
            "玩家": { "重力": 15.0, "水平阻尼": 4.0, "俯仰上限": 1.4,
                      "移动速度": 7.0, "跳跃速度": 6.0, "视角灵敏度": 0.004 },
            "采集": { "射线长度": 8.0 },
            "世界": { "一天秒数": 600.0 },
            "掉落物": { "寿命": 30.0, "拾取半径": 2.0, "生成高度偏移": 0.6 },
            "资源点": { "生成概率": 0.5, "石矿上限": 0.1, "树木上限": 0.3 },
            "物品": { "背包格数": 6, "掉落物槽位": 128, "配方容量": 48 }
        })");
        ok = 检查(玩法参数应用(valid), "合法配置应用") && ok;
        const 玩法参数表& applied = 玩法参数获取();
        ok = 检查(applied.玩家重力 == 15.0f && applied.玩家水平阻尼 == 4.0f
            && applied.采集射线长度 == 8.0f, "合法覆盖生效") && ok;
        ok = 检查(applied.玩家移动速度 == 7.0f && applied.玩家跳跃速度 == 6.0f
            && applied.玩家视角灵敏度 == 0.004f, "玩家操作参数覆盖生效") && ok;
        ok = 检查(applied.世界一天秒数 == 600.0f && applied.掉落物生成高度偏移 == 0.6f,
            "世界与生成偏移覆盖生效") && ok;
        ok = 检查(applied.掉落物寿命 == 30.0f && applied.掉落物拾取半径 == 2.0f
            && applied.资源点生成概率 == 0.5f, "掉落物与概率覆盖生效") && ok;
        ok = 检查(applied.背包格数 == 6 && applied.掉落物槽位 == 128
            && applied.配方容量 == 48, "容量参数覆盖生效") && ok;

        //部分缺失字段保留默认
        const nlohmann::json partial = nlohmann::json::parse(R"({
            "采集": { "射线长度": 6.0 }
        })");
        ok = 检查(玩法参数应用(partial), "部分配置应用") && ok;
        ok = 检查(玩法参数获取().采集射线长度 == 6.0f
            && 玩法参数获取().玩家重力 == 9.8f, "缺失字段保留默认") && ok;

        //越界值回落默认
        const nlohmann::json invalid = nlohmann::json::parse(R"({
            "玩家": { "重力": -1.0, "水平阻尼": -2.0,
                      "移动速度": 0.0, "跳跃速度": -1.0, "视角灵敏度": 0.0 },
            "采集": { "射线长度": 0.0 },
            "世界": { "一天秒数": 0.0 },
            "掉落物": { "寿命": -5.0, "生成高度偏移": -1.0 },
            "资源点": { "生成概率": 2.0 },
            "物品": { "背包格数": 0, "掉落物槽位": 0, "配方容量": 0 }
        })");
        ok = 检查(玩法参数应用(invalid), "越界配置仍可应用") && ok;
        const 玩法参数表& fallback = 玩法参数获取();
        ok = 检查(fallback.玩家重力 == 9.8f && fallback.玩家水平阻尼 == 10.0f,
            "越界玩家参数回落") && ok;
        ok = 检查(fallback.玩家移动速度 == 5.0f && fallback.玩家跳跃速度 == 5.0f
            && fallback.玩家视角灵敏度 == 0.0025f, "越界操作参数回落") && ok;
        ok = 检查(fallback.采集射线长度 == 5.0f && fallback.掉落物寿命 == 60.0f
            && fallback.资源点生成概率 == 0.30f, "越界其余参数回落") && ok;
        ok = 检查(fallback.世界一天秒数 == 1200.0f
            && fallback.掉落物生成高度偏移 == 0.4f, "越界世界与偏移回落") && ok;
        ok = 检查(fallback.背包格数 == 9 && fallback.掉落物槽位 == 64
            && fallback.配方容量 == 32, "越界容量参数回落") && ok;

        //阈值逆序整体回落
        const nlohmann::json reversed = nlohmann::json::parse(R"({
            "资源点": { "生成概率": 0.30, "石矿上限": 0.20, "树木上限": 0.10 }
        })");
        ok = 检查(玩法参数应用(reversed), "阈值逆序仍可应用") && ok;
        ok = 检查(玩法参数获取().石矿概率上限 == 0.06f
            && 玩法参数获取().树木概率上限 == 0.16f, "阈值逆序回落") && ok;

        //非对象根节点拒绝且不改动
        const 玩法参数表 before = 玩法参数获取();
        ok = 检查(!玩法参数应用(nlohmann::json::array()), "非对象根节点拒绝") && ok;
        ok = 检查(玩法参数获取().玩家重力 == before.玩家重力, "拒绝时保持原参数") && ok;

        //复原默认，避免影响后续自检
        玩法参数重置();
        日志信息("玩法参数自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
