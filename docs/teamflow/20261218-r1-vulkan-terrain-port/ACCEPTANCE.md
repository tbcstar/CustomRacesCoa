# 验收记录 · 20261218-r1-vulkan-terrain-port（第 4 轮 · 已知问题验收）

> 本轮为宿主强制收口：QA 已达返修上限，需求标记 needs-human，本文件只在**已知问题**前提下给出交付级判定，**不重跑 QA 全套**。
> 本版更正上一版两处失实：上一版把 V2 与「回归底线」记为通过（与 QA-REPORT §2 R8、D13 冲突），本版按实测改为未通过。

基线：`TECH-CHANGE.md` V1–V7（PRD 无独立功能 AC，见 PRD.md:24-30）。分支 `CoA64`，HEAD `44c6e3c8`，工作树 74 项未提交改动；交付未提交、未合并。

## 判定总览

| 项 | 判据 | 结论 | 证据来源 |
| --- | --- | --- | --- |
| V1 编译 | `cmake --build out/build/x64-Release --target Wow` exit 0 并链接 | ✅ 通过 | QA-REPORT R9（exit 0）+ 本人核对 `bin/Win/CoA64.exe` 时间戳 `16:32:13`，晚于最新源码改动 `16:31:01`（`Pipelines/Regs.cpp`、`MapRenderChunk.cpp`），产物覆盖当前树 |
| V2 关卡 | `Tools/coa/check.bat` exit 0 | ❌ 未通过（D13） | **本人实测**：`python -m unittest discover -s Tools/coa/tests -t Tools/coa` → 27 tests，**3 failed**（350≠346 / 1351≠1346 / 538≠533） |
| V3 画面 | 同机位截图差异像素 <2% | ⏸ 未验证（环境） | 采信 QA-REPORT §4 M1；本人核对 `Data/` 不存在、无 GPU 会话 |
| V4 缓存 | 首启建 v2、二次启动命中且耗时下降 | ⏸ 未验证（环境） | 采信 QA §4 M2；本人核对 `Cache/` 不存在 |
| V5 压力 | `regsFull==0`、`descriptorRetained>0`、帧时不劣化 ±3% | ⏸ 未验证（环境）且**出口失效** | 采信 QA §4 M3；但出口之一 `perf` 计数因 D9 恒 0，`vulkan.log` 亦因无实机不存在 |
| V6 注释预算 | `node --test "Tools/__tests__/*.test.mjs"` exit 0 | ✅ 通过 | 采信 QA-REPORT R7（12/12；R6 removed=7 均为交付文件），本轮未复跑 |
| V7（可选） | 移植 `Tools/VulkanTests/*` | ➖ 未移植 | TECH-CHANGE 假设 6，可选，不计缺陷 |
| 回归底线 | V1 + V2 全绿 | ❌ 未达成 | V1 绿、V2 红（见上） |
| 架构一致性（M3 门） | 按蓝图分层/接缝，无重复实现、装配齐全 | ❌ 未通过 | 本人 grep 复核 + QA R1–R5/R11：分层与接口全部成立，但**装配点缺 3 处、半闭合 1 处**（见「架构门」） |

## 未闭合阻塞缺陷（按当前工作树实测，非引用 QA 旧表）

> 与 QA-REPORT 表的差异：QA 称 `RigidDepth::Start/Layer/EndOpaque/Reset` 四个入口**全零调用者**；本树已补上 `Start`(`CWorldSceneRender.cpp:268`)、`Layer`(`:310`)、`Reset`(`World.cpp:1937`)，仅 `EndOpaque` 仍缺 → D10 **降为半闭合，但仍阻塞**。其余 D9/D11/D12 与 QA 结论一致。

