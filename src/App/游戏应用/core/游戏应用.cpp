#include "App/游戏应用/游戏应用.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <new>
#include <string>
#include <system_error>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
#include "Engine/EngineFoundation/src/time/Timer/计时器.h"
#include "Engine/EngineFoundation/src/loader/assets/Fbx_Loader/fbx加载器.h"
//平台窗口（原生窗口句柄供鼠标相对模式使用）
#include "Engine/EngineSystem/src/platform/平台窗口.h"
#include "Engine/EngineSystem/common/runtime/逻辑帧.h"
#include "Engine/EngineRenderer/src/render/Asset/渲染fbx加载.h"
//演员调色板容量与骨骼上限契约
#include "Engine/EngineRenderer/src/render/Animation/动画数据.h"
//动作采样与姿态构建（用于重定向后再写调色板）
#include "Engine/EngineRenderer/src/render/Animation/动画应用.h"
//骨骼四元数运算（重定向偏移组合）
#include "Engine/EngineSystem/src/world/skeleton/Common/骨骼数学.h"
#include "Engine/EngineRenderer/src/render/Pipeline/材质数据.h"
#include "Gameplay/资源/资源交互.h"
#include "Gameplay/资源/资源点.h"
#include "Gameplay/物品/初始物资.h"
#include "World/地形/地形生成.h"
#include "World/地形/生物群系.h"
#include "World/光照/天空盒.h"
#include "Foundation/资产路径/资产路径.h"
#include "Foundation/玩法参数/玩法参数.h"
#include "Presentation/外观/外观配置.h"
#include "World/对象/演员.h"
#include "App/模块/游戏模块.h"

namespace SilverEra
{
    namespace
    {
        /*
        裁剪动作尾段停顿
        部分动作（如截短后的疾跑）关键帧已只保留前段，但 FBX 时长仍为原始长度，
        加载后尾部是重复末帧的静止保持；按轨道尾段重复值计算真实运动结束时间并裁剪，
        避免循环播放时在末帧长时间停顿。无尾段停顿的动作不受影响。
        */
        void 动作片段裁剪尾段停顿(SilverEngine::Animation_Clip& 片段)
        {
            //空片段或非法时长直接返回
            if (片段.tracks.empty() || !(片段.duration > 0.0f))
                return;
            float 有效结束 = 0.0f;
            bool 有运动轨道 = false;
            for (const SilverEngine::Animation_Track& 轨道 : 片段.tracks)
            {
                //单关键帧轨道不参与判定
                if (轨道.keys.size() < 2)
                    continue;
                const SilverEngine::Animation_Key& 末帧 = 轨道.keys.back();
                //从末尾向前找最后一个与末帧不同的关键帧
                std::size_t 最后变化 = 轨道.keys.size();
                for (std::size_t i = 轨道.keys.size() - 1; i > 0; --i)
                {
                    const SilverEngine::Animation_Key& 键 = 轨道.keys[i - 1];
                    bool 相同 = true;
                    for (int 分量 = 0; 分量 < 4; ++分量)
                    {
                        if (std::abs(键.value[分量] - 末帧.value[分量]) > 1e-4f)
                        {
                            相同 = false;
                            break;
                        }
                    }
                    if (!相同)
                    {
                        最后变化 = i - 1;
                        break;
                    }
                }
                //全程恒定轨道跳过
                if (最后变化 >= 轨道.keys.size())
                    continue;
                有运动轨道 = true;
                //末帧之前仍在变化：无尾段停顿，保持原时长
                if (最后变化 + 1 >= 轨道.keys.size() - 1)
                {
                    有效结束 = 片段.duration;
                    break;
                }
                //尾段从末帧首次重复出现开始，该时刻即真实运动结束
                const float 保持起点 = 轨道.keys[最后变化 + 1].time;
                if (保持起点 > 有效结束)
                    有效结束 = 保持起点;
            }
            //没有可判定的运动或没有明显停顿不裁剪（至少 0.05 秒）
            if (!有运动轨道 || 有效结束 <= 0.0f || 有效结束 >= 片段.duration - 0.05f)
                return;
            //裁掉超过有效结束的关键帧，保持片段时长覆盖全部关键帧
            for (SilverEngine::Animation_Track& 轨道 : 片段.tracks)
            {
                while (轨道.keys.size() > 1 && 轨道.keys.back().time > 有效结束 + 1e-4f)
                    轨道.keys.pop_back();
            }
            片段.duration = 有效结束;
        }

        /*
        蒙皮网格清洗构建
        从 FBX 资产合并全部蒙皮图元，剔除横跨两脚中线且低于脚踝的连桥三角面
        （模型原始网格自带 25 个跨脚面，表现为两鞋之间一条黑杠），再创建蒙皮网格资源。
        骨骼数 > 0 时成功返回真并写出是否蒙皮 / 骨骼数；资产无蒙皮数据时返回假由调用方回落原生加载。
        */
        bool 蒙皮网格清洗构建(SilverEngine::Renderer& renderer, const std::string& 路径,
            SilverEngine::Mesh_Handle& 网格输出, bool* 蒙皮输出, std::uint32_t* 骨骼数输出,
            float 渲染最小[3], float 渲染最大[3],
            std::vector<std::string>* 材质名输出 = nullptr)
        {
            SilverEngine::Fbx_Asset 资产{};
            SilverEngine::Fbx_Load_Options 选项{};
            if (!SilverEngine::Fbx_Loader::load_file(路径, 资产, 选项))
                return false;

            //合并全部蒙皮图元（记录每三角形材质槽，供分段绘制）
            SilverEngine::Skinned_Mesh_Data 数据{};
            std::vector<std::uint32_t> 原索引;
            std::vector<std::uint32_t> 原材质;
            for (const SilverEngine::Fbx_Mesh& 网格项 : 资产.meshes)
            {
                for (const SilverEngine::Fbx_Primitive& 图元 : 网格项.primitives)
                {
                    //跳过非蒙皮图元
                    if (图元.skinned_vertices.empty())
                        continue;
                    const std::uint32_t 基址 = static_cast<std::uint32_t>(数据.vertices.size());
                    数据.vertices.insert(数据.vertices.end(),
                        图元.skinned_vertices.begin(), 图元.skinned_vertices.end());
                    //材质槽（无材质按 0）
                    const std::uint32_t 材质槽 = 图元.material >= 0
                        ? static_cast<std::uint32_t>(图元.material) : 0u;
                    for (std::size_t 起 = 0; 起 + 2 < 图元.data.indices.size(); 起 += 3)
                    {
                        原索引.push_back(图元.data.indices[起] + 基址);
                        原索引.push_back(图元.data.indices[起 + 1] + 基址);
                        原索引.push_back(图元.data.indices[起 + 2] + 基址);
                        原材质.push_back(材质槽);
                    }
                }
            }
            //无蒙皮顶点直接失败
            if (数据.vertices.empty())
                return false;

            //脚部骨骼在网格空间的位置：逆绑定矩阵求逆后的平移列（兼容 Mixamo 与 VRM 命名）
            bool 有脚 = false;
            float 左脚x = 0.0f, 左脚y = 0.0f, 右脚x = 0.0f, 右脚y = 0.0f;
            for (const SilverEngine::Fbx_Bone& 骨 : 资产.bones)
            {
                //只取左右脚骨骼
                const bool 左脚 = 骨.name == "mixamorig:LeftFoot" || 骨.name == "J_Bip_L_Foot";
                const bool 右脚 = 骨.name == "mixamorig:RightFoot" || 骨.name == "J_Bip_R_Foot";
                if (!左脚 && !右脚)
                    continue;
                float 逆矩阵[16] = {};
                if (!SilverEngine::detail::bone_matrix_inverse(骨.inverse_bind, 逆矩阵))
                    continue;
                if (左脚)
                {
                    左脚x = 逆矩阵[12];
                    左脚y = 逆矩阵[13];
                }
                else
                {
                    右脚x = 逆矩阵[12];
                    右脚y = 逆矩阵[13];
                }
                有脚 = true;
            }

            //过滤跨两脚中线且低于脚踝的连桥三角面（与 Unity 侧清洗口径一致）
            std::vector<std::uint32_t> 保留索引;
            保留索引.reserve(原索引.size());
            std::vector<std::uint32_t> 保留材质;
            保留材质.reserve(原材质.size());
            std::size_t 剔除数 = 0;
            for (std::size_t 三角形 = 0; 三角形 * 3 + 2 < 原索引.size(); ++三角形)
            {
                const std::size_t 起 = 三角形 * 3;
                if (有脚)
                {
                    const float 中线x = (左脚x + 右脚x) * 0.5f;
                    const float 半间距 = std::abs(左脚x - 右脚x) * 0.5f;
                    const float 脚踝y = std::min(左脚y, 右脚y);
                    const float 边距 = 半间距 * 0.2f;
                    const SilverEngine::Skinned_Vertex& a = 数据.vertices[原索引[起]];
                    const SilverEngine::Skinned_Vertex& b = 数据.vertices[原索引[起 + 1]];
                    const SilverEngine::Skinned_Vertex& c = 数据.vertices[原索引[起 + 2]];
                    //三顶点都在脚踝以下才可能是连桥
                    const bool 踝下 = a.position[1] <= 脚踝y + 0.02f
                        && b.position[1] <= 脚踝y + 0.02f
                        && c.position[1] <= 脚踝y + 0.02f;
                    if (踝下)
                    {
                        const float 最小x = std::min(std::min(a.position[0], b.position[0]), c.position[0]);
                        const float 最大x = std::max(std::max(a.position[0], b.position[0]), c.position[0]);
                        //横跨中线两侧的判为连桥，剔除
                        if (最小x < 中线x - 边距 && 最大x > 中线x + 边距)
                        {
                            ++剔除数;
                            continue;
                        }
                    }
                }
                保留索引.push_back(原索引[起]);
                保留索引.push_back(原索引[起 + 1]);
                保留索引.push_back(原索引[起 + 2]);
                保留材质.push_back(原材质[三角形]);
            }
            数据.indices = std::move(保留索引);

            /*
            绑定姿态渲染包围盒：按引擎蒙皮公式求真实渲染范围
            蒙皮矩阵 = 骨骼绑定世界矩阵 × 逆绑定矩阵，顶点位置按四槽权重混合；
            兼容单位换算写在 bind_scale（旧模型 100 倍）或写在 inverse_bind（新模型）两种导出方式。
            */
            if (!资产.bones.empty() && 渲染最小 != nullptr && 渲染最大 != nullptr)
            {
                const std::size_t 骨数 = 资产.bones.size();
                std::vector<std::array<float, 16>> 骨世界(骨数);
                for (std::size_t 骨 = 0; 骨 < 骨数; ++骨)
                {
                    SilverEngine::detail::bone_matrix_from_transform(资产.bones[骨].bind_translation,
                        资产.bones[骨].bind_rotation, 资产.bones[骨].bind_scale, 骨世界[骨].data());
                    const int32_t 父 = 资产.bones[骨].parent;
                    //有父骨则合成父世界矩阵
                    if (父 >= 0 && static_cast<std::size_t>(父) < 骨)
                    {
                        float 合成[16] = {};
                        SilverEngine::detail::bone_matrix_multiply(
                            骨世界[static_cast<std::size_t>(父)].data(), 骨世界[骨].data(), 合成);
                        for (std::size_t 项 = 0; 项 < 16; ++项)
                            骨世界[骨][项] = 合成[项];
                    }
                }
                std::vector<std::array<float, 16>> 蒙皮矩阵(骨数);
                for (std::size_t 骨 = 0; 骨 < 骨数; ++骨)
                    SilverEngine::detail::bone_matrix_multiply(骨世界[骨].data(),
                        资产.bones[骨].inverse_bind, 蒙皮矩阵[骨].data());
                for (std::size_t 轴 = 0; 轴 < 3; ++轴)
                {
                    渲染最小[轴] = 1e30f;
                    渲染最大[轴] = -1e30f;
                }
                for (const SilverEngine::Skinned_Vertex& 顶点 : 数据.vertices)
                {
                    float 坐标[3] = { 0.0f, 0.0f, 0.0f };
                    float 权重和 = 0.0f;
                    for (std::size_t 槽 = 0; 槽 < 4; ++槽)
                    {
                        const std::uint16_t 权重 = 顶点.weight[槽];
                        const std::uint16_t 关节 = 顶点.joint[槽];
                        //零权重或关节越界跳过
                        if (权重 == 0 || 关节 >= 骨数)
                            continue;
                        const float 权值 = static_cast<float>(权重);
                        const float* 矩阵 = 蒙皮矩阵[关节].data();
                        const float x = 顶点.position[0];
                        const float y = 顶点.position[1];
                        const float z = 顶点.position[2];
                        const float 变换后[3] = {
                            矩阵[0] * x + 矩阵[4] * y + 矩阵[8] * z + 矩阵[12],
                            矩阵[1] * x + 矩阵[5] * y + 矩阵[9] * z + 矩阵[13],
                            矩阵[2] * x + 矩阵[6] * y + 矩阵[10] * z + 矩阵[14] };
                        for (std::size_t 轴 = 0; 轴 < 3; ++轴)
                            坐标[轴] += 变换后[轴] * 权值;
                        权重和 += 权值;
                    }
                    //无有效权重按顶点原位置兜底
                    if (权重和 <= 0.0f)
                        for (std::size_t 轴 = 0; 轴 < 3; ++轴)
                            坐标[轴] = 顶点.position[轴];
                    else
                        for (std::size_t 轴 = 0; 轴 < 3; ++轴)
                            坐标[轴] /= 权重和;
                    for (std::size_t 轴 = 0; 轴 < 3; ++轴)
                    {
                        渲染最小[轴] = std::min(渲染最小[轴], 坐标[轴]);
                        渲染最大[轴] = std::max(渲染最大[轴], 坐标[轴]);
                    }
                }
            }

            //按材质槽把连续三角形合并为分段（多材质模型各段使用各自材质）
            const std::uint32_t 骨骼数 = static_cast<std::uint32_t>(资产.bones.size());
            std::vector<SilverEngine::Mesh_Section> 分段集合;
            for (std::size_t 三角形 = 0; 三角形 < 保留材质.size(); ++三角形)
            {
                //与上一段材质不同则新开分段
                if (分段集合.empty() || 分段集合.back().material != 保留材质[三角形])
                {
                    SilverEngine::Mesh_Section 分段{};
                    分段.first_index = static_cast<std::uint32_t>(三角形 * 3u);
                    分段.index_count = 0;
                    分段.material = 保留材质[三角形];
                    分段集合.push_back(分段);
                }
                分段集合.back().index_count += 3u;
            }
            if (分段集合.empty())
                return false;
            if (!renderer.resource().mesh_load_skinned_sections(网格输出, 数据,
                分段集合.data(), static_cast<std::uint32_t>(分段集合.size()), 骨骼数))
                return false;

            //材质名（按材质槽顺序输出，供贴图映射）
            if (材质名输出 != nullptr)
            {
                材质名输出->clear();
                for (const SilverEngine::Fbx_Material& 材质项 : 资产.materials)
                    材质名输出->push_back(材质项.name);
            }
            SilverEngine::logger.info("玩家模型：网格清洗剔除连桥三角面 {} 个，保留 {} 个，分段 {}",
                剔除数, 数据.indices.size() / 3u, 分段集合.size());
            if (蒙皮输出 != nullptr)
                *蒙皮输出 = true;
            if (骨骼数输出 != nullptr)
                *骨骼数输出 = 骨骼数;
            return true;
        }

        //按地形类型取区块主色（雪线以上向雪色过渡）
        void 地形颜色获取(地形类型 type, std::int32_t surface_height, float out[4])
        {
            switch (type)
            {
            case 地形类型::海洋:
            {
                const SilverEngine::Ui_Color c = 外观颜色("地形.色.海洋", 0.06f, 0.16f, 0.24f, 1.0f);
                out[0] = c.r; out[1] = c.g; out[2] = c.b; out[3] = 1.0f;
                break;
            }
            case 地形类型::浅海:
            {
                const SilverEngine::Ui_Color c = 外观颜色("地形.色.浅海", 0.12f, 0.34f, 0.42f, 1.0f);
                out[0] = c.r; out[1] = c.g; out[2] = c.b; out[3] = 1.0f;
                break;
            }
            case 地形类型::沙滩:
            {
                const SilverEngine::Ui_Color c = 外观颜色("地形.色.沙滩", 0.80f, 0.74f, 0.52f, 1.0f);
                out[0] = c.r; out[1] = c.g; out[2] = c.b; out[3] = 1.0f;
                break;
            }
            case 地形类型::平原:
            {
                const SilverEngine::Ui_Color c = 外观颜色("地形.色.平原", 0.36f, 0.60f, 0.28f, 1.0f);
                out[0] = c.r; out[1] = c.g; out[2] = c.b; out[3] = 1.0f;
                break;
            }
            case 地形类型::丘陵:
            {
                const SilverEngine::Ui_Color c = 外观颜色("地形.色.丘陵", 0.30f, 0.50f, 0.24f, 1.0f);
                out[0] = c.r; out[1] = c.g; out[2] = c.b; out[3] = 1.0f;
                break;
            }
            case 地形类型::山地:
            {
                const SilverEngine::Ui_Color c = 外观颜色("地形.色.山地", 0.36f, 0.40f, 0.30f, 1.0f);
                out[0] = c.r; out[1] = c.g; out[2] = c.b; out[3] = 1.0f;
                break;
            }
            case 地形类型::高山:
            {
                const SilverEngine::Ui_Color c = 外观颜色("地形.色.高山", 0.42f, 0.42f, 0.44f, 1.0f);
                out[0] = c.r; out[1] = c.g; out[2] = c.b; out[3] = 1.0f;
                break;
            }
            case 地形类型::雪峰:
            {
                const SilverEngine::Ui_Color c = 外观颜色("地形.色.雪峰", 0.94f, 0.95f, 0.98f, 1.0f);
                out[0] = c.r; out[1] = c.g; out[2] = c.b; out[3] = 1.0f;
                break;
            }
            case 地形类型::盆地:
            {
                const SilverEngine::Ui_Color c = 外观颜色("地形.色.盆地", 0.30f, 0.44f, 0.26f, 1.0f);
                out[0] = c.r; out[1] = c.g; out[2] = c.b; out[3] = 1.0f;
                break;
            }
            case 地形类型::深谷:
            {
                const SilverEngine::Ui_Color c = 外观颜色("地形.色.深谷", 0.26f, 0.30f, 0.28f, 1.0f);
                out[0] = c.r; out[1] = c.g; out[2] = c.b; out[3] = 1.0f;
                break;
            }
            case 地形类型::河谷:
            {
                const SilverEngine::Ui_Color c = 外观颜色("地形.色.河谷", 0.34f, 0.52f, 0.34f, 1.0f);
                out[0] = c.r; out[1] = c.g; out[2] = c.b; out[3] = 1.0f;
                break;
            }
            case 地形类型::高原:
            {
                const SilverEngine::Ui_Color c = 外观颜色("地形.色.高原", 0.50f, 0.48f, 0.34f, 1.0f);
                out[0] = c.r; out[1] = c.g; out[2] = c.b; out[3] = 1.0f;
                break;
            }
            case 地形类型::荒漠:
            {
                const SilverEngine::Ui_Color c = 外观颜色("地形.色.荒漠", 0.78f, 0.66f, 0.42f, 1.0f);
                out[0] = c.r; out[1] = c.g; out[2] = c.b; out[3] = 1.0f;
                break;
            }
            case 地形类型::湿地:
            {
                const SilverEngine::Ui_Color c = 外观颜色("地形.色.湿地", 0.26f, 0.44f, 0.32f, 1.0f);
                out[0] = c.r; out[1] = c.g; out[2] = c.b; out[3] = 1.0f;
                break;
            }
            case 地形类型::苔原:
            {
                const SilverEngine::Ui_Color c = 外观颜色("地形.色.苔原", 0.46f, 0.52f, 0.42f, 1.0f);
                out[0] = c.r; out[1] = c.g; out[2] = c.b; out[3] = 1.0f;
                break;
            }
            case 地形类型::冰原:
            {
                const SilverEngine::Ui_Color c = 外观颜色("地形.色.冰原", 0.78f, 0.88f, 0.94f, 1.0f);
                out[0] = c.r; out[1] = c.g; out[2] = c.b; out[3] = 1.0f;
                break;
            }
            }
            //雪线：高于阈值的区块向雪色过渡（外观可配）
            const float 雪线 = 外观数值("地形.雪线高度", 44.0f);
            const float 过渡 = 外观数值("地形.雪线过渡", 8.0f);
            const float t = (static_cast<float>(surface_height) - 雪线)
                / (过渡 > 0.01f ? 过渡 : 0.01f);
            if (!(t > 0.0f))
                return;
            const float k = t > 1.0f ? 1.0f : t;
            const SilverEngine::Ui_Color 雪色 = 外观颜色("地形.雪色",
                0.94f, 0.95f, 0.98f, 1.0f);
            out[0] += (雪色.r - out[0]) * k;
            out[1] += (雪色.g - out[1]) * k;
            out[2] += (雪色.b - out[2]) * k;
        }

