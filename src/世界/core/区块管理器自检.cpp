#include "世界/区块管理器.h"

#include "世界/区块数据.h"
#include "世界/体素类型.h"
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
                日志错误("区块管理器自检：{} 失败", name);
            return condition;
        }
    }

    bool 区块管理器自检运行(void)
    {
        bool ok = true;

        // 空表：数量为零、查询为空、卸载被拒绝
        区块管理器 empty;
        ok = 检查(empty.区块数量() == 0, "空表数量为零") && ok;
        ok = 检查(empty.容量获取() == 区块容量默认, "默认容量") && ok;
        ok = 检查(empty.区块获取(0, 0, 0) == nullptr, "空表查询返回空") && ok;
        ok = 检查(!empty.区块卸载(0, 0, 0), "空表卸载被拒绝") && ok;
        ok = 检查(区块管理器(0).容量获取() == 区块容量默认, "非法容量回落默认") && ok;

        // 确保与获取：重复确保返回同一区块，坐标写入正确
        区块数据* first = empty.区块确保(2, 1, -3);
        ok = 检查(first != nullptr, "确保区块成功") && ok;
        ok = 检查(first != nullptr && first->坐标X() == 2
            && first->坐标Y() == 1 && first->坐标Z() == -3, "区块坐标写入") && ok;
        ok = 检查(empty.区块数量() == 1, "确保后数量为一") && ok;
        ok = 检查(empty.区块确保(2, 1, -3) == first, "重复确保返回同一区块") && ok;
        ok = 检查(empty.区块获取(2, 1, -3) == first, "获取命中同一区块") && ok;
        const 区块管理器& empty_view = empty;
        ok = 检查(empty_view.区块获取(2, 1, -3) == first, "常量获取命中同一区块") && ok;

        // 卸载：查询为空、数量归零、重复卸载被拒绝
        ok = 检查(empty.区块卸载(2, 1, -3), "卸载已加载区块") && ok;
        ok = 检查(empty.区块获取(2, 1, -3) == nullptr, "卸载后查询返回空") && ok;
        ok = 检查(empty.区块数量() == 0, "卸载后数量归零") && ok;
        ok = 检查(!empty.区块卸载(2, 1, -3), "重复卸载被拒绝") && ok;

        // 半径更新：中心层方形范围加载，范围外与其他层不加载
        区块管理器 world;
        ok = 检查(world.半径更新(区块坐标{ 0, 0, 0 }, 1), "半径 1 更新成功") && ok;
        ok = 检查(world.区块数量() == 9, "半径 1 加载 9 个区块") && ok;
        ok = 检查(world.区块获取(1, 0, 1) != nullptr, "半径内角区块已加载") && ok;
        ok = 检查(world.区块获取(2, 0, 0) == nullptr, "半径外区块未加载") && ok;
        ok = 检查(world.区块获取(0, 1, 0) == nullptr, "其他层区块未加载") && ok;

        // 半径收缩：范围外区块被卸载
        ok = 检查(world.半径更新(区块坐标{ 5, 0, 5 }, 0), "半径 0 更新成功") && ok;
        ok = 检查(world.区块数量() == 1, "半径 0 仅保留中心区块") && ok;
        ok = 检查(world.区块获取(5, 0, 5) != nullptr, "新中心区块已加载") && ok;
        ok = 检查(world.区块获取(0, 0, 0) == nullptr, "旧中心区块已卸载") && ok;
        ok = 检查(!world.半径更新(区块坐标{ 0, 0, 0 }, -1), "负半径被拒绝") && ok;

        // 换层：上一层区块全部卸载
        ok = 检查(world.半径更新(区块坐标{ 5, 1, 5 }, 1), "换层半径更新成功") && ok;
        ok = 检查(world.区块数量() == 9, "换层后加载 9 个区块") && ok;
        ok = 检查(world.区块获取(5, 0, 5) == nullptr, "换层后旧层区块已卸载") && ok;

        // 容量上限：第 N+1 个区块被拒绝
        区块管理器 limited(4);
        ok = 检查(limited.区块确保(0, 0, 0) != nullptr, "容量内第 1 个区块") && ok;
        ok = 检查(limited.区块确保(1, 0, 0) != nullptr, "容量内第 2 个区块") && ok;
        ok = 检查(limited.区块确保(2, 0, 0) != nullptr, "容量内第 3 个区块") && ok;
        ok = 检查(limited.区块确保(3, 0, 0) != nullptr, "容量内第 4 个区块") && ok;
        ok = 检查(limited.区块确保(4, 0, 0) == nullptr, "超容量区块被拒绝") && ok;
        ok = 检查(limited.区块数量() == 4, "超容量后数量不变") && ok;

        // 卸载后重建为全空
        区块管理器 recycle;
        区块数据* chunk = recycle.区块确保(0, 0, 0);
        ok = 检查(chunk != nullptr && chunk->方块设置(0, 0, 0, 方块类型::石), "重建前写入方块") && ok;
        recycle.区块卸载(0, 0, 0);
        区块数据* rebuilt = recycle.区块确保(0, 0, 0);
        ok = 检查(rebuilt != nullptr && rebuilt->是否全空(), "卸载后重建为全空") && ok;

        // 坐标相等与哈希
        const 区块坐标 left{ 1, 2, 3 };
        const 区块坐标 right{ 1, 2, 3 };
        const 区块坐标 other{ 1, 2, 4 };
        ok = 检查(left == right && left != other, "坐标相等比较") && ok;
        ok = 检查(区块坐标哈希{}(left) == 区块坐标哈希{}(right), "同坐标哈希一致") && ok;

        日志信息("区块管理器自检：{}", ok ? "通过" : "失败");
        return ok;
    }
}