| 编号 | 严重级 | 模块 | 破坏什么 | Check command（当前结果） |
| --- | --- | --- | --- | --- |
| D9 | P1 | ② 性能数据面 / 观测面 | `GxPerfFrameEnd()` 零调用者（仅 `Gx.h:157` 声明、`Gx.cpp:336` 定义），`CGxDevice::ScenePresent()` 未锁存 ⇒ `perf` 的 draws/tris **恒 0**；`GxPerfCountBatch` 仍只在 Vulkan 后端接入，三后端口径不一 | `findstr /C:"GxPerfFrameEnd" Engine\Source\Gx\CGxDevice\CGxDevice.cpp` → **exit 1** |
| D10 | P1 | ④/⑤ 刚性深度层 | `RigidDepth::EndOpaque` 仅有定义（`RigidLayer.h:86`），无任何调用 ⇒ 深度层从不 `Dispatch/EndRead`，`Active()` 恒 false，`CM2SceneRender.cpp:723-733` 的剔除分支与 `captures/tested/matched/removed` 恒 0 | `findstr /s /C:"RigidDepth::EndOpaque" Engine\Source WoW\Source` → **exit 1** |
| D11 | P1 | ④ 刚性实例化可达性 | `GxRigid::enabled` 无任何赋值点（`GxRigid.h:10` 恒 false），无 `M2RigidInstancing` cvar 绑定 ⇒ 分组/刚性绘制与 `WorldDoodads::Add` 运行时**永不执行** | `findstr /s /C:"M2RigidInstancing" Engine\Source WoW\Source` → **exit 1**（仅头注释与 `Frame.cpp:58` 日志串） |
| D12 | P2 | ④-b M2 模型侧 | `WorldDoodads::Prepare()`（`std::sort`）与 `placements.clear()` 零调用者，而 `Contains()` 用 `binary_search` ⇒ 未排序即二分、表无界增长 | `findstr /C:"WorldDoodads::Prepare" WoW\Source\WorldClient\CWorldSceneRender.cpp` → **exit 1** |
| D13 | P2 | 自检关卡 V2 / 回归底线 | `Tools/coa/tests/test_inventory.py:111/114/117` 期望值陈旧（应为 pin 文档的 1351/538/350）⇒ `check.bat` 红，回归底线失效；与本交付源码无关但门禁不可用 | `cmd /c Tools\coa\check.bat` → **exit 1**；最小复现见上表 V2 行 |
| D14 | P3 | ⑤ 地平线（死代码） | `MapLowDetail.cpp:97` 的 `WarmHorizon` 零调用者，等价语义由 `World.cpp:3431 WarmTurnTerrain()`（调用点 `:4645`）承担 ⇒ 行为不缺，仅重复实现易误读 | 观测项，不阻塞 |
| D15 | P1（派生） | 架构 · 接缝装配完整性 | D9/D10/D11/D12 的共同根因：六组接缝**接口全对、装配未闭合** ⇒ 等于「模块交付完成、装配未完成」；不重复计分，随 D9–D12 闭合 | `check-callsites.ps1`（QA 脚本）★ 行数为 0 即闭合 |

## 架构门（M3，必判项）

- **符合蓝图的部分**：三层（Gx → GxVulkan → WorldClient）未被重建；新增接缝文件与蓝图一一对应（`FrameBudget.h`/`TurnCosts.h`/`GxRecording.h`/`GxRigid.h`/`RigidDepth.h`/地形可见性头组）；`GxPerf` 计数入口在 Gx 层唯一；录制器仍留 `Pipelines.cpp` 匿名命名空间（与蓝图一致）；未发现重复实现（`GxEffects.h` 未漂移、`WarmHorizon` 属已知等价重复= D14）。逻辑探针全绿：R1 66/66、R2 19/19、R3 双标准 0 err、R4 4/4、R5 25/25、R11 36/36。
- **不符蓝图的部分**：蓝图要求「接口 + 装配点」同时落地，当前 ② 的 `ScenePresent` 锁存、④ 的 cvar 开关、④-b 的 doodads 排序、⑤ 的 `EndOpaque` 四处装配点缺失/半闭合 ⇒ ④ 与深度剔除在运行时不可达，② 的观测出口恒 0。按 M3 判据（「只功能绿但有偏离蓝图」→⚠️；「显著偏离/结构破损」→❌），四组接缝里三组不可达属**显著**，故判 ❌。

