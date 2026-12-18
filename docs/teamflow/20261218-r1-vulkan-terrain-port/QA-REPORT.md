# QA 回归报告（第 3 轮 · 修复后复验）

需求：20261218-r1-vulkan-terrain-port（Vulkan 管线 / 异步录制 / 刚性实例 / 地形可见性移植）
任务夹：docs/teamflow/20261218-r1-vulkan-terrain-port/
轮次：round-3（round-2 结论「有条件可验收」；本轮验证 D5/D7/D8 修复、复跑回归契约、并新扫「跨模块接缝布线」这一上轮未覆盖的表面）
分支：CoA64（工作树 74 项改动/新增，未提交；HEAD `44c6e3c8`）

## 1. 范围与环境

- 复跑上一轮留下的全部 11 个 checker（回归契约），不重建、不替换；新增 1 个表面扫描 `check-callsites.ps1`（本地 vs 上游 `b6b85a39` 的「符号 → 文件」命中数对比），因为上一轮只验了「符号定义存在 + 少量调用点」，没有系统核对「提取出来的接缝是否全部接线」。
- 工具链：Visual Studio 18 Community（MSVC 14.51），cmake+ninja `out/build/x64-Release`；Node、Python 取本机运行时。
- 环境限制（非交付缺陷）：工作区无 `Data/`（3.3.5 MPQ）、无 `Cache/`，无可用 GPU 桌面会话 ⇒ V3 像素差、V4 缓存热启动、V5 压力、刚性剔除目视、录制线程回退、地平线/液体目视仍列 §4 人工补测。本模型无图像输入，截图类判据一律不做猜测。

## 2. 回归契约复跑（逐条原样计数，命令均在 `logs/teamflow/tf-mxsm4bt0-x775b2/scripts/`）

| # | checker | 命令 | 本轮结果 |
|---|---|---|---|
| R1 | 地形/头文件纯逻辑 | `cmd /c logs\...\scripts\check-terrain-logic.bat` | exit 0，`PASSED=66 FAILED=0` |
| R2 | FrameBudget/TurnCosts | `cmd /c logs\...\scripts\run-perf-headers-test.bat` | exit 0，`PASSED asserts=19` |
| R3 | Headers 组双标准编译 | `powershell -File logs\...\scripts\check_headers.ps1` | exit 0（C++17 + C++20 各 0 err 0 warn） |
| R4 | GxRigid 与上游逐字节 | `powershell -File logs\...\scripts\check-gxrigid.ps1` | exit 0，4/4 PASS |
| R5 | ⑤-c 移植 marker | `node logs\...\scripts\check-5c-port.mjs` | exit 0，markers 25/25 |
| R6 | 注释预算增量 | `node logs\...\scripts\budget-delta.mjs` | exit 0，HEAD 273 → now 358（added=92 removed=7 changed=0） |
| R7 | 自检套件 | `node --test "Tools/__tests__/*.test.mjs"` | exit 0，**12 passed / 0 failed**（round-2 为 10，本轮新增 2 条交付契约门禁） |
| R8 | 产品关卡 V2 | `cmd /c Tools\coa\check.bat` | **exit 1**（`BUILD OK` / `SKIP CoATests` 之后 3 项单测失败，见 D13） |
| R9 | V1 全量构建 | `cmd /c logs\...\scripts\build-wow.bat` | exit 0，`WOWEXIT=0`，增量链接 `bin/Win/CoA64.exe` |
| R10 | CoATests 目标 | `cmd /c logs\...\scripts\probe-build-CoATests.bat` | exit 2（既有缺陷，与本交付无关，见 §3.4） |
| R11 | ③ 录制策略 | `cmd /c logs\...\scripts\probe-gxrecording.bat` | exit 0，`PASSED=36 FAILED=0` |

## 3. 用例与结果

### 3.1 验收项 V1–V7

