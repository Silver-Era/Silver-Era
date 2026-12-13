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

        /*
        区间校验
        数值落在闭区间内即通过；越界记录告警并回落默认值。
        */
        void 区间校验(float& value, float fallback, float minimum, float maximum,
            const char* name)
        {
            //闭区间合法
            if (value >= minimum && value <= maximum)
                return;
            日志警告("玩法参数：{} 非法，保留默认值", name);
            value = fallback;
        }

        //整数区间校验（越界回落默认值）
        void 区间校验整数(std::int32_t& value, std::int32_t fallback,
            std::int32_t minimum, std::int32_t maximum, const char* name)
        {
            //闭区间合法
            if (value >= minimum && value <= maximum)
                return;
            日志警告("玩法参数：{} 非法，保留默认值", name);
            value = fallback;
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
        数值应用(root, "玩家", "碰撞半长", loaded.玩家碰撞半长);
        数值应用(root, "玩家", "碰撞半高", loaded.玩家碰撞半高);
        数值应用(root, "相机", "眼高", loaded.相机眼高);
        数值应用(root, "相机", "第三人称高度", loaded.相机第三人称高度);
        数值应用(root, "相机", "距离最小", loaded.相机距离最小);
        数值应用(root, "相机", "距离最大", loaded.相机距离最大);
        数值应用(root, "相机", "视场角最小", loaded.相机视场角最小);
        数值应用(root, "相机", "视场角最大", loaded.相机视场角最大);
        数值应用(root, "相机", "平滑系数", loaded.相机平滑系数);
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
        数值应用(root, "世界", "沙滩带宽", loaded.地形沙滩带宽);
        数值应用(root, "世界", "河流线阈值", loaded.地形河流线阈值);
        数值应用(root, "世界", "峡谷线阈值", loaded.地形峡谷线阈值);
        数值应用(root, "世界", "盆地阈值", loaded.地形盆地阈值);
        数值应用(root, "世界", "高原阈值", loaded.地形高原阈值);
        数值应用(root, "世界", "丘陵抬升阈值", loaded.地形丘陵抬升阈值);
        数值应用(root, "世界", "雪线比例", loaded.地形雪线比例);
        数值应用(root, "世界", "山地抬升余量", loaded.地形山地抬升余量);
        数值应用(root, "世界", "山地场阈值", loaded.地形山地场阈值);
        数值应用(root, "群系", "沙漠温度下限", loaded.群系沙漠温度下限);
        数值应用(root, "群系", "沙漠湿度上限", loaded.群系沙漠湿度上限);
        数值应用(root, "群系", "雪原温度上限", loaded.群系雪原温度上限);
        数值应用(root, "群系", "森林湿度下限", loaded.群系森林湿度下限);
        整数应用(root, "世界", "流式预算", loaded.地形流式预算);
        数值应用(root, "掉落物", "寿命", loaded.掉落物寿命);
        数值应用(root, "掉落物", "拾取半径", loaded.掉落物拾取半径);
        数值应用(root, "掉落物", "生成高度偏移", loaded.掉落物生成高度偏移);
        数值应用(root, "资源点", "生成概率", loaded.资源点生成概率);
        数值应用(root, "资源点", "石矿上限", loaded.石矿概率上限);
        数值应用(root, "资源点", "树木上限", loaded.树木概率上限);
        整数应用(root, "物品", "背包格数", loaded.背包格数);
        整数应用(root, "物品", "掉落物槽位", loaded.掉落物槽位);
        整数应用(root, "物品", "配方容量", loaded.配方容量);

        //逐项区间校验：越界回落默认值（名称与区间集中成表，新增键只需加一行）
        区间校验(loaded.玩家重力, 默认.玩家重力, 0.01f, 100.0f, "玩家.重力");
        区间校验(loaded.玩家水平阻尼, 默认.玩家水平阻尼, 0.0f, 1000.0f, "玩家.水平阻尼");
        区间校验(loaded.玩家俯仰上限, 默认.玩家俯仰上限, 0.01f, 1.5707964f, "玩家.俯仰上限");
        区间校验(loaded.玩家移动速度, 默认.玩家移动速度, 0.01f, 100.0f, "玩家.移动速度");
        区间校验(loaded.玩家跳跃速度, 默认.玩家跳跃速度, 0.01f, 100.0f, "玩家.跳跃速度");
        区间校验(loaded.玩家视角灵敏度, 默认.玩家视角灵敏度, 0.00001f, 1.0f, "玩家.视角灵敏度");
        区间校验(loaded.玩家碰撞半长, 默认.玩家碰撞半长, 0.05f, 2.0f, "玩家.碰撞半长");
        区间校验(loaded.玩家碰撞半高, 默认.玩家碰撞半高, 0.2f, 4.0f, "玩家.碰撞半高");
        区间校验(loaded.相机眼高, 默认.相机眼高, 0.2f, 5.0f, "相机.眼高");
        区间校验(loaded.相机第三人称高度, 默认.相机第三人称高度, 0.2f, 5.0f, "相机.第三人称高度");
        //距离区间：上下限各自合法且上限必须大于下限
        const bool 距离区间合法 = loaded.相机距离最小 >= 0.5f && loaded.相机距离最小 <= 10.0f
            && loaded.相机距离最大 >= 0.5f && loaded.相机距离最大 <= 50.0f
            && loaded.相机距离最大 > loaded.相机距离最小;
        if (!距离区间合法)
        {
            日志警告("玩法参数：相机.距离区间非法，上下限一并保留默认值");
            loaded.相机距离最小 = 默认.相机距离最小;
            loaded.相机距离最大 = 默认.相机距离最大;
        }
        //视场角区间：上下限各自合法且上限必须大于下限
        const bool 视场区间合法 = loaded.相机视场角最小 >= 0.1f
            && loaded.相机视场角最小 <= 3.0f && loaded.相机视场角最大 >= 0.1f
            && loaded.相机视场角最大 <= 3.1f && loaded.相机视场角最大 > loaded.相机视场角最小;
        if (!视场区间合法)
        {
            日志警告("玩法参数：相机.视场角区间非法，上下限一并保留默认值");
            loaded.相机视场角最小 = 默认.相机视场角最小;
            loaded.相机视场角最大 = 默认.相机视场角最大;
        }
        区间校验(loaded.相机平滑系数, 默认.相机平滑系数, 0.5f, 50.0f, "相机.平滑系数");
        区间校验(loaded.采集射线长度, 默认.采集射线长度, 0.01f, 100.0f, "采集.射线长度");
        区间校验(loaded.世界一天秒数, 默认.世界一天秒数, 1.0f, 86400.0f, "世界.一天秒数");
        区间校验(loaded.地形丘陵高度, 默认.地形丘陵高度, 0.0f, 40.0f, "世界.丘陵高度");
        区间校验(loaded.地形山脉高度, 默认.地形山脉高度, 0.0f, 200.0f, "世界.山脉高度");
        区间校验(loaded.地形谷底深度, 默认.地形谷底深度, 0.0f, 30.0f, "世界.谷底深度");
        区间校验(loaded.地形山脉密度, 默认.地形山脉密度, 0.0f, 1.0f, "世界.山脉密度");
        区间校验(loaded.地形海平面, 默认.地形海平面, 1.0f, 30.0f, "世界.海平面");
        区间校验(loaded.地形海底深度, 默认.地形海底深度, 0.0f, 40.0f, "世界.海底深度");
        区间校验(loaded.地形平原高度, 默认.地形平原高度, 0.0f, 40.0f, "世界.平原高度");
        区间校验(loaded.地形高原高度, 默认.地形高原高度, 0.0f, 60.0f, "世界.高原高度");
        区间校验(loaded.地形盆地深度, 默认.地形盆地深度, 0.0f, 30.0f, "世界.盆地深度");
        区间校验(loaded.地形峡谷深度, 默认.地形峡谷深度, 0.0f, 40.0f, "世界.峡谷深度");
        区间校验(loaded.地形河流深度, 默认.地形河流深度, 0.0f, 10.0f, "世界.河流深度");
        区间校验(loaded.地形沙滩带宽, 默认.地形沙滩带宽, 0.0f, 12.0f, "世界.沙滩带宽");
        区间校验(loaded.地形河流线阈值, 默认.地形河流线阈值, 0.0f, 1.0f, "世界.河流线阈值");
        区间校验(loaded.地形峡谷线阈值, 默认.地形峡谷线阈值, 0.0f, 1.0f, "世界.峡谷线阈值");
        区间校验(loaded.地形盆地阈值, 默认.地形盆地阈值, 0.0f, 1.0f, "世界.盆地阈值");
        区间校验(loaded.地形高原阈值, 默认.地形高原阈值, 0.0f, 1.0f, "世界.高原阈值");
        区间校验(loaded.地形丘陵抬升阈值, 默认.地形丘陵抬升阈值, 0.0f, 20.0f,
            "世界.丘陵抬升阈值");
        区间校验(loaded.地形雪线比例, 默认.地形雪线比例, 0.1f, 1.0f, "世界.雪线比例");
        区间校验(loaded.地形山地抬升余量, 默认.地形山地抬升余量, 0.0f, 30.0f,
            "世界.山地抬升余量");
        区间校验(loaded.地形山地场阈值, 默认.地形山地场阈值, 0.0f, 1.0f, "世界.山地场阈值");
        区间校验(loaded.群系沙漠温度下限, 默认.群系沙漠温度下限, 0.0f, 1.0f,
            "群系.沙漠温度下限");
        区间校验(loaded.群系沙漠湿度上限, 默认.群系沙漠湿度上限, 0.0f, 1.0f,
            "群系.沙漠湿度上限");
        区间校验(loaded.群系雪原温度上限, 默认.群系雪原温度上限, 0.0f, 1.0f,
            "群系.雪原温度上限");
        区间校验(loaded.群系森林湿度下限, 默认.群系森林湿度下限, 0.0f, 1.0f,
            "群系.森林湿度下限");
        区间校验整数(loaded.地形流式预算, 默认.地形流式预算, 1, 64, "世界.流式预算");
        区间校验(loaded.掉落物寿命, 默认.掉落物寿命, 0.01f, 3600.0f, "掉落物.寿命");
        区间校验(loaded.掉落物拾取半径, 默认.掉落物拾取半径, 0.01f, 16.0f, "掉落物.拾取半径");
        区间校验(loaded.掉落物生成高度偏移, 默认.掉落物生成高度偏移, 0.0f, 8.0f,
            "掉落物.生成高度偏移");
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
        ok = 检查(defaults.相机眼高 == 1.6f && defaults.相机第三人称高度 == 1.4f
            && defaults.相机距离最小 == 1.5f && defaults.相机距离最大 == 8.0f,
            "默认相机参数") && ok;
        ok = 检查(defaults.玩家碰撞半长 == 0.3f && defaults.玩家碰撞半高 == 0.9f
            && defaults.地形流式预算 == 2, "默认碰撞尺寸与流式预算") && ok;
        ok = 检查(defaults.地形河流线阈值 == 0.45f && defaults.地形沙滩带宽 == 2.0f
            && defaults.群系沙漠温度下限 == 0.7f, "默认地貌与群系门槛") && ok;

        //合法覆盖
        const nlohmann::json valid = nlohmann::json::parse(R"({
            "玩家": { "重力": 15.0, "水平阻尼": 4.0, "俯仰上限": 1.4,
                      "移动速度": 7.0, "跳跃速度": 6.0, "视角灵敏度": 0.004 },
            "相机": { "眼高": 1.7, "距离最大": 10.0 },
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
        ok = 检查(applied.相机眼高 == 1.7f && applied.相机距离最大 == 10.0f,
            "相机参数覆盖生效") && ok;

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