## 未验证项的明确说明

V3/V4/V5 与刚性剔除目视、录制线程回退、地平线/液体目视均未验证，原因是工作区无 `Data/`、无 `Cache/`、无可用 GPU 桌面会话（本人核对 `Data=False`、`Cache=False`、无 `vulkan.log`、`CoA64` 进程 0）——属环境限制，不是交付缺陷。但须强调：本次移植的核心价值（描述符跨帧保留率、寄存器环不溢出、帧时间不劣化）**至今零实测证据**，且其观测出口本身被 D9 打断。

## 闭合路径（每项都是小改动，未实施）

1. D9：`CGxDevice::ScenePresent()` 末尾加 `if (GxPerfEnabled()) GxPerfFrameEnd();`；三后端 `Draw` 末尾统一调 `GxPerfCountBatch`；
2. D10：在 `WorldFrame.cpp` 不透明 pass 结束处调 `RigidDepth::EndOpaque()`；
3. D11：`Client_CVar.cpp` 注册 `M2RigidInstancing` 并驱动 `GxRigid::enabled`（默认 off）；
4. D12：`CWorldSceneRender.cpp` 场景切换处 `placements.clear()`、消费前 `WorldDoodads::Prepare()`；
5. D13：把 `test_inventory.py` 三处期望值对齐 pin 文档（1351/538/350）——与交付源码无关，需人类确认是否纳入本轮；
6. 修完 D9–D12 后复跑 V1/V2 并按 §4 清单做 V3/V4/V5 实机补测，再送一次验收。

## 裁决请求（人类决定，本报告不代替）

- 选项 A：按闭合路径修完 D9–D12（+D13 期望值）后再验 → 届时 V1/V2 可绿、④/深度/perf 可达，实机补测才有意义；
- 选项 B：接受已知问题并入（不推荐：④ 与 perf 在运行时不可达，等于两组成果空载）；
- 选项 C：丢弃本轮（工作树 74 项未提交改动回退，分组 revert 边界见 TECH-CHANGE）。

验收结论：❌ 不通过

## 人工闭合记录（2026-12-18，流水线收口之后实施，未再进流水线）

D9–D13 按上面「闭合路径」实施：

1. D9：`CGxDevice::ScenePresent()` 末尾锁存 `if (GxPerfEnabled()) GxPerfFrameEnd();`；Vulkan 与 OpenGL 两个后端的 `Draw` 调 `GxPerfCountBatch(batch)`。D3d / D3d9Ex 未接：这两个后端在本 64 位构建里不可达，且接入会把两处 15 行历史注释一并拖进注释预算改造，留作后续；
2. D10：`WorldFrame.cpp` 不透明 pass 内、`Lumenveil::OpaqueDone()` 之前调 `RigidDepth::EndOpaque()`；
3. D11：`Client_CVar.cpp` 注册 `M2RigidInstancing` 并驱动 `GxRigid::enabled`——**默认值取 0**，与上游 default 1 是有意偏离：没有实机画面证据前不默认打开，验收时可 `/console M2RigidInstancing 1` 打开；
4. D12：`CWorldSceneRender.cpp` 在剔除阶段起点 `WorldDoodads::placements.clear()`，`scene->Animate` 前 `WorldDoodads::Prepare()`、之后清表；
5. D13：`test_inventory.py` 期望值对齐 pin 文档（1351 / 538 / 350）。

观测出口（D9 修好后才有非 0 值，都写在引擎 `vulkan.log`）：`vulkan: perf:` 行、`refused by full pools` 行、`texture sets/frame` 计数；`perf` 控制台命令只输出 Gx draws/tris 与 FrameBudget 分段。