        /*
        区块平滑配色
        在区块内均匀采样 4×4 个地形列并对其颜色求平均，使相邻区块颜色渐变而非按中心点硬切；
        同时把雪线过渡、气候带与地貌过渡自然混入区块主色。
        */
        void 区块颜色计算(std::uint64_t seed, const 区块坐标& key, float out[4])
        {
            out[0] = 0.0f;
            out[1] = 0.0f;
            out[2] = 0.0f;
            out[3] = 1.0f;
            const std::int32_t origin_x = key.x * 区块边长;
            const std::int32_t origin_z = key.z * 区块边长;
            //4×4 采样点（区块内均匀分布）
            const std::int32_t 偏移[4] = { 2, 6, 10, 14 };
            float 累计[3] = { 0.0f, 0.0f, 0.0f };
            std::int32_t 数量 = 0;
            for (std::int32_t j = 0; j < 4; ++j)
                for (std::int32_t i = 0; i < 4; ++i)
                {
                    const 地形列 column = 地形列生成(seed, origin_x + 偏移[i], origin_z + 偏移[j]);
                    float 样本色[4] = {};
                    地形颜色获取(column.类型,
                        static_cast<std::int32_t>(std::lround(column.高度)), 样本色);
                    累计[0] += 样本色[0];
                    累计[1] += 样本色[1];
                    累计[2] += 样本色[2];
                    ++数量;
                }
            if (数量 > 0)
            {
                out[0] = 累计[0] / static_cast<float>(数量);
                out[1] = 累计[1] / static_cast<float>(数量);
                out[2] = 累计[2] / static_cast<float>(数量);
            }
        }

        //地貌贴图类别：0 草地 / 1 土壤 / 2 岩石 / 3 沙地 / 4 雪地
        int 地貌贴图类别(地形类型 类型, float 高度, float 雪线)
        {
            if (高度 >= 雪线)
                return 4;
            switch (类型)
            {
            case 地形类型::雪峰:
            case 地形类型::冰原:
                return 4;
            case 地形类型::沙滩:
            case 地形类型::荒漠:
                return 3;
            case 地形类型::山地:
            case 地形类型::高山:
            case 地形类型::深谷:
                return 2;
            case 地形类型::高原:
                return 1;
            default:
                return 0;
            }
        }

        /*
        区块主导地貌类别
        与区块平滑配色同口径采样 4×4 个地形列，按多数票选出该区块使用的地表贴图类别；
        同票时按「雪 > 岩石 > 沙 > 土 > 草」的优先级取更有辨识度的地貌。
        */
        int 区块地貌类别计算(std::uint64_t seed, const 区块坐标& key, float 雪线)
        {
            const std::int32_t origin_x = key.x * 区块边长;
            const std::int32_t origin_z = key.z * 区块边长;
            const std::int32_t 偏移[4] = { 2, 6, 10, 14 };
            int 计数[5] = { 0, 0, 0, 0, 0 };
            for (std::int32_t j = 0; j < 4; ++j)
                for (std::int32_t i = 0; i < 4; ++i)
                {
                    const 地形列 column = 地形列生成(seed, origin_x + 偏移[i], origin_z + 偏移[j]);
                    const int 类别 = 地貌贴图类别(column.类型, column.高度, 雪线);
                    ++计数[类别];
                }
            int 最佳 = 0;
            for (int 类 = 1; 类 < 5; ++类)
                if (计数[类] >= 计数[最佳])
                    最佳 = 类;
            return 最佳;
        }

        //世界重建耗时计时时钟（引擎时钟别名）
        using 计时时钟 = SilverEngine::Clock;

        //两个时间点之间的毫秒差（引擎计时单位换算）
        double 毫秒差(SilverEngine::TimePoint from, SilverEngine::TimePoint to)
        {
            return SilverEngine::Timer::Milli_units(to - from);
        }

        //小端写入 16 位
        void 小端写入16(std::vector<std::uint8_t>& buffer, std::size_t offset, std::uint16_t value)
        {
            buffer[offset] = static_cast<std::uint8_t>(value & 0xFFu);
            buffer[offset + 1] = static_cast<std::uint8_t>((value >> 8) & 0xFFu);
        }

        //小端写入 32 位
        void 小端写入32(std::vector<std::uint8_t>& buffer, std::size_t offset, std::uint32_t value)
        {
            buffer[offset] = static_cast<std::uint8_t>(value & 0xFFu);
            buffer[offset + 1] = static_cast<std::uint8_t>((value >> 8) & 0xFFu);
            buffer[offset + 2] = static_cast<std::uint8_t>((value >> 16) & 0xFFu);
            buffer[offset + 3] = static_cast<std::uint8_t>((value >> 24) & 0xFFu);
        }

        /*
        整帧像素写 BMP（离屏抓图出口）
        pixels 为交换链回读的原始字节、自上而下；交换链格式为 B8G8R8A8 时字节序为 BGRA，
        为 R8G8B8A8 时字节序为 RGBA，由源为BGRA 指定；输出 24 位 BMP（自下而上、每行 4 字节对齐）。
        */
        bool 像素存BMP(const std::filesystem::path& path, const std::uint8_t* pixels,
            std::uint32_t width, std::uint32_t height, bool 源为BGRA)
        {
            //参数不合法直接失败
            if (pixels == nullptr || width == 0 || height == 0)
                return false;
            //每行字节数（24 位像素、按 4 字节对齐）
            const std::uint32_t 行字节 = ((width * 3u + 3u) / 4u) * 4u;
            const std::uint32_t 图像字节 = 行字节 * height;
            std::vector<std::uint8_t> buffer(static_cast<std::size_t>(54u + 图像字节), 0);
            //位图文件头
            buffer[0] = 'B';
            buffer[1] = 'M';
            小端写入32(buffer, 2, 54u + 图像字节);
            小端写入32(buffer, 10, 54u);
            //位图信息头（40 字节，高度为正表示自下而上）
            小端写入32(buffer, 14, 40u);
            小端写入32(buffer, 18, width);
            小端写入32(buffer, 22, height);
            小端写入16(buffer, 26, 1u);
            小端写入16(buffer, 28, 24u);
            小端写入32(buffer, 34, 图像字节);
            //逐行倒序写入并转为 BMP 的 BGR 字节序（按源字节序取红 / 蓝分量）
            for (std::uint32_t row = 0; row < height; ++row)
            {
                const std::uint8_t* source = pixels
                    + static_cast<std::size_t>(height - 1u - row) * width * 4u;
                std::uint8_t* target = buffer.data() + 54u + static_cast<std::size_t>(row) * 行字节;
                for (std::uint32_t column = 0; column < width; ++column)
                {
                    //源为 BGRA 时红在偏移 2、蓝在偏移 0；源为 RGBA 时相反
                    const std::uint8_t 红 = 源为BGRA ? source[column * 4u + 2u] : source[column * 4u];
                    const std::uint8_t 蓝 = 源为BGRA ? source[column * 4u] : source[column * 4u + 2u];
                    target[column * 3u] = 蓝;
                    target[column * 3u + 1u] = source[column * 4u + 1u];
                    target[column * 3u + 2u] = 红;
                }
            }
            //落盘
            std::ofstream file(path, std::ios::binary);
            if (!file.is_open())
                return false;
            file.write(reinterpret_cast<const char*>(buffer.data()),
                static_cast<std::streamsize>(buffer.size()));
            return file.good();
        }

        /*
        骨架静置世界旋转构建
        按父下标升序把绑定局部旋转合成为世界旋转（四元数归一化），每骨骼 4 项。
        */
        void 静置世界旋转构建(const SilverEngine::Animation_Skeleton& 骨架,
            std::vector<float>& 输出)
        {
            const std::uint32_t 数量 = 骨架.bone_count();
            输出.assign(static_cast<std::size_t>(数量) * 4u, 0.0f);
            for (std::uint32_t 骨 = 0; 骨 < 数量; ++骨)
            {
                const SilverEngine::Animation_Bone* 节点 = 骨架.bone_get(骨);
                //节点缺失按单位旋转占位
                if (节点 == nullptr)
                {
                    输出[static_cast<std::size_t>(骨) * 4u + 3u] = 1.0f;
                    continue;
                }
                float 局部[4] = {};
                SilverEngine::detail::bone_quaternion_normalize(节点->bind_rotation, 局部);
                float 世界[4] = {};
                //有父骨则父世界 × 局部
                if (节点->parent >= 0 && static_cast<std::uint32_t>(节点->parent) < 骨)
                    SilverEngine::detail::bone_quaternion_multiply(
                        &输出[static_cast<std::size_t>(节点->parent) * 4u], 局部, 世界);
                else
                    for (std::size_t 分量 = 0; 分量 < 4; ++分量)
                        世界[分量] = 局部[分量];
                SilverEngine::detail::bone_quaternion_normalize(
                    世界, &输出[static_cast<std::size_t>(骨) * 4u]);
            }
        }

        /*
        姿态世界旋转构建
        按父下标升序把姿态局部旋转合成为世界旋转，每骨骼 4 项。
        */
        void 姿态世界旋转构建(const SilverEngine::Animation_Skeleton& 骨架,
            const std::vector<float>& 局部旋转, std::vector<float>& 输出)
        {
            const std::uint32_t 数量 = 骨架.bone_count();
            输出.assign(static_cast<std::size_t>(数量) * 4u, 0.0f);
            for (std::uint32_t 骨 = 0; 骨 < 数量; ++骨)
            {
                const SilverEngine::Animation_Bone* 节点 = 骨架.bone_get(骨);
                //节点缺失按单位旋转占位
                if (节点 == nullptr)
                {
                    输出[static_cast<std::size_t>(骨) * 4u + 3u] = 1.0f;
                    continue;
                }
                //局部旋转越界按单位旋转处理
                float 局部[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
                if (局部旋转.size() >= static_cast<std::size_t>(骨 + 1u) * 4u)
                    for (std::size_t 分量 = 0; 分量 < 4; ++分量)
                        局部[分量] = 局部旋转[static_cast<std::size_t>(骨) * 4u + 分量];
                SilverEngine::detail::bone_quaternion_normalize(局部, 局部);
                float 世界[4] = {};
                //有父骨则父世界 × 局部
                if (节点->parent >= 0 && static_cast<std::uint32_t>(节点->parent) < 骨)
                    SilverEngine::detail::bone_quaternion_multiply(
                        &输出[static_cast<std::size_t>(节点->parent) * 4u], 局部, 世界);
                else
                    for (std::size_t 分量 = 0; 分量 < 4; ++分量)
                        世界[分量] = 局部[分量];
                SilverEngine::detail::bone_quaternion_normalize(
                    世界, &输出[static_cast<std::size_t>(骨) * 4u]);
            }
        }

        /*
        动作重定向构建
        目标骨架（VRM 人形命名）与动作源骨架（Pelvis/Spine/L_* 命名）骨骼体系不同，
        按人形部位建立「目标骨 → 源骨」映射并预计算两侧静置世界旋转；返回命中骨骼数。
        */
        std::uint32_t 动作重定向构建(const SilverEngine::Animation_Skeleton& 目标骨架,
            const SilverEngine::Animation_Skeleton& 源骨架,
            std::vector<std::uint32_t>& 映射输出, std::vector<float>& 源静置输出,
            std::vector<float>& 目标静置输出)
        {
            const std::uint32_t 目标骨数 = 目标骨架.bone_count();
            const std::uint32_t 源骨数 = 源骨架.bone_count();
            映射输出.assign(目标骨数, 0xFFFFFFFFu);
            静置世界旋转构建(目标骨架, 目标静置输出);
            静置世界旋转构建(源骨架, 源静置输出);

            //主干与四肢映射：目标 VRM 骨骼名 → 源动作骨骼名
            const std::pair<const char*, const char*> 主干映射[] = {
                { "J_Bip_C_Hips", "Pelvis" },
                { "J_Bip_C_Spine", "Spine1" },
                { "J_Bip_C_Chest", "Spine2" },
                { "J_Bip_C_UpperChest", "Spine3" },
                { "J_Bip_C_Neck", "Neck" },
                { "J_Bip_C_Head", "Head" },
                { "J_Bip_L_Shoulder", "L_Collar" },
                { "J_Bip_L_UpperArm", "L_Shoulder" },
                { "J_Bip_L_LowerArm", "L_Elbow" },
                { "J_Bip_L_Hand", "L_Wrist" },
                { "J_Bip_R_Shoulder", "R_Collar" },
                { "J_Bip_R_UpperArm", "R_Shoulder" },
                { "J_Bip_R_LowerArm", "R_Elbow" },
                { "J_Bip_R_Hand", "R_Wrist" },
                { "J_Bip_L_UpperLeg", "L_Hip" },
                { "J_Bip_L_LowerLeg", "L_Knee" },
                { "J_Bip_L_Foot", "L_Ankle" },
                { "J_Bip_L_ToeBase", "L_Foot" },
                { "J_Bip_R_UpperLeg", "R_Hip" },
                { "J_Bip_R_LowerLeg", "R_Knee" },
                { "J_Bip_R_Foot", "R_Ankle" },
                { "J_Bip_R_ToeBase", "R_Foot" }
            };
            std::uint32_t 命中 = 0;
            for (const auto& 条目 : 主干映射)
            {
                const int32_t 目标下标 = 目标骨架.bone_seek(条目.first);
                const int32_t 源下标 = 源骨架.bone_seek(条目.second);
                //目标与源骨均存在才建立映射
                if (目标下标 >= 0 && 源下标 >= 0)
                {
                    映射输出[static_cast<std::size_t>(目标下标)] = static_cast<std::uint32_t>(源下标);
                    ++命中;
                }
            }
            //手指映射：Thumb/Index/Middle/Ring/Little ↔ Thumb/Index/Middle/Ring/Pinky，各三节
            const std::pair<const char*, const char*> 手指名[] = {
                { "Thumb", "Thumb" }, { "Index", "Index" }, { "Middle", "Middle" },
                { "Ring", "Ring" }, { "Little", "Pinky" }
            };
            for (const char* 侧 : { "L", "R" })
            {
                for (const auto& 指 : 手指名)
                {
                    for (int 节 = 1; 节 <= 3; ++节)
                    {
                        const std::string 目标名 = std::string("J_Bip_") + 侧 + "_" + 指.first
                            + std::to_string(节);
                        const std::string 源名 = std::string(侧) + "_" + 指.second
                            + std::to_string(节);
                        const int32_t 目标下标 = 目标骨架.bone_seek(目标名);
                        const int32_t 源下标 = 源骨架.bone_seek(源名);
                        //目标与源骨均存在才建立映射
                        if (目标下标 >= 0 && 源下标 >= 0)
                        {
                            映射输出[static_cast<std::size_t>(目标下标)] =
                                static_cast<std::uint32_t>(源下标);
                            ++命中;
                        }
                    }
                }
            }
            return 命中;
        }

        //状态名称（日志用）
        const char* 状态名称(应用状态 state)
        {
            switch (state)
            {
            case 应用状态::启动:
                return "启动";
            case 应用状态::游戏中:
                return "游戏中";
            case 应用状态::暂停:
                return "暂停";
            case 应用状态::退出:
                return "退出";
            }
            return "未知";
        }

        //模块调度追踪开关（仅模块自检开启）
        bool g_模块追踪 = false;
        //模块调度轨迹
        std::vector<std::string> g_模块轨迹;

        //记录一条模块轨迹
        void 轨迹记录(const std::string& entry)
        {
            if (g_模块追踪)
                g_模块轨迹.push_back(entry);
        }

        /*
        空壳模块
        只记录生命周期轨迹，用于验证注册表顺序；后续由真实模块替换。
        */
        class 空壳模块 final : public 游戏模块
        {
        public:
            explicit 空壳模块(const char* name) : name(name) {}

            const char* 名称(void) const override
            {
                return name;
            }

            bool init(void) override
            {
                轨迹记录(std::string(name) + ":init");
                return true;
            }

            void update(float) override
            {
                轨迹记录(std::string(name) + ":update");
            }

            void shutdown(void) override
            {
                轨迹记录(std::string(name) + ":shutdown");
            }

        private:
            //模块名
            const char* name;
        };
    }

    游戏应用::~游戏应用(void)
    {
        //析构兜底关闭
        shutdown();
    }

