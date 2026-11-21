#include "实体/实体注册表.h"

#include <new>
#include <string>
#include <vector>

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
                日志错误("实体自检：{} 失败", name);
            return condition;
        }

        /*
        记录组件
        每次更新把名称写入轨迹，用于验证更新顺序与启用开关。
        */
        class 记录组件 final : public 组件
        {
        public:
            记录组件(const char* name, std::vector<std::string>* log)
                : name(name), log(log) {}

            const char* 名称(void) const override
            {
                return name;
            }

            void 更新(float) override
            {
                // 记录本次更新
                if (log != nullptr)
                    log->push_back(name);
            }

        private:
            // 组件名
            const char* name;
            // 轨迹（可为空）
            std::vector<std::string>* log;
        };

        // 创建记录组件（禁用异常）
        std::unique_ptr<组件> 记录组件创建(const char* name, std::vector<std::string>* log)
        {
            return std::unique_ptr<组件>(new (std::nothrow) 记录组件(name, log));
        }
    }

    bool 实体自检运行(void)
    {
        bool ok = true;

        // 空表：数量为零、查询为空、销毁被拒绝
        实体注册表 registry;
        ok = 检查(registry.实体数量() == 0, "空表数量为零") && ok;
        ok = 检查(registry.容量获取() == 实体容量默认, "默认容量") && ok;
        ok = 检查(registry.实体获取(1) == nullptr, "空表查询返回空") && ok;
        ok = 检查(!registry.实体销毁(1), "空表销毁被拒绝") && ok;
        ok = 检查(实体注册表(0).容量获取() == 实体容量默认, "非法容量回落默认") && ok;

        // 创建：编号递增且不同
        const std::uint64_t first_id = registry.实体创建();
        const std::uint64_t second_id = registry.实体创建();
        ok = 检查(first_id != 0 && second_id != 0 && first_id != second_id, "实体编号唯一") && ok;
        ok = 检查(second_id > first_id, "实体编号递增") && ok;
        ok = 检查(registry.实体数量() == 2, "创建后数量为二") && ok;
        实体* entity = registry.实体获取(first_id);
        ok = 检查(entity != nullptr && entity->编号获取() == first_id, "获取实体编号一致") && ok;
        const 实体注册表& view = registry;
        ok = 检查(view.实体获取(first_id) == entity, "常量获取同一实体") && ok;

        // 组件挂载：挂载顺序即更新顺序
        std::vector<std::string> log;
        ok = 检查(entity != nullptr && entity->组件挂载(记录组件创建("甲", &log)), "挂载组件甲") && ok;
        ok = 检查(entity != nullptr && entity->组件挂载(记录组件创建("乙", &log)), "挂载组件乙") && ok;
        ok = 检查(entity != nullptr && entity->组件数量() == 2, "组件数量为二") && ok;
        ok = 检查(entity != nullptr && entity->组件获取("甲") != nullptr, "按名称获取组件") && ok;
        ok = 检查(entity != nullptr && entity->组件获取("丙") == nullptr, "未挂载组件返回空") && ok;
        ok = 检查(entity != nullptr && !entity->组件挂载(nullptr), "空组件被拒绝") && ok;
        ok = 检查(entity != nullptr && !entity->组件挂载(记录组件创建("甲", &log)), "重名组件被拒绝") && ok;
        ok = 检查(entity != nullptr && entity->组件挂载(记录组件创建("丙", &log))
            && entity->组件挂载(记录组件创建("丁", &log))
            && entity->组件挂载(记录组件创建("戊", &log))
            && entity->组件挂载(记录组件创建("己", &log))
            && entity->组件挂载(记录组件创建("庚", &log))
            && entity->组件挂载(记录组件创建("辛", &log)), "挂载至容量上限") && ok;
        ok = 检查(entity != nullptr && !entity->组件挂载(记录组件创建("壬", &log)), "超出组件容量被拒绝") && ok;
        ok = 检查(entity != nullptr && entity->组件数量() == 实体组件容量, "组件数量等于容量") && ok;

        // 更新：按挂载顺序
        log.clear();
        registry.更新(0.016f);
        const std::vector<std::string> expected = { "甲", "乙", "丙", "丁", "戊", "己", "庚", "辛" };
        ok = 检查(log == expected, "组件按挂载顺序更新") && ok;

        // 禁用单个组件
        log.clear();
        ok = 检查(entity != nullptr && entity->组件启用设置("甲", false), "禁用组件甲") && ok;
        ok = 检查(entity != nullptr && !entity->组件启用设置("未知", false), "未知组件启用设置被拒绝") && ok;
        registry.更新(0.016f);
        const std::vector<std::string> expected_disabled = { "乙", "丙", "丁", "戊", "己", "庚", "辛" };
        ok = 检查(log == expected_disabled, "禁用组件不更新") && ok;

        // 禁用实体
        log.clear();
        if (entity != nullptr)
            entity->启用设置(false);
        registry.更新(0.016f);
        ok = 检查(log.empty(), "禁用实体不更新组件") && ok;
        if (entity != nullptr)
            entity->启用设置(true);

        // 销毁实体
        ok = 检查(registry.实体销毁(first_id), "销毁实体") && ok;
        ok = 检查(registry.实体获取(first_id) == nullptr, "销毁后查询返回空") && ok;
        ok = 检查(registry.实体数量() == 1, "销毁后数量为一") && ok;
        ok = 检查(!registry.实体销毁(first_id), "重复销毁被拒绝") && ok;

        // 容量上限
        实体注册表 limited(1);
        ok = 检查(limited.实体创建() != 0, "容量内创建实体") && ok;
        ok = 检查(limited.实体创建() == 0, "超容量创建被拒绝") && ok;
        ok = 检查(limited.实体数量() == 1, "超容量后数量不变") && ok;

        // 编号只增不减
        ok = 检查(registry.实体创建() > second_id, "销毁后编号不复用") && ok;
        registry.清空();
        ok = 检查(registry.实体数量() == 0, "清空后数量为零") && ok;
        ok = 检查(registry.实体创建() > second_id, "清空后编号继续递增") && ok;

        日志信息("实体自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
