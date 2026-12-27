# FBX 解析器（EngineFoundation/Fbx_Loader）

> 依据版次：EngineFoundation `26259978` ｜ 更新日期：2026-12-16（版次内更新）

## 文件内目录

- §1 模块介绍
- §2 公开接口
- §3 私有实现
- §4 内部架构
- §5 设计细节
- §6 运行链路

## §1 模块介绍

`Fbx_Loader` 是 Foundation 的 FBX 解析入口：把 Binary FBX 7.4 / ASCII FBX 解析为 Vulkan-free 的 `Fbx_Asset`（网格图元 / PBR 材质 / 纹理 / 骨架 / 动画）。解析后端为第三方单文件库 **ufbx v0.18.0**（`Engine/EngineFoundation/external/ufbx/`），ufbx 类型只出现在 `core/fbx加载器.cpp` 内，不进入公开头。

源码范围：

- `Engine/EngineFoundation/external/ufbx/{ufbx.h,ufbx.c,LICENSE,README.md}`
- `Engine/EngineFoundation/src/loader/assets/Fbx_Loader/fbx加载器.h`
- `Engine/EngineFoundation/src/loader/assets/Fbx_Loader/局部命名空间使用.h`
- `Engine/EngineFoundation/src/loader/assets/Fbx_Loader/core/fbx加载器.cpp`

职责边界：

- 只做文件解析与数据转换，不创建 GPU 资源、不解码贴图、不做单位缩放与坐标轴翻转；
- 失败（路径不可读 / 体量超限 / 非 FBX / 空内容 / 骨架父下标越界 / 动画时长非法）一律返回假并清空输出，不做部分构建；
- System / Renderer 只消费 `Fbx_Asset`，不直接依赖 ufbx。

## §2 公开接口

| 类型 | 说明 |
| --- | --- |
| `Fbx_Channel` | 动画通道：`Translation` / `Rotation` / `Scale` |
| `Fbx_Primitive` | 单材质子网格：`Mesh_Data data`、`int material`、`vector<Skinned_Vertex> skinned_vertices`、`uint32_t bone_count` |
| `Fbx_Mesh` | 节点网格：`name` ＋ 图元集合 |
| `Fbx_Texture` | 纹理：`name`、`relative_path`（正斜杠）、`embedded_bytes`、`mime_type` |
| `Fbx_Material` | 材质：基础色 / 金属度 / 粗糙度 / 自发光 / `alpha_mode` / `double_sided`；贴图下标 `base_color_texture`、`normal_texture`、`metallic_texture`、`roughness_texture`、`occlusion_texture`、`emissive_texture` |
| `Fbx_Bone` | 骨骼：`name`、`parent`、局部绑定平移 / 旋转（xyzw）/ 缩放、列主序 `inverse_bind[16]` |
| `Fbx_Animation_Track` | 轨道：`bone`、`channel`、`keys`（`Fbx_Animation_Key { time, value[4] }`） |
| `Fbx_Animation` | 动画：`name`、`duration`、轨道集合 |
| `Fbx_Asset` | 解析结果：`meshes` / `materials` / `textures` / `bones` / `animations` |
| `Fbx_Load_Options` | `file_size_limit`（默认 256 MiB）、`load_skeleton`、`load_animation` |
| `Fbx_Loader::load_file` | `static bool load_file(path, Fbx_Asset&, const Fbx_Load_Options& = {})` |

## §3 私有实现

| 函数 | 职责 |
| --- | --- |
| `textures_collect` | 遍历 `scene->textures`，记录相对路径（优先 `relative_filename`）、内嵌字节与 MIME 猜测 |
| `material_extract` | PBR 优先 / FBX 漫反射回退；粗糙度 / 金属度 / 自发光 / 透明 / 双面；贴图下标解析（分层纹理回退到首个文件层） |
| `skeleton_build` | 收集骨骼节点、蒙皮簇骨骼节点及其祖先，按 `node_depth` 升序登记（父先于子）；重名追加序号；逆绑定取 `cluster->geometry_to_bone`（列主序） |
| `mesh_extract` | 逐节点网格按面材质分组图元；`ufbx_triangulate_face` 三角化；索引重映射去重；缺法线按三角形面积加权补齐；静态图元烘焙 `node->geometry_to_world`；蒙皮图元保留局部坐标并按权重降序裁剪 4 槽、归一化为 65535 |
| `track_append_vec3` / `track_append_quat` | 关键帧时间转秒、过滤非有限值、严格递增（重复时间覆盖末帧） |
| `animations_extract` | 逐 `anim_stacks` 调用 `ufbx_bake_anim`（`trim_start_time`、30 Hz、关键帧精简）；时长取播放时长与最大关键帧时间较大者 |

## §4 内部架构

```text
Fbx_Loader::load_file
  ├─ detail::path_check / file_size_get / file_read_whole（UTF-8 路径）
  ├─ ufbx_load_memory（load_external_files = false，clean_skin_weights，use_blender_pbr_material）
  ├─ textures_collect        → Fbx_Asset::textures
  ├─ material_extract × N    → Fbx_Asset::materials
  ├─ skeleton_build          → Fbx_Asset::bones（node* → 骨骼下标）
  ├─ mesh_extract × 节点     → Fbx_Asset::meshes
  ├─ animations_extract      → Fbx_Asset::animations
  └─ 校验（父下标 / 空内容） → 写出 receiver
```

`external/ufbx/ufbx.c` 为 C 源，由 `EngineFoundation/CMakeLists.txt` 显式 `target_sources` 登记（MSVC `/std:c11`）；Foundation 的 `external/*.cpp` 递归 GLOB 不包含 `.c`，故需显式登记。ufbx 头不进入对外头快照（与 stb / tinygltf 同口径）。

## §5 设计细节

- **单位与坐标**：`Fbx_Load_Options::normalize_units` 默认开启（2026-12-17 新增）：按 `ufbx_scene.settings.unit_meters` 自动把世界坐标换算为米（厘米口径 ×0.01，米口径不变），同步缩放静态图元顶点、骨骼绑定平移、逆绑定矩阵前三行（含平移列）与动画平移关键帧；旋转 / 缩放 / 法线 / 蒙皮网格局部顶点不变。设为 `false` 可保留原始数值。坐标轴仍不做翻转（实测 lowpoly rigged 为 Z-up、motions 为 Y-up）。
- **静态 vs 蒙皮**：静态图元烘焙节点 `geometry_to_world` 到顶点；蒙皮图元保留网格局部坐标，逆绑定矩阵取蒙皮簇 `geometry_to_bone`，引擎蒙皮公式 `pose_world × inverse_bind` 在绑定姿态下等价于 `mesh_world`。
- **权重裁剪**：每顶点取前 4 个正权重并归一化为 65535；无有效权重回落 `joint[0]=0, weight[0]=65535`；舍入误差归入首槽保证权重和恰为 65535。
- **空内容口径**：网格 / 骨架 / 动画三者皆空才拒绝；纯骨架或纯动画文件允许通过。
- **已知限制**：ufbx 不解析 Draco 压缩（FBX 无此概念）；glTF 侧 Draco 已于 2026-12-17 由 Foundation Draco 解码器支持（见 `资产标识与元数据.md` 与执行报告），未知必需扩展仍拒绝。

## §6 运行链路

```text
Fbx_Loader::load_file("角色.fbx", asset)
  → 读整文件 → ufbx_load_memory
  → 纹理 / 材质 / 骨架 / 网格 / 动画逐段转换
  → 父下标与空内容校验
  → asset.meshes[0].primitives[0].skinned_vertices（bone_count = asset.bones.size()）
```

测试：`EngineFoundation/tests/src/加载/fbx加载器测试.cpp`（最小 ASCII 解析、选项与体量上限、非法输入清空）；真实资产验收见 `任务报告合集/main/2026年/12月/16日/白银纪元角色资产加载_.../执行报告.md`。

## 2026-12-18 增量（资产系统二期）

- `Fbx_Channel::Morph = 3`；`Fbx_Mesh::morph_targets`（`Morph_Target` 稀疏位置/法线增量，顶点下标按图元拼接后的全局下标）。
- blendshape 提取：`mesh->blend_deformers` 的 `target_shape` 稀疏增量合并到 `morph_targets`；动画形态权重由 `ufbx_evaluate_blend_weight` 采样生成 Morph 轨道（仅保留变化轨道）。
- `Fbx_Load_Options::normalize_axes`（默认关闭）：按 `ufbx_scene.settings.axes` 构造 `Axis_Transform`，对静态顶点位置/法线、骨骼平移/旋转、逆绑定矩阵、动画平移/旋转做换算；左手系翻转绕序。
- `Fbx_Load_Options::animation_fps`（默认 30，合法域 (0,240]）：用于 `ufbx_bake_anim` 的 `resample_rate` 与形态权重采样密度。