    bool 游戏应用::init(const 应用配置& config_in, SilverEngine::Event_Broker& broker)
    {
        //重复初始化直接返回
        if (ready)
            return true;

        //可变启动配置（用户设置可覆盖）
        应用配置 config = config_in;

        //玩法参数（缺省时使用内置默认值，须先于存档恢复、资源点生成与玩家推进）
        const std::filesystem::path 玩法参数路径 =
            资产路径(std::filesystem::path(u8"config/玩法参数.json"));
        玩法参数监视.路径设置(玩法参数路径);
        const bool 玩法参数已加载 = 玩法参数加载(玩法参数路径);
        if (玩法参数已加载)
            玩法参数监视.记录();
        SilverEngine::logger.info("玩法：玩法参数{}（{}）", 玩法参数已加载 ? "已加载" : "使用默认值",
            路径文本(玩法参数路径));

        //外观配置（缺省时各界面与占位模型使用内置默认值）
        const std::filesystem::path 外观路径 =
            资产路径(std::filesystem::path(u8"config/外观.json"));
        const bool 外观已加载 = 外观配置文件加载(外观路径);
        外观监视.路径设置(外观路径);
        if (外观已加载)
            外观监视.记录();
        SilverEngine::logger.info("外观：外观配置{}（{}）", 外观已加载 ? "已加载" : "使用默认值",
            路径文本(外观路径));

        //背包格数与掉落物槽位（启动期容量，热重载不改变）
        背包.格数设置(玩法参数获取().背包格数);
        掉落物.初始化(玩法参数获取().掉落物槽位);

        //存档：默认新世界 → 尝试读取已有存档
        存档 = 存档默认创建(默认世界种子);
        存档读取(存档文件路径(), 存档);

        //恢复背包
        for (std::size_t index = 0; index < 存档物品格数; ++index)
            背包.格子设置(static_cast<std::int32_t>(index),
                存档.物品栏[index].物品, 存档.物品栏[index].数量);

        //空背包给予初始物资，保证快捷栏与放置可直接验证
        const std::filesystem::path 初始物资路径 =
            资产路径(std::filesystem::path(u8"config/初始物资.json"));
        std::error_code 物资文件错误;
        const bool 初始物资已加载 = std::filesystem::exists(初始物资路径, 物资文件错误);
        if (背包.已用格数() == 0)
        {
            const std::size_t 发放件数 = 初始物资发放(初始物资加载(初始物资路径), 背包);
            SilverEngine::logger.info("玩法：初始物资已发放 {} 件（{}）", 发放件数,
                路径文本(初始物资路径));
        }

        //用户设置（saves/设置.json）覆盖启动配置
        设置 = 设置默认获取(config);
        const std::filesystem::path 设置路径 = 设置文件路径();
        const bool 设置已加载 = 设置加载(设置路径, 设置);
        if (设置已加载)
        {
            config.窗口宽度 = 设置.分辨率宽度;
            config.窗口高度 = 设置.分辨率高度;
            config.多重采样 = 设置.多重采样;
            config.垂直同步 = 设置.垂直同步;
        }
        设置归一(设置);

        //运行时设置：帧率上限即时生效；灵敏度以已保存设置优先，未保存过则沿用玩法参数
        config.帧率上限 = 设置.帧率上限;
        if (设置已加载)
            玩家视角灵敏度设置(设置.视角灵敏度);
        else
            设置.视角灵敏度 = 玩法参数获取().玩家视角灵敏度;

        //设置监视：运行期文件变更即热重载（分辨率优先）
        设置监视.路径设置(设置路径);
        if (设置已加载)
            设置监视.记录();

        //记录最终启动配置
        this->config = config;

#ifdef _WIN32
        //窗口不得超出桌面，否则菜单按钮会落在屏幕外
        const int screen_width = GetSystemMetrics(SM_CXSCREEN);
        const int screen_height = GetSystemMetrics(SM_CYSCREEN);
        const int margin = 80;
        if (screen_width > margin && screen_height > margin
            && (static_cast<int>(config.窗口宽度) > screen_width - margin
                || static_cast<int>(config.窗口高度) > screen_height - margin))
        {
            const float scale_x = static_cast<float>(screen_width - margin)
                / static_cast<float>(config.窗口宽度);
            const float scale_y = static_cast<float>(screen_height - margin)
                / static_cast<float>(config.窗口高度);
            const float scale = scale_x < scale_y ? scale_x : scale_y;
            config.窗口宽度 = static_cast<std::uint32_t>(
                static_cast<float>(config.窗口宽度) * scale);
            config.窗口高度 = static_cast<std::uint32_t>(
                static_cast<float>(config.窗口高度) * scale);
            SilverEngine::logger.info("框架：窗口已适配桌面 {}×{} → {}×{}",
                screen_width, screen_height, config.窗口宽度, config.窗口高度);
        }
#endif

        //渲染器配置
        SilverEngine::Renderer_Config renderer_config{};
        renderer_config.width = config.窗口宽度;
        renderer_config.height = config.窗口高度;
        renderer_config.title = config.窗口标题;
        renderer_config.frame_overlap = 2;
        renderer_config.vsync = config.垂直同步;
        renderer_config.validation = config.校验层;
        renderer_config.hidden = config.隐藏窗口;
        renderer_config.msaa_samples = config.多重采样;
        renderer_config.static_batching = true;

        //初始化渲染器（创建窗口、设备与默认资源）
        if (!renderer.init(renderer_config))
        {
            SilverEngine::logger.error("框架：渲染器初始化失败");
            return false;
        }
        //渲染器就绪后即置位，后续任一步失败都走统一回收
        ready = true;

        //绑定资源缓存
        if (!缓存.初始化(&renderer))
        {
            SilverEngine::logger.error("框架：资源缓存初始化失败");
            shutdown();
            return false;
        }

        //记录渲染层版本
        SilverEngine::logger.info("框架：渲染器版本 {}", SilverEngine::renderer_version());

        //界面对齐实际绘制区（高 DPI 下窗口逻辑尺寸与像素尺寸可能不一致）
        const std::uint32_t extent_width = renderer.device().extent_width();
        const std::uint32_t extent_height = renderer.device().extent_height();
        if (extent_width > 0 && extent_height > 0)
        {
            if (extent_width != config.窗口宽度 || extent_height != config.窗口高度)
                SilverEngine::logger.info("框架：绘制区 {}×{}，按实际尺寸布局界面",
                    extent_width, extent_height);
            config.窗口宽度 = extent_width;
            config.窗口高度 = extent_height;
            this->config = config;
        }

        //界面字体：按绘制区缩放生成四档字号（未绑定字体时所有文字不绘制）
        if (!界面字体加载(renderer, 界面缩放获取(), 界面字型))
            SilverEngine::logger.warn("框架：界面字体不可用，文字将不显示");

        //接入游戏输入（渲染层事件桥 → 焦点 → 输入映射）
        输入.接线(&renderer, broker);
        if (!输入.初始化(&renderer))
        {
            SilverEngine::logger.error("框架：游戏输入初始化失败");
            shutdown();
            return false;
        }

        //初始化鼠标捕获（视角旋转不依赖引擎相对鼠标模式）
        if (!鼠标.初始化(config.窗口标题.c_str()))
            SilverEngine::logger.warn("框架：鼠标捕获初始化失败，视角将使用引擎指针增量");
        else
            SilverEngine::logger.info("框架：鼠标捕获已就绪");
        //传入原生窗口句柄，供相对鼠标模式锁定指针
        if (renderer.platform_window() != nullptr)
            鼠标.原生窗口设置(renderer.platform_window()->native_window());

        /*
        二次元风格化（引擎内置 toon）
        全局色阶量化 + 边缘光 + 硬边高光 + 偏冷暗部色调，作用于地形 / 水面 / 占位体；
        角色材质在加载时另有逐物体覆盖（见 玩家模型加载）。
        */
        renderer.scene().toon_set(3, 0.35f);
        renderer.scene().toon_shadow_tint_set(0.55f, 0.66f, 1.00f);
        renderer.scene().toon_specular_set(0.18f);

        //建立界面（准星、信息标签与主菜单）
        if (!界面.初始化(renderer.ui().ui_context(),
            static_cast<float>(config.窗口宽度), static_cast<float>(config.窗口高度)))
        {
            SilverEngine::logger.error("框架：界面初始化失败");
            shutdown();
            return false;
        }

        //建立快捷栏（底部九格）
        if (!热栏.初始化(renderer.ui().ui_context(),
            static_cast<float>(config.窗口宽度), static_cast<float>(config.窗口高度)))
        {
            SilverEngine::logger.error("框架：快捷栏初始化失败");
            shutdown();
            return false;
        }

        //建立合成界面（默认隐藏）
        if (!合成面板.初始化(renderer.ui().ui_context(),
            static_cast<float>(config.窗口宽度), static_cast<float>(config.窗口高度)))
        {
            SilverEngine::logger.error("框架：合成界面初始化失败");
            shutdown();
            return false;
        }

        //建立调试面板（默认隐藏）
        if (!调试.初始化(renderer.ui().ui_context(),
            static_cast<float>(config.窗口宽度), static_cast<float>(config.窗口高度)))
        {
            SilverEngine::logger.error("框架：调试面板初始化失败");
            shutdown();
            return false;
        }

        //建立设置面板（默认隐藏）
        if (!设置面板.初始化(renderer.ui().ui_context(),
            static_cast<float>(config.窗口宽度), static_cast<float>(config.窗口高度), 设置))
        {
            SilverEngine::logger.error("框架：设置界面初始化失败");
            shutdown();
            return false;
        }

        //建立提示覆盖层（默认隐藏）
        if (!提示.初始化(renderer.ui().ui_context(),
            static_cast<float>(config.窗口宽度), static_cast<float>(config.窗口高度)))
        {
            SilverEngine::logger.error("框架：提示界面初始化失败");
            shutdown();
            return false;
        }

        //界面基准尺寸（绘制区变化时据此重建）
        界面宽 = static_cast<float>(config.窗口宽度);
        界面高 = static_cast<float>(config.窗口高度);

        //相机基线
        renderer.scene().camera_position_set(
            config.相机位置[0], config.相机位置[1], config.相机位置[2]);
        renderer.scene().camera_target_set(
            config.相机注视[0], config.相机注视[1], config.相机注视[2]);
        renderer.scene().camera_fov_set(config.相机视场角);
        renderer.scene().camera_near_far_set(config.相机近平面, config.相机远平面);
        //清屏色（首帧前占位，随后由光照系统按天空色覆写）
        renderer.scene().clear_color_set(config.清屏色);

        //光照配置（缺省时使用内置默认值）
        const std::filesystem::path 光照路径 =
            资产路径(std::filesystem::path(u8"config/光照.json"));
        光照配置 光照参数{};
        const bool 光照已加载 = 光照配置加载(光照路径, 光照参数);
        光照.配置设置(光照参数);
        //用户亮度倍率（设置页）
        光照.亮度倍率设置(设置.亮度);
        光照.静态设置应用(renderer);
        光照监视.路径设置(光照路径);
        if (光照已加载)
            光照监视.记录();
        SilverEngine::logger.info("光照：光照配置{}（{}）", 光照已加载 ? "已加载" : "使用默认值",
            路径文本(光照路径));

        /*
        程序化天空穹顶（白天 / 黄昏 / 夜晚三套等距柱状贴图 + 球体 + 发光材质）
        引擎天空盒通道在本版快照中采样方向恒定（整屏只取同一方向，无法呈现渐变与云层），
        故改由游戏层用球体承载天空贴图：材质自发光近似无光照，绘制于场景最前且不写深度。
        */
        {
            const 计时时钟::time_point 天空开始 = 计时时钟::now();
            for (std::uint32_t 时段 = 0; 时段 < 3u; ++时段)
            {
                if (!天空穹顶贴图创建(renderer, static_cast<天空时段>(时段), sky_textures[时段]))
                    SilverEngine::logger.warn("框架：天空穹顶贴图 {} 创建失败", 时段);
            }
            if (!renderer.resource().mesh_sphere_load(sky_dome_mesh, 1.0f, 32, 16))
            {
                SilverEngine::logger.warn("框架：天空穹顶网格创建失败");
                sky_dome_mesh = 0;
            }
            for (std::uint32_t 时段 = 0; 时段 < 3u; ++时段)
            {
                if (sky_textures[时段] == 0 || sky_dome_mesh == 0)
                    continue;
                SilverEngine::Material_Data 天空材质{};
                天空材质.texture = sky_textures[时段];
                天空材质.tint_override = true;
                //低反照率压低受光项，自发光（上限 8）按倍率补回贴图原色，避免法线与阴影导致天空明暗不均
                for (int 分量 = 0; 分量 < 3; ++分量)
                    天空材质.tint[分量] = 0.20f;
                天空材质.emissive = 5.0f;
                天空材质.toon_override = true;
                天空材质.toon_steps = 0.0f;
                天空材质.toon_rim = 0.0f;
                天空材质.toon_specular = 0.0f;
                天空材质.double_sided = true;
                天空材质.depth_write = false;
                if (!renderer.resource().material_load(sky_dome_materials[时段], 天空材质))
                {
                    SilverEngine::logger.warn("框架：天空穹顶材质 {} 创建失败", 时段);
                    sky_dome_materials[时段] = 0;
                }
            }
            SilverEngine::logger.info("框架：程序化天空穹顶已创建（{}，耗时 {:.1f} ms）",
                sky_textures[0] && sky_textures[1] && sky_textures[2] ? "三套" : "部分",
                毫秒差(天空开始, 计时时钟::now()));
        }
        //渲染贴图（地形细节 / 水面 / 卡通渐变 / 高光球）
        渲染贴图加载();
        //后处理链（泛光 + 分级调色）与画质档（天空盒 / 描边 / 阴影分辨率 / 后处理）
        后处理初始化();
        画质应用();

        //世界钟：按玩法参数的一日时长与启动配置的起始时刻建立并应用首帧光照
        世界钟.初始化(玩法参数获取().世界一天秒数, config.起始时刻);
        世界光照明应用();
        SilverEngine::logger.info("世界：时间 {:.2f} 时（{}），点光源 {} 盏",
            世界钟.时刻获取(), 世界钟.天气名称获取(), 光照.最近点光源数量获取());

        //配方表：默认转换配方 → 外部合成配方覆盖
        const std::filesystem::path 合成配方路径 =
            资产路径(std::filesystem::path(u8"config/合成配方.json"));
        合成配方监视.路径设置(合成配方路径);
        配方数据 = 配方表加载(合成配方路径, 玩法参数获取().配方容量);
        std::error_code 配方文件错误;
        const bool 合成配方已加载 = std::filesystem::exists(合成配方路径, 配方文件错误);
        if (合成配方已加载)
            合成配方监视.记录();
        SilverEngine::logger.info("玩法：配方 {} 条（{}）", 配方数据.数量(),
            路径文本(合成配方路径));

        //场景基线资源
        if (!scene_build())
        {
            SilverEngine::logger.error("框架：场景基线构建失败");
            shutdown();
            return false;
        }

        //模块构建与注册
        g_模块追踪 = config.模块自检;
        g_模块轨迹.clear();
        if (!modules_build())
        {
            SilverEngine::logger.error("框架：模块构建失败");
            shutdown();
            return false;
        }

        //地形流式：视距来自用户设置，初始加载按较大预算快速完成
        流式.初始化(static_cast<std::int32_t>(设置.视距));
        const 区块坐标 world_centre{ 0, 0, 0 };
        std::vector<区块坐标> initial_created;
        std::vector<区块坐标> initial_removed;
        for (int round = 0; round < 512 && !流式.是否完成(world_centre); ++round)
            流式.更新(world_centre, 64, initial_created, initial_removed);
        if (!流式.是否完成(world_centre))
        {
            SilverEngine::logger.error("框架：地形区块初始加载失败");
            shutdown();
            return false;
        }

        //地形网格
        提示.加载显示("正在生成地形…");
        if (!world_build())
        {
            提示.隐藏();
            SilverEngine::logger.error("框架：世界构建失败");
            shutdown();
            return false;
        }
        提示.隐藏();

        //玩家实体
        玩家实体 = 玩家创建(实体表);
        if (玩家实体.empty())
        {
            SilverEngine::logger.error("框架：玩家实体创建失败");
            shutdown();
            return false;
        }
        玩家 = 实体表.component_get<玩家组件>(玩家实体);
        if (玩家 == nullptr)
        {
            SilverEngine::logger.error("框架：玩家组件缺失");
            shutdown();
            return false;
        }

        //应用存档中的玩家状态
        玩家->位置设置(存档.玩家.position[0], 存档.玩家.position[1],
            存档.玩家.position[2]);
        玩家->朝向设置(存档.玩家.yaw, 存档.玩家.pitch);
        //出生点不得埋入地形：按玩家实际所在列取地表高度
        const 玩家状态& spawn_state = 玩家->状态获取();
        const std::int32_t spawn_x = static_cast<std::int32_t>(std::floor(spawn_state.position[0]));
        const std::int32_t spawn_z = static_cast<std::int32_t>(std::floor(spawn_state.position[2]));
        const std::int32_t spawn_top = 地形高度生成(存档.种子, spawn_x, spawn_z);
        if (spawn_state.position[1] < static_cast<float>(spawn_top) + 1.0f)
            玩家->位置设置(spawn_state.position[0], static_cast<float>(spawn_top) + 1.0f,
                spawn_state.position[2]);

        //出生点若在水域，向四周搜索最近的干燥陆地
        if (地形类型为水域(地形列生成(存档.种子, spawn_x, spawn_z).类型))
        {
            const float 海平面 = 玩法参数获取().地形海平面;
            bool 已找到 = false;
            float 陆地x = 0.0f;
            float 陆地y = 0.0f;
            float 陆地z = 0.0f;
            for (int radius = 4; radius <= 160 && !已找到; radius += 4)
            {
                for (int dz = -radius; dz <= radius && !已找到; dz += 8)
                    for (int dx = -radius; dx <= radius && !已找到; dx += 8)
                    {
                        const std::int32_t 列x = spawn_x + dx;
                        const std::int32_t 列z = spawn_z + dz;
                        const 地形列 候选 = 地形列生成(存档.种子, 列x, 列z);
                        //跳过水域与贴近水面的低滩
                        if (地形类型为水域(候选.类型) || 候选.高度 < 海平面 + 1.0f)
                            continue;
                        陆地x = static_cast<float>(列x) + 0.5f;
                        陆地z = static_cast<float>(列z) + 0.5f;
                        陆地y = 候选.高度 + 1.0f;
                        已找到 = true;
                    }
            }
            if (已找到)
            {
                玩家->位置设置(陆地x, 陆地y, 陆地z);
                SilverEngine::logger.info("框架：出生点位于水域，已移至最近陆地 ({:.1f}, {:.1f})",
                    陆地x, 陆地z);
            }
            else
            {
                SilverEngine::logger.warn("框架：附近未找到陆地，出生点保留在水域上方");
            }
        }
        SilverEngine::logger.info("框架：玩家实体 槽位 {} 代际 {}（脚底 y {:.2f}）",
            玩家实体.index(), 玩家实体.generation(), 玩家->状态获取().position[1]);

        //玩家碰撞接入（碰撞体按当前脚底位置建立）
        碰撞.接线(broker);
        if (!碰撞.初始化())
        {
            SilverEngine::logger.error("框架：玩家碰撞初始化失败");
            shutdown();
            return false;
        }
        if (!碰撞.位置同步(玩家->状态获取().position[0], 玩家->状态获取().position[1],
            玩家->状态获取().position[2]))
        {
            SilverEngine::logger.error("框架：玩家碰撞体位置同步失败");
            shutdown();
            return false;
        }
        //玩家演员身份与碰撞体关联（供碰撞体反查对象）
        {
            Actor_Info 玩家演员{};
            玩家演员.type_id = 1;
            玩家演员.name = "玩家";
            玩家演员.acl_key = static_cast<std::int64_t>(
                玩家演员.event_terminal.key().value_or(0));
            if (实体表.component_add<Actor_Info>(玩家实体, std::move(玩家演员)) == nullptr)
                SilverEngine::logger.warn("框架：玩家演员元信息挂载失败");
            else if (!碰撞索引.link(实体表, 玩家实体, 碰撞.玩家碰撞体编号()))
                SilverEngine::logger.warn("框架：玩家碰撞体关联失败");
            else
                SilverEngine::logger.info("框架：玩家碰撞体已关联（碰撞体 {}）",
                    碰撞.玩家碰撞体编号());
        }

        //资源交互（采集记录随世界种子）
        资源采集.初始化(存档.种子);
        //外部采集规则（缺省时使用内置默认表）
        const std::filesystem::path 采集规则路径 =
            资产路径(std::filesystem::path(u8"config/采集规则.json"));
        采集规则监视.路径设置(采集规则路径);
        std::error_code 规则文件错误;
        const bool 采集规则已加载 = std::filesystem::exists(采集规则路径, 规则文件错误)
            && 资源采集.规则加载(采集规则路径);
        if (采集规则已加载)
        {
            采集规则监视.记录();
            SilverEngine::logger.info("玩法：采集规则已加载 {}", 路径文本(采集规则路径));
        }

        //相机初始状态（配置提供首帧基线）
        相机.状态获取().position[0] = config.相机位置[0];
        相机.状态获取().position[1] = config.相机位置[1];
        相机.状态获取().position[2] = config.相机位置[2];
        相机.状态获取().target[0] = config.相机注视[0];
        相机.状态获取().target[1] = config.相机注视[1];
        相机.状态获取().target[2] = config.相机注视[2];
        相机.视场角设置(config.相机视场角);

        //启动配置汇总（各文件加载状态；缺失时对应模块使用内置默认值）
        SilverEngine::logger.info(
            "配置汇总：输入映射 {} · 玩法参数 {} · 采集规则 {} · 合成配方 {} · 初始物资 {} · 外观 {}",
            输入.映射配置已加载() ? "已加载" : "默认值",
            玩法参数已加载 ? "已加载" : "默认值",
            采集规则已加载 ? "已加载" : "默认值",
            合成配方已加载 ? "已加载" : "默认值",
            初始物资已加载 ? "已加载" : "默认值",
            外观已加载 ? "已加载" : "默认值");

        //初始化完成即进入游戏中
        if (!state_set(应用状态::游戏中))
        {
            SilverEngine::logger.error("框架：进入游戏中状态失败");
            shutdown();
            return false;
        }
        SilverEngine::logger.info("框架：初始化完成（{}×{}，MSAA {}×，模块 {} 个）",
            config.窗口宽度, config.窗口高度, config.多重采样, registry.数量());
        return true;
    }

