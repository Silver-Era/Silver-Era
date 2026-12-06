# 白银纪元 · 测试分支（占位）

本分支为测试预留分支，当前**不承载用例代码**。测试已下放各层，随层源码一起演进。

---

## 一、当前测试分布

| 层 | 测试分支 | 工程 | 用例规模 |
| --- | --- | --- | --- |
| EngineFoundation | `Silver-Engine/EngineFoundationTest` | googletest | 26 份源文件 / **473 例**：工具集、事件、对象池、配置、空间、日志 |
| EngineSystem | `Silver-Engine/EngineSystemTest` | googletest | 22 份源文件 / **167 例**：ECS、场景、碰撞、输入（含系统输入桥）、骨骼 |
| EngineRenderer | `Silver-Engine/EngineRendererTest`、`SilverEra-Renderer/EngineRendererTest` | googletest | 约 203 份源文件 / 1220 例 |

---

## 二、构建与运行

三层测试均为独立 CMake 工程，构建顺序：

```text
Foundation 静态库 → Foundation 测试
System 静态库     → System 测试
Renderer 静态库   → Renderer 测试
```

各层测试命令：

```powershell
cmake --preset x64-Debug
cmake --build --preset build-Debug
.\<层名>Tests.exe --gtest_filter=*
```

渲染测试需先同步着色器到测试工程根；规模 1220 例，单进程约 212s，3 分片并行约 94s。

---

## 三、测试编排

跨层运行、选择、并行与结果汇总由独立仓库 `Silver-Era/Silver-Tester` 承担，其 `packages/*.json` 登记三个测试包（Foundation / System / Renderer）。

---

## 四、说明

- 本分支保留为空，避免与各层测试分支重复、产生口径漂移。
- 若后续需要跨层集成测试，再在本分支建立聚合工程，并复用各层测试静态库的注册锚。