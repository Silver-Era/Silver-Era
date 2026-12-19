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
        平滑值噪声采样（五次淡入淡出）
        以 cell 为格距对哈希值做双线性插值，五次曲线让一阶与二阶导连续，地形坡面更柔和。
        */
        float 平滑采样(std::uint64_t seed, float x, float z, float cell)
        {
            const float fx = x / cell;
            const float fz = z / cell;
            const std::int32_t x0 = static_cast<std::int32_t>(std::floor(fx));
            const std::int32_t z0 = static_cast<std::int32_t>(std::floor(fz));
            const float tx = fx - static_cast<float>(x0);
            const float tz = fz - static_cast<float>(z0);
            //五次平滑曲线（quintic fade）
            const float sx = tx * tx * tx * (tx * (tx * 6.0f - 15.0f) + 10.0f);
            const float sz = tz * tz * tz * (tz * (tz * 6.0f - 15.0f) + 10.0f);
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
        每层格距减半、振幅减半，并对坐标做小角度旋转，削弱轴对齐网格纹，得到 0..1 分形场。
        */
        float 分形采样(std::uint64_t seed, float x, float z, float cell, int octaves)
        {
            float sum = 0.0f;
            float amplitude = 1.0f;
            float total = 0.0f;
            float 当前格距 = cell;
            float rx = x;
            float rz = z;
            for (int index = 0; index < octaves; ++index)
            {
                //每层换偏移种子，避免层间对齐产生网格纹
                const std::uint64_t 层种子 = seed
                    + static_cast<std::uint64_t>(index) * 0x9E3779B97F4A7C15ull;
                sum += 平滑采样(层种子, rx, rz, 当前格距) * amplitude;
                total += amplitude;
                当前格距 *= 0.5f;
                amplitude *= 0.5f;
                //层间旋转约 0.6 弧度，打散正交纹理
                const float cos_r = 0.82533561f;
                const float sin_r = 0.56464247f;
                const float nx = rx * cos_r - rz * sin_r;
                const float nz = rx * sin_r + rz * cos_r;
                rx = nx;
                rz = nz;
            }
            return total > 0.0f ? sum / total : 0.0f;
        }

        /*
        脊线多倍频噪声
        每层取 1-|2n-1| 形成尖脊并按前一层强度加权（ridged multifractal），
        让山脉呈现主脊连贯、支脊分叉的写实形态，结果 0..1（1 为脊顶）。
        */
        float 脊线采样(std::uint64_t seed, float x, float z, float cell, int octaves)
        {
            float sum = 0.0f;
            float amplitude = 1.0f;
            float total = 0.0f;
            float 权重 = 1.0f;
            float 当前格距 = cell;
            float rx = x;
            float rz = z;
            for (int index = 0; index < octaves; ++index)
            {
                const std::uint64_t 层种子 = seed
                    + static_cast<std::uint64_t>(index) * 0x9E3779B97F4A7C15ull;
                const float n = 平滑采样(层种子, rx, rz, 当前格距);
                float ridge = 1.0f - std::fabs(2.0f * n - 1.0f);
                ridge *= ridge;
                ridge *= 权重;
                权重 = 1.0f - ridge;
                if (权重 < 0.0f)
                    权重 = 0.0f;
                else if (权重 > 1.0f)
                    权重 = 1.0f;
                sum += ridge * amplitude;
                total += amplitude;
                当前格距 *= 0.5f;
                amplitude *= 0.5f;
                //层间旋转
                const float cos_r = 0.82533561f;
                const float sin_r = 0.56464247f;
                const float nx = rx * cos_r - rz * sin_r;
                const float nz = rx * sin_r + rz * cos_r;
                rx = nx;
                rz = nz;
            }
            return total > 0.0f ? sum / total : 0.0f;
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
            float 丘陵场, float 高原场, float 盆地场, float 峡谷线, float 河流线,
            float 荒漠场, float 湿地场, float 苔原场, float 冰原场)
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
            //山脉带按海拔分档（雪线由参数推导）
            const float 雪线 = 参数.地形平原高度 + 参数.地形丘陵高度
                + 参数.地形山脉高度 * 参数.地形雪线比例;
            if (height >= 雪线)
                return 地形类型::雪峰;
            if (height >= 雪线 - 10.0f)
                return 地形类型::高山;
            //气候带地貌（冰原 / 苔原 / 荒漠 / 湿地）：优先于盆地 / 高原等成片地貌
            if (冰原场 > 0.45f)
                return 地形类型::冰原;
            if (苔原场 > 0.45f)
                return 地形类型::苔原;
            if (荒漠场 > 0.45f)
                return 地形类型::荒漠;
            if (湿地场 > 0.30f)
                return 地形类型::湿地;
            if (盆地场 > 参数.地形盆地阈值)
                return 地形类型::盆地;
            if (高原场 > 参数.地形高原阈值)
                return 地形类型::高原;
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
        case 地形类型::荒漠:
            return "荒漠";
        case 地形类型::湿地:
            return "湿地";
        case 地形类型::苔原:
            return "苔原";
        case 地形类型::冰原:
            return "冰原";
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

        /*
        域扭曲：把采样坐标用大尺度噪声弯折
        海岸线、山系与河道不再沿坐标轴排布，呈现自然的弯曲与分叉。
        */
        const float 扭曲_x = (分形采样(seed ^ 0x243f6a88ull, fx, fz, 420.0f, 2) - 0.5f) * 2.0f;
        const float 扭曲_z = (分形采样(seed ^ 0x85a308d3ull, fx, fz, 420.0f, 2) - 0.5f) * 2.0f;
        const float wx = fx + 扭曲_x * 28.0f;
        const float wz = fz + 扭曲_z * 28.0f;

        //大陆度：决定海洋与内陆（多倍频 + 对比拉伸，海岸更清晰）
        const float 大陆度 = 钳制((分形采样(seed ^ 0x6a09e667ull, wx, wz, 460.0f, 5) - 0.5f)
            * 1.35f + 0.5f, 0.0f, 1.0f);
        //气候基底：温度与湿度（大尺度平滑场，对比拉伸保证寒带 / 热带 / 干湿区都成片出现）
        const float 温度基 = 钳制((分形采样(seed ^ 0x13198a2eull, wx + 37.0f, wz - 53.0f, 480.0f, 4)
            - 0.5f) * 1.9f + 0.5f, 0.0f, 1.0f);
        const float 湿度基 = 钳制((分形采样(seed ^ 0x03707344ull, wx - 61.0f, wz + 29.0f, 360.0f, 4)
            - 0.5f) * 1.9f + 0.5f, 0.0f, 1.0f);
        //气候带权重（宽过渡带，避免气候区硬切）
        const float 荒漠场 = 平滑阶梯(温度基, 0.70f, 0.86f) * (1.0f - 平滑阶梯(湿度基, 0.26f, 0.40f));
        const float 冰原场 = 1.0f - 平滑阶梯(温度基, 0.55f, 0.66f);
        const float 苔原场 = (1.0f - 平滑阶梯(温度基, 0.66f, 0.78f)) * (1.0f - 冰原场);
        const float 湿地潜在 = 平滑阶梯(湿度基, 0.42f, 0.60f)
            * 平滑阶梯(大陆度, 0.44f, 0.54f) * (1.0f - 荒漠场) * (1.0f - 冰原场);

        //丘陵覆盖与细节（域扭曲后的场，过渡更宽）
        const float 丘陵场 = 平滑阶梯(分形采样(seed ^ 0xbb67ae85ull, wx, wz, 260.0f, 3),
            0.38f, 0.64f);
        const float 丘陵细节 = 分形采样(seed ^ 0x3c6ef372ull, fx, fz, 64.0f, 3);
        //山脉覆盖（对比拉伸后按密度切带）与多倍频山脊
        const float 山脉原始 = 分形采样(seed ^ 0xa54ff53aull, wx, wz, 240.0f, 3);
        const float 山脉噪声 = 平滑阶梯(山脉原始, 0.30f, 0.76f);
        const float 山脉下限 = 参数.地形山脉密度 - 0.12f < 0.0f
            ? 0.0f : 参数.地形山脉密度 - 0.12f;
        const float 山脉上限 = 参数.地形山脉密度 + 0.12f > 1.0f
            ? 1.0f : 参数.地形山脉密度 + 0.12f;
        const float 山脉场 = 平滑阶梯(山脉噪声, 山脉下限, 山脉上限);
        const float 山脊 = 脊线采样(seed ^ 0x510e527full, wx, wz, 170.0f, 3);
        //高原（成片抬升的平顶，边缘宽缓过渡）
        const float 高原场 = 平滑阶梯(平滑阶梯(
            分形采样(seed ^ 0x1f83d9abull, wx, wz, 300.0f, 3), 0.30f, 0.70f), 0.66f, 0.84f);
        //盆地（碗形低地）
        const float 盆地场 = 平滑阶梯(平滑阶梯(
            分形采样(seed ^ 0x5be0cd19ull, wx, wz, 280.0f, 3), 0.30f, 0.70f), 0.70f, 0.86f);
        const float 盆地细节 = 分形采样(seed ^ 0x2b3c4d5eull, fx, fz, 90.0f, 2);
        //湿地：低洼且不处于山系 / 高原
        const float 湿地场 = 湿地潜在 * (1.0f - 平滑阶梯(丘陵场, 0.55f, 0.85f))
            * (1.0f - 山脉场) * (1.0f - 高原场) * (1.0f - 盆地场);
        //峡谷与河流（域扭曲后的细长通道，主支流叠加；收窄宽度避免大片深谷）
        const float 峡谷噪声 = 分形采样(seed ^ 0x9b05688cull, wx, wz, 150.0f, 3);
        const float 峡谷支线 = 分形采样(seed ^ 0x4f1bbcdcull, wx + 120.0f, wz - 70.0f, 180.0f, 3);
        const float 峡谷主线强 = 线状强度(峡谷噪声, 0.012f, 0.052f);
        const float 峡谷支线强 = 线状强度(峡谷支线, 0.008f, 0.034f) * 0.80f;
        const float 峡谷线 = 峡谷主线强 > 峡谷支线强 ? 峡谷主线强 : 峡谷支线强;
        const float 河流噪声 = 分形采样(seed ^ 0x0f1e2d3cull, wx, wz, 300.0f, 3);
        const float 河流线 = 线状强度(河流噪声, 0.008f, 0.030f);
        //荒漠沙丘：定向起伏叠加噪声
        const float 沙丘 = 脊线采样(seed ^ 0x7f4a7c15ull, wx * 0.8f + wz * 0.25f, wz * 0.8f, 58.0f, 3);
        //冰原冰盖细节
        const float 冰盖细节 = 分形采样(seed ^ 0x6c8e9cf5ull, fx, fz, 70.0f, 2);

        //高度合成：平原基底 + 丘陵 + 山脉 + 高原 − 盆地 − 峡谷 − 河流
        const float 海平面 = 参数.地形海平面;
        float height = 参数.地形平原高度 + (大陆度 - 0.5f) * 3.0f;
        const float 丘陵 = 丘陵场 * (参数.地形丘陵高度 + 丘陵细节 * 4.0f);
        const float 山脉 = 山脉场 * (山脊 * 参数.地形山脉高度 * 1.05f
            - (1.0f - 山脊) * 参数.地形谷底深度 * 0.40f);
        const float 高原 = 高原场 * 参数.地形高原高度;
        //高原与荒漠压低细节，让顶部成片平坦、沙面顺滑
        const float 细节抑制 = 1.0f - 0.7f * 高原场 - 0.45f * 荒漠场;
        height += (丘陵 + 山脉) * 细节抑制 + 高原;
        //气候带地貌塑形
        height += 荒漠场 * (沙丘 * 5.0f - 1.2f);
        height += 苔原场 * ((分形采样(seed ^ 0x7d1f3a6bull, fx, fz, 80.0f, 2) - 0.5f) * 3.0f);
        height += 冰原场 * (5.0f + 冰盖细节 * 4.0f);
        //湿地：整体压低并出现浅水洼地（保留在海平面以上，避免被归入浅海）
        const float 湿地洼地 = 平滑阶梯(分形采样(seed ^ 0x2c1b3c6dull, fx, fz, 46.0f, 2), 0.34f, 0.66f);
        height -= 湿地场 * (0.8f + 湿地洼地 * 1.6f);
        //盆地：中心更深
        height -= 盆地场 * 参数.地形盆地深度 * (0.5f + 0.5f * 盆地细节);
        //峡谷下切（高山区减弱下切深度并柔化谷壁，避免陡直断崖）
        if (峡谷线 > 0.0f)
        {
            const float 峡谷强度 = 峡谷线 * (1.0f - 0.55f * 山脉场) * (1.0f - 0.35f * 高原场);
            const float 峡谷深度 = 峡谷强度 * 参数.地形峡谷深度;
            const float 台阶 = std::floor(峡谷深度 / 4.0f) * 4.0f;
            const float 混合深度 = 峡谷深度 * 0.80f + 台阶 * 0.20f;
            height -= 混合深度;
        }
        /*
        河流：河床压到海平面以下形成连续水面
        高山区减弱下切（河流高度因子），避免河道在陡峭山体上切出断崖式深沟。
        */
        if (河流线 > 0.0f)
        {
            const float 河流高度因子 = 1.0f - 平滑阶梯(height, 海平面 + 12.0f, 海平面 + 42.0f);
            const float 河道因子 = 河流线 * 河流高度因子;
            height -= 河道因子 * 参数.地形河流深度;
            const float 河床 = 海平面 - 1.0f;
            height = height * (1.0f - 河道因子) + 河床 * 河道因子;
        }
        //海洋：大陆度低处压成海底（浅滩向深海平滑过渡）
        const float 海洋因子 = 1.0f - 平滑阶梯(大陆度, 0.28f, 0.48f);
        if (海洋因子 > 0.0f)
        {
            const float 海底 = 海平面 - 参数.地形海底深度 * (0.5f + 0.5f * (1.0f - 大陆度));
            height = height * (1.0f - 海洋因子) + 海底 * 海洋因子;
        }
        //平原压平：地貌掩膜都很弱的核心区向「平原高度 ± 少量倾斜」平滑收敛
        const float 平原权重 = (1.0f - 平滑阶梯(丘陵场, 0.38f, 0.54f))
            * (1.0f - 平滑阶梯(河流线, 0.02f, 0.10f))
            * (1.0f - 平滑阶梯(峡谷线, 0.05f, 0.20f))
            * (1.0f - 平滑阶梯(盆地场, 0.30f, 0.55f))
            * (1.0f - 平滑阶梯(高原场, 0.20f, 0.45f))
            * (1.0f - 平滑阶梯(山脉场, 0.10f, 0.30f))
            * (1.0f - 湿地场) * (1.0f - 荒漠场) * (1.0f - 冰原场)
            * (1.0f - 海洋因子);
        if (平原权重 > 0.0f)
        {
            const float 平坦高度 = 参数.地形平原高度 + (大陆度 - 0.5f) * 1.2f;
            height = height * (1.0f - 平原权重) + 平坦高度 * 平原权重;
        }
        //钳制到高度范围
        height = 钳制(height, static_cast<float>(地形高度最小), static_cast<float>(地形高度最大));

        //海拔降温与近水增湿
        const float 海拔降温 = height > 海平面 ? (height - 海平面) * 0.0045f : 0.0f;
        const float 温度 = 钳制(温度基 - 海拔降温, 0.0f, 1.0f);
        const float 湿度 = 钳制(湿度基 + 河流线 * 0.35f + 海洋因子 * 0.15f, 0.0f, 1.0f);

        //组装结果
        地形列 column{};
        column.高度 = height;
        column.河流 = 河流线;
        column.大陆度 = 大陆度;
        column.温度 = 温度;
        column.湿度 = 湿度;
        column.类型 = 类型判定(参数, height, 山脉场, 山脊, 丘陵场, 高原场,
            盆地场, 峡谷线, 河流线, 荒漠场, 湿地场, 苔原场, 冰原场);
        return column;
    }

    std::int32_t 地形高度生成(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z)
    {
        const 地形列 column = 地形列生成(seed, world_x, world_z);
        return static_cast<std::int32_t>(std::lround(column.高度));
    }
}