| 项 | 判据 | 结果 | 证据 |
|---|---|---|---|
| V1 编译 | Wow 目标 0 错并链接 | **通过** | R9 exit 0 |
| V2 关卡 | `Tools/coa/check.bat` 全绿 | **失败** | R8 exit 1；3 项 `test_inventory.py` 期望值陈旧（D13） |
| V3 像素差 <2% | 实机同机位帧差 | 阻塞（环境） | 无 `Data/`、无 GPU 会话 |
| V4 缓存 v2 热启动 | 实机二次启动 | 阻塞（环境） | 无 `Cache/` |
| V5 压力 `regsFull==0`、`descriptorRetained>0` | 实机 + `vulkan.log` | 阻塞（环境） | 出口已由 ACCEPTANCE 正确指认（D7 已修） |
| V6 注释预算 | `node --test` 全绿 | **通过** | R7 12/12；R6 removed=7 均为交付文件 |
| V7（可选）VulkanTests | 可选 | 未实施（可选，非缺陷） | TECH-CHANGE 假设 6 |
| 回归底线 V1+V2 | 全绿 | **未达成** | V1 绿，V2 红（D13） |

### 3.2 新增表面：跨模块接缝布线（上一轮未覆盖：上轮只核「符号存在 + 少数调用点」）

`check-callsites.ps1` 把本地 `git grep --untracked -c` 与上游 `git -C D:/DSH-source/wowdecomp grep -c b6b85a39` 按「文件 → 命中数」对齐，剔除 `races-extras/`（上游快照）后只输出不一致项。结论：**模块本体都在、逻辑探针全绿，但 4 个接缝的装配点缺失**，导致对应特性在运行时永不执行：

| 接缝 | 上游装配点（`b6b85a39`） | 本地状态 | 影响 |
|---|---|---|---|
| `GxPerfFrameEnd()` | `CGxDevice.cpp:176-178` 的 `ScenePresent` 内 | 全仓零调用者 | `perf` 的 draws/tris 恒 0（D9） |
| `RigidDepth::Start/Layer/EndOpaque/Reset` | `CWorldSceneRender.cpp:538/587`、`WorldFrame.cpp:1789`、`World.cpp:1979` | 四个入口全零调用者 | 刚性深度层整段不执行（D10） |
| `GxRigid::enabled` 开关 | `Client_CVar.cpp:819-822`（`M2RigidInstancing`） | 无任何赋值点/无 cvar | ④ 刚性实例化不可达（D11） |
| `WorldDoodads::Prepare()/placements.clear()` | `CWorldSceneRender.cpp:476/478`、`:377` | 零调用者 | 一旦启用刚性则二分查找未排序表（D12） |

已核对为**等价实现、非缺陷**的差异：`TerrainHorizon::WarmHorizon` 无调用者，但本地以 `World.cpp:3431 WarmTurnTerrain()`（调用点 `World.cpp:4645`）实现同一预热语义（含 `warming/distantWarm/reserveStops` 计数），功能面不缺失，仅余死函数（D14）；`TerrainVisibility::`（up 4 文件 / 本地 4 文件）、`LiquidOrder::`（3/3）、`WmoRun::Extend`（`MapObj.cpp` 三处一致）计数吻合；`Client_CVar.cpp` 的 cvar 面未移植属已知范围（默认值已在头内硬编码：`GxRecording::enabled=true/mode=2`、`WmoRun::enabled=true`、`TerrainHorizon::enabled=true`）。

### 3.3 接口一致性（0a 静态核对，逐个跨模块调用）

| 调用 | 定义 | 结论 |
|---|---|---|
| `GxPerfCountBatch(batch)` `CGxDeviceVulkanDraw.cpp:312` | `Gx.cpp:320` / `Gx.h:156` | 命中；但仅在 Vulkan 后端接入（蓝图要求三后端 Draw 末尾统一入口，D3d/D3d9Ex/OpenGL 未接，并入 D9） |
| `GxPerfDrawCalls/Triangles` `Client_Console.cpp:43` | `Gx.cpp:343/347` | 命中（读 `s_perfLast*`，因 D9 恒 0） |
| `GxRigid::TryDraw(CGxBatch&,uint32_t)` `CGxDeviceVulkanDraw.cpp:324` | `GxRigid.h` | 命中；`CM2SceneRender.cpp:612` 整段受 `GxRigid::enabled` 门控（D11） |
| `RigidDepth::Active()/current` `CM2SceneRender.cpp:723-733` | `RigidDepth.h:65/87` | 签名命中；`Active()` 依赖 `Start()`，后者零调用者（D10） |
| `GxRecording::Drain()` ×9 / `WorldLayer` / `Begin/End` | `Pipelines.cpp:308-312`、`Frame.cpp:642` | 命中（R11 36/36 覆盖策略机） |
| `TerrainVisibility::*`、`LiquidOrder::*`、`WmoRun::Extend` | `TerrainVisibility.h`、`LiquidOrder.h`、`OpaqueBatchRun.h` | 命中（R5 markers 25/25，调用点计数与上游一致） |