    int 游戏应用::run(void)
    {
        //未初始化视为失败
        if (!ready)
        {
            SilverEngine::logger.error("框架：未初始化，拒绝进入主循环");
            return 1;
        }

        //模块调度自检不进入渲染主循环
        if (config.模块自检)
            return run_module_test() ? 0 : 1;

        //资源缓存自检不进入渲染主循环
        if (config.资源自检)
        {
            const bool ok = 缓存.自检();
            state_set(应用状态::退出);
            return ok ? 0 : 1;
        }

        //输入系统自检不进入渲染主循环
        if (config.输入自检)
        {
            const bool ok = 输入.可用() && 输入.主对象获取() == 玩家输入对象
                && !输入.键按住(SilverEngine::INPUT_KEY_W);
            SilverEngine::logger.info("输入自检：{}（主对象 {}）", ok ? "通过" : "失败",
                输入.主对象获取());
            state_set(应用状态::退出);
            return ok ? 0 : 1;
        }

        //界面自检不进入渲染主循环
        if (config.界面自检)
        {
            bool ok = 界面.可用() && 界面.控件数量() >= 8
                && renderer.ui().ui_context() != nullptr
                && renderer.ui().ui_context()->font_get() != 0;
            const bool menu_shown = 界面.菜单是否显示();
            界面.菜单显隐设置(!menu_shown);
            ok = ok && 界面.菜单是否显示() == !menu_shown;
            界面.信息刷新(1.0f, 2.0f, 3.0f, "第一人称", 60.0f);
            ok = ok && !界面.退出请求取走();
            界面.菜单显隐设置(menu_shown);
            SilverEngine::logger.info("界面自检：{}（控件 {} 个）", ok ? "通过" : "失败",
                界面.控件数量());
            state_set(应用状态::退出);
            return ok ? 0 : 1;
        }

        //快捷栏自检不进入渲染主循环
        if (config.快捷栏自检)
        {
            bool ok = 热栏.可用() && 热栏.控件数量() >= 18;
            物品栏 bag;
            bag.添加(物品类型::木材, 12);
            bag.选中设置(3);
            热栏.刷新(bag);
            热栏.显隐设置(false);
            ok = ok && !热栏.是否显示();
            热栏.显隐设置(true);
            ok = ok && 热栏.是否显示();
            SilverEngine::logger.info("快捷栏自检：{}（控件 {} 个）", ok ? "通过" : "失败",
                热栏.控件数量());
            state_set(应用状态::退出);
            return ok ? 0 : 1;
        }

        //合成界面自检不进入渲染主循环
        if (config.合成界面自检)
        {
            bool ok = 合成面板.可用() && 合成面板.控件数量() >= 14;
            合成面板.刷新(配方数据);
            合成面板.显隐设置(true);
            ok = ok && 合成面板.是否显示();
            合成面板.显隐设置(false);
            ok = ok && !合成面板.是否显示();
            SilverEngine::logger.info("合成界面自检：{}（控件 {} 个）", ok ? "通过" : "失败",
                合成面板.控件数量());
            state_set(应用状态::退出);
            return ok ? 0 : 1;
        }

        //调试面板自检不进入渲染主循环
        if (config.调试自检)
        {
            bool ok = 调试.可用() && 调试.控件数量() >= 6 && !调试.是否显示();
            调试.显隐切换();
            ok = ok && 调试.是否显示();
            调试数据 data{};
            data.fps = 60.0f;
            data.frame_ms = 16.6f;
            data.player[0] = 1.0f;
            data.player[1] = 2.0f;
            data.player[2] = 3.0f;
            data.chunks = 9;
            data.meshes = 9;
            调试.刷新(data);
            调试.显隐切换();
            ok = ok && !调试.是否显示();
            SilverEngine::logger.info("调试面板自检：{}（控件 {} 个）", ok ? "通过" : "失败",
                调试.控件数量());
            state_set(应用状态::退出);
            return ok ? 0 : 1;
        }

        //提示界面自检不进入渲染主循环
        if (config.提示自检)
        {
            bool ok = 提示.可用() && 提示.控件数量() >= 7;
            提示.暂停显示();
            ok = ok && 提示.是否显示();
            提示.隐藏();
            ok = ok && !提示.是否显示();
            提示.错误显示("测试错误");
            ok = ok && 提示.是否显示();
            提示.隐藏();
            SilverEngine::logger.info("提示界面自检：{}（控件 {} 个）", ok ? "通过" : "失败",
                提示.控件数量());
            state_set(应用状态::退出);
            return ok ? 0 : 1;
        }

        using clock = SilverEngine::Clock;
        clock::time_point last_time = clock::now();
        //固定更新步长（秒，由配置的逻辑帧率换算）
        const double 固定步长 = 1.0 / static_cast<double>(config.逻辑帧率);
        //单帧最大追赶步数（配置项，转 int 参与循环比较）
        const int 追赶上限 = static_cast<int>(config.最大追赶步数);
        //向引擎登记逻辑帧率（模块可经 Logics 取帧计数做周期判定）
        SilverEngine::Logics::logic_frames_set(config.逻辑帧率);
        //固定步长累加器（秒）
        double accumulator = 0.0;

        //状态自检脚本状态
        const clock::time_point test_start = clock::now();
        bool paused_once = false;
        bool resumed_once = false;
        std::uint64_t paused_updates = 0;
        bool state_test_ok = false;
        //恢复时刻（秒）：首帧加载耗时长时按恢复后重新计时，避免恢复瞬间直接触发退出检查
        double 恢复时刻 = 0.0;

        //离屏抓图缓冲（诊断用；容量按当前窗口尺寸的 RGBA8 紧排）
        std::vector<std::uint8_t> 抓图像素;
        //离屏抓图起始时刻（保证模型与地形加载完成后再取图）
        const clock::time_point 抓图起始 = clock::now();
        if (!config.抓图路径.empty())
        {
            抓图像素.resize(static_cast<std::size_t>(config.窗口宽度) * config.窗口高度 * 4u);
            //取证模式：隐藏主菜单并切第三人称，否则玩家模型不参与绘制
            界面.菜单显隐设置(false);
            相机.模式设置(相机模式::第三人称);
        }

        //主循环：事件泵与呈现由渲染器统一推进
        while (state_get() != 应用状态::退出)
        {
            //窗口关闭请求即进入退出
            if (renderer.close_requested())
            {
                state_set(应用状态::退出);
                break;
            }

            const clock::time_point frame_start = clock::now();
            //帧间隔（限制上限，避免卡顿后跳步）
            float dt = std::chrono::duration<float>(frame_start - last_time).count();
            if (dt > 0.1f)
                dt = 0.1f;
            last_time = frame_start;

            //视角采样：按渲染帧累计指针增量（与固定更新解耦），并处理边缘回中
            视角采样();

            //状态自检脚本：0.10 s 暂停、0.30 s 恢复、0.60 s 退出
            if (config.状态自检)
            {
                const double elapsed = std::chrono::duration<double>(frame_start - test_start).count();
                if (!paused_once && elapsed > 0.10)
                {
                    paused_once = true;
                    paused_updates = update_count;
                    state_set(应用状态::暂停);
                }
                else if (paused_once && !resumed_once && elapsed > 0.30)
                {
                    //暂停期间固定更新不得增长
                    if (update_count != paused_updates)
                    {
                        SilverEngine::logger.error("框架：暂停期间固定更新仍在推进（{}/{}）",
                            update_count, paused_updates);
                        state_set(应用状态::退出);
                        return 1;
                    }
                    resumed_once = true;
                    恢复时刻 = elapsed;
                    state_set(应用状态::游戏中);
                }
                else if (resumed_once && elapsed > 恢复时刻 + 0.30)
                {
                    //恢复后固定更新必须继续增长
                    if (update_count <= paused_updates)
                    {
                        SilverEngine::logger.error("框架：恢复后固定更新未推进");
                        state_set(应用状态::退出);
                        return 1;
                    }
                    state_test_ok = true;
                    state_set(应用状态::退出);
                    break;
                }
            }

            //固定步长更新：仅游戏中推进
            if (state_get() == 应用状态::游戏中)
            {
                accumulator += static_cast<double>(dt);
                int steps = 0;
                while (accumulator >= static_cast<double>(固定步长) && steps < 追赶上限)
                {
                    update(static_cast<float>(固定步长));
                    //推进引擎逻辑帧计数
                    SilverEngine::Logics::frame_tick();
                    accumulator -= static_cast<double>(固定步长);
                    ++steps;
                }
                if (steps >= 追赶上限)
                    accumulator = 0.0;
            }
            else
            {
                //暂停 / 启动不累积，避免恢复时瞬间追赶
                accumulator = 0.0;
            }

            //更新阶段已请求退出：不再绘制该帧，直接收敛
            if (state_get() == 应用状态::退出)
                break;

            //登记本帧绘制项
            frame_draw();

            //界面层在本帧请求退出（菜单 / 暂停层按钮）：跳过本帧提交
            if (state_get() == 应用状态::退出)
                break;

            //本帧是否需要离屏抓图（帧数达标且距启动已满 6 秒，确保资产加载完成）
            const bool 本帧抓图 = !抓图像素.empty() && frame_index + 1u >= config.抓图帧
                && std::chrono::duration<double>(frame_start - 抓图起始).count() >= 6.0;
            std::uint32_t 抓图宽 = 0;
            std::uint32_t 抓图高 = 0;

            //推进一帧（事件泵 → 录制 → 提交 → 呈现）
            if (!renderer.frame_render(本帧抓图 ? 抓图像素.data() : nullptr,
                本帧抓图 ? static_cast<std::uint32_t>(抓图像素.size()) : 0u,
                本帧抓图 ? &抓图宽 : nullptr, 本帧抓图 ? &抓图高 : nullptr))
            {
                SilverEngine::logger.error("框架：第 {} 帧渲染失败", frame_index);
                return 1;
            }

            ++frame_index;

            //离屏抓图落盘后退出
            if (本帧抓图)
            {
                /*
                判定回读字节序：交换链颜色格式 B8G8R8A8_UNORM(44) / B8G8R8A8_SRGB(50)
                回读字节为 BGRA，R8G8B8A8_UNORM(37) / R8G8B8A8_SRGB(43) 回读字节为 RGBA。
                */
                const std::uint32_t 交换链格式 = renderer.device().swapchain_format();
                const bool 源为BGRA = 交换链格式 == 44u || 交换链格式 == 50u;
                if (像素存BMP(config.抓图路径, 抓图像素.data(), 抓图宽, 抓图高, 源为BGRA))
                    SilverEngine::logger.info("框架：离屏抓图已写出 {}（{}×{}）",
                        路径文本(config.抓图路径), 抓图宽, 抓图高);
                else
                    SilverEngine::logger.warn("框架：离屏抓图写出失败 {}", 路径文本(config.抓图路径));
                state_set(应用状态::退出);
                break;
            }

            //自检时降低空转占用
            if (config.状态自检 || config.最大帧数 != 0)
                std::this_thread::sleep_for(std::chrono::milliseconds(2));

            //帧率上限（垂直同步开启时以垂直同步为准）
            if (config.帧率上限 > 0 && !config.垂直同步)
            {
                const auto target = std::chrono::duration<double>(1.0 / config.帧率上限);
                const auto elapsed = clock::now() - frame_start;
                if (elapsed < target)
                    std::this_thread::sleep_for(target - elapsed);
            }

            //达到固定更新次数后主动退出（自检）
            if (config.固定更新次数 != 0 && update_count >= config.固定更新次数)
            {
                state_set(应用状态::退出);
                break;
            }
            //达到最大帧数后主动退出（自检兜底）
            if (config.最大帧数 != 0 && frame_index >= config.最大帧数)
            {
                state_set(应用状态::退出);
                break;
            }
        }

        //状态自检未闭环视为失败
        if (config.状态自检 && !state_test_ok)
        {
            SilverEngine::logger.error("框架：状态自检未完成");
            return 1;
        }

        //自检要求固定更新次数未达标视为失败
        if (config.固定更新次数 != 0 && update_count < config.固定更新次数)
        {
            SilverEngine::logger.error("框架：固定更新未达标（{}/{}）", update_count, config.固定更新次数);
            return 1;
        }

        //退出统计
        const SilverEngine::Frame_Stats stats = renderer.frame_stats_get();
        SilverEngine::logger.info("框架：退出，渲染 {} 帧，固定更新 {} 次（模拟 {:.2f} s）",
            stats.frames, update_count, simulated_seconds);
        SilverEngine::logger.info("框架：帧统计 主机 {:.2f} ms，绘制项 {}，实绘 {}，GPU {:.2f} ms",
            stats.frame_ms, stats.draw_items, stats.drawn_items, stats.gpu_frame_ms);
        //世界重建耗时汇总
        const 性能统计 perf = 世界重建采样.统计获取();
        SilverEngine::logger.info("世界性能：地块 {}，网格 {}，重建 {} 次，平均 {:.3f} ms，峰值 {:.3f} ms",
            流式.区块集获取().size(), 世界网格.网格数量(), perf.采样次数,
            世界重建采样.平均耗时毫秒(), perf.峰值耗时毫秒);
        //UI 字体诊断：跳过码点应保持 0
        if (界面字型.正文 != 0)
            SilverEngine::logger.info("框架：UI 字体跳过码点 {}",
                renderer.ui().font_skipped_codepoints(界面字型.正文));
        return 0;
    }

    bool 游戏应用::state_set(应用状态 next)
    {
        const 应用状态 current = state;
        //同态切换视为无效
        if (current == next)
            return false;

        //合法迁移：启动 → 游戏中 / 退出；游戏中 ↔ 暂停；任意 → 退出
        bool valid = false;
        switch (current)
        {
        case 应用状态::启动:
            valid = (next == 应用状态::游戏中 || next == 应用状态::退出);
            break;
        case 应用状态::游戏中:
            valid = (next == 应用状态::暂停 || next == 应用状态::退出);
            break;
        case 应用状态::暂停:
            valid = (next == 应用状态::游戏中 || next == 应用状态::退出);
            break;
        case 应用状态::退出:
            valid = false;
            break;
        }

        //非法迁移拒绝并记录
        if (!valid)
        {
            SilverEngine::logger.warn("框架：非法状态切换 {} → {}",
                状态名称(current), 状态名称(next));
            return false;
        }

        state = next;
        SilverEngine::logger.info("框架：状态 {} → {}", 状态名称(current), 状态名称(next));
        return true;
    }

    应用状态 游戏应用::state_get(void) const
    {
        return state;
    }

    float 游戏应用::界面缩放获取(void) const
    {
        const std::uint32_t 宽 = renderer.device().extent_width();
        const std::uint32_t 高 = renderer.device().extent_height();
        if (宽 == 0 || 高 == 0)
            return 1.0f;
        //取宽高缩放的较小值，避免非等比例时文字过大
        const float 缩放x = static_cast<float>(宽) / 1600.0f;
        const float 缩放y = static_cast<float>(高) / 900.0f;
        return 缩放x < 缩放y ? 缩放x : 缩放y;
    }

    void 游戏应用::窗口尺寸应用(std::uint32_t width, std::uint32_t height)
    {
        const std::uint32_t 当前宽 = renderer.device().extent_width();
        const std::uint32_t 当前高 = renderer.device().extent_height();
        //与当前绘制区一致时无需重建
        if (width == 当前宽 && height == 当前高)
            return;
        //调整窗口并置重建标志，界面在下一帧按新绘制区重建
        if (renderer.device().window_size_set(width, height))
            SilverEngine::logger.info("配置：窗口尺寸已应用（{}×{}）", width, height);
        else
            SilverEngine::logger.warn("配置：窗口尺寸应用失败（{}×{}）", width, height);
    }

    bool 游戏应用::界面重建(void)
    {
        auto* context = renderer.ui().ui_context();
        if (context == nullptr)
            return false;
        const float width = static_cast<float>(renderer.device().extent_width());
        const float height = static_cast<float>(renderer.device().extent_height());
        if (!(width > 0.0f) || !(height > 0.0f))
            return false;

        //记录显隐状态，重建后恢复
        const bool menu_visible = 界面.菜单是否显示();
        const bool settings_visible = 设置面板.是否显示();
        const bool craft_visible = 合成面板.是否显示();
        const bool overlay_visible = 提示.是否显示();
        const bool debug_visible = 调试.是否显示();

        //解除旧句柄并清空控件树（旧控件随上下文一并销毁）
        界面.关闭();
        热栏.关闭();
        合成面板.关闭();
        设置面板.关闭();
        提示.关闭();
        调试.关闭();
        context->shutdown();
        context->build();

        //按新绘制区重载界面字体分级（旧字体随旧控件树一并弃用）
        if (!界面字体加载(renderer, 界面缩放获取(), 界面字型))
            SilverEngine::logger.warn("框架：界面重建后字体加载失败");

        //按新尺寸重建全部界面
        const bool ok = 界面.初始化(context, width, height)
            && 热栏.初始化(context, width, height)
            && 合成面板.初始化(context, width, height)
            && 调试.初始化(context, width, height)
            && 设置面板.初始化(context, width, height, 设置)
            && 提示.初始化(context, width, height);
        界面宽 = width;
        界面高 = height;
        if (!ok)
        {
            SilverEngine::logger.error("框架：界面重建失败（{}×{}）", width, height);
            return false;
        }

        //恢复显隐与数据
        界面.菜单显隐设置(menu_visible);
        if (settings_visible)
        {
            设置面板.刷新();
            设置面板.显隐设置(true);
        }
        if (craft_visible)
        {
            合成面板.刷新(配方数据);
            合成面板.显隐设置(true);
        }
        if (overlay_visible && state_get() == 应用状态::暂停)
            提示.暂停显示();
        调试.显示设置(debug_visible);
        热栏.刷新(背包);
        SilverEngine::logger.info("界面：已按绘制区 {}×{} 重建", width, height);
        return true;
    }

    void 游戏应用::配置热重载更新(float dt)
    {
        //玩法参数（玩家运动、采集与掉落数值即时生效）
        if (玩法参数监视.变更检测(dt)
            && 玩法参数加载(玩法参数监视.路径获取()))
        {
            //一日时长变化同步到世界钟（不重置当前时刻）
            世界钟.一天秒数设置(玩法参数获取().世界一天秒数);
            SilverEngine::logger.info("配置：玩法参数已热重载");
        }
        //采集规则
        if (采集规则监视.变更检测(dt)
            && 资源采集.规则加载(采集规则监视.路径获取()))
            SilverEngine::logger.info("配置：采集规则已热重载");
        //合成配方
        if (合成配方监视.变更检测(dt))
        {
            配方数据 = 配方表加载(合成配方监视.路径获取(), 玩法参数获取().配方容量);
            SilverEngine::logger.info("配置：合成配方已热重载（{} 条）", 配方数据.数量());
            //合成界面显示中则同步刷新
            if (合成面板.是否显示())
                合成面板.刷新(配方数据);
        }
        //外观（配色/布局）热重载：重新读取后按新外观重建界面
        if (外观监视.变更检测(dt))
        {
            if (外观配置文件加载(外观监视.路径获取()))
            {
                SilverEngine::logger.info("配置：外观已热重载");
                if (!界面重建())
                    SilverEngine::logger.warn("框架：外观热重载后界面重建失败");
            }
        }
        //用户设置热重载：分辨率/亮度/帧率/灵敏度即时应用
        if (设置监视.变更检测(dt))
        {
            游戏设置 新设置 = 设置;
            if (设置加载(设置监视.路径获取(), 新设置))
            {
                设置归一(新设置);
                const bool 分辨率变化 = 新设置.分辨率宽度 != 设置.分辨率宽度
                    || 新设置.分辨率高度 != 设置.分辨率高度;
                const bool 亮度变化 = 新设置.亮度 != 设置.亮度;
                const bool 帧率变化 = 新设置.帧率上限 != 设置.帧率上限;
                const bool 灵敏度变化 = 新设置.视角灵敏度 != 设置.视角灵敏度;
                if (分辨率变化 || 亮度变化 || 帧率变化 || 灵敏度变化)
                {
                    设置 = 新设置;
                    光照.亮度倍率设置(设置.亮度);
                    config.帧率上限 = 设置.帧率上限;
                    玩家视角灵敏度设置(设置.视角灵敏度);
                    画质应用();
                    设置面板.刷新();
                    //仅分辨率变化需要重建交换链
                    if (分辨率变化)
                        窗口尺寸应用(设置.分辨率宽度, 设置.分辨率高度);
                    SilverEngine::logger.info("配置：设置已热重载（分辨率 {}×{}，亮度 {:.2f}）",
                        设置.分辨率宽度, 设置.分辨率高度, 设置.亮度);
                }
            }
        }
        //光照配置热重载：昼夜曲线、雾、点光源与阴影参数即时生效
        if (光照监视.变更检测(dt))
        {
            光照配置 新光照{};
            if (光照配置加载(光照监视.路径获取(), 新光照))
            {
                光照.配置设置(新光照);
                光照.静态设置应用(renderer);
                SilverEngine::logger.info("配置：光照配置已热重载");
            }
        }
    }

