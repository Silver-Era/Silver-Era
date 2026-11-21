#include "世界/方块射线.h"

#include <cmath>
#include <limits>

namespace Sliver_Era
{
    射线命中 方块射线检测(const float origin[3], const float direction[3],
        float max_distance, const 方块查询& query)
    {
        射线命中 result{};

        // 方向长度
        const float length = std::sqrt(direction[0] * direction[0]
            + direction[1] * direction[1] + direction[2] * direction[2]);
        // 零向量或零距离直接未命中
        if (!(length > 0.0f) || !(max_distance > 0.0f))
            return result;

        // 归一化方向
        const float dir[3] = {
            direction[0] / length,
            direction[1] / length,
            direction[2] / length };

        // 起点所在方块
        std::int32_t voxel[3] = {
            static_cast<std::int32_t>(std::floor(origin[0])),
            static_cast<std::int32_t>(std::floor(origin[1])),
            static_cast<std::int32_t>(std::floor(origin[2])) };

        // 起点在固体内部：距离为零，法向未定义
        if (方块类型是固体(query(voxel[0], voxel[1], voxel[2])))
        {
            result.命中 = true;
            result.x = voxel[0];
            result.y = voxel[1];
            result.z = voxel[2];
            result.距离 = 0.0f;
            return result;
        }

        // 步进方向与单位步长下穿越一个方块的距离
        const float infinity = std::numeric_limits<float>::infinity();
        std::int32_t step[3] = { 0, 0, 0 };
        float t_delta[3] = { infinity, infinity, infinity };
        float t_max[3] = { infinity, infinity, infinity };
        for (int axis = 0; axis < 3; ++axis)
        {
            // 无方向分量的轴不参与步进
            if (dir[axis] == 0.0f)
                continue;
            step[axis] = dir[axis] > 0.0f ? 1 : -1;
            t_delta[axis] = std::fabs(1.0f / dir[axis]);
            // 到下一格边界的距离
            const float boundary = dir[axis] > 0.0f
                ? static_cast<float>(voxel[axis] + 1)
                : static_cast<float>(voxel[axis]);
            t_max[axis] = (boundary - origin[axis]) / dir[axis];
        }

        // 逐格步进
        while (true)
        {
            // 选择最先穿越的轴
            int axis = 0;
            if (t_max[1] < t_max[axis])
                axis = 1;
            if (t_max[2] < t_max[axis])
                axis = 2;
            // 下一格已超出最大距离
            if (!(t_max[axis] <= max_distance))
                break;

            // 前进一格
            voxel[axis] += step[axis];
            const float distance = t_max[axis];
            t_max[axis] += t_delta[axis];

            // 命中固体方块
            if (方块类型是固体(query(voxel[0], voxel[1], voxel[2])))
            {
                result.命中 = true;
                result.x = voxel[0];
                result.y = voxel[1];
                result.z = voxel[2];
                result.法向[axis] = -step[axis];
                result.距离 = distance;
                return result;
            }
        }

        return result;
    }
}