### 3.4 既有缺陷（与本交付无关，实测确认）

- `CoATests` 目标编译失败：`ThirdParty/vulkan-headers/version`（文本文件）被 `nlohmann/json.hpp:2402` 的 `#include <version>` 命中 → `C2143/C2059`，ninja 停止。`CoA/Tests`、`ThirdParty`、CMake 本轮零改动。

## 4. 人工补测清单（环境限制，非交付缺陷）

| # | 项 | 方法 | 工具 |
|---|---|---|---|
| M1 | V3 渲染像素差 <2% | 同机位前后各截一帧逐像素比 | 实机客户端 + 帧差分脚本 |
| M2 | V4 缓存 v2 热启动 | 首启重建后二次启动，比管线构建耗时与 `Cache/VulkanPipelines.bin` 版本字段 | 实机 + 日志 |
| M3 | V5 压力 | 达拉然 + 25–40 人团本，读 `vulkan.log` 的 `refused by full pools` / `reused from previous frames` | 实机 + 引擎日志 |
| M4 | 刚性剔除正确性 | 大量 M2 单位前景/背景对比，读 `Logs/WorldPerf.log` 的 `rigid depth captures/tested/matched/removed`（**修复 D10/D11 后才有非零值**） | 实机 |
| M5 | 录制线程回退 | 触发 `winner=false`/`hold`，确认无撕裂 | 实机 |
| M6 | 地平线/流式与液体顺序目视 | 远裁剪、跨块边界、水面遮挡，对照 `Logs/WorldPerf.log` 的 horizon 计数 | 实机 |