    void 游戏应用::update(float dt)
    {
        //累计模拟时间
        simulated_seconds += static_cast<double>(dt);
        ++update_count;
        //推进世界时间并同步光照与天空色
        世界钟.推进(dt);
        世界光照明应用();
        //按注册顺序调度模块
        registry.update(dt);
        //输入帧首（应用焦点转移）并驱动玩家
        输入.热重载更新(dt);
        //配置热重载（玩法参数 / 采集规则 / 合成配方）
        配置热重载更新(dt);
        输入.帧首();
        player_control(dt);
        //玩家组件推进（阻尼与重力）后按碰撞结果修正位置
        if (玩家 != nullptr)
        {
            玩家->更新(dt);
            碰撞.推进(dt, 玩家->状态获取(), 存档.种子);
        }
        /*
        动作状态机
        仅主动起跳（空格按下沿触发）时播放跳跃并持续到落地；其余时间按水平速度选待机 / 行走 / 慢跑 / 快跑
        （Shift 慢跑、双击 Shift 后按住快跑），离地（走下坡 / 坠落）不再自动播放跳跃；目标动作缺失时回落待机。
        切换动作时重置播放时间，避免跳帧。
        */
        {
            std::uint32_t 下一动作 = 0;
            if (玩家 != nullptr)
            {
                const 玩家状态& 动画状态 = 玩家->状态获取();
                //着地且竖直速度不再向上即视为跳跃结束
                if (jump_active && 动画状态.on_ground && 动画状态.velocity[1] <= 0.1f)
                    jump_active = false;
                const float 水平速度 = std::sqrt(动画状态.velocity[0] * 动画状态.velocity[0]
                    + 动画状态.velocity[2] * 动画状态.velocity[2]);
                const bool 奔跑键 = 输入.键按住(SilverEngine::INPUT_KEY_LSHIFT)
                    || 输入.键按住(SilverEngine::INPUT_KEY_RSHIFT);
                if (jump_active)
                    下一动作 = 4;
                else if (水平速度 > 0.5f)
                    下一动作 = sprint_active ? 3 : (奔跑键 ? 2 : 1);
                else
                    下一动作 = 0;
            }
            //目标动作缺失时回落待机
            if (player_clips[下一动作] == nullptr)
                下一动作 = 0;
            if (下一动作 != player_clip_index)
            {
                player_clip_index = 下一动作;
                player_clip_time = 0.0f;
                //动作切换日志（便于核对状态机切换时机）
                const char* 动作名称[5] = { "idle", "walk", "jog", "sprint", "jump" };
                SilverEngine::logger.info("玩家动作：切换为 {}", 动作名称[player_clip_index]);
            }
            player_clip_time += dt;
        }
        //掉落物推进与拾取
        if (玩家 != nullptr)
            掉落物.更新(dt, 玩家->状态获取().position, 背包);
        //F5 按下沿循环切换相机视角（第一人称 → 第三人称 → 越肩 → 正面 → 俯瞰）
        const bool f5 = 输入.键按住(SilverEngine::INPUT_KEY_F5);
        if (f5 && !f5_held)
        {
            相机.模式切换();
            SilverEngine::logger.info("相机：视角切换为 {}", 相机模式名称(相机.模式获取()));
        }
        f5_held = f5;
        //F6 按下沿循环切换天气（晴 → 阴 → 雨）
        const bool f6 = 输入.键按住(SilverEngine::INPUT_KEY_F6);
        if (f6 && !f6_held)
        {
            天气类型 next = 天气类型::晴;
            switch (世界钟.天气获取())
            {
            case 天气类型::晴:
                next = 天气类型::阴;
                break;
            case 天气类型::阴:
                next = 天气类型::雨;
                break;
            case 天气类型::雨:
                next = 天气类型::晴;
                break;
            }
            世界钟.天气设置(next);
            世界光照明应用();
            SilverEngine::logger.info("世界：天气切换为 {}（时刻 {:.2f} 时）",
                世界钟.天气名称获取(), 世界钟.时刻获取());
        }
        f6_held = f6;
        //主菜单下按回车直接开始（鼠标点击之外的备用入口）
        const bool enter = 输入.键按住(SilverEngine::INPUT_KEY_ENTER);
        if (enter && !enter_held && 界面.菜单是否显示())
        {
            界面.菜单显隐设置(false);
            SilverEngine::logger.info("界面：回车开始游戏");
        }
        enter_held = enter;
        //C 按下沿切换合成界面
        const bool c = 输入.键按住(SilverEngine::INPUT_KEY_C);
        if (c && !c_held)
        {
            合成面板.显隐设置(!合成面板.是否显示());
            //打开时刷新配方摘要
            if (合成面板.是否显示())
                合成面板.刷新(配方数据);
        }
        c_held = c;
        //滚轮循环切换快捷栏选中格
        const std::int32_t selected_before = 背包.选中获取();
        if (输入.键按住(SilverEngine::INPUT_KEY_WHEEL_UP))
            背包.选中循环(-1);
        if (输入.键按住(SilverEngine::INPUT_KEY_WHEEL_DOWN))
            背包.选中循环(1);
        //数字键直选快捷栏
        const SilverEngine::Input_Key 数字键[9] = {
            SilverEngine::INPUT_KEY_1, SilverEngine::INPUT_KEY_2, SilverEngine::INPUT_KEY_3,
            SilverEngine::INPUT_KEY_4, SilverEngine::INPUT_KEY_5, SilverEngine::INPUT_KEY_6,
            SilverEngine::INPUT_KEY_7, SilverEngine::INPUT_KEY_8, SilverEngine::INPUT_KEY_9 };
        for (std::int32_t index = 0; index < 9; ++index)
        {
            if (输入.键按住(数字键[index]))
            {
                背包.选中设置(index);
                break;
            }
        }
        //选中变化时给出日志反馈
        if (背包.选中获取() != selected_before)
        {
            const 物品格 selected = 背包.选中格子获取();
            SilverEngine::logger.info("玩法：快捷栏选中 {} 号格（{}）", 背包.选中获取() + 1,
                selected.数量 > 0 ? 物品类型名称(selected.物品) : "空");
        }
        //相机跟随玩家
        if (玩家 != nullptr)
            相机.更新(玩家->状态获取(), dt);

        //地形流式加载（每次预算 2）
        if (玩家 != nullptr)
        {
            const 玩家状态& player_state = 玩家->状态获取();
            const std::int32_t block_x = static_cast<std::int32_t>(
                std::floor(player_state.position[0]));
            const std::int32_t block_z = static_cast<std::int32_t>(
                std::floor(player_state.position[2]));
            const std::int32_t centre_x = block_x >= 0 ? block_x / 区块边长
                : (block_x - 区块边长 + 1) / 区块边长;
            const std::int32_t centre_z = block_z >= 0 ? block_z / 区块边长
                : (block_z - 区块边长 + 1) / 区块边长;
            const 区块坐标 centre{ centre_x, 0, centre_z };
            std::vector<区块坐标> created;
            std::vector<区块坐标> removed;
            //流式更新（每帧新建预算由玩法参数控制）
            流式.更新(centre, 玩法参数获取().地形流式预算, created, removed);
            //新加载区块重建网格
            for (const 区块坐标& key : created)
            {
                const 计时时钟::time_point start = 计时时钟::now();
                世界网格.网格重建(key, 存档.种子);
                世界重建采样.采样(毫秒差(start, 计时时钟::now()));
            }
            //移出范围的区块释放网格并清掉配色缓存
            for (const 区块坐标& key : removed)
            {
                世界网格.网格释放(key);
                区块颜色缓存.erase(key);
            }
        }

        //资源交互（瞄准与采集）
        {
            const 相机状态& camera_state = 相机.状态获取();
            const float eye[3] = { camera_state.position[0], camera_state.position[1],
                camera_state.position[2] };
            const float look[3] = { camera_state.target[0] - camera_state.position[0],
                camera_state.target[1] - camera_state.position[1],
                camera_state.target[2] - camera_state.position[2] };
            if (资源采集.更新(dt, eye, look, 工具类型::徒手, 采集资源点, 采集掉落))
            {
                //采集完成：产出掉落物并播报
                for (std::int32_t index = 0; index < 采集掉落.数量; ++index)
                {
                    掉落物.生成(采集资源点.列X + 0.5f,
                        采集资源点.高度 + 玩法参数获取().掉落物生成高度偏移,
                        采集资源点.列Z + 0.5f, 采集掉落.项[index].物品,
                        采集掉落.项[index].数量);
                }
                SilverEngine::logger.info("玩法：采集{}（列 {} {}）", 资源类型名称(采集资源点.类型),
                    采集资源点.列X, 采集资源点.列Z);
            }
        }

        //平滑帧率
        if (dt > 0.0f)
            frame_rate = frame_rate * 0.9f + (1.0f / dt) * 0.1f;

        //刷新 HUD 信息
        if (玩家 != nullptr)
        {
            const 玩家状态& player_state = 玩家->状态获取();
            const char* mode_name = 相机模式名称(相机.模式获取());
            界面.信息刷新(player_state.position[0], player_state.position[1],
                player_state.position[2], mode_name, frame_rate);
        }
        //刷新快捷栏
        热栏.刷新(背包);

        //F3 按下沿切换调试面板（菜单打开时隐藏）
        const bool f3 = 输入.键按住(SilverEngine::INPUT_KEY_F3);
        if (f3 && !f3_held)
            调试.显隐切换();
        f3_held = f3;
        if (界面.菜单是否显示() || 设置面板.是否显示())
            调试.显示设置(false);

        //刷新调试数据
        const SilverEngine::Frame_Stats stats = renderer.frame_stats_get();
        调试数据 debug_data{};
        debug_data.frame_ms = stats.frame_ms;
        debug_data.fps = frame_rate;
        debug_data.frames = stats.frames;
        debug_data.updates = update_count;
        debug_data.draw_items = stats.draw_items;
        debug_data.drawn_items = stats.drawn_items;
        debug_data.chunks = static_cast<std::int32_t>(流式.区块集获取().size());
        debug_data.meshes = 世界网格.网格数量();
        if (玩家 != nullptr)
        {
            const 玩家状态& player_state = 玩家->状态获取();
            debug_data.player[0] = player_state.position[0];
            debug_data.player[1] = player_state.position[1];
            debug_data.player[2] = player_state.position[2];
        }
        调试.刷新(debug_data);
    }

    bool 游戏应用::modules_build(void)
    {
        //创建四个空壳模块（内存分配禁用异常）
        模块_输入.reset(new (std::nothrow) 空壳模块("输入"));
        模块_世界.reset(new (std::nothrow) 空壳模块("世界"));
        模块_实体.reset(new (std::nothrow) 空壳模块("实体"));
        模块_资源.reset(new (std::nothrow) 空壳模块("资源"));

        //任一分配失败即中止
        if (!模块_输入 || !模块_世界 || !模块_实体 || !模块_资源)
        {
            SilverEngine::logger.error("框架：模块分配失败");
            return false;
        }

        //固定注册顺序：输入 → 世界 → 实体 → 资源
        if (!registry.注册(模块_输入.get())
            || !registry.注册(模块_世界.get())
            || !registry.注册(模块_实体.get())
            || !registry.注册(模块_资源.get()))
        {
            SilverEngine::logger.error("框架：模块注册失败");
            return false;
        }

        //正序初始化
        if (!registry.init())
        {
            SilverEngine::logger.error("框架：模块初始化失败");
            return false;
        }

        return true;
    }

    bool 游戏应用::run_module_test(void)
    {
        //初始化轨迹必须为注册正序
        const std::vector<std::string> 期望初始化 = {
            "输入:init", "世界:init", "实体:init", "资源:init" };
        if (g_模块轨迹 != 期望初始化)
        {
            SilverEngine::logger.error("框架：模块初始化顺序不符（{} 条）", g_模块轨迹.size());
            return false;
        }

        //重名注册必须被拒绝
        if (registry.注册(模块_输入.get()))
        {
            SilverEngine::logger.error("框架：重名模块未被拒绝");
            return false;
        }

        //更新轨迹必须为注册正序（两轮；步长不影响顺序判定）
        const float 测试步长 = 1.0f / 60.0f;
        g_模块轨迹.clear();
        update(测试步长);
        update(测试步长);
        const std::vector<std::string> 期望更新 = {
            "输入:update", "世界:update", "实体:update", "资源:update",
            "输入:update", "世界:update", "实体:update", "资源:update" };
        if (g_模块轨迹 != 期望更新)
        {
            SilverEngine::logger.error("框架：模块更新顺序不符（{} 条）", g_模块轨迹.size());
            return false;
        }

        //关闭轨迹必须为注册逆序
        g_模块轨迹.clear();
        registry.shutdown();
        const std::vector<std::string> 期望关闭 = {
            "资源:shutdown", "实体:shutdown", "世界:shutdown", "输入:shutdown" };
        if (g_模块轨迹 != 期望关闭)
        {
            SilverEngine::logger.error("框架：模块关闭顺序不符（{} 条）", g_模块轨迹.size());
            return false;
        }

        //自检结束
        g_模块追踪 = false;
        state_set(应用状态::退出);
        SilverEngine::logger.info("框架：模块自检通过（4 模块，顺序 输入→世界→实体→资源）");
        return true;
    }

    void 游戏应用::shutdown(void)
    {
        //未初始化无需清理
        if (!ready)
            return;

        //关闭计时（用于定位退出卡顿）
        const auto 关闭开始 = std::chrono::steady_clock::now();

        //先逆序关闭模块（模块可能持有渲染资源）
        registry.shutdown();
        模块_输入.reset();
        模块_世界.reset();
        模块_实体.reset();
        模块_资源.reset();

        //保存玩家状态并写盘（失败只记录错误）
        if (玩家 != nullptr)
        {
            const 玩家状态& player_state = 玩家->状态获取();
            存档.玩家.position[0] = player_state.position[0];
            存档.玩家.position[1] = player_state.position[1];
            存档.玩家.position[2] = player_state.position[2];
            存档.玩家.yaw = player_state.yaw;
            存档.玩家.pitch = player_state.pitch;
            //保存背包
            for (std::size_t index = 0; index < 存档物品格数; ++index)
            {
                const 物品格 slot = 背包.格子获取(static_cast<std::int32_t>(index));
                存档.物品栏[index].物品 = slot.物品;
                存档.物品栏[index].数量 = slot.数量;
            }
            存档写入(存档文件路径(), 存档);
        }

        //清空地形流式与网格
        流式.清空();
        世界网格.清空();
        //清空掉落物
        掉落物.清空();
        //关闭玩家碰撞（卸载碰撞空间）
        碰撞.关闭();
        //退场时的玩家落地情况（碰撞链路是否生效的观测点）
        if (玩家 != nullptr)
            SilverEngine::logger.info("框架：玩家脚底 y {:.2f}（着地 {}）",
                玩家->状态获取().position[1], 玩家->状态获取().on_ground);
        //清空实体世界（玩家组件指针先失效）
        玩家 = nullptr;
        玩家实体 = 实体{};
        实体表.clear();

        //回收基线网格（释放缓存引用）
        if (cube_mesh != 0)
        {
            缓存.网格释放("@立方体");
            cube_mesh = 0;
        }
        //关闭缓存（兜底卸载剩余条目）
        缓存.关闭();

        //回收玩家动画调色板区间（须在渲染器关闭前，避免区间泄漏到相邻演员）
        if (player_palette_offset != 调色板偏移无效)
        {
            renderer.animation().actor_destroy(player_palette_offset);
            player_palette_offset = 调色板偏移无效;
        }

        //退出系统输入
        输入.关闭();

        //清空界面句柄
        界面.关闭();

        //清空调试面板句柄
        调试.关闭();

        //清空设置面板句柄
        设置面板.关闭();

        //清空提示界面句柄
        提示.关闭();

        //清空快捷栏句柄
        热栏.关闭();

        //清空合成界面句柄
        合成面板.关闭();

        //释放鼠标捕获
        鼠标.关闭();

        //卸载界面字体（须在渲染器关闭前）
        界面字体卸载(renderer, 界面字型);

        //释放后处理链（须在渲染器关闭前）
        后处理释放();

        //资源释放阶段耗时（渲染器关闭前记录，避免日志系统随渲染器一并关闭后丢失）
        const double 释放毫秒 = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - 关闭开始).count();
        SilverEngine::logger.info("框架：关闭阶段完成（资源释放），耗时 {:.1f} ms", 释放毫秒);

        //关闭渲染器（窗口、设备与默认资源）
        renderer.shutdown();

        //清理完成后进入退出态
        state = 应用状态::退出;
        ready = false;
    }

    bool 游戏应用::scene_build(void)
    {
        //基准立方体：半边长 0.5（边长 1）
        cube_mesh = 缓存.网格获取("@立方体");
        if (cube_mesh == 0)
        {
            SilverEngine::logger.error("框架：立方体网格加载失败");
            return false;
        }

        //玩家角色模型（失败保持方块占位，不阻断场景构建）
        玩家模型加载();
        return true;
    }

    bool 游戏应用::world_build(void)
    {
        //绑定渲染器
        if (!世界网格.初始化(&renderer))
        {
            SilverEngine::logger.error("框架：地形网格集初始化失败");
            return false;
        }

        //清空旧配色缓存，随世界重建重新计算
        区块颜色缓存.clear();
        区块地貌缓存.clear();
        //逐区块生成地形网格（资产优先，否则高度场生成）
        for (const 区块坐标& key : 流式.区块集获取())
        {
            const 计时时钟::time_point start = 计时时钟::now();
            if (!世界网格.网格重建(key, 存档.种子))
            {
                SilverEngine::logger.error("框架：地形网格生成失败 ({},{})", key.x, key.z);
                return false;
            }
            世界重建采样.采样(毫秒差(start, 计时时钟::now()));
        }

        SilverEngine::logger.info("框架：地形区块 {} 个，可见网格 {} 个（视距 {}）",
            流式.区块集获取().size(), 世界网格.网格数量(), 流式.视距获取());
        return true;
    }

    bool 游戏应用::视角可用(void) const
    {
        //隐藏窗口、非前台或任一面板显示时不可视角
        return !config.隐藏窗口 && 鼠标.前台()
            && !界面.菜单是否显示() && !设置面板.是否显示()
            && !合成面板.是否显示() && !提示.是否显示();
    }

    void 游戏应用::视角采样(void)
    {
        float dx = 0.0f;
        float dy = 0.0f;
        const bool 有增量 = 输入.指针增量(dx, dy);

        /*
        相对鼠标模式切换
        视角可用（窗口前台、无覆盖界面）时锁定指针持续输出位移；打开菜单 / 设置 / 暂停层时
        恢复自由光标以便点击界面。切换帧丢弃指针增量，避免锁定 / 解锁瞬间产生视角跳变。
        */
        const bool 相对目标 = 视角可用();
        if (相对目标 != 鼠标相对状态)
        {
            if (鼠标.相对模式设置(相对目标))
            {
                鼠标相对状态 = 相对目标;
                SilverEngine::logger.info("视角：相对鼠标模式{}", 相对目标 ? "已启用" : "已关闭");
            }
            视角累计X = 0.0f;
            视角累计Y = 0.0f;
            回中补偿X = 0.0f;
            回中补偿Y = 0.0f;
            return;
        }

        //扣除上一帧回中造成的位移，避免视角跳变
        dx -= 回中补偿X;
        dy -= 回中补偿Y;
        回中补偿X = 0.0f;
        回中补偿Y = 0.0f;

        //非视角态丢弃累计，避免恢复视角时跳变
        if (!视角可用())
        {
            视角累计X = 0.0f;
            视角累计Y = 0.0f;
            return;
        }
        if (有增量)
        {
            视角累计X += dx;
            视角累计Y += dy;
        }

        //相对模式不可用时的兜底：指针贴边即回中，保证屏幕边缘仍能持续转动
        if (!鼠标.相对模式启用())
        {
            float 位移x = 0.0f;
            float 位移y = 0.0f;
            if (鼠标.指针回中(位移x, 位移y))
            {
                回中补偿X = 位移x;
                回中补偿Y = 位移y;
            }
        }
    }

