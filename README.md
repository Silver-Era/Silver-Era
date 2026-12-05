# 白银纪元（Silver Era）

> 组织：`Silver-Era`　仓库：`Silver-Era`　默认分支：`main`

《白银纪元》是使用自研「白银引擎」开发的游戏本体。本仓库只包含游戏逻辑与资源，引擎三层以**已构建静态库 + 头快照**的形式从 `external/Engine/` 消费。

---

## 一、能力概览

- 世界、玩法、实体、相机、界面、输入、存档、框架、主调九大模块
- 通过引擎原生 UI（`Renderer::ui().ui_context()`）构建界面，不使用外部 UI 通道
- 通过骨架 / 碰撞 / 输入映射等引擎系统层能力组织玩法
- 逐物体/逐材质渲染风格配置（写实与二次元同帧）

---

## 二、目录结构

```text
Silver-Era/
├── CMakeLists.txt
├── CMakePresets.json
├── cmake/
│   └── 引擎版本锁.cmake        # 记录所消费引擎三层的版本
├── external/
│   └── Engine/x64-<Debug|Release>/
│       ├── include/            # 三层对外头快照（已合并）
│       ├── lib/                # EngineFoundation / EngineSystem / EngineRenderer 静态库
│       └── shaders/            # 渲染层 SPIR-V
├── assets/
│   ├── config/                 # 输入映射等配置（含测试用配置）
│   ├── fonts/                  # 字体
│   ├── levels/                 # 关卡
│   ├── materials/              # 材质
│   ├── meshes/                 # 网格
│   └── textures/               # 纹理
└── src/
    ├── 主调/                   # 程序入口与主循环
    ├── 框架/                   # 应用框架、生命周期、场景切换
    ├── 世界/                   # 世界运行、区域、地形与物体管理
    ├── 实体/                   # 游戏实体与组件
    ├── 玩法/                   # 玩法规则与系统
    ├── 界面/                   # 原生 UI 界面
    ├── 相机/                   # 相机控制
    ├── 输入/                   # 输入绑定与交互映射
    └── 存档/                   # 存档读写
```

---

## 三、依赖与契约

| 项目 | 说明 |
| --- | --- |
| 引擎依赖 | `external/Engine/x64-<配置>/`，含三层静态库、合并头快照与着色器 |
| 版本校验 | `cmake/引擎版本锁.cmake` 记录版本；配置期核对头快照的版次锚点哈希，副本被替换或未同步直接报错 |
| 链接方式 | 只链接已构建静态库，不拉入引擎源码 |
| 编译标准 | C++20 |
| 生成器 | Ninja 双预设（`x64-Debug` / `x64-Release`） |

---

## 四、构建

前置：引擎三层已按 Debug / Release 构建，并把产物同步到 `external/Engine/x64-<配置>/`。

```powershell
cmake -S . -B out/build/x64-Debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build out/build/x64-Debug

cmake -S . -B out/build/x64-Release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build out/build/x64-Release
```

> 需要在 Visual Studio 开发人员环境中执行；配置期需 UTF-8 代码页（`chcp 65001`）。

---

## 五、运行资源

- 着色器：`external/Engine/x64-<配置>/shaders/`，随可执行文件同目录部署。
- 配置与资产：`assets/`，运行期按相对路径解析。
- 界面字体：`assets/fonts/`，由原生 UI 的 TTF 图集加载。

---

## 六、相关仓库

| 内容 | 地址 |
| --- | --- |
| 引擎总仓 | https://github.com/Silver-Era/Silver-Engine |
| 渲染层（活跃） | https://github.com/yuxingyuzhong/SilverEra-Renderer |
| 弹幕游戏 | https://github.com/Silver-Era/Stardust-Danmaku |
| 独立测试编排 | https://github.com/Silver-Era/Silver-Tester |
| 工作站文档 | 本仓库 `Doc` 分支 |