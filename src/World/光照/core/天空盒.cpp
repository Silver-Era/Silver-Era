#include "World/光照/天空盒.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <vector>

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "Foundation/资产路径/资产路径.h"

namespace SilverEra
{
    namespace
    {
        //等距柱状天空贴图尺寸（2:1 经纬展开）
        constexpr std::uint32_t 贴图宽 = 1024;
        constexpr std::uint32_t 贴图高 = 512;
        //圆周率
        constexpr float 圆周率 = 3.14159265358979f;

        //颜色钳制
        float 钳制(float value, float low, float high)
        {
            return value < low ? low : (value > high ? high : value);
        }

        //平滑阶跃
        float 平滑阶跃(float edge0, float edge1, float x)
        {
            if (!(edge1 > edge0))
                return x >= edge1 ? 1.0f : 0.0f;
            const float t = 钳制((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        }

        //三维整数哈希（值噪声基元）
        float 哈希3(int x, int y, int z)
        {
            std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u
                + static_cast<std::uint32_t>(y) * 668265263u
                + static_cast<std::uint32_t>(z) * 2147483647u;
            h = (h ^ (h >> 13u)) * 1274126177u;
            h ^= h >> 16u;
            return static_cast<float>(h & 0xFFFFu) / 65535.0f;
        }

        //三维值噪声（三线性 + 平滑插值）
        float 值噪声(float x, float y, float z)
        {
            const int ix = static_cast<int>(std::floor(x));
            const int iy = static_cast<int>(std::floor(y));
            const int iz = static_cast<int>(std::floor(z));
            const float fx = x - static_cast<float>(ix);
            const float fy = y - static_cast<float>(iy);
            const float fz = z - static_cast<float>(iz);
            const float ux = fx * fx * (3.0f - 2.0f * fx);
            const float uy = fy * fy * (3.0f - 2.0f * fy);
            const float uz = fz * fz * (3.0f - 2.0f * fz);
            const float c000 = 哈希3(ix, iy, iz);
            const float c100 = 哈希3(ix + 1, iy, iz);
            const float c010 = 哈希3(ix, iy + 1, iz);
            const float c110 = 哈希3(ix + 1, iy + 1, iz);
            const float c001 = 哈希3(ix, iy, iz + 1);
            const float c101 = 哈希3(ix + 1, iy, iz + 1);
            const float c011 = 哈希3(ix, iy + 1, iz + 1);
            const float c111 = 哈希3(ix + 1, iy + 1, iz + 1);
            const float x00 = c000 + (c100 - c000) * ux;
            const float x10 = c010 + (c110 - c010) * ux;
            const float x01 = c001 + (c101 - c001) * ux;
            const float x11 = c011 + (c111 - c011) * ux;
            const float y0 = x00 + (x10 - x00) * uy;
            const float y1 = x01 + (x11 - x01) * uy;
            return y0 + (y1 - y0) * uz;
        }

        //分形噪声（四倍频）
        float 分形噪声(float x, float y, float z, int 倍频数)
        {
            float 累计 = 0.0f;
            float 幅度 = 0.55f;
            float 归一 = 0.0f;
            for (int 层 = 0; 层 < 倍频数; ++层)
            {
                累计 += 值噪声(x, y, z) * 幅度;
                归一 += 幅度;
                x = x * 2.03f + 13.7f;
                y = y * 2.03f + 7.1f;
                z = z * 2.03f + 5.3f;
                幅度 *= 0.5f;
            }
            return 归一 > 0.0f ? 累计 / 归一 : 0.0f;
        }

        //时段配色
        struct 天空配色
        {
            float 天顶[3];
            float 地平[3];
            float 地面[3];
            float 云亮[3];
            float 云暗[3];
            float 日轮[3];
            float 太阳方向[3];
            float 星点;
        };

        天空配色 配色获取(天空时段 时段)
        {
            天空配色 色{};
            if (时段 == 天空时段::白天)
            {
                色.天顶[0] = 0.06f; 色.天顶[1] = 0.32f; 色.天顶[2] = 0.90f;
                色.地平[0] = 0.48f; 色.地平[1] = 0.78f; 色.地平[2] = 1.00f;
                色.地面[0] = 0.40f; 色.地面[1] = 0.60f; 色.地面[2] = 0.82f;
                色.云亮[0] = 1.00f; 色.云亮[1] = 1.00f; 色.云亮[2] = 1.00f;
                色.云暗[0] = 0.80f; 色.云暗[1] = 0.88f; 色.云暗[2] = 1.00f;
                色.日轮[0] = 1.00f; 色.日轮[1] = 0.95f; 色.日轮[2] = 0.82f;
                色.太阳方向[0] = 0.38f; 色.太阳方向[1] = 0.52f; 色.太阳方向[2] = 0.76f;
                色.星点 = 0.0f;
            }
            else if (时段 == 天空时段::黄昏)
            {
                色.天顶[0] = 0.22f; 色.天顶[1] = 0.26f; 色.天顶[2] = 0.58f;
                色.地平[0] = 1.00f; 色.地平[1] = 0.58f; 色.地平[2] = 0.36f;
                色.地面[0] = 0.38f; 色.地面[1] = 0.26f; 色.地面[2] = 0.36f;
                色.云亮[0] = 1.00f; 色.云亮[1] = 0.78f; 色.云亮[2] = 0.62f;
                色.云暗[0] = 0.56f; 色.云暗[1] = 0.40f; 色.云暗[2] = 0.56f;
                色.日轮[0] = 1.00f; 色.日轮[1] = 0.62f; 色.日轮[2] = 0.32f;
                色.太阳方向[0] = 0.52f; 色.太阳方向[1] = 0.16f; 色.太阳方向[2] = 0.84f;
                色.星点 = 0.0f;
            }
            else
            {
                色.天顶[0] = 0.015f; 色.天顶[1] = 0.030f; 色.天顶[2] = 0.10f;
                色.地平[0] = 0.08f; 色.地平[1] = 0.14f; 色.地平[2] = 0.30f;
                色.地面[0] = 0.03f; 色.地面[1] = 0.05f; 色.地面[2] = 0.10f;
                色.云亮[0] = 0.24f; 色.云亮[1] = 0.29f; 色.云亮[2] = 0.46f;
                色.云暗[0] = 0.10f; 色.云暗[1] = 0.13f; 色.云暗[2] = 0.24f;
                色.日轮[0] = 0.85f; 色.日轮[1] = 0.92f; 色.日轮[2] = 1.00f;
                色.太阳方向[0] = 0.38f; 色.太阳方向[1] = 0.52f; 色.太阳方向[2] = 0.76f;
                色.星点 = 1.0f;
            }
            //太阳方向归一化
            const float 长度 = std::sqrt(色.太阳方向[0] * 色.太阳方向[0]
                + 色.太阳方向[1] * 色.太阳方向[1]
                + 色.太阳方向[2] * 色.太阳方向[2]);
            if (长度 > 0.0001f)
            {
                色.太阳方向[0] /= 长度;
                色.太阳方向[1] /= 长度;
                色.太阳方向[2] /= 长度;
            }
            return 色;
        }

        //按方向计算天空像素颜色
        void 天空像素计算(const 天空配色& 色, const float 方向[3], bool 夜晚, float 结果[3])
        {
            const float 高度 = 方向[1];
            if (高度 >= 0.0f)
            {
                //天空渐变：天顶到地平线
                const float 渐变 = std::pow(钳制(高度, 0.0f, 1.0f), 0.55f);
                for (int 分量 = 0; 分量 < 3; ++分量)
                    结果[分量] = 色.地平[分量] + (色.天顶[分量] - 色.地平[分量]) * 渐变;
                //太阳/月亮光晕与日轮
                const float 点积 = 方向[0] * 色.太阳方向[0] + 方向[1] * 色.太阳方向[1]
                    + 方向[2] * 色.太阳方向[2];
                if (点积 > 0.0f)
                {
                    const float 光晕 = std::pow(点积, 10.0f) * 0.20f
                        + std::pow(点积, 90.0f) * 0.55f;
                    const float 日轮 = std::pow(点积, 900.0f) * (夜晚 ? 1.2f : 1.8f);
                    for (int 分量 = 0; 分量 < 3; ++分量)
                        结果[分量] += 色.日轮[分量] * (光晕 + 日轮);
                }
                //云层：方向域 fBm + 低空淡出
                const float 云淡出 = 平滑阶跃(0.02f, 0.16f, 高度);
                if (云淡出 > 0.0f)
                {
                    const float 扰动 = 分形噪声(方向[0] * 1.4f + 3.1f, 方向[1] * 1.4f + 1.7f,
                        方向[2] * 1.4f + 5.3f, 2);
                    const float 主体 = 分形噪声(方向[0] * 2.4f + 扰动 * 0.9f,
                        方向[1] * 2.4f + 9.2f, 方向[2] * 2.4f + 扰动 * 0.7f, 4);
                    const float 细节 = 分形噪声(方向[0] * 6.5f + 2.3f,
                        方向[1] * 6.5f + 4.1f, 方向[2] * 6.5f + 8.7f, 3);
                    /*
                    云值实测均值约 0.50、标准差约 0.09；
                    阈值取在均值上方（0.44 起映射），使天空约四成为清晰白云、其余保持纯净蓝天。
                    */
                    const float 云值 = 主体 * 0.72f + 细节 * 0.28f;
                    const float 云归一 = 钳制((云值 - 0.44f) / 0.14f, 0.0f, 1.0f);
                    const float 云掩码 = 平滑阶跃(0.42f, 0.72f, 云归一) * 云淡出;
                    if (云掩码 > 0.0f)
                    {
                        //云体明暗：云值高处更亮
                        const float 明暗 = 平滑阶跃(0.52f, 0.92f, 云归一);
                        for (int 分量 = 0; 分量 < 3; ++分量)
                        {
                            const float 云色 = 色.云暗[分量]
                                + (色.云亮[分量] - 色.云暗[分量]) * 明暗;
                            结果[分量] += (云色 - 结果[分量]) * 云掩码 * 0.94f;
                        }
                    }
                }
                //夜空星点：高频哈希稀疏亮点
                if (色.星点 > 0.0f && 高度 > 0.08f)
                {
                    const float 星格x = 方向[0] * 90.0f;
                    const float 星格y = 方向[1] * 90.0f;
                    const float 星格z = 方向[2] * 90.0f;
                    const float 星值 = 哈希3(static_cast<int>(std::floor(星格x)),
                        static_cast<int>(std::floor(星格y)),
                        static_cast<int>(std::floor(星格z)));
                    if (星值 > 0.992f)
                    {
                        const float 亮 = (星值 - 0.992f) / 0.008f;
                        for (int 分量 = 0; 分量 < 3; ++分量)
                            结果[分量] += 亮 * 0.85f * 色.星点;
                    }
                }
            }
            else
            {
                //地平线以下：地面/远景底色
                const float 渐变 = 平滑阶跃(0.0f, 0.5f, -高度);
                for (int 分量 = 0; 分量 < 3; ++分量)
                    结果[分量] = 色.地平[分量] + (色.地面[分量] - 色.地平[分量]) * 渐变;
            }
        }
    }

    天空时段 天空时段判定(float hour)
    {
        //时刻回绕到 0..24
        const float 时刻 = hour - std::floor(hour / 24.0f) * 24.0f;
        if (时刻 < 5.0f || 时刻 >= 19.0f)
            return 天空时段::夜晚;
        if (时刻 < 8.0f || 时刻 >= 16.0f)
            return 天空时段::黄昏;
        return 天空时段::白天;
    }

    bool 天空穹顶贴图创建(SilverEngine::Renderer& renderer, 天空时段 时段, std::uint64_t& 输出句柄)
    {
        输出句柄 = 0;
        /*
        外部离线贴图优先：assets/sky 下存在对应 PNG/JPG（2:1 等距柱状）时直接加载，
        缺失或解码失败时回退到程序化生成，保证无外部资产也能正常显示天空。
        */
        const char* 外部文件名 = 时段 == 天空时段::白天 ? "sky_day.png"
            : (时段 == 天空时段::黄昏 ? "sky_dusk.png" : "sky_night.png");
        {
            const std::string 外部路径 = 路径文本(资产路径(std::filesystem::path(u8"sky") / 外部文件名));
            if (renderer.resource().texture_load_file(输出句柄, 外部路径))
            {
                SilverEngine::logger.info("天空穹顶：已加载外部贴图 {}（{}）", 外部文件名, 外部路径);
                return true;
            }
            输出句柄 = 0;
        }
        const 天空配色 色 = 配色获取(时段);
        const bool 夜晚 = 时段 == 天空时段::夜晚;
        //等距柱状投影：横向经度 -π..π，纵向纬度 +π/2（顶空）..-π/2（地面）
        std::vector<std::uint8_t> 像素(static_cast<std::size_t>(贴图宽) * 贴图高 * 4u, 0);
        for (std::uint32_t y = 0; y < 贴图高; ++y)
        {
            const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(贴图高);
            const float 纬度 = (0.5f - v) * 圆周率;
            const float 纬度余弦 = std::cos(纬度);
            const float 纬度正弦 = std::sin(纬度);
            for (std::uint32_t x = 0; x < 贴图宽; ++x)
            {
                const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(贴图宽);
                const float 经度 = (u - 0.5f) * 2.0f * 圆周率;
                const float 方向[3] = { 纬度余弦 * std::sin(经度), 纬度正弦,
                    纬度余弦 * std::cos(经度) };
                float 结果[3] = {};
                天空像素计算(色, 方向, 夜晚, 结果);
                std::uint8_t* 目标 = 像素.data()
                    + (static_cast<std::size_t>(y) * 贴图宽 + x) * 4u;
                for (int 分量 = 0; 分量 < 3; ++分量)
                    目标[分量] = static_cast<std::uint8_t>(钳制(结果[分量], 0.0f, 1.0f) * 255.0f + 0.5f);
                目标[3] = 255u;
            }
        }
        if (!renderer.resource().texture_load(输出句柄, 像素.data(), 贴图宽, 贴图高))
        {
            SilverEngine::logger.warn("天空穹顶：贴图创建失败");
            输出句柄 = 0;
            return false;
        }
        return true;
    }
}