    void 游戏应用::player_control(float dt)
    {
        //玩家或输入不可用则不驱动
        if (玩家 == nullptr || !输入.可用())
            return;

        玩家状态& state = 玩家->状态获取();

        //Shift 双击检测：快速连按两次后按住进入快跑，松开 Shift 复位
        const bool 奔跑键 = 输入.键按住(SilverEngine::INPUT_KEY_LSHIFT)
            || 输入.键按住(SilverEngine::INPUT_KEY_RSHIFT);
        if (奔跑键 && !shift_held)
        {
            //距上次按下在双击窗口内则进入快跑
            if (shift_tap_timer <= 0.4f)
                sprint_active = true;
            shift_tap_timer = 0.0f;
        }
        else
            shift_tap_timer += dt;
        //松开 Shift 即退出快跑
        if (!奔跑键)
            sprint_active = false;
        //计时封顶，避免长时间未按后累积
        if (shift_tap_timer > 1.0f)
            shift_tap_timer = 1.0f;
        shift_held = 奔跑键;

        //鼠标视角：消费按渲染帧累计的指针增量（与渲染帧率解耦）
        const bool look_available = 视角可用();
        if (look_available)
        {
            if (视角累计X != 0.0f || 视角累计Y != 0.0f)
            {
                //像素增量转弧度
                const float sensitivity = 玩法参数获取().玩家视角灵敏度;
                玩家->朝向设置(state.yaw - 视角累计X * sensitivity,
                    state.pitch - 视角累计Y * sensitivity);
            }
        }
        else
        {
            //非视角态退化为轴值（手柄等）
            const float mouse_x = 输入.轴值("鼠标X");
            const float mouse_y = 输入.轴值("鼠标Y");
            if (mouse_x != 0.0f || mouse_y != 0.0f)
                玩家->朝向设置(state.yaw - mouse_x, state.pitch - mouse_y);
        }
        //累计一次消费完
        视角累计X = 0.0f;
        视角累计Y = 0.0f;

        //前后左右输入
        const float forward = (输入.键按住(SilverEngine::INPUT_KEY_W) ? 1.0f : 0.0f)
            - (输入.键按住(SilverEngine::INPUT_KEY_S) ? 1.0f : 0.0f);
        const float right = (输入.键按住(SilverEngine::INPUT_KEY_D) ? 1.0f : 0.0f)
            - (输入.键按住(SilverEngine::INPUT_KEY_A) ? 1.0f : 0.0f);

        //存在移动输入时按朝向合成水平速度
        if (forward != 0.0f || right != 0.0f)
        {
            //对角输入归一化
            const float length = std::sqrt(forward * forward + right * right);
            const float norm_forward = forward / length;
            const float norm_right = right / length;
            const float sin_yaw = std::sin(state.yaw);
            const float cos_yaw = std::cos(state.yaw);
            //前 = (-sin, 0, -cos)，右 = (cos, 0, -sin)
            //移动速度倍率：普通 Shift 慢跑 ×1.3，双击 Shift 后按住快跑 ×1.8
            const float 速度倍率 = sprint_active ? 1.8f : (奔跑键 ? 1.3f : 1.0f);
            const float speed = 玩法参数获取().玩家移动速度 * 速度倍率;
            const float velocity_x = (-sin_yaw * norm_forward + cos_yaw * norm_right) * speed;
            const float velocity_z = (-cos_yaw * norm_forward - sin_yaw * norm_right) * speed;
            玩家->速度设置(velocity_x, state.velocity[1], velocity_z);
        }

        /*
        着地时跳跃（空格按下沿触发）
        长按空格不会在落地后自动连跳；起跳同时置跳跃动作标记，由动作状态机维持到落地。
        */
        const bool space = 输入.键按住(SilverEngine::INPUT_KEY_SPACE);
        if (space && !space_held && state.on_ground)
        {
            玩家->速度设置(state.velocity[0], 玩法参数获取().玩家跳跃速度, state.velocity[2]);
            jump_active = true;
        }
        space_held = space;
    }

    void 游戏应用::overlay_process(void)
    {
        //输入不可用则不处理
        if (!输入.可用())
            return;

        //ESC 按下沿：设置 → 暂停层 → 主菜单 → 暂停
        const bool esc = 输入.键按住(SilverEngine::INPUT_KEY_ESCAPE);
        const bool esc_edge = esc && !esc_held;
        esc_held = esc;
        //合成界面优先关闭
        if (esc_edge && 合成面板.是否显示())
        {
            合成面板.显隐设置(false);
            return;
        }
        if (esc_edge)
        {
            if (设置面板.是否显示())
            {
                设置面板.显隐设置(false);
                if (state_get() == 应用状态::暂停)
                    提示.暂停显示();
            }
            else if (提示.是否显示())
            {
                if (state_get() == 应用状态::暂停)
                {
                    提示.隐藏();
                    state_set(应用状态::游戏中);
                    输入.输入启用设置(true);
                }
                else
                    提示.隐藏();
            }
            else if (界面.菜单是否显示())
                界面.菜单显隐设置(false);
            else
            {
                state_set(应用状态::暂停);
                提示.暂停显示();
                输入.输入启用设置(false);
            }
        }

        //暂停层按钮
        if (提示.是否显示())
        {
            if (提示.继续请求取走())
            {
                提示.隐藏();
                state_set(应用状态::游戏中);
                输入.输入启用设置(true);
            }
            if (提示.设置请求取走())
            {
                提示.隐藏();
                设置面板.刷新();
                设置面板.显隐设置(true);
            }
            if (提示.退出请求取走())
                state_set(应用状态::退出);
            if (提示.确定请求取走())
                提示.隐藏();
        }

        //设置保存请求（分辨率/亮度/帧率/灵敏度即时生效，MSAA/垂直同步重启生效）
        if (设置面板.保存请求取走())
        {
            const std::uint32_t 旧宽 = 设置.分辨率宽度;
            const std::uint32_t 旧高 = 设置.分辨率高度;
            设置 = 设置面板.设置获取();
            设置归一(设置);
            if (设置保存(设置文件路径(), 设置))
                SilverEngine::logger.info("设置：已保存（分辨率/亮度/帧率/灵敏度即时生效，"
                    "MSAA/垂直同步重启后生效）");
            //即时项：亮度、帧率上限、视角灵敏度、画质档
            光照.亮度倍率设置(设置.亮度);
            config.帧率上限 = 设置.帧率上限;
            玩家视角灵敏度设置(设置.视角灵敏度);
            画质应用();
            //分辨率变化立即应用，界面随后按新绘制区重建
            if (设置.分辨率宽度 != 旧宽 || 设置.分辨率高度 != 旧高)
                窗口尺寸应用(设置.分辨率宽度, 设置.分辨率高度);
            if (state_get() == 应用状态::暂停)
                提示.暂停显示();
        }
    }

    void 游戏应用::frame_draw(void)
    {
        //绘制区尺寸变化 → 按新尺寸重建界面（随窗口/屏幕自动缩放）
        const float extent_width = static_cast<float>(renderer.device().extent_width());
        const float extent_height = static_cast<float>(renderer.device().extent_height());
        if (extent_width > 0.0f && extent_height > 0.0f
            && (std::fabs(extent_width - 界面宽) > 0.5f
                || std::fabs(extent_height - 界面高) > 0.5f))
        {
            界面重建();
            //后处理渲染目标须与交换链范围一致，尺寸变化后同步重建
            if (post_pipelines[0] != 0)
                后处理目标重建();
        }

        //覆盖层请求（暂停 / 错误）每帧处理，保证暂停时仍可操作
        overlay_process();

        //主菜单请求每帧处理（不依赖固定更新状态，暂停/菜单层也能退出）
        if (界面.设置请求取走())
        {
            SilverEngine::logger.info("界面：打开设置面板");
            界面.菜单显隐设置(false);
            设置面板.刷新();
            设置面板.显隐设置(true);
        }
        if (界面.退出请求取走())
            state_set(应用状态::退出);

        //菜单或设置面板打开时隐藏快捷栏
        热栏.显隐设置(!界面.菜单是否显示() && !设置面板.是否显示()
            && !合成面板.是否显示());

        //鼠标状态：窗口定位与前台判定（增量取自引擎，无捕获控制）

        /*
        取证取景（仅 --capture 生效）
        把相机固定放在玩家正面斜上方近景：既能看到正脸，又不会被第三人称相机埋进山体，
        同时玩家暖光仍在角色身上，取到的光照与实机一致。
        */
        if (!config.抓图路径.empty() && 玩家 != nullptr)
        {
            const 玩家状态& 取证玩家 = 玩家->状态获取();
            相机状态& 取证相机 = 相机.状态获取();
            //玩家前进方向（偏航 0 时为 -Z）
            const float 前向x = -std::sin(取证玩家.yaw);
            const float 前向z = -std::cos(取证玩家.yaw);
            取证相机.position[0] = 取证玩家.position[0] + 前向x * 3.1f + 0.3f;
            取证相机.position[1] = 取证玩家.position[1] + 1.35f;
            取证相机.position[2] = 取证玩家.position[2] + 前向z * 3.1f;
            取证相机.target[0] = 取证玩家.position[0];
            取证相机.target[1] = 取证玩家.position[1] + 0.95f;
            取证相机.target[2] = 取证玩家.position[2];
        }

        //相机状态写入渲染器
        const 相机状态& camera_state = 相机.状态获取();
        renderer.scene().camera_position_set(
            camera_state.position[0], camera_state.position[1], camera_state.position[2]);
        renderer.scene().camera_target_set(
            camera_state.target[0], camera_state.target[1], camera_state.target[2]);
        renderer.scene().camera_fov_set(camera_state.fov);

        /*
        区块级粗剔除（视距 8 时共 289 区块，叠加水面后超过引擎每帧实例容量 256）
        按相机前向剔除背后区块，并按可视半径剔除方阵四角，控制单帧登记项数。
        */
        float 相机前向x = camera_state.target[0] - camera_state.position[0];
        float 相机前向z = camera_state.target[2] - camera_state.position[2];
        const float 相机前向长度 = std::sqrt(相机前向x * 相机前向x + 相机前向z * 相机前向z);
        if (相机前向长度 > 0.0001f)
        {
            相机前向x /= 相机前向长度;
            相机前向z /= 相机前向长度;
        }
        else
        {
            相机前向x = 0.0f;
            相机前向z = -1.0f;
        }
        const float 区块可视距离 = static_cast<float>(流式.视距获取() * 区块边长) + 24.0f;
        const auto 区块可见 = [&](const 区块坐标& key) -> bool
        {
            const float 中心x = static_cast<float>(key.x * 区块边长) + static_cast<float>(区块边长) * 0.5f;
            const float 中心z = static_cast<float>(key.z * 区块边长) + static_cast<float>(区块边长) * 0.5f;
            const float dx = 中心x - camera_state.position[0];
            const float dz = 中心z - camera_state.position[2];
            //超出可视半径
            if (dx * dx + dz * dz > 区块可视距离 * 区块可视距离)
                return false;
            //位于相机背后且超出余量
            const float 前向投影 = dx * 相机前向x + dz * 相机前向z;
            if (前向投影 < -(static_cast<float>(区块边长) * 0.75f + 8.0f))
                return false;
            return true;
        };

        //天空穹顶：绘制于场景最前（不写深度，后续地形与角色覆盖），低画质档跳过
        if (设置.画质档 > 0u && sky_dome_mesh != 0)
        {
            const 天空时段 时段 = 天空时段判定(世界钟.时刻获取());
            const SilverEngine::Material_Handle 天空材质 =
                sky_dome_materials[static_cast<std::uint32_t>(时段)];
            if (天空材质 != 0)
            {
                float 穹顶变换[16] = {};
                const float 穹顶位置[3] = { camera_state.position[0],
                    camera_state.position[1], camera_state.position[2] };
                //半径 8：大于近平面且小于雾起始距离，避免天空被距离雾染色
                const float 穹顶缩放[3] = { 8.0f, 8.0f, 8.0f };
                transform_build(穹顶变换, 穹顶位置, 0.0f, 穹顶缩放);
                renderer.resource().material_bind_set(天空材质);
                renderer.resource().mesh_draw(sky_dome_mesh, 穹顶变换, nullptr);
                renderer.resource().material_bind_set(0);
            }
        }

        //地形网格：按区块主导地貌绑定分区贴图材质（缺失时回落细节材质/纯区块色）
        const float 雪线 = 外观数值("地形.雪线高度", 78.0f);
        const float unit_scale[3] = { 1.0f, 1.0f, 1.0f };
        //AI 重制地表贴图亮度已足够；略降红升蓝把偏黄绿草色校正为参考图的通透翠绿
        const float 白色贴图色[4] = { 0.90f, 1.0f, 1.08f, 1.0f };
        for (const 区块坐标& key : 流式.区块集获取())
        {
            const SilverEngine::Mesh_Handle handle = 世界网格.网格获取(key);
            //跳过无几何体的区块
            if (handle == 0)
                continue;
            //跳过被粗剔除的区块
            if (!区块可见(key))
                continue;

            float chunk_transform[16] = {};
            const float chunk_position[3] = {
                static_cast<float>(key.x * 区块边长), 0.0f,
                static_cast<float>(key.z * 区块边长) };
            transform_build(chunk_transform, chunk_position, 0.0f, unit_scale);
            //区块平滑配色：缓存 4×4 采样平均色，避免按中心点硬切导致区块边界色差
            float chunk_color[4] = {};
            auto 色迭代 = 区块颜色缓存.find(key);
            if (色迭代 == 区块颜色缓存.end())
            {
                std::array<float, 4> 新色{};
                区块颜色计算(存档.种子, key, 新色.data());
                色迭代 = 区块颜色缓存.emplace(key, 新色).first;
            }
            chunk_color[0] = 色迭代->second[0];
            chunk_color[1] = 色迭代->second[1];
            chunk_color[2] = 色迭代->second[2];
            chunk_color[3] = 色迭代->second[3];
            //主导地貌贴图材质（按区块缓存）
            auto 地貌迭代 = 区块地貌缓存.find(key);
            if (地貌迭代 == 区块地貌缓存.end())
            {
                const int 类别 = 区块地貌类别计算(存档.种子, key, 雪线);
                地貌迭代 = 区块地貌缓存.emplace(key, 类别).first;
            }
            const SilverEngine::Material_Handle 地貌材质 = biome_materials[地貌迭代->second];
            if (地貌材质 != 0)
            {
                renderer.resource().material_bind_set(地貌材质);
                renderer.resource().mesh_draw(handle, chunk_transform, 白色贴图色);
                renderer.resource().material_bind_set(0);
            }
            else if (terrain_material != 0)
            {
                renderer.resource().material_bind_set(terrain_material);
                renderer.resource().mesh_draw(handle, chunk_transform, chunk_color);
                renderer.resource().material_bind_set(0);
            }
            else
                renderer.resource().mesh_draw(handle, chunk_transform, chunk_color);
        }

        //海平面水面：按区块铺半透明水片（地形高于水面的部分自然遮挡）
        if (cube_mesh != 0)
        {
            const float 海平面 = 玩法参数获取().地形海平面;
            //水面贴图材质：贴图自带冷蓝青波纹色，绘制色取白色与透明度
            if (water_material != 0)
                renderer.resource().material_bind_set(water_material);
            //水面片相对海平面的抬升（外观可配，避免与地形顶面 Z 冲突）
            const float 水面抬升 = 外观数值("地形.水面抬升", 0.06f);
            const SilverEngine::Ui_Color 水色 = 外观颜色("地形.水色",
                0.10f, 0.32f, 0.55f, 0.62f);
            const float 水rgba[4] = { 水色.r, 水色.g, 水色.b, 水色.a };
            for (const 区块坐标& key : 流式.区块集获取())
            {
                //被粗剔除的区块不铺水面
                if (!区块可见(key))
                    continue;
                /*
                仅低洼区块铺水面
                水面片为整区块大小，地形高于海平面的区块完全遮挡它，铺了只会白占实例名额；
                取区块中心与四角高度，任一点低于海平面才需要水面。
                */
                const std::int32_t 列起点x = key.x * 区块边长;
                const std::int32_t 列起点z = key.z * 区块边长;
                const std::int32_t 列终点 = 区块边长 - 1;
                const 地形列 中心列 = 地形列生成(存档.种子,
                    列起点x + 区块边长 / 2, 列起点z + 区块边长 / 2);
                bool 需要水面 = 中心列.高度 < 海平面 + 12.0f;
                if (需要水面)
                {
                    需要水面 = 中心列.高度 < 海平面
                        || 地形列生成(存档.种子, 列起点x, 列起点z).高度 < 海平面
                        || 地形列生成(存档.种子, 列起点x + 列终点, 列起点z).高度 < 海平面
                        || 地形列生成(存档.种子, 列起点x, 列起点z + 列终点).高度 < 海平面
                        || 地形列生成(存档.种子, 列起点x + 列终点, 列起点z + 列终点).高度 < 海平面;
                }
                //无需水面的区块跳过
                if (!需要水面)
                    continue;
                float water_transform[16] = {};
                const float water_position[3] = {
                    static_cast<float>(key.x * 区块边长) + static_cast<float>(区块边长) * 0.5f,
                    海平面 + 水面抬升,
                    static_cast<float>(key.z * 区块边长) + static_cast<float>(区块边长) * 0.5f };
                const float water_scale[3] = {
                    static_cast<float>(区块边长), 0.08f, static_cast<float>(区块边长) };
                transform_build(water_transform, water_position, 0.0f, water_scale);
                if (water_material != 0)
                {
                    const float 水贴图色[4] = { 1.0f, 1.0f, 1.0f, 水色.a };
                    renderer.resource().mesh_draw(cube_mesh, water_transform, 水贴图色);
                }
                else
                    renderer.resource().mesh_draw(cube_mesh, water_transform, 水rgba);
            }
            if (water_material != 0)
                renderer.resource().material_bind_set(0);
        }

        //世界掉落物：小型旋转立方体
        if (cube_mesh != 0)
        {
            for (std::int32_t index = 0; index < 掉落物.容量(); ++index)
            {
                const 掉落实体 drop = 掉落物.快照获取(index);
                //跳过空槽
                if (!drop.活动)
                    continue;
                float drop_transform[16] = {};
                const float drop_edge = 外观数值("掉落物.边长", 0.25f);
                const float drop_scale[3] = { drop_edge, drop_edge, drop_edge };
                transform_build(drop_transform, drop.position,
                    simulated_seconds * 2.0f + static_cast<float>(index), drop_scale);
                const SilverEngine::Ui_Color drop_color = 外观颜色("掉落物.颜色",
                    0.95f, 0.78f, 0.25f, 1.0f);
                const float drop_rgba[4] = { drop_color.r, drop_color.g, drop_color.b,
                    drop_color.a };
                renderer.resource().mesh_draw(cube_mesh, drop_transform, drop_rgba);
            }
        }

        //玩家角色：除第一人称外均绘制自身（第三人称 / 越肩 / 正面 / 俯瞰）
        if (玩家 != nullptr && 相机.模式获取() != 相机模式::第一人称)
        {
            //首次启用时加载角色模型（失败回落方块占位）
            if (!player_model_tried)
                玩家模型加载();
            //模型可用则绘制模型
            if (player_mesh != 0)
                玩家模型绘制(玩家->状态获取());
            //模型不可用时保持原方块占位
            else if (cube_mesh != 0)
            {
                const 玩家状态& player_state = 玩家->状态获取();
                //身体
                float body_transform[16] = {};
                const float body_width = 外观数值("玩家.身体宽度", 0.6f);
                const float body_height = 外观数值("玩家.身体高度", 1.8f);
                const float body_position[3] = { player_state.position[0],
                    player_state.position[1] + 外观数值("玩家.身体中心Y偏移", 0.9f),
                    player_state.position[2] };
                const float body_scale[3] = { body_width, body_height, body_width };
                transform_build(body_transform, body_position, player_state.yaw, body_scale);
                const SilverEngine::Ui_Color body_color = 外观颜色("玩家.身体颜色",
                    0.20f, 0.42f, 0.70f, 1.0f);
                const float body_rgba[4] = { body_color.r, body_color.g, body_color.b,
                    body_color.a };
                renderer.resource().mesh_draw(cube_mesh, body_transform, body_rgba);
                //头部
                float head_transform[16] = {};
                const float head_edge = 外观数值("玩家.头部边长", 0.42f);
                const float head_position[3] = { player_state.position[0],
                    player_state.position[1] + 外观数值("玩家.头部Y偏移", 2.1f),
                    player_state.position[2] };
                const float head_scale[3] = { head_edge, head_edge, head_edge };
                transform_build(head_transform, head_position, player_state.yaw, head_scale);
                const SilverEngine::Ui_Color head_color = 外观颜色("玩家.头部颜色",
                    0.92f, 0.76f, 0.62f, 1.0f);
                const float head_rgba[4] = { head_color.r, head_color.g, head_color.b,
                    head_color.a };
                renderer.resource().mesh_draw(cube_mesh, head_transform, head_rgba);
            }
        }
    }