## 5. 缺陷表（仅本轮仍 open 的项）

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
|---|---|---|---|---|---|---|---|---|
| D9 | P1 | ② 性能数据面 / 观测面 | 1) 运行客户端执行控制台 `perf`；2) 读 `perf: draws=%u tris=%u` | 蓝图 §② 明写 `CGxDevice::ScenePresent()` 末尾 `if (GxPerfEnabled()) GxPerfFrameEnd();`，使 `GxPerfDrawCalls/Triangles` 返回上一帧真实计数；ACCEPTANCE:24 亦声称「命令首次执行为计数器使能，第二帧起有数」 | `GxPerfFrameEnd()` 全仓零调用者（只有定义 `Gx.cpp:336-341` 与声明 `Gx.h:157`），`CGxDevice.cpp:183 ScenePresent()` 无该行 ⇒ `s_perfLast*` 永不被锁存，`perf` 的 draws/tris **恒为 0**；另 `GxPerfCountBatch` 只在 Vulkan 后端接入，D3d/D3d9Ex/OpenGL 未接 | V5 / ACCEPTANCE:24 | `findstr /C:"GxPerfFrameEnd" Engine\Source\Gx\CGxDevice\CGxDevice.cpp`（现 exit 1） | 命令 exit 0，且 `ScenePresent()` 末尾出现 `if (GxPerfEnabled()) GxPerfFrameEnd();` |
| D10 | P1 | ④ 刚性深度层（RigidLayer 接缝） | 1) 开启刚性实例化后跑人族/奥格场景；2) 读 `Logs/WorldPerf.log` 的 `rigid depth` 一组 | 蓝图 §④/⑤ 要求「`HdTerrain/World` 只需在阶段边界调 `Layer/EndOpaque`」；上游在 `CWorldSceneRender.cpp:538 RigidDepth::Start`、`:587 RigidDepth::Layer`、`WorldFrame.cpp:1789 RigidDepth::EndOpaque`、`World.cpp:1979 RigidDepth::Reset` 四处装配 | `WoW/Source/WorldClient/RigidLayer.h`（`namespace RigidDepth` 的 `Reset/Layer/EndOpaque`）与 `Engine/Source/Gx/RigidDepth.h`（`Start/Filter`）**四个入口全仓零调用者** ⇒ `RigidDepth::Active()` 恒 false、`CM2SceneRender.cpp:723-733` 的剔除分支不可达、`captures/tested/matched/removed` 恒 0；每帧也不产生 `CopyDepth + Dispatch` | V3/M4（刚性剔除） | `findstr /s /C:"RigidDepth::Start" /C:"RigidDepth::Layer" /C:"RigidDepth::EndOpaque" Engine\Source WoW\Source`（现 exit 1） | 命令 exit 0（四处调用点就位） |
| D11 | P1 | ④ 刚性实例化（可达性） | 1) 起客户端；2) 找任何可关/可开的刚性开关 | 蓝图 §④ 的 `GxRigid::enabled` 应有主线程开关（上游 `Client_CVar.cpp:819-822` 的 `M2RigidInstancing` + `SStrToInt` 绑定），使分组路径可启用并可回退 | `GxRigid.h:10 inline bool enabled = false` 是全仓**唯一**赋值点（另 `Vulkan/Frame.cpp:58` 仅打印状态）；`M2RigidInstancing` 在 `Engine/Source`+`WoW/Source` 无任何命中 ⇒ `CM2SceneRender.cpp:612` 的整段分组逻辑与 ④-b 的 `WorldDoodads::Add` 永不执行（④ 交付物运行时不可达） | V3/M4 | `findstr /s /C:"M2RigidInstancing" Engine\Source WoW\Source`（现 exit 1） | 命令 exit 0 且 `Client_CVar.cpp` 内 `GxRigid::enabled` 受 cvar 驱动 |
| D12 | P2 | ④-b M2 模型侧（doodads 表） | 1) 启用刚性（修 D11 后）；2) 大量 doodad 场景 | `WorldDoodads` 的收集表须在消费前排序、在场景切换处清空（上游 `CWorldSceneRender.cpp:377 clear`、`:476 Prepare`、`:478 clear`） | 本地 `WorldDoodads::Prepare()`（`WorldDoodads.h:21`，`std::sort`）与 `placements.clear()` **零调用者**，而 `Contains()`（:25）用 `std::binary_search` ⇒ 未排序即二分（结果不可信）+ 表无界增长；上游 `OverlapSort/overlaps/audits/errors/disableOverlap` 亦未移植 | V3/M4（潜伏） | `findstr /C:"WorldDoodads::Prepare" WoW\Source\WorldClient\CWorldSceneRender.cpp`（现 exit 1） | 命令 exit 0（`Prepare`+`clear` 就位） |
| D13 | P2 | 自检关卡 V2 / 变更单 | 1) `Tools/coa/check.bat`；2) 看 `ACCEPTANCE.md:12` | V2 判据 `check.bat` exit 0；`ACCEPTANCE.md:12` 标「通过」 | `python -m unittest` 3 项失败：`test_hooks 350 != 346`、`test_native_pairs 1351 != 1346`、`test_packets 538 != 533`（`Tools/coa/tests/test_inventory.py:111/114/117`）；实测 pin `140e1c5` 与当前 checkout 的 `docs/DLL_REFERENCE.md` 均为 1351/538/350 ⇒ 期望值陈旧，与本交付源码无关，但使回归底线失效 | 回归底线 V1+V2 | `cmd /c Tools\coa\check.bat`（现 exit 1） | exit 0，`python -m unittest discover -s Tools/coa/tests -t Tools/coa` 全绿（期望值更新到 pin 文档） |
| D14 | P3 | ⑤ 地平线（死代码） | `git grep -n WarmHorizon`（现 exit 0，仅定义+声明两处） | 上游 `CWorldSceneRender.cpp:592-593` 调用 `TerrainHorizon::WarmHorizon` | 本地 `MapLowDetail.cpp:97` 的实现零调用者（等价语义由 `World.cpp:3431 WarmTurnTerrain()` 承担，`World.cpp:4645` 调用）⇒ 行为不缺，仅遗留重复实现，易被误读为「预热未接」 | - | （观测项，非阻塞） | 删除死函数，或在 TECH-CHANGE 记录等价实现已由 `WarmTurnTerrain` 承担 |
| D15 | P1 | 架构 · 接缝装配完整性 | 见 §3.2 表；一次 `check-callsites` 扫描即可复现 | 蓝图列出 FrameBudget/TurnCosts/GxRecording/GxRigid/RigidDepth/地形可见性 六组接缝，每组「接口 + 装配点」同时落地 | 六组接口全部提取正确、分层未重建、无重复实现；但**四处装配点缺失**（D9/D10/D11/D12 的根因），架构上等于「模块交付完成、装配未完成」——派生项，不重复计分，修完 D9–D12 即闭合 | 蓝图 §②④⑤ | `powershell -NoProfile -File logs\...\scripts\check-callsites.ps1` | 输出中 ★ 行数为 0 |

