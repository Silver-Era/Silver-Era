# PMX 与 VMD 解析器（EngineFoundation · 2026-12-18 新增）

## 一、文件内目录

- [一、文件内目录](#一文件内目录)
- [二、模块功能介绍](#二模块功能介绍)
- [三、模块公开接口介绍](#三模块公开接口介绍)
- [四、模块内部架构介绍](#四模块内部架构介绍)
- [五、模块设计/实现细节](#五模块设计实现细节)
- [六、模块运行链路详例](#六模块运行链路详例)

## 二、模块功能介绍

MMD 模型（PMX 2.0 / 2.1）与动作（VMD 0002 / 0001）的纯 CPU 解析器，位于 Foundation `src/loader/assets/Pmx_Loader/` 与 `Vmd_Loader/`。Vulkan-free、不依赖第三方库（二进制格式自研解析）；解析阶段统一完成 MMD 左手 Y-up → 引擎右手 Y-up 换算与可选单位归一化。

- **PMX**：文件头 / 全局参数（编码、附加 UV 数、6 种索引宽度）、模型信息、顶点（位置 / 法线 / UV0 / 附加 UV 跳过 / BDEF1/2/4 + SDEF/QDEF 近似权重）、面（反转绕序）、纹理路径表（`\`→`/`）、材质（diffuse/specular/ambient/flags/edge/贴图/sphere/toon/memo/面数）、骨骼（位置/父/层级/标志/尾部/附加父子/固定轴/局部轴/外部父/IK 链）、顶点 morph（转 `Morph_Target`）、显示枠 / 刚体 / 关节跳过。
- **VMD**：头部与版本、模型名（Shift-JIS→UTF-8）、骨骼帧（名称/帧号/位置/四元数/64 字节插值曲线跳过）、形态帧（名称/帧号/权重）；按名称聚合轨道、按帧号升序并合并重复帧；帧号转秒（/30）；相机 / 灯光 / 阴影 / IK 段跳过。

## 三、模块公开接口介绍

### PMX（`pmx加载器.h`）
- `struct Pmx_Vertex`：`position/normal/uv`（已换算）、`joint[4]`（u16）、`weight[4]`（归一化）、`weight_type`。
- `struct Pmx_Material`：diffuse / specular / ambient / flags / edge / texture_index / sphere_texture_index / sphere_mode / toon_flag / toon_index / memo / face_vertex_count。
- `struct Pmx_Bone`：name / position（已换算）/ parent / layer / flags / tail_bone / tail_position / append_parent / append_ratio / append_move_parent / append_move_ratio / axis / local_x / local_z / external_parent / has_ik / ik_target / ik_loop / ik_limit / ik_links。
- `struct Pmx_Morph`（仅顶点 morph）、`struct Pmx_Section`、`struct Pmx_Mesh`、`struct Pmx_Asset`（含 `morph_targets` 与 `morphs` 一一对应）。
- `struct Pmx_Load_Options { file_size_limit = 256 MiB; normalize_units = true; unit_scale = 0.08f; }`。
- `Pmx_Loader::load_file(path, receiver, options)` / `load_memory(data, size, receiver, options)`：失败返回假并清空输出。

### VMD（`vmd加载器.h`）
- `struct Vmd_Bone_Frame { frame; time; position[3]; rotation[4]; }`（位置已 Z 取反×缩放；四元数 `(-x,-y,z,w)`）。
- `struct Vmd_Bone_Track { bone_name; keys; }`、`struct Vmd_Morph_Frame { frame; time; weight; }`、`struct Vmd_Morph_Track { morph_name; keys; }`。
- `struct Vmd_Asset { model_name; duration; bone_tracks; morph_tracks; }`。
- `struct Vmd_Load_Options { file_size_limit; normalize_units = true; unit_scale = 0.08f; }`。
- `Vmd_Loader::load_file` / `load_memory`：失败返回假并清空输出。

## 四、模块内部架构介绍

- `core/pmx加载器.cpp`：私有 `Reader`（越界即置失败标志）＋ UTF-16LE→UTF-8 解码（含代理对）＋ 索引读取（有符号 1/2/4、无符号 1/2/4）＋ 位置/法线换算与权重归一化。
- `core/vmd加载器.cpp`：私有 `Reader` ＋ Windows `MultiByteToWideChar(932)` Shift-JIS 解码（非 Windows 回退原始字节）＋ 模板 `frames_sort_unique`。
- 头文件仅暴露纯数据类型，不引入 Vulkan / 系统层类型。

## 五、模块设计/实现细节

1. **坐标换算**：PMX 位置 / 骨骼位置 / 尾部位置 / morph 偏移：`(x,y,z) → (x·s, y·s, -z·s)`；法线仅 Z 取反；每三角形交换后两个索引以在翻手性后保持正面朝向；默认 `s = 0.08`（米 / MMD 单位，真实样本身高约 2.39 m 含头饰）。
2. **权重**：BDEF1 单骨骼全权重；BDEF2 权重 `w1` 与 `1-w1`；BDEF4/QDEF 四权重；SDEF 读 `w1` 后跳过 C/R0/R1 共 9 浮点并按 BDEF2 近似；负值钳零后归一化（全零回落首槽 1）。
3. **索引范围**：面索引必须 < 顶点数；顶点关节下标须 < 骨骼数；材质贴图/sphere/toon 索引越界即失败；材质面索引总数不得超过面索引总数，不足部分补无材质分段（material = -1）。
4. **显示枠**：元素仅含 `type (u8) + index`，不含显示名（按真实样本字节结构确认）。
5. **形态**：仅 `type = 1`（顶点）转换；其余类型（分组 / 骨骼 / UV / 材质 / 翻转 / 冲量）按各自结构解析后跳过，并在末尾汇总告警一次。
6. **VMD**：版本判定 `data+20` 为 `" 0002"`（模型名 20 字节）或 `" file"`（0001，模型名 10 字节）；时间 = frame / 30；时长 = 最大帧 / 30；插值曲线一期不解析（线性关键帧）。

## 六、模块运行链路详例

`Pmx_Loader::load_file("模型.pmx", asset)`：
1. `detail::file_size_get` 校验存在与体量上限 → `detail::file_read_whole` 读入字节 → `load_memory`。
2. 校验 `PMX ` 魔数与版本（1.99..2.11）→ 读全局参数（编码 / 附加 UV / 索引宽度）。
3. 依次解析模型信息 → 顶点（换算与权重归一化）→ 面（范围校验与绕序反转）→ 纹理 → 材质（分段与索引校验）→ 骨骼 → 顶点关节范围校验 → 变形（顶点转 `Morph_Target`，其余跳过）→ 显示枠 → 刚体 → 关节 →（2.1）软体段计数。
4. 空网格校验通过后整体 `std::move` 交出；任一阶段失败统一 `parse_failed` 返回假且输出保持空。