    bool 游戏应用::玩家模型加载(void)
    {
        //只尝试一次（失败后保持方块占位）
        if (player_model_tried)
            return player_mesh != 0;
        player_model_tried = true;

        //总耗时计时（47 MB FBX 解析耗时定位用）
        const 计时时钟::time_point 加载开始 = 计时时钟::now();

        //模型路径（exe/assets 下，纯 ASCII 以避开窄路径编码问题）
        const std::string 模型路径 =
            路径文本(资产路径(std::filesystem::path(u8"models/player/guanxingcai/model.fbx")));
        bool 蒙皮 = false;
        std::uint32_t 骨骼数 = 0;
        const 计时时钟::time_point 网格开始 = 计时时钟::now();
        //清洗网格产出的绑定姿态渲染包围盒（用于身高归一与脚底对齐）
        float 清洗最小[3] = { 0.0f, 0.0f, 0.0f };
        float 清洗最大[3] = { 0.0f, 0.0f, 0.0f };
        bool 清洗成功 = false;
        //FBX 材质槽名称（按槽顺序，用于服装贴图映射）
        std::vector<std::string> 材质名;
        /*
        优先走网格清洗构建（合并蒙皮图元并剔除两鞋连桥三角面）；
        解析或创建失败时回落到引擎原生 FBX 网格加载，保证模型仍可显示。
        */
        清洗成功 = 蒙皮网格清洗构建(renderer, 模型路径, player_mesh, &蒙皮, &骨骼数,
            清洗最小, 清洗最大, &材质名);
        if (!清洗成功)
        {
            SilverEngine::logger.warn("玩家模型：清洗网格构建失败，回落引擎原生加载");
            if (!SilverEngine::fbx_mesh_load(renderer, 模型路径, player_mesh, &蒙皮, &骨骼数))
            {
                SilverEngine::logger.warn("玩家模型：加载失败 {}", 模型路径);
                player_mesh = 0;
                return false;
            }
        }
        player_skinned = 蒙皮;
        player_bone_count = 骨骼数;
        SilverEngine::logger.info("玩家模型：网格已创建（句柄 {}，蒙皮 {}，骨骼 {}，耗时 {:.1f} ms）",
            player_mesh, 蒙皮 ? "是" : "否", 骨骼数, 毫秒差(网格开始, 计时时钟::now()));

        //骨架：仅蒙皮且在单演员骨骼上限内才启用动画链路
        if (蒙皮 && 骨骼数 > 0 && 骨骼数 <= SilverEngine::ANIMATION_ACTOR_BONES_MAX)
        {
            const 计时时钟::time_point 骨架开始 = 计时时钟::now();
            SilverEngine::Skeleton_Asset 骨架{};
            if (SilverEngine::fbx_skeleton_load(模型路径, 骨架) && 骨架.valid())
            {
                //骨架资产按共享只读保存（动画门面按共享指针消费）
                player_skeleton =
                    std::make_shared<const SilverEngine::Animation_Skeleton>(std::move(骨架));
                SilverEngine::logger.info("玩家模型：骨架已加载（骨骼 {}，耗时 {:.1f} ms）",
                    player_skeleton->bone_count(), 毫秒差(骨架开始, 计时时钟::now()));
            }
            else
                SilverEngine::logger.warn("玩家模型：骨架加载失败 {}", 模型路径);
        }

        /*
        动作重定向
        动作源骨架（Pelvis/Spine/L_* 命名）与目标 VRM 骨架（J_Bip_* 命名）骨骼体系不同，
        无法按轨道名直接采样；改为按人形部位映射骨骼，用「源世界旋转增量 × 目标静置世界旋转」
        重定向到目标骨架（详见 动作重定向构建 与 玩家模型绘制）。
        */
        //全部动作片段：待机 / 行走 / 慢跑 / 快跑 / 跳跃
        const char* 动作名[5] = { "idle", "walk", "jog", "sprint", "jump" };
        const 计时时钟::time_point 动画开始 = 计时时钟::now();
        for (std::size_t 动作 = 0; 动作 < 5; ++动作)
        {
            const std::filesystem::path 动作路径 =
                std::filesystem::path(u8"models/player/guanxingcai/motions/")
                / (std::string(动作名[动作]) + ".fbx");
            const std::string 动画路径 = 路径文本(资产路径(动作路径));
            std::shared_ptr<const SilverEngine::Animation_Clip> 片段{};
            if (SilverEngine::fbx_animation_load(动画路径, 0, 片段) && 片段 != nullptr)
            {
                //首个成功动作的骨架作为动作源骨架（全部动作同源同骨架）
                if (player_source_skeleton == nullptr)
                {
                    SilverEngine::Skeleton_Asset 源骨架{};
                    if (SilverEngine::fbx_skeleton_load(动画路径, 源骨架) && 源骨架.valid())
                    {
                        player_source_skeleton = std::make_shared<const SilverEngine::Animation_Skeleton>(
                            std::move(源骨架));
                        SilverEngine::logger.info("玩家模型：动作源骨架已加载（骨骼 {}）",
                            player_source_skeleton->bone_count());
                    }
                    else
                        SilverEngine::logger.warn("玩家模型：动作源骨架加载失败 {}", 动画路径);
                }
                /*
                去掉动作自带位移
                源动作在根骨骼上带有水平位移轨道，循环播放时会让角色相对玩家位置漂移；
                统一移除全部平移轨道，骨骼局部平移回落绑定姿态，角色位移完全由玩家物理驱动。
                */
                auto 去位移片段 = std::make_shared<SilverEngine::Animation_Clip>(*片段);
                const std::size_t 原始轨道数 = 去位移片段->tracks.size();
                去位移片段->tracks.erase(
                    std::remove_if(去位移片段->tracks.begin(), 去位移片段->tracks.end(),
                        [](const SilverEngine::Animation_Track& 轨道)
                        {
                            return 轨道.channel == SilverEngine::Animation_Channel::Translation;
                        }),
                    去位移片段->tracks.end());
                const std::size_t 移除轨道数 = 原始轨道数 - 去位移片段->tracks.size();
                //裁剪尾段静止保持（如截短后的疾跑），避免循环末尾长时间停在末帧
                动作片段裁剪尾段停顿(*去位移片段);
                player_clips[动作] = 去位移片段;
                SilverEngine::logger.info(
                    "玩家模型：动作 {} 已加载（名 {}，时长 {:.2f} s，轨道 {}，移除位移轨道 {}）",
                    动作名[动作], 片段->name, 去位移片段->duration, 去位移片段->tracks.size(), 移除轨道数);
            }
            else
                SilverEngine::logger.warn("玩家模型：动作 {} 加载失败 {}", 动作名[动作], 动画路径);
        }
        SilverEngine::logger.info("玩家模型：动作加载耗时 {:.1f} ms", 毫秒差(动画开始, 计时时钟::now()));

        //构建重定向映射（目标骨架与动作源骨架齐备时）
        if (player_skeleton != nullptr && player_source_skeleton != nullptr)
        {
            const std::uint32_t 命中 = 动作重定向构建(*player_skeleton, *player_source_skeleton,
                player_retarget_source, player_source_rest_world, player_target_rest_world);
            player_retarget_ready = 命中 > 0;
            SilverEngine::logger.info("玩家模型：动作重定向映射 {} / {} 骨骼",
                命中, player_skeleton->bone_count());
        }

        //演员调色板区间：骨架与至少一个动作齐备才分配，否则退回静态绘制
        const bool 有动作 = player_clips[0] != nullptr || player_clips[1] != nullptr
            || player_clips[2] != nullptr || player_clips[3] != nullptr
            || player_clips[4] != nullptr;
        if (player_skeleton != nullptr && 有动作)
        {
            std::uint32_t 偏移 = 0;
            if (renderer.animation().actor_create(player_skeleton->bone_count(), 偏移))
            {
                player_palette_offset = 偏移;
                SilverEngine::logger.info("玩家模型：调色板区间已分配（偏移 {}，骨骼 {}）",
                    偏移, player_skeleton->bone_count());
            }
            else
            {
                //分配失败即放弃动画链路，避免每帧无效写入
                for (std::size_t 动作 = 0; 动作 < 5; ++动作)
                    player_clips[动作].reset();
                SilverEngine::logger.warn("玩家模型：调色板区间分配失败（骨骼 {}），退回静态绘制",
                    player_skeleton->bone_count());
            }
        }

        //包围盒归一：按目标身高缩放，并记录脚底偏移
        float 最小[3] = { 0.0f, 0.0f, 0.0f };
        float 最大[3] = { 0.0f, 0.0f, 0.0f };
        const float 目标身高 = 外观数值("玩家.模型身高", 1.7f);
        /*
        蒙皮网格按绑定姿态渲染包围盒对齐脚底：FBX 网格节点自带约 +1m 偏移，
        直接用网格局部包围盒会把角色整体抬高约 1m；清洗网格未产出包围盒时才回落局部包围盒。
        */
        bool 包围盒有效 = false;
        if (清洗成功 && 清洗最大[1] - 清洗最小[1] > 0.01f)
        {
            for (std::size_t 轴 = 0; 轴 < 3; ++轴)
            {
                最小[轴] = 清洗最小[轴];
                最大[轴] = 清洗最大[轴];
            }
            包围盒有效 = true;
        }
        else
            包围盒有效 = renderer.resource().mesh_bounds(player_mesh, 最小, 最大);
        if (包围盒有效)
        {
            const float 高度 = 最大[1] - 最小[1];
            player_model_scale = 高度 > 0.01f ? 目标身高 / 高度 : 1.0f;
            player_model_foot_offset = -最小[1] * player_model_scale;
            SilverEngine::logger.info("玩家模型：包围盒 y {:.2f}..{:.2f}，缩放 {:.3f}，脚底偏移 {:.3f}",
                最小[1], 最大[1], player_model_scale, player_model_foot_offset);
        }

        //贴图（基础色 / 粗糙度；法线与 AO 暂不挂接，保持二次元平涂画风）
        const std::string 基础色路径 =
            路径文本(资产路径(std::filesystem::path(u8"models/player/guanxingcai/textures/basecolor.jpg")));
        const std::string 粗糙度路径 =
            路径文本(资产路径(std::filesystem::path(u8"models/player/guanxingcai/textures/roughness.jpg")));
        if (!renderer.resource().texture_load_file(player_base_texture, 基础色路径))
        {
            SilverEngine::logger.warn("玩家模型：基础色贴图加载失败 {}", 基础色路径);
            player_base_texture = 0;
        }
        player_normal_texture = 0;
        if (!renderer.resource().texture_load_file(player_roughness_texture, 粗糙度路径))
            player_roughness_texture = 0;
        player_ao_texture = 0;
        SilverEngine::logger.info("玩家模型：贴图 基础色 {} 粗糙度 {}",
            player_base_texture, player_roughness_texture);

        //材质：默认场景管线 + PBR 粗糙度，贴图按句柄挂接
        SilverEngine::Material_Data 材质{};
        材质.pipeline = 0;
        材质.texture = player_base_texture;
        /*
        材质贴图 UV：V 轴翻转一次
        FBX 的 UV 竖直原点在左下，而采样端的贴图原点在左上，
        故 uv' = (u, 1 - v) 才能与图集对齐；不翻转会把每个 UV 岛采到图集黑底上（全身斑驳）。
        该变换对基础色 / 法线 / 粗糙度 / 遮蔽贴图一律适用（材质层共用同一 UV 变换）。
        */
        材质.uv_scale[0] = 1.0f;
        材质.uv_scale[1] = -1.0f;
        材质.uv_offset[0] = 0.0f;
        材质.uv_offset[1] = 1.0f;
        /*
        法线贴图暂不挂接
        FBX 载入不含切线，且 V 轴翻转后法线贴图的切向 Y 与实际几何不一致，
        实测整只角色出现大面积明暗噪斑；粗糙度与遮蔽贴图共用同一 UV，表现正常。
        */
        材质.normal_texture = 0;
        材质.normal_strength = 0.0f;
        材质.roughness_texture = player_roughness_texture;
        /*
        AO 贴图不挂接（二次元画风）
        原 AO 贴图带有写实布料褶皱暗纹，乘进环境光后会在白衬衫 / 皮肤上留下脏污斑块，
        与卡通平涂风格冲突；置 0 后引擎绑定白纹理（遮蔽恒为 1），明暗完全交给 toon 色阶。
        */
        材质.ao_texture = 0;
        材质.pbr_override = true;
        //参考方案光滑度 0.22 → 粗糙度 0.78
        材质.pbr_roughness = 0.78f;
        材质.pbr_metallic = 0.0f;
        /*
        二次元卡通着色（引擎内置 toon）：色阶量化 + 边缘光 + 硬边高光 + 偏冷暗部色调；
        角色材质逐物体覆盖，避免受场景全局参数变化影响。
        */
        材质.toon_override = true;
        材质.toon_steps = 3.0f;
        材质.toon_rim = 0.55f;
        材质.toon_specular = 0.35f;
        //肤色暗部偏暖玫红（参考二次元肤色通透感）
        材质.toon_shadow_tint[0] = 1.00f;
        材质.toon_shadow_tint[1] = 0.91f;
        材质.toon_shadow_tint[2] = 0.93f;
        //卡通明暗渐变贴图（替代硬色阶量化）
        材质.toon_ramp_texture = toon_ramp_texture;
        if (!renderer.resource().material_load(player_material, 材质))
        {
            SilverEngine::logger.warn("玩家模型：材质创建失败，改用纯色绘制");
            player_material = 0;
        }

        //分段材质：按 FBX 材质槽创建（槽 0 底模复用已创建材质，其余槽按名称加载服装贴图）
        player_materials.clear();
        if (player_material != 0 && !材质名.empty())
        {
            player_materials.assign(材质名.size(), player_material);
            //服装材质名 → 贴图文件映射
            const std::pair<const char*, const char*> 服装贴图[] = {
                { "V2_Tshirt_v2_mat", "v2_tshirt.jpg" },
                { "V2_CorsetA_mat", "v2_corset.jpg" },
                { "V2_Shorts_mat", "v2_shorts.jpg" },
                { "V2_LegRingA_mat", "v2_legring.jpg" },
                { "V2_Socks_mat", "v2_socks.jpg" },
                { "V2_Shoes_mat", "v2_shoes.jpg" },
                { "V6_Shoes_AI_mat", "v6_shoes.jpg" },
                { "V2_AccessoriesV1_mat", "v2_accessories.jpg" },
                { "V3_Necklace_AI_mat", "v3_necklace.jpg" },
                { "V6_AccessoryAI_mat", "v6_accessory.jpg" }
            };
            for (std::size_t 槽 = 0; 槽 < 材质名.size(); ++槽)
            {
                //底模槽保持肤色材质
                if (槽 == 0 || 材质名[槽] == "tripo_mat")
                    continue;
                const char* 贴图文件 = nullptr;
                for (const auto& 项 : 服装贴图)
                {
                    if (材质名[槽] == 项.first)
                    {
                        贴图文件 = 项.second;
                        break;
                    }
                }
                //未识别的材质槽沿用底模材质
                if (贴图文件 == nullptr)
                    continue;
                const std::string 服装贴图路径 = 路径文本(资产路径(
                    std::filesystem::path(u8"models/player/guanxingcai/textures/") / 贴图文件));
                std::uint64_t 服装贴图句柄 = 0;
                if (!renderer.resource().texture_load_file(服装贴图句柄, 服装贴图路径))
                {
                    SilverEngine::logger.warn("玩家模型：服装贴图加载失败 {}（材质 {}）",
                        服装贴图路径, 材质名[槽]);
                    continue;
                }
                SilverEngine::Material_Data 服装材质 = 材质;
                服装材质.texture = 服装贴图句柄;
                //服装无粗糙度贴图，清空以沿用标量粗糙度
                服装材质.roughness_texture = 0;
                //服装暗部偏冷蓝紫，与暖色肤色形成冷暖对比
                服装材质.toon_shadow_tint[0] = 0.90f;
                服装材质.toon_shadow_tint[1] = 0.89f;
                服装材质.toon_shadow_tint[2] = 0.98f;
                服装材质.toon_rim = 0.45f;
                服装材质.toon_ramp_texture = toon_ramp_texture;
                //配饰与鞋加算高光球（黑底白斑贴图，sphere_mode=2 加算）
                const std::string 槽名 = 材质名[槽];
                if (sphere_map_texture != 0
                    && (槽名.find("Accessor") != std::string::npos
                        || 槽名.find("Necklace") != std::string::npos
                        || 槽名.find("Shoes") != std::string::npos))
                {
                    服装材质.sphere_texture = sphere_map_texture;
                    服装材质.sphere_mode = 2;
                }
                SilverEngine::Material_Handle 服装句柄 = 0;
                if (renderer.resource().material_load(服装句柄, 服装材质))
                    player_materials[槽] = 服装句柄;
                else
                    SilverEngine::logger.warn("玩家模型：服装材质创建失败（材质 {}）", 材质名[槽]);
            }
            SilverEngine::logger.info("玩家模型：分段材质 {} 槽", player_materials.size());
        }

        const bool 动画启用 = player_clips[0] != nullptr || player_clips[1] != nullptr
            || player_clips[2] != nullptr || player_clips[3] != nullptr
            || player_clips[4] != nullptr;
        SilverEngine::logger.info(
            "玩家模型：已加载（缩放 {:.2f}，脚底偏移 {:.2f}，蒙皮 {}，骨骼 {}，动画 {}，耗时 {:.1f} ms）",
            player_model_scale, player_model_foot_offset, 蒙皮 ? "是" : "否", 骨骼数,
            动画启用 ? "启用" : "未启用", 毫秒差(加载开始, 计时时钟::now()));
        return true;
    }

