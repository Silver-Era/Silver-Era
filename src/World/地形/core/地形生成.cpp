#include "World/地形/地形生成.h"

#include <cmath>

#include "Foundation/玩法参数/玩法参数.h"

namespace SilverEra
{
    namespace
    {
        //坐标哈希归一化到 0..1（确定性）
        float 哈希单位(std::uint64_t seed, std::int32_t x, std::int32_t z)
        {
            std::uint64_t mix = seed;
            mix ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(x))
                * 0x9E3779B97F4A7C15ull;
            mix ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(z))
                * 0xC2B2AE3D27D4EB4Full;
            mix ^= mix >> 33;
            mix *= 0xff51afd7ed558ccdull;
            mix ^= mix >> 33;
            return static_cast<float>(mix % 1000003ull) / 1000003.0f;
        }

        /*
        平滑值噪声采样
        以 cell 为格距对哈希值做双线性 + 平滑插值，得到连续起伏的 0..1 场。
        */
        float 平滑采样(std::uint64_t seed, float x, float z, float cell)
        {
            const float fx = x / cell;
            const float fz = z / cell;
            const std::int32_t x0 = static_cast<std::int32_t>(std::floor(fx));
            const std::int32_t z0 = static_cast<std::int32_t>(std::floor(fz));
            const float tx = fx - static_cast<float>(x0);
            const float tz = fz - static_cast<float>(z0);
            //平滑曲线（smoothstep）
            const float sx = tx * tx * (3.0f - 2.0f * tx);
            const float sz = tz * tz * (3.0f - 2.0f * tz);
            const float v00 = 哈希单位(seed, x0, z0);
            const float v10 = 哈希单位(seed, x0 + 1, z0);
            const float v01 = 哈希单位(seed, x0, z0 + 1);
            const float v11 = 哈希单位(seed, x0 + 1, z0 + 1);
            const float a = v00 + (v10 - v00) * sx;
            const float b = v01 + (v11 - v01) * sx;
            return a + (b - a) * sz;
        }

        /*
        多倍频值噪声
        每层格距减半、振幅减半，按总振幅归一，得到 0..1 的分形场。
        */
        float 分形采样(std::uint64_t seed, float x, float z, float cell, int octaves)
        {
            float sum = 0.0f;
            float amplitude = 1.0f;
            float total = 0.0f;
            float 当前格距 = cell;
            for (int index = 0; index < octaves; ++index)
            {
                //每层换偏移种子，避免层间对齐产生网格纹
                const std::uint64_t 层种子 = seed
                    + static_cast<std::uint64_t>(index) * 0x9E3779B97F4A7C15ull;
                sum += 平滑采样(层种子, x, z, 当前格距) * amplitude;
                total += amplitude;
                当前格距 *= 0.5f;
                amplitude *= 0.5f;
            }
            return total > 0.0f ? sum / total : 0.0f;
        }

        //脊线：1-|2n-1| 平方锐化，结果 0..1（1 为脊顶）
        float 脊线采样(std::uint64_t seed, float x, float z, float cell, int octaves)
        {
            const float n = 分形采样(seed, x, z, cell, octaves);
            const float ridge = 1.0f - std::fabs(2.0f * n - 1.0f);
            return ridge * ridge;
        }

        //平滑阶梯（0..1 压缩到 edge0..edge1）
        float 平滑阶梯(float value, float edge0, float edge1)
        {
            if (!(edge1 > edge0))
                return value >= edge1 ? 1.0f : 0.0f;
            const float t = (value - edge0) / (edge1 - edge0);
            const float clamped = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
            return clamped * clamped * (3.0f - 2.0f * clamped);
        }

        //数值钳制
        float 钳制(float value, float low, float high)
        {
            return value < low ? low : (value > high ? high : value);
        }

        /*
        线状地貌强度
        |噪声-0.5| 越接近 0 越强，用于河流与峡谷这类细长通道。
        */
        float 线状强度(float 噪声, float 内边, float 外边)
        {
            const float distance = std::fabs(噪声 - 0.5f) * 2.0f;
            return 1.0f - 平滑阶梯(distance, 内边, 外边);
        }

        //地形类型判定
        地形类型 类型判定(const 玩法参数表& 参数, float height, float 山脉场, float 山脊,
            float 丘陵场, float 高原场, float 盆地场, float 峡谷线, float 河流线)
        {
            //水下与海岸带（境界面取自玩法参数）
            if (height <= 参数.地形海平面 - 1.6f)
                return 地形类型::海洋;
            if (height <= 参数.地形海平面 - 0.3f)
                return 地形类型::浅海;
            if (height <= 参数.地形海平面 + 参数.地形沙滩带宽)
                return 地形类型::沙滩;
            //细长地貌优先于成片地貌
            if (河流线 > 参数.地形河流线阈值)
                return 地形类型::河谷;
            if (峡谷线 > 参数.地形峡谷线阈值)
                return 地形类型::深谷;
            if (盆地场 > 参数.地形盆地阈值)
                return 地形类型::盆地;
            if (高原场 > 参数.地形高原阈值)
                return 地形类型::高原;
            //山脉带按海拔分档（雪线由参数推导）
            const float 雪线 = 参数.地形平原高度 + 参数.地形丘陵高度
                + 参数.地形山脉高度 * 参数.地形雪线比例;
            if (height >= 雪线)
                return 地形类型::雪峰;
            if (height >= 雪线 - 10.0f)
                return 地形类型::高山;
            //其余按相对平原的抬升量分档，避免掩膜边界处误判
            //河道与峡谷岸边并入对应地貌，避免平原被拉低
            if (河流线 > 0.10f)
                return 地形类型::河谷;
            if (峡谷线 > 0.15f)
                return 地形类型::深谷;
            //盆周斜坡不算平原
            if (盆地场 > 0.30f)
                return 地形类型::丘陵;
            const float 抬升 = height - 参数.地形平原高度;
            if (抬升 >= 参数.地形丘陵高度 + 参数.地形山地抬升余量
                && 山脉场 > 参数.地形山地场阈值)
                return 地形类型::山地;
            if (抬升 >= 参数.地形丘陵抬升阈值)
                return 地形类型::丘陵;
            return 地形类型::平原;
        }
    }

    const char* 地形类型名称(地形类型 type)
    {
        switch (type)
        {
        case 地形类型::海洋:
            return "海洋";
        case 地形类型::浅海:
            return "浅海";
        case 地形类型::沙滩:
            return "沙滩";
        case 地形类型::平原:
            return "平原";
        case 地形类型::丘陵:
            return "丘陵";
        case 地形类型::山地:
            return "山地";
        case 地形类型::高山:
            return "高山";
        case 地形类型::雪峰:
            return "雪峰";
        case 地形类型::盆地:
            return "盆地";
        case 地形类型::深谷:
            return "深谷";
        case 地形类型::河谷:
            return "河谷";
        case 地形类型::高原:
            return "高原";
        }
        return "未知";
    }

    bool 地形类型为水域(地形类型 type)
    {
        //海洋与浅海为水下地形
        return type == 地形类型::海洋 || type == 地形类型::浅海;
    }

    地形列 地形列生成(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z)
    {
        const float fx = static_cast<float>(world_x);
        const float fz = static_cast<float>(world_z);
        const 玩法参数表& 参数 = 玩法参数获取();

        //大陆度：决定海洋与内陆
        const float 大陆度 = 分形采样(seed ^ 0x6a09e667ull, fx, fz, 420.0f, 4);
        //丘陵覆盖与细节
        const float 丘陵场 = 平滑阶梯(分形采样(seed ^ 0xbb67ae85ull, fx, fz, 260.0f, 3),
            0.42f, 0.62f);
        const float 丘陵细节 = 分形采样(seed ^ 0x3c6ef372ull, fx, fz, 70.0f, 2);
        //山脉覆盖（对比拉伸后按密度切带）与山脊
        const float 山脉原始 = 分形采样(seed ^ 0xa54ff53aull, fx, fz, 230.0f, 2);
        const float 山脉噪声 = 平滑阶梯(山脉原始, 0.28f, 0.72f);
        const float 山脉下限 = 参数.地形山脉密度 - 0.12f < 0.0f
            ? 0.0f : 参数.地形山脉密度 - 0.12f;
        const float 山脉上限 = 参数.地形山脉密度 + 0.12f > 1.0f
            ? 1.0f : 参数.地形山脉密度 + 0.12f;
        const float 山脉场 = 平滑阶梯(山脉噪声, 山脉下限, 山脉上限);
        //山脊：三层细节、更大格距，形成成片山体而非碎刺
        const float 山脊 = 脊线采样(seed ^ 0x510e527full, fx, fz, 120.0f, 3);
        //高原（成片抬升的平顶）
        const float 高原场 = 平滑阶梯(平滑阶梯(
            分形采样(seed ^ 0x1f83d9abull, fx, fz, 300.0f, 2), 0.30f, 0.70f), 0.55f, 0.72f);
        //盆地（碗形低地）
        const float 盆地场 = 平滑阶梯(平滑阶梯(
            分形采样(seed ^ 0x5be0cd19ull, fx, fz, 280.0f, 2), 0.30f, 0.70f), 0.58f, 0.76f);
        const float 盆地细节 = 分形采样(seed ^ 0x2b3c4d5eull, fx, fz, 90.0f, 2);
        //峡谷与河流（细长通道）
        const float 峡谷噪声 = 分形采样(seed ^ 0x9b05688cull, fx, fz, 150.0f, 3);
        const float 峡谷线 = 线状强度(峡谷噪声, 0.03f, 0.10f);
        const float 河流噪声 = 分形采样(seed ^ 0x0f1e2d3cull, fx, fz, 300.0f, 2);
        const float 河流线 = 线状强度(河流噪声, 0.010f, 0.035f);

        //高度合成：平原基底 + 丘陵 + 山脉 + 高原 − 盆地 − 峡谷 − 河流
        const float 海平面 = 参数.地形海平面;
        float height = 参数.地形平原高度 + (大陆度 - 0.5f) * 2.5f;
        const float 丘陵 = 丘陵场 * (参数.地形丘陵高度 + 丘陵细节 * 3.0f);
        const float 山脉 = 山脉场 * 山脊 * 参数.地形山脉高度
            - 山脉场 * (1.0f - 山脊) * 参数.地形谷底深度;
        const float 高原 = 高原场 * 参数.地形高原高度;
        //高原覆盖区压低细节，让顶部成片平坦
        const float 细节抑制 = 1.0f - 0.7f * 高原场;
        height += (丘陵 + 山脉) * 细节抑制 + 高原;
        //盆地：中心更深
        height -= 盆地场 * 参数.地形盆地深度 * (0.5f + 0.5f * 盆地细节);
        //峡谷下切
        height -= 峡谷线 * 参数.地形峡谷深度;
        //河流：河床压到海平面以下，形成连续水面
        if (河流线 > 0.0f)
        {
            height -= 河流线 * 参数.地形河流深度;
            const float 河床 = 海平面 - 1.0f;
            height = height * (1.0f - 河流线) + 河床 * 河流线;
        }
        //海洋：大陆度低处压成海底
        const float 海洋因子 = 1.0f - 平滑阶梯(大陆度, 0.30f, 0.46f);
        if (海洋因子 > 0.0f)
        {
            const float 海底 = 海平面 - 参数.地形海底深度 * (0.5f + 0.5f * (1.0f - 大陆度));
            height = height * (1.0f - 海洋因子) + 海底 * 海洋因子;
        }
        //平原压平：地貌掩膜都很弱的核心区向「平原高度 ± 少量倾斜」平滑收敛
        const float 平原权重 = (1.0f - 平滑阶梯(丘陵场, 0.40f, 0.52f))
            * (1.0f - 平滑阶梯(河流线, 0.02f, 0.10f))
            * (1.0f - 平滑阶梯(峡谷线, 0.05f, 0.20f))
            * (1.0f - 平滑阶梯(盆地场, 0.30f, 0.55f))
            * (1.0f - 平滑阶梯(高原场, 0.20f, 0.45f))
            * (1.0f - 平滑阶梯(山脉场, 0.10f, 0.30f))
            * (1.0f - 海洋因子);
        if (平原权重 > 0.0f)
        {
            const float 平坦高度 = 参数.地形平原高度 + (大陆度 - 0.5f) * 1.2f;
            height = height * (1.0f - 平原权重) + 平坦高度 * 平原权重;
        }
        //钳制到高度范围
        height = 钳制(height, static_cast<float>(地形高度最小), static_cast<float>(地形高度最大));

        //组装结果
        地形列 column{};
        column.高度 = height;
        column.河流 = 河流线;
        column.大陆度 = 大陆度;
        column.类型 = 类型判定(参数, height, 山脉场, 山脊, 丘陵场, 高原场,
            盆地场, 峡谷线, 河流线);
        return column;
    }

    std::int32_t 地形高度生成(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z)
    {
        const 地形列 column = 地形列生成(seed, world_x, world_z);
        return static_cast<std::int32_t>(std::lround(column.高度));
    }
}