## 6. 上一轮缺陷复验对比（表头为「round-2 级」，非 open 列表）

| 编号 | round-2 级 | 复验命令 | 本轮结论 |
|---|---|---|---|
| D5 | P3 | `findstr /C:"g_paletteVersions" TECH-CHANGE.md`（exit 0） | **已修（文档化接受）**：TECH-CHANGE「与本地实现的等价偏离」节记录了 `m_paletteVersions` → `inline g_paletteVersions` + `thread_local t_rigidInstances/t_drawRecorded` |
| D7 | P2 | `findstr /C:"refused by full pools" ACCEPTANCE.md`（exit 0） | **已修**：V5 出口改指 `vulkan.log` 的 `vulkan: perf:` 行；`perf` 命令与 `WorldPerf.log` 的职责边界已写明（但 `perf` 的计数本身失效 ⇒ 由 D9 立项，同一「观测面与实现不符」类在新表面复现） |
| D8 | P3 | `findstr /C:"comment_budget" TECH-CHANGE.md`（exit 0） | **已修**：影响范围列出 `.gitignore/check.bat/comment_budget.mjs/comment_budget.json` 及理由 |

## 7. 架构核查（轻量，M3 门）

- 分层未被重建：Gx → GxVulkan → WorldClient 三层与 GLOB 构建保留；新接缝全部落在既有接缝上；`GxRecording.h` 零 Vulkan 依赖（策略/机制分离成立，R11 36/36）；`RigidDepth.h` 是唯一引擎头 include 游戏头的点（与蓝图一致）。
- 重复实现：无第二套描述符保留/寄存器环；FNV 索引 + `recent[256]` 并存但索引为唯一真源；`TerrainVisibility` 统一了 MapRenderChunk/MapChunk/LiquidSystem 的可见性状态机（R5 25/25）。
- **抽象已提取但装配缺失**：D15（接缝逐个见 §3.2）——这是本轮唯一架构级结论，风险不在模块内部而在「调用点」层。

## 8. 结论

**不可验收（P1×4 未闭）。**

- 已确认转好：D5/D7/D8 三项 round-2 缺陷全部闭合（文档与实现一致、变更单范围完整）；回归契约 R1–R7、R9、R11 全绿（66/66、19/19、4/4、25/25、注释预算 +85 且本交付文件 0 违规、12/12、链接成功、录制策略 36/36）。
- 阻塞项：**D9**（`perf` 计数恒 0，蓝图点未落地且 ACCEPTANCE:24 描述为真）、**D10**（刚性深度层四入口零调用者，特性永不执行且 M4 无法观测）、**D11**（刚性实例化无任何运行时开关，④ 不可达）、**D15**（架构级：接缝装配未完成，派生自 D9–D12）。**D13** 使回归底线 V1+V2 中的 V2 变红（期望值陈旧，非本交付源码问题，但 `ACCEPTANCE.md:12` 仍标「通过」，须修期望值或改写验收记录）。
- 修复顺序建议：D9（一处 `ScenePresent` 锁存）→ D10（四处调用点：`CWorldSceneRender.cpp` Start/Layer、`WorldFrame.cpp` EndOpaque、`World.cpp` Reset）→ D11（`Client_CVar.cpp` 恢复 `M2RigidInstancing` + `GxRigid::enabled` 绑定）→ D12（`Prepare`/`clear` 两处）→ D13（更新 `test_inventory.py` 期望到 1351/538/350）。每项修完用本表「检测命令」复跑，D9/D10/D11 还需重跑 R9 保证 V1 不回归。
- 实机项 V3/V4/V5、刚性剔除正确性、录制回退、地平线/液体目视仍在 §4 人工补测清单（环境限制，非交付缺陷）；本模型的判据一律为数值/静态断言，截图不做猜测。