    void 游戏应用::玩家模型绘制(const 玩家状态& player_state)
    {
        //模型不可用直接返回
        if (player_mesh == 0)
            return;

        //变换：脚底贴玩家位置，按偏航旋转并统一缩放
        //模型正面朝 +Z，玩家前进方向为 -Z，需额外加 π 朝向偏移使正面朝向前进方向
        float 变换[16] = {};
        const float 位置[3] = { player_state.position[0],
            player_state.position[1] + player_model_foot_offset, player_state.position[2] };
        const float 缩放[3] = { player_model_scale, player_model_scale, player_model_scale };
        transform_build(变换, 位置, player_state.yaw + 3.14159265f, 缩放);
        //接触阴影落点（默认玩家脚下；取证取景时跟随前置模型）
        float 阴影锚点[3] = { 位置[0], 位置[1], 位置[2] };
        /*
        离屏取证取景（仅 --capture 生效）
        把模型摆到相机正前方固定距离并正面朝向相机，避免第三人称相机被地形遮挡，
        便于逐像素核对贴图与材质；正常游玩路径不受影响。
        */
        if (config.抓图前置模型)
        {
            const 相机状态& 眼点 = 相机.状态获取();
            //相机前向（注视点 - 眼点，未归一化）
            float 前向[3] = { 眼点.target[0] - 眼点.position[0],
               眼点.target[1] - 眼点.position[1], 眼点.target[2] - 眼点.position[2] };
            const float 长度 = std::sqrt(前向[0] * 前向[0] + 前向[1] * 前向[1] + 前向[2] * 前向[2]);
            //前向为零时退回 -Z
            if (长度 < 0.0001f)
            {
                前向[0] = 0.0f;
                前向[1] = 0.0f;
                前向[2] = -1.0f;
            }
            else
            {
                前向[0] /= 长度;
                前向[1] /= 长度;
                前向[2] /= 长度;
            }
            //取景距离（米）：模型身高 1.7 m，2.6 m 处约占画面竖向六成
            const float 取景距离 = 2.6f;
            const float 取景位置[3] = { 眼点.position[0] + 前向[0] * 取景距离,
                眼点.position[1] + 前向[1] * 取景距离 - 0.85f,
                眼点.position[2] + 前向[2] * 取景距离 };
            //令模型正面指向相机（-前向）即可正对镜头
            const float 取景偏航 = std::atan2(-前向[0], -前向[2]);
            transform_build(变换, 取景位置, 取景偏航, 缩放);
            for (int 分量 = 0; 分量 < 3; ++分量)
                阴影锚点[分量] = 取景位置[分量];
        }

        /*
        角色接触阴影：脚下径向渐变椭圆（Alpha 混合、不写深度）
        贴在锚点所在列的地表顶面（地形高度 + 1）上方，先于角色绘制。
        */
        if (shadow_blob_material != 0 && cube_mesh != 0)
        {
            const std::int32_t 列x = static_cast<std::int32_t>(std::floor(阴影锚点[0]));
            const std::int32_t 列z = static_cast<std::int32_t>(std::floor(阴影锚点[2]));
            const float 地面y = static_cast<float>(地形高度生成(存档.种子, 列x, 列z)) + 1.0f;
            float 阴影变换[16] = {};
            const float 接触阴影位置[3] = { 阴影锚点[0], 地面y + 0.04f, 阴影锚点[2] };
            const float 接触阴影缩放[3] = { 1.25f, 0.02f, 0.92f };
            transform_build(阴影变换, 接触阴影位置, 0.0f, 接触阴影缩放);
            renderer.resource().material_bind_set(shadow_blob_material);
            //mesh_draw 的颜色参数覆盖材质色调（含 alpha），此处直接给近黑冷灰半透明阴影色
            const float 接触阴影色[4] = { 0.03f, 0.04f, 0.06f, 0.85f };
            renderer.resource().mesh_draw(cube_mesh, 阴影变换, 接触阴影色);
            renderer.resource().material_bind_set(0);
        }

        /*
        蒙皮路径：源骨架采样动作 → 世界旋转增量重定向到目标骨架 → 写调色板 → 分段绘制
        源动作骨架与目标 VRM 骨架骨骼命名不同，按人形映射逐骨重定向；
        重定向不可用时退回引擎原生采样（老路径）。
        */
        //当前动作片段（下标由 update 中的动作状态机维护；缺失时退回静态绘制）
        const std::shared_ptr<const SilverEngine::Animation_Clip>& 当前片段 =
            player_clips[player_clip_index];
        if (player_skinned && player_palette_offset != 调色板偏移无效
            && player_skeleton != nullptr && 当前片段 != nullptr)
        {
            bool 已写入 = false;
            //重定向路径：源世界增量 × 目标静置世界 → 目标局部旋转
            if (player_retarget_ready && player_source_skeleton != nullptr
                && player_retarget_source.size() == static_cast<std::size_t>(player_bone_count)
                && player_target_rest_world.size() == static_cast<std::size_t>(player_bone_count) * 4u
                && player_source_rest_world.size()
                    == static_cast<std::size_t>(player_source_skeleton->bone_count()) * 4u)
            {
                SilverEngine::Animation_Pose 源姿态;
                if (SilverEngine::animation_clip_pose_build(*当前片段, player_source_skeleton,
                    player_clip_time, true, 源姿态))
                {
                    //源骨架当前世界旋转
                    const std::uint32_t 源骨数 = player_source_skeleton->bone_count();
                    std::vector<float> 源世界;
                    姿态世界旋转构建(*player_source_skeleton, 源姿态.local_rotation, 源世界);
                    //目标姿态复位绑定姿态，再逐骨写入重定向局部旋转
                    SilverEngine::Animation_Pose 目标姿态;
                    if (目标姿态.build(player_skeleton))
                    {
                        std::vector<float> 目标世界(
                            static_cast<std::size_t>(player_bone_count) * 4u, 0.0f);
                        for (std::uint32_t 骨 = 0; 骨 < player_bone_count; ++骨)
                        {
                            const SilverEngine::Animation_Bone* 节点 = player_skeleton->bone_get(骨);
                            //节点缺失跳过
                            if (节点 == nullptr)
                                continue;
                            const std::size_t 基址 = static_cast<std::size_t>(骨) * 4u;
                            const std::uint32_t 源骨 = player_retarget_source[骨];
                            float 局部[4] = {};
                            //映射骨：世界旋转增量重定向
                            if (源骨 < 源骨数)
                            {
                                //源静置世界旋转的共轭
                                float 源共轭[4] = {};
                                SilverEngine::detail::bone_quaternion_conjugate(
                                    &player_source_rest_world[static_cast<std::size_t>(源骨) * 4u],
                                    源共轭);
                                //世界增量 = 源当前世界 × 源静置共轭
                                float 增量[4] = {};
                                SilverEngine::detail::bone_quaternion_multiply(
                                    &源世界[static_cast<std::size_t>(源骨) * 4u], 源共轭, 增量);
                                //目标当前世界 = 世界增量 × 目标静置世界
                                float 目标当前世界[4] = {};
                                SilverEngine::detail::bone_quaternion_multiply(
                                    增量, &player_target_rest_world[基址], 目标当前世界);
                                SilverEngine::detail::bone_quaternion_normalize(
                                    目标当前世界, 目标当前世界);
                                //目标局部 = 父世界共轭 × 目标当前世界
                                if (节点->parent >= 0 && static_cast<std::uint32_t>(节点->parent) < 骨)
                                {
                                    float 父共轭[4] = {};
                                    SilverEngine::detail::bone_quaternion_conjugate(
                                        &目标世界[static_cast<std::size_t>(节点->parent) * 4u], 父共轭);
                                    SilverEngine::detail::bone_quaternion_multiply(
                                        父共轭, 目标当前世界, 局部);
                                }
                                else
                                    for (std::size_t 分量 = 0; 分量 < 4; ++分量)
                                        局部[分量] = 目标当前世界[分量];
                                SilverEngine::detail::bone_quaternion_normalize(局部, 局部);
                                for (std::size_t 分量 = 0; 分量 < 4; ++分量)
                                    目标世界[基址 + 分量] = 目标当前世界[分量];
                            }
                            else
                            {
                                //未映射骨：保持绑定局部旋转
                                SilverEngine::detail::bone_quaternion_normalize(
                                    节点->bind_rotation, 局部);
                                if (节点->parent >= 0 && static_cast<std::uint32_t>(节点->parent) < 骨)
                                    SilverEngine::detail::bone_quaternion_multiply(
                                        &目标世界[static_cast<std::size_t>(节点->parent) * 4u],
                                        局部, &目标世界[基址]);
                                else
                                    for (std::size_t 分量 = 0; 分量 < 4; ++分量)
                                        目标世界[基址 + 分量] = 局部[分量];
                                SilverEngine::detail::bone_quaternion_normalize(
                                    &目标世界[基址], &目标世界[基址]);
                            }
                            目标姿态.rotation_set(骨, 局部);
                        }
                        已写入 = renderer.animation().actor_palette_write(player_palette_offset,
                            player_skeleton, 目标姿态);
                    }
                }
            }
            //重定向不可用：沿用引擎原生采样
            if (!已写入)
                已写入 = renderer.animation().actor_clip_write(player_palette_offset, *当前片段,
                    player_skeleton, player_clip_time, true);
            if (已写入)
            {
                //蒙皮绘制：调色板区间作为 set0 binding5 起点；材质走分段重载
                if (!player_materials.empty())
                {
                    renderer.resource().mesh_draw_skinned_sections(player_mesh, 变换,
                        player_palette_offset, player_materials.data(),
                        static_cast<std::uint32_t>(player_materials.size()), nullptr);
                }
                else if (player_material != 0)
                {
                    const SilverEngine::Material_Handle 材质[1] = { player_material };
                    renderer.resource().mesh_draw_skinned_sections(player_mesh, 变换,
                        player_palette_offset, 材质, 1, nullptr);
                }
                else
                    renderer.resource().mesh_draw_skinned(player_mesh, 变换, player_palette_offset);
                return;
            }
        }

        //静态回落：有材质走分段绘制（多材质段按槽绑定各自材质）
        if (!player_materials.empty())
        {
            renderer.resource().mesh_draw_sections(player_mesh, 变换,
                player_materials.data(), static_cast<std::uint32_t>(player_materials.size()));
            return;
        }
        if (player_material != 0)
        {
            const SilverEngine::Material_Handle 材质[1] = { player_material };
            renderer.resource().mesh_draw_sections(player_mesh, 变换, 材质, 1);
            return;
        }
        //无材质退化为纯色
        const float 颜色[4] = { 0.82f, 0.80f, 0.78f, 1.0f };
        renderer.resource().mesh_draw(player_mesh, 变换, 颜色);
    }

    void 游戏应用::世界光照明应用(void)
    {
        //玩家位置（未创建时退回启动相机位置）
        float 玩家位置[3] = { config.相机位置[0], config.相机位置[1], config.相机位置[2] };
        if (玩家 != nullptr)
        {
            const 玩家状态& 状态 = 玩家->状态获取();
            玩家位置[0] = 状态.position[0];
            玩家位置[1] = 状态.position[1];
            玩家位置[2] = 状态.position[2];
        }

        //发光掉落物位置（实际登记数量由光照配置的上限约束）
        点光源输入 点光[8] = {};
        std::uint32_t 点光数量 = 0;
        for (std::int32_t index = 0; index < 掉落物.容量() && 点光数量 < 8; ++index)
        {
            const 掉落实体 drop = 掉落物.快照获取(index);
            //跳过空槽
            if (!drop.活动)
                continue;
            点光[点光数量].位置[0] = drop.position[0];
            点光[点光数量].位置[1] = drop.position[1];
            点光[点光数量].位置[2] = drop.position[2];
            ++点光数量;
        }

        /*
        补光方向取相机前向（从相机指向注视点）
        头灯式补光始终照亮镜头可见面，避免角色正面背光时整片落入暗部色阶。
        */
        const 相机状态& 相机当前 = 相机.状态获取();
        float 补光方向[3] = { 相机当前.target[0] - 相机当前.position[0],
            相机当前.target[1] - 相机当前.position[1],
            相机当前.target[2] - 相机当前.position[2] };
        const float 补光长度 = std::sqrt(补光方向[0] * 补光方向[0]
            + 补光方向[1] * 补光方向[1] + 补光方向[2] * 补光方向[2]);
        if (补光长度 > 0.0001f)
        {
            补光方向[0] /= 补光长度;
            补光方向[1] /= 补光长度;
            补光方向[2] /= 补光长度;
        }
        else
        {
            补光方向[0] = 0.0f;
            补光方向[1] = 0.0f;
            补光方向[2] = -1.0f;
        }
        //交给光照系统统一写入场景（方向光/环境光/天空色/雾/点光源/补光）
        光照.应用(renderer, 世界钟, 玩家位置, 点光, 点光数量, 补光方向);
    }

    void 游戏应用::画质应用(void)
    {
        //档位未变化不重复下发
        if (applied_quality == 设置.画质档)
            return;
        applied_quality = 设置.画质档;
        //阴影分辨率：高/中 2048，低 1024（引擎仅支持 512/1024/2048；当前方向光阴影已关闭，保留配置）
        renderer.scene().shadow_resolution_set(设置.画质档 >= 1u ? 2048u : 1024u);
        /*
        反向外扩描边为全场景管线（含地形双面索引），开启会把地形外扩成整屏遮挡；
        暂不启用全局描边，保持关闭（角色材质高光与边缘光负责轮廓分离）。
        */
        renderer.scene().outline_clear();
        /*
        后处理链（泛光 + 分级调色）：中/高档启用，低档关闭回落直通路径。
        */
        if (post_pipelines[0] != 0 && post_targets[0] != 0)
        {
            if (设置.画质档 > 0u)
            {
                const std::uint64_t 链[4] = { post_pipelines[0], post_pipelines[1],
                    post_pipelines[2], post_pipelines[3] };
                renderer.device().post_chain_set(链, 4);
                //泛光：较高阈值只提取高光（云边/高光点），低强度避免整片发白
                renderer.device().post_stage_param_set(0, 0.72f, 0.12f, 1.0f);
                renderer.device().post_stage_param_set(1, 0.0f, 0.0f, 2.0f);
                renderer.device().post_stage_param_set(2, 0.0f, 0.0f, 0.22f);
                //分级调色：轻提饱和与轻微对比，保持二次元通透色彩
                renderer.device().post_stage_param4_set(3, 0.0f, 0.95f, 1.0f, 1.08f);
                renderer.device().render_target_present_chain_set(post_targets, 4);
            }
            else
            {
                renderer.device().post_chain_set(nullptr, 0);
                renderer.device().render_target_present_chain_set(nullptr, 0);
            }
        }
        SilverEngine::logger.info("画质：档位 {}（天空盒 {}，阴影 {}，后处理 {}）",
            设置.画质档 == 0u ? "低" : (设置.画质档 == 1u ? "中" : "高"),
            设置.画质档 > 0u ? "开" : "关",
            设置.画质档 >= 1u ? 2048 : 1024,
            设置.画质档 > 0u ? "开" : "关");
    }

    bool 游戏应用::渲染贴图加载(void)
    {
        const auto 加载贴图 = [this](const char* 文件名, std::uint64_t& 句柄) -> bool
        {
            const std::string 路径 = 路径文本(资产路径(std::filesystem::path(u8"textures") / 文件名));
            if (!renderer.resource().texture_load_file(句柄, 路径))
            {
                SilverEngine::logger.warn("渲染贴图：加载失败 {}", 路径);
                句柄 = 0;
                return false;
            }
            return true;
        };
        加载贴图("terrain_detail.png", terrain_detail_texture);
        加载贴图("water_surface.png", water_surface_texture);
        加载贴图("toon_ramp.png", toon_ramp_texture);
        加载贴图("sphere_map.png", sphere_map_texture);
        //地形细节材质：中性亮灰贴图与区块色相乘，UV 按区块平铺 4 次
        if (terrain_detail_texture != 0)
        {
            SilverEngine::Material_Data 材质{};
            材质.texture = terrain_detail_texture;
            材质.uv_scale[0] = 4.0f;
            材质.uv_scale[1] = 4.0f;
            if (!renderer.resource().material_load(terrain_material, 材质))
            {
                SilverEngine::logger.warn("渲染贴图：地形细节材质创建失败");
                terrain_material = 0;
            }
        }
        //地貌分区贴图材质：草地/土壤/岩石/沙地/雪地，UV 按区块平铺 4 次
        {
            const char* 地貌贴图名[5] = { "terrain_grass.png", "terrain_dirt.png",
                "terrain_rock.png", "terrain_sand.png", "terrain_snow.png" };
            for (int 类 = 0; 类 < 5; ++类)
            {
                if (!加载贴图(地貌贴图名[类], biome_textures[类]))
                    continue;
                SilverEngine::Material_Data 材质{};
                材质.texture = biome_textures[类];
                材质.uv_scale[0] = 4.0f;
                材质.uv_scale[1] = 4.0f;
                if (!renderer.resource().material_load(biome_materials[类], 材质))
                {
                    SilverEngine::logger.warn("渲染贴图：地貌材质 {} 创建失败", 地貌贴图名[类]);
                    biome_materials[类] = 0;
                }
            }
        }
        //水面材质：冷蓝青波纹贴图，半透明混合、不写深度，UV 平铺 2 次
        if (water_surface_texture != 0)
        {
            SilverEngine::Material_Data 材质{};
            材质.texture = water_surface_texture;
            材质.blend = SilverEngine::Blend_Mode::Alpha;
            材质.depth_write = false;
            材质.uv_scale[0] = 4.0f;
            材质.uv_scale[1] = 4.0f;
            if (!renderer.resource().material_load(water_material, 材质))
            {
                SilverEngine::logger.warn("渲染贴图：水面材质创建失败");
                water_material = 0;
            }
        }
        /*
        角色接触阴影贴图与材质
        引擎阴影 pass 会把蒙皮网格按静态顶点解析导致巨大块状阴影，方向光阴影已关闭，
        改由脚下径向渐变椭圆承担角色接地阴影：64×64 RGBA，中心 alpha 1 向边缘平滑衰减到 0。
        */
        {
            constexpr std::uint32_t 贴图边 = 64;
            std::vector<std::uint8_t> 像素(static_cast<std::size_t>(贴图边) * 贴图边 * 4u, 0);
            for (std::uint32_t y = 0; y < 贴图边; ++y)
            {
                for (std::uint32_t x = 0; x < 贴图边; ++x)
                {
                    const float u = (static_cast<float>(x) + 0.5f)
                        / static_cast<float>(贴图边) * 2.0f - 1.0f;
                    const float v = (static_cast<float>(y) + 0.5f)
                        / static_cast<float>(贴图边) * 2.0f - 1.0f;
                    const float 衰减 = std::max(0.0f, 1.0f - std::sqrt(u * u + v * v));
                    const float 平滑 = 衰减 * 衰减 * (3.0f - 2.0f * 衰减);
                    std::uint8_t* 目标 = 像素.data()
                        + (static_cast<std::size_t>(y) * 贴图边 + x) * 4u;
                    目标[0] = 255u;
                    目标[1] = 255u;
                    目标[2] = 255u;
                    目标[3] = static_cast<std::uint8_t>(平滑 * 255.0f + 0.5f);
                }
            }
            if (renderer.resource().texture_load(shadow_blob_texture, 像素.data(), 贴图边, 贴图边))
            {
                SilverEngine::Material_Data 材质{};
                材质.texture = shadow_blob_texture;
                材质.blend = SilverEngine::Blend_Mode::Alpha;
                材质.depth_write = false;
                //近黑冷灰软阴影，关闭卡通高光与边缘光，避免受光后发亮
                材质.tint_override = true;
                材质.tint[0] = 0.03f;
                材质.tint[1] = 0.04f;
                材质.tint[2] = 0.06f;
                材质.tint[3] = 1.0f;
                材质.toon_override = true;
                材质.toon_steps = 0.0f;
                材质.toon_rim = 0.0f;
                材质.toon_specular = 0.0f;
                if (!renderer.resource().material_load(shadow_blob_material, 材质))
                {
                    SilverEngine::logger.warn("渲染贴图：接触阴影材质创建失败");
                    shadow_blob_material = 0;
                }
            }
            else
            {
                shadow_blob_texture = 0;
                SilverEngine::logger.warn("渲染贴图：接触阴影贴图创建失败");
            }
        }
        SilverEngine::logger.info("渲染贴图：地形 {}，水面 {}，卡通渐变 {}，高光球 {}，接触阴影 {}",
            terrain_detail_texture ? "就绪" : "缺失", water_surface_texture ? "就绪" : "缺失",
            toon_ramp_texture ? "就绪" : "缺失", sphere_map_texture ? "就绪" : "缺失",
            shadow_blob_material != 0 ? "就绪" : "缺失");
        return terrain_detail_texture != 0 || water_surface_texture != 0
            || toon_ramp_texture != 0 || sphere_map_texture != 0
            || shadow_blob_material != 0;
    }

    bool 游戏应用::后处理初始化(void)
    {
        const char* 顶点着色器 = "后处理.vert.spv";
        const char* 片元着色器[4] = { "亮部提取.frag.spv", "模糊.frag.spv",
            "泛光叠加.frag.spv", "分级调色.frag.spv" };
        for (int 级 = 0; 级 < 4; ++级)
        {
            if (!renderer.resource().pipeline_load(post_pipelines[级], 顶点着色器, 片元着色器[级]))
            {
                SilverEngine::logger.warn("后处理：管线 {} 登记失败", 片元着色器[级]);
                post_pipelines[级] = 0;
                for (int 前 = 0; 前 < 级; ++前)
                {
                    renderer.resource().pipeline_unload(post_pipelines[前]);
                    post_pipelines[前] = 0;
                }
                return false;
            }
        }
        if (!后处理目标重建())
        {
            SilverEngine::logger.warn("后处理：渲染目标创建失败，回落直通路径");
            for (int 级 = 0; 级 < 4; ++级)
            {
                renderer.resource().pipeline_unload(post_pipelines[级]);
                post_pipelines[级] = 0;
            }
            return false;
        }
        SilverEngine::logger.info("后处理：泛光 + 分级调色链已就绪（{}×{}）", post_width, post_height);
        return true;
    }

    bool 游戏应用::后处理目标重建(void)
    {
        const std::uint32_t 宽 = renderer.device().extent_width();
        const std::uint32_t 高 = renderer.device().extent_height();
        if (宽 == 0 || 高 == 0)
            return false;
        if (宽 == post_width && 高 == post_height && post_targets[0] != 0)
            return true;
        for (int 项 = 0; 项 < 4; ++项)
        {
            if (post_targets[项] != 0)
            {
                renderer.resource().render_target_destroy(post_targets[项]);
                post_targets[项] = 0;
            }
        }
        for (int 项 = 0; 项 < 4; ++项)
        {
            if (!renderer.resource().render_target_create(post_targets[项], 宽, 高))
            {
                SilverEngine::logger.warn("后处理：渲染目标 {} 创建失败", 项);
                for (int 前 = 0; 前 < 项; ++前)
                {
                    renderer.resource().render_target_destroy(post_targets[前]);
                    post_targets[前] = 0;
                }
                post_width = 0;
                post_height = 0;
                return false;
            }
        }
        post_width = 宽;
        post_height = 高;
        if (设置.画质档 > 0u && post_pipelines[0] != 0)
            renderer.device().render_target_present_chain_set(post_targets, 4);
        return true;
    }

    void 游戏应用::后处理释放(void)
    {
        renderer.device().post_chain_set(nullptr, 0);
        renderer.device().render_target_present_chain_set(nullptr, 0);
        for (int 项 = 0; 项 < 4; ++项)
        {
            if (post_targets[项] != 0)
            {
                renderer.resource().render_target_destroy(post_targets[项]);
                post_targets[项] = 0;
            }
            if (post_pipelines[项] != 0)
            {
                renderer.resource().pipeline_unload(post_pipelines[项]);
                post_pipelines[项] = 0;
            }
        }
        post_width = 0;
        post_height = 0;
    }

    void 游戏应用::transform_build(float out[16], const float position[3], float yaw,
        const float scale[3]) const
    {
        //绕 Y 轴旋转的三角函数
        const float cy = std::cos(yaw);
        const float sy = std::sin(yaw);

        /*
        列主序矩阵：前三列 = 旋转基向量 × 缩放，第四列 = 平移
        Ry = [ cy 0 sy; 0 1 0; -sy 0 cy ]
        */
        out[0] = cy * scale[0];
        out[1] = 0.0f;
        out[2] = -sy * scale[0];
        out[3] = 0.0f;

        out[4] = 0.0f;
        out[5] = scale[1];
        out[6] = 0.0f;
        out[7] = 0.0f;

        out[8] = sy * scale[2];
        out[9] = 0.0f;
        out[10] = cy * scale[2];
        out[11] = 0.0f;

        out[12] = position[0];
        out[13] = position[1];
        out[14] = position[2];
        out[15] = 1.0f;
    }
}
