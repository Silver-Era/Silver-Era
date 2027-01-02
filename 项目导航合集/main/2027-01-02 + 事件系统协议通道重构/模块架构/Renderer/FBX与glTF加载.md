# FBX 与 glTF 渲染加载（Renderer/Asset）

> 依据版次：EngineRenderer `c09fa62` ｜ 更新日期：2026-12-16（版次内更新）

## 文件内目录

- §1 模块介绍
- §2 公开接口
- §3 私有实现
- §4 内部架构
- §5 设计细节
- §6 运行链路

## §1 模块介绍

本模块把 Foundation 解析出的 `Fbx_Asset` / `Gltf_Asset` 转换为渲染层资源（网格 / 材质 / 骨架 / 动画片段），并供场景装配按扩展名分派。

源码范围：

- `Engine/EngineRenderer/src/render/Asset/渲染fbx加载.h`
- `Engine/EngineRenderer/src/render/Asset/core/渲染fbx加载.cpp`
- `Engine/EngineRenderer/src/render/Asset/渲染gltf加载.h`
- `Engine/EngineRenderer/src/render/Asset/core/渲染gltf加载.cpp`
- 场景分派：`Engine/EngineRenderer/src/render/Scene/场景装配.cpp`
- 相关契约：`Asset_Scene.textures`（`Renderer/渲染器类型.h`）、`ANIMATION_ACTOR_BONES_MAX = 1024`（`Animation/动画数据.h`，2026-12-18 由 128 提升）

## §2 公开接口

### 2.1 渲染 FBX 加载（`渲染fbx加载.h`）

| 接口 | 说明 |
| --- | --- |
| `fbx_mesh_build(renderer, asset, mesh_out, skinned_out*, bone_count_out*)` | 含蒙皮图元走 `mesh_load_skinned_sections`（按图元材质分组生成分段，`section.material` 为图元材质全局下标；含形态目标时走 `mesh_load_skinned_morph`；bone_count 取各图元最大值）；否则静态图元合并为分段网格（`mesh_load_sections`，material 为槽下标，缺材质按 0） |
| `fbx_mesh_load(renderer, path, mesh_out, ...)` | 内部解析一次（关闭动画解析）后调用 build；失败清空句柄 |
| `fbx_material_build(renderer, asset, base_dir, materials_out, names_out*, textures_out*)` | 创建材质与贴图；`textures_out` 返回本次创建句柄；失败整体回退 |
| `fbx_material_load(renderer, path, ...)` | 内部解析一次（关闭骨架 / 动画）后调用 build |
| `fbx_skeleton_build(asset, Skeleton_Asset&)` | 经 System `fbx_skeleton_asset_build`；骨骼数超过 `ANIMATION_ACTOR_BONES_MAX` 拒绝并清空 |
| `fbx_skeleton_load(path, Skeleton_Asset&)` | 文件入口 |
| `fbx_animation_build(asset, clip_index, Animation_Clip&)` | `Fbx_Animation` → `Animation_Clip`（骨骼名 ＋ 通道 ＋ 关键帧；时长补足最大关键帧时间；`animation_clip_valid` 校验） |
| `fbx_animation_load(path, clip_index, shared_ptr<const Animation_Clip>&)` | 文件入口（关闭骨架解析） |
| `fbx_animation_names(_load)` | 读取动画名称清单 |

### 2.2 渲染 glTF 加载（`渲染gltf加载.h`）

| 接口 | 说明 |
| --- | --- |
| `gltf_mesh_build(renderer, asset, mesh_out)` | 逐节点按 parent 链累乘世界矩阵（环检测），图元烘焙后合并为分段网格；无节点引用网格时按网格单位变换装配 |
| `gltf_mesh_load(renderer, path, mesh_out)` | 文件入口 |
| `gltf_material_build(renderer, asset, base_dir, materials_out, names_out*, textures_out*)` | PBR 材质与贴图；金属度粗糙度贴图拆为两张 R 通道贴图；内嵌 `embedded_bytes` 优先内存解码，外部 `uri` 相对 `base_dir` 回退 |
| `gltf_material_load(renderer, path, ...)` | 文件入口 |

## §3 私有实现

### 3.1 FBX

- `fbx_texture_load`：内嵌字节 → `texture_image_load_memory` → `texture_load`；失败或外部路径时依次尝试 `base_dir + 相对路径`、`base_dir + 文件名`、原相对路径的 `texture_load_file`。
- `fbx_material_build`：有基础色贴图时 tint RGB 取白（避免 FBX 默认漫反射灰压暗贴图），仅取 alpha；无贴图时用基础色；粗糙度下限 0.06；自发光取颜色亮度，有自发光贴图且亮度为 0 时按 1.0；透明模式 2 → `Blend_Mode::Alpha`，1 → `alpha_cutoff = 0.5`；贴图按资产下标缓存复用。
- 回退：任一材质创建失败，卸载本次已建材质与贴图并清空输出。

### 3.2 glTF

- 列主序矩阵乘法 / 点变换 / 方向变换 / 单位化；`gltf_node_world_get` 三态（未访问 / 访问中 / 完成）检测环。
- `Gltf_Texture_Loader`：图像下标 → 句柄缓存；`image_pixels_load` 内嵌优先、外部 uri 归一化（反斜杠 / `%20` / `./`）；`split_metallic_roughness` 把 G 通道写入粗糙度灰度图、B 通道写入金属度灰度图（引擎材质分别读 R 通道）。
- 回退：材质创建失败卸载本次已建材质与贴图。

## §4 内部架构

