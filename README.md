# 白银纪元 · 测试分支（占位）

本分支为测试预留分支，当前**不承载用例代码**。

## 当前测试分布

测试用例已下放到引擎各层，随层源码一起演进：

| 层 | 测试分支 / 仓库 | 说明 |
| --- | --- | --- |
| EngineFoundation | `Silver-Engine` 的 `EngineFoundationTest` | 基础工具、事件、对象池、配置、空间、日志用例 |
| EngineSystem | `Silver-Engine` 的 `EngineSystemTest` | ECS、世界数据、输入、碰撞、骨骼用例 |
| EngineRenderer | `Silver-Engine` 与 `SilverEra-Renderer` 的 `EngineRendererTest` | 渲染层用例，约 204 份源文件 / 1220 例 |

## 构建与运行

各测试分支均为独立 CMake 工程（googletest），先构建所测层静态库，再构建对应测试工程。详见各测试分支 README。

## 说明

- 本分支保留为空，避免与各层测试分支产生重复与口径漂移。
- 若后续需要跨层集成测试，再在本分支建立聚合工程。