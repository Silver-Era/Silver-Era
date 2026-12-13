#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

#include "Engine/EngineFoundation/src/loader/assets/Mesh_Loader/网格加载器.h"
#include "World/区块/区块坐标.h"

namespace Sliver_Era
{
    // 地形列高度（最高实心层索引；地表顶面世界坐标为 高度 + 1）
    std::int32_t 地形列高度(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z);
    // 地表顶面世界高度
    float 地形顶面高度(std::uint64_t seed, std::int32_t world_x, std::int32_t world_z);

    // 地形网格资产路径：<exe>/assets/meshes/关卡/区块_x_z.obj
    std::filesystem::path 地形网格资产路径(const 区块坐标& key);

    /*
    地形网格生成
    资产存在则直接使用资产网格；否则按高度场生成共享顶点网格。
    顶点坐标为区块局部坐标（区块原点 = 区块坐标 × 区块边长），与旧区块网格绘制口径一致。
    */
    void 地形网格生成(std::uint64_t seed, const 区块坐标& key, SilverEngine::Mesh_Data& data);

    /*
    碰撞网格落盘
    把区块网格按世界坐标写成 OBJ，返回绝对路径文本供碰撞体 mesh 几何引用；
    写入失败返回空串。
    */
    std::string 碰撞网格落盘(const 区块坐标& key, const SilverEngine::Mesh_Data& data);

    /*
    地形网格自检
    校验列高度范围与确定性、网格规模、法线归一、资产优先与碰撞网格落盘。
    */
    bool 地形网格自检运行(void);
}
