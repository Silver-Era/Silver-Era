# 白银纪元（Silver Era）

> 组织：`Silver-Era`　仓库：`Silver-Era`　默认分支：`main`

《白银纪元》是使用自研「白银引擎」开发的游戏本体。本仓库只包含游戏逻辑与资源；引擎三层以**已构建静态库 + 头快照**的形式从 `external/Engine/` 消费，不拉入引擎源码。

---

## 一、目录结构

```text
Silver-Era/
├── CMakeLists.txt
├── CMakePresets.json
├── cmake/引擎版本锁.cmake
├── external/Engine/x64-<Debug|Release>/
│   ├── include/        # 三层对外头快照（已合并）
│   ├── lib/            # EngineFoundation / EngineSystem / EngineRenderer 静态库
│   └── shaders/        # 渲染层 SPIR-V
├── assets/
│   ├── config/         # 输入映射等配置（含测试用配置）
│   ├── fonts/          # 字体
│   ├── levels/         # 关卡
│   ├── materials/      # 材质
│   ├── meshes/         # 网格
│   └── textures/       # 纹理
└── src/
    ├── 主调/
    ├── 框架/
    ├── 世界/
    ├── 实体/
    ├── 玩法/
    ├── 界面/
    ├── 相机/
    ├── 输入/
    └── 存档/
```

---

## 二、模块职责

### 2.1 框架（16 份文件）

| 文件 | 职责 |
| --- | --- |
| `游戏应用.h` | 应用生命周期、主循环编排 |
| `游戏模块.h` / `模块注册表.h` | 模块注册、初始化和更新顺序 |
| `应用配置.h` / `游戏设置.h` | 应用配置与用户设置 |
| `资产路径.h` | 资产根路径解析 |
| `资源缓存.h` | 运行时资源缓存 |
| `运行日志.h` | 运行日志接入 |

### 2.2 世界（40 份文件）

| 文件 | 职责 |
| --- | --- |
| `区块管理器.h` / `区块数据.h` / `区块坐标.h` | 区块组织与数据 |
| `区块流式加载.h` | 随玩家位置流式加载 / 卸载区块 |
| `区块网格生成.h` / `区块网格集.h` | 区块网格生成与合并 |
| `地形生成.h` | 地形生成 |
| `体素类型.h` | 体素类型定义 |
| `方块交互.h` / `方块射线.h` | 方块选取与交互 |
| `世界时间.h` / `世界性能.h` | 世界时间与性能统计 |

### 2.3 实体（9 份文件）

| 文件 | 职责 |
| --- | --- |
| `实体.h` / `实体注册表.h` | 实体定义与注册 |
| `组件.h` | 组件类型 |
| `玩家.h` | 玩家实体 |

### 2.4 玩法（19 份文件）

| 文件 | 职责 |
| --- | --- |
| `物品类型.h` / `物品栏.h` | 物品类型与背包 |
| `合成配方.h` / `合成界面.h` | 合成配方与界面 |
| `掉落物.h` / `掉落规则.h` | 掉落物与掉落规则 |
| `采集规则.h` | 采集规则 |
| `玩法闭环.h` | 采集 → 合成 → 使用闭环 |

### 2.5 界面（12 份文件）

`游戏界面.h`、`快捷栏.h`、`合成界面.h`、`设置界面.h`、`提示界面.h`、`调试面板.h`。

全部基于引擎原生 UI（`Renderer::ui().ui_context()`）构建，不使用外部 UI 通道。

### 2.6 相机（3 份文件）

`游戏相机.h`：第一 / 第三人称相机与视角控制。

### 2.7 输入（7 份文件）

| 文件 | 职责 |
| --- | --- |
| `游戏输入.h` | 游戏输入语义与绑定 |
| `输入映射配置.h` | 输入映射配置加载 |
| `鼠标捕获.h` | 鼠标捕获与释放 |

输入经引擎系统层的输入映射与焦点系统处理。

### 2.8 存档（5 份文件）

`存档数据.h` / `存档文件.h`：存档数据结构与文件读写。

### 2.9 主调（1 份文件）

程序入口：初始化引擎、加载配置、进入游戏应用主循环。

---

## 三、依赖与契约

| 项目 | 说明 |
| --- | --- |
| 引擎依赖 | `external/Engine/x64-<配置>/`：三层静态库、合并头快照、着色器 |
| 版本校验 | `cmake/引擎版本锁.cmake` 记录版本；配置期核对头快照的版次锚点，副本被替换或未同步直接报错 |
| 链接方式 | 只链接已构建静态库，不拉入引擎源码 |
| 编译标准 | C++20 |
| 生成器 | Ninja 双预设（`x64-Debug` / `x64-Release`） |
| 依赖方向 | Foundation → System → Renderer → 本作 |

---

## 四、构建

前置：引擎三层已按 Debug / Release 构建，并把产物同步到 `external/Engine/x64-<配置>/`。

```powershell
cmake -S . -B out/build/x64-Debug   -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build out/build/x64-Debug

cmake -S . -B out/build/x64-Release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build out/build/x64-Release
```

> 需在 Visual Studio 开发人员环境中执行；配置期需 UTF-8 代码页（`chcp 65001`）；`TMP` / `TEMP` 使用纯 ASCII 路径。

---

## 五、运行资源

- 着色器：`external/Engine/x64-<配置>/shaders/`，随可执行文件同目录部署。
- 配置与资产：`assets/`，运行期按相对路径解析。
- 字体：`assets/fonts/`，由原生 UI 的 TTF 图集加载，中文字形惰性补烘。

---

## 六、相关仓库

| 内容 | 地址 |
| --- | --- |
| 引擎总仓 | https://github.com/Silver-Era/Silver-Engine |
| 组织渲染工程 | `Silver-Engine` 的 `EngineRender` 分支 |
| 个人渲染实现 | https://github.com/yuxingyuzhong/SilverEra-Renderer |
| 弹幕游戏 | https://github.com/Silver-Era/Stardust-Danmaku |
| 测试编排 | https://github.com/Silver-Era/Silver-Tester |
| 工作站文档 | 本仓库 `Doc` 分支 |

---

## 七、引擎快照版本（2026-12-06）

本作 `external/Engine` 已同步到「平台能力下沉」版（SDL3 与平台窗口 / 输入聚合下沉到 EngineSystem），命名空间为 `SilverEngine`。版本锁：

| 层 | Debug | Release |
| --- | --- | --- |
| EngineFoundation | `110e14988cda` | `b66c7c167f65` |
| EngineSystem | `ca3ed7cf2fe9` | `a8e4bc290c1d` |
| EngineRenderer | `e08cb3c6010b` | `bd9d858e9602` |

> 配置期会读取 `external/Engine/x64-<配置>/include` 下的版次锚点逐项核对；只有重新导出 external 副本时才更新版本锁，并需重新完成 Debug / Release 双配置验证。