```text
Foundation Fbx_Asset ──► 渲染fbx加载 ──► Mesh_Handle / Material_Handle[] / Skeleton_Asset / Animation_Clip
Foundation Gltf_Asset ─► 渲染gltf加载 ─► Mesh_Handle / Material_Handle[]
                                   │
场景装配（Scene/场景装配.cpp）─────┴─► 按扩展名分派（.fbx / .gltf / .glb / 其余 OBJ·MTL）
```

场景分派：

| 位置 | `.fbx` | `.gltf` / `.glb` | 其余 |
| --- | --- | --- | --- |
| 清单 `mesh` | `fbx_mesh_load` | `gltf_mesh_load` | `mesh_load_obj` |
| 清单 `mtl` | `fbx_material_load` | `gltf_material_load` | `material_load_mtl` |
| 关卡演员 `skeleton` | `fbx_skeleton_load` | — | `Animation_Skeleton::load_file`（JSON） |
| 关卡演员 `anim` | `Fbx_Loader` + `fbx_animation_build`（`#下标` / `#动画名`） | — | `animation_clip_load_file`（.anim JSON） |

## §5 设计细节

- **贴图生命周期**：FBX / glTF 材质创建的贴图句柄写入 `Asset_Scene::textures`，`level_bridge_unload` 与装配回退统一 `texture_unload`；MTL 旧路径保持原行为。
- **骨骼上限**：`ANIMATION_ACTOR_BONES_MAX` 64 → 128 → 1024（2026-12-18 覆盖 622 骨骼 MMD 模型）；调色板每帧槽容量 1024 不变；`mesh_load_skinned` / `mesh_load_skinned_sections` 的关节越界校验继续按 `bone_count` 生效。
- **蒙皮网格多材质（2026-12-18 更新）**：`fbx_mesh_build` 对蒙皮图元改走 `mesh_load_skinned_sections` / `mesh_load_skinned_morph`，按图元材质分组保存分段；绘制时用 `mesh_draw_skinned_sections(mesh, transform, palette_offset, materials, count)` 逐段绑定材质（材质 `pipeline = 0` 即可，蒙皮管线由 `forced_pipeline` 覆盖；贴图来自 `Material_Data`，详见[《动画》](动画.md)§5.3）。仅用 `mesh_draw_skinned` 时不带材质、采样当前全局绑定纹理（默认白纹理，表现为白模）。
- **蒙皮网格绘制入口**：`fbx_mesh_load` 对含蒙皮图元的资产返回 48 字节步长的蒙皮网格（`skinned_out = true`），**不可**用静态 `mesh_draw_sections` / `mesh_draw` 绘制（顶点步长 32 不匹配）；应使用 `mesh_draw_skinned` 或 `mesh_draw_skinned_sections`。
- **单位**：`Fbx_Loader` 默认自动归一化为米（`normalize_units = true`，按 FBX `UnitScaleFactor`），渲染层与调用方无需再手写 0.01 缩放；如需原始数值可在解析选项中关闭。坐标轴不做翻转（lowpoly rigged 为 Z-up、motions 为 Y-up）。
- **GLB 限制（2026-12-17 更新）**：`KHR_draco_mesh_compression` 已由 Foundation Draco 解码器支持（`ultra_raw.glb` 1,826,791 顶点 / 10,961,022 索引解析约 11.4 s）；静态 glTF 子集仍不支持蒙皮 / 动画 / 形态目标，未知必需扩展仍拒绝。
- **缓存分派（2026-12-17）**：共享网格 / 异步网格按扩展名分派 FBX 与 glTF；共享材质库支持 FBX/glTF 并跟踪贴图；共享动画支持 `.fbx#下标` / `#动画名`（见 `Renderer/资产加载.md`）。

## §6 运行链路

```text
fbx_mesh_load(renderer, path, mesh)
  → Fbx_Loader::load_file（关闭动画）
  → fbx_mesh_build：图元拼接 → mesh_load_skinned_sections / mesh_load_skinned_morph（含蒙皮）或 mesh_load_sections / mesh_load_morph（静态）

scene_bundle_load(清单)
  → 清单解析 → 目录拼接
  → mesh 行按扩展名分派 → fbx_mesh_load / gltf_mesh_load / mesh_load_obj
  → mtl 行按扩展名分派 → fbx_material_load / gltf_material_load / material_load_mtl
  → place 装配 Asset_Object；贴图记入 scene.textures

level_bridge_load(关卡)
  → 资产段落同上；演员 skeleton / anim 按扩展名分派
  → 骨架 → 调色板区间分配 → Asset_Actor
```

测试：`EngineRenderer/tests/src/资产/渲染FBX静态测试.cpp`、`渲染GLB测试.cpp`、`渲染FBX蒙皮动画测试.cpp`；真实资产验收见本轮执行报告 §4.3。

## 2026-12-18 增量（资产系统二期）

- 新增 `渲染pmx加载.{h,cpp}`（详见 [MMD加载.md](MMD加载.md)）：PMX 蒙皮分段网格与形态目标、材质（toon ramp / sphere map / 双面 / 透明）、骨架、VMD 动画片段。
- `渲染gltf加载`：`gltf_mesh_build/load` 支持蒙皮（JOINTS_0/WEIGHTS_0 → `Skinned_Vertex`）与形态目标；新增 `gltf_skeleton_build/load`、`gltf_animation_build/load`、`gltf_animation_names(_load)`。
- `fbx_mesh_build` 支持蒙皮分段与形态目标；`fbx_animation_build` 支持 `Fbx_Channel::Morph`。
- `场景装配`：网格/材质/骨架按 `.pmx`、`.gltf/.glb` 分派；演员片段按 `.vmd`、`.gltf/.glb`（`#下标`/`#名称`）分派。