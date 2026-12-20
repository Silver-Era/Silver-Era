# MMD 渲染加载（EngineRenderer · 2026-12-18 新增）

## 一、文件内目录

- [一、文件内目录](#一文件内目录)
- [二、模块功能介绍](#二模块功能介绍)
- [三、模块公开接口介绍](#三模块公开接口介绍)
- [四、模块内部架构介绍](#四模块内部架构介绍)
- [五、模块设计/实现细节](#五模块设计实现细节)
- [六、模块运行链路详例](#六模块运行链路详例)

## 二、模块功能介绍

把 Foundation 解析出的 `Pmx_Asset` / `Vmd_Asset` 转换为渲染资源：蒙皮分段网格 ＋ 形态目标、材质（贴图 / toon ramp / sphere map / 双面 / 透明）、骨架（经系统层 `pmx_skeleton_asset_build`）、VMD 动画片段（平移 / 旋转 / 形态轨道）。同时承接场景装配与资产缓存的 `.pmx` / `.vmd` 分派。

## 三、模块公开接口介绍

头文件 `src/render/Asset/渲染pmx加载.h`：
- `bool pmx_mesh_build(Renderer&, const Pmx_Asset&, Mesh_Handle&, bool* skinned_out=nullptr, uint32_t* bone_count_out=nullptr)` / `pmx_mesh_load(renderer, path, ...)`：`Pmx_Vertex` → `Skinned_Vertex`（四槽关节与 `u16` 权重）；分段复用；`morph_targets` → `Morph_Set`；有形态目标走 `mesh_load_skinned_morph`，否则 `mesh_load_skinned_sections`。
- `bool pmx_material_build(Renderer&, const Pmx_Asset&, const std::string& base_dir, std::vector<Material_Handle>&, std::vector<std::string>* names_out=nullptr, std::vector<uint64_t>* textures_out=nullptr)` / `pmx_material_load(renderer, path, ...)`：按 PMX 所在目录加载贴图；模型内 toon 贴图或共享 toon 候选（`toonN.png` / `toon0N.png` / `.bmp`）；sphere map 与模式（1=乘算、2/3=加算）；`toon_override = true` 且 `toon_steps/rim/specular = 0`（不继承全局量化）；`flags bit0` → `double_sided`；`diffuse alpha < 0.999` → Alpha 混合档。
- `bool pmx_skeleton_build(const Pmx_Asset&, Skeleton_Asset&)` / `pmx_skeleton_load(path, receiver)`：经系统层转换并校验单演员骨骼上限。
- `bool vmd_animation_build(const Vmd_Asset&, Animation_Clip&)` / `vmd_animation_load(path, std::shared_ptr<const Animation_Clip>&)`：每骨骼轨道拆平移 / 旋转两条轨道，形态轨道走 `Animation_Channel::Morph`；时长取片段时长与关键帧最大时间较大者；`animation_clip_valid` 校验。

## 四、模块内部架构介绍

- `core/渲染pmx加载.cpp`：私有辅助 `pmx_directory_of` / `pmx_path_join` / `pmx_clamp_unit` / `pmx_texture_load` / `pmx_shared_toon_load`；材质构建内用 `unordered_map` 缓存纹理表下标与共享 toon 序号，失败整体回退已建材质与贴图。
- 场景装配（`src/render/Scene/场景装配.cpp`）：网格 / 材质 / 骨架按 `.pmx` 分派；演员片段按 `.vmd` 分派；同时补齐 `.gltf/.glb` 骨架（skin 0）与动画（按 `#下标` / `#名称` 选择器）分派。
- 资产缓存（`src/render/Asset/资产缓存.cpp`）：共享网格 / 材质 / 动画与异步网格加载增加 `.pmx` / `.vmd` / `.gltf` 分派；异步状态新增 `Pmx_Asset pmx` 与 `异步格式::pmx`。

## 五、模块设计/实现细节

1. **骨骼上限**：`ANIMATION_ACTOR_BONES_MAX` 由 128 提升到 1024（调色板容量 1024），以容纳真实样本 622 骨骼；`网格缓冲` 的关节下标校验与 `actor_create` 同步放宽。
2. **材质字段**：`Material_Data` 新增 `toon_ramp_texture / sphere_texture / sphere_mode`；`Material_Record` 与 `Resource_State` 同步保存并下发到实例属性与 set1 描述符。
3. **贴图缺失容忍**：PMX 纹理表中缺失文件（如样本 `颜赤.tga`）记录告警并返回 0，材质按无该贴图创建，不阻断整体构建。
4. **VMD 非有限值**：位置 / 旋转 / 权重中的非有限值回落默认（0 或单位四元数），避免非法关键帧使片段校验失败。

## 六、模块运行链路详例

`pmx_material_load(renderer, "D:\\资产\\...\\星穹铁道-阿哈2.pmx", materials, &names, &textures)`：
1. `Pmx_Loader::load_file` 解析资产 → `pmx_material_build`，`base_dir` 取路径前缀。
2. 逐材质：解析基础贴图（候选：`base_dir+相对路径`、`base_dir+文件名`、原相对路径）→ 解析 toon（`toon_flag == 0` 走纹理表，`1` 走共享 toon 候选）→ 解析 sphere map（索引有效且模式非 0）→ 组装 `Material_Data` → `material_load`。
3. 任一材质失败：卸载本次已建材质与贴图并清空输出返回假；成功则交出材质句柄、名称与贴图句柄列表（调用方负责随材质卸载）。
