# QA 功能测试报告（返修复验）· r6 Azeroth 过曝 / Vulkan 挂起

**结论：可验收（P1 open ×0）。** 上轮唯一阻断 D1 已闭合：按 TECH-CHANGE §4.2.4 的默认止血已落地（`GxRecording.h` 的 `enabled=false`、`reuseWorld=false`，另 `mode=0`、`sceneMode=0`）并在 §9 记录；原缺陷检测命令由 exit 1 转为 exit 0，新增执行式 harness 证明默认值真的让录制/世界层复用停用。根因仍未定案，止血为临时措施，实机补测见 §5。

## 1 范围与环境

- 本轮是 QA 打回后的复验轮（非全新测试）：先重跑上轮 `logs/teamflow/tf-mxtxhuhx-psecz9/scripts/` 全部回归检查，再对「新增的 mode/sceneMode 默认值是否真正停掉录制」补 1 个执行式探针。
- 分支/基线：`CoA64` @ `3e6b2ee0`，交付改动未提交（12 个已跟踪文件 + `Stall.hpp/.cpp`、`Tools/__tests__/r6_hang_mitigation.test.mjs` 新增）。本轮修复只动 `Engine/Source/Gx/GxRecording.h`（4 个 inline 默认值）、`TECH-CHANGE.md` §9、新 node 测试；其余源码与上轮一致。
- 工具链：Windows / MSVC 14.51（VS18）/ CMake + Ninja。产物 `bin/Win/CoA64.exe` 2026-12-19 13:41:02，20,224,512 B；晚于 `GxRecording.h`（13:39:08），5 个包含该头的 TU（Frame/Uploads/Pipelines/World/CWorldSceneRender）obj 均 13:40:23 重编，修复确已进产物。
- 环境限制：本会话为 depth-1 子代理，`cua.getApp(coa-launcher.exe)` 返回 `APP_APPROVAL_UNAVAILABLE`，无法实机启动客户端（未重试、未以 shell 绕过）。部署机 `D:\Game\ascension-copy\CoA64.exe` 仍是 12:08:28 旧版（20,219,392 B），`Logs\vulkan.log` 末行为 `first liquid draw: psLiquidWater:0, recorded; ...`，其中 `vulkan: stall:` 计数 0。

## 2 执行验证（命令 + 退出码 + 断言）

| 检查 | 命令 | exit | 结果/断言 |
|---|---|---|---|
| HD 静态契约 | `node logs\teamflow\tf-mxtxhuhx-psecz9\scripts\check-hd-sky-contract.mjs` | 0 | 20/20 checks passed |
| HD 真实数据主路径 | `node logs\teamflow\tf-mxtxhuhx-psecz9\scripts\check-hd-ambient-runtime.mjs` | 0 | PASS 4/4：`85 ambient settings`；band1 缺失 → sky=clientSky(0.25,0.5,0.75)；horizon=(0,0.243137,0.482353)、ground=(0,0.117647,0.227451) 取自 band18/19；nullSky→1,1,1；unknownLight→false |
| Frame/Images Stall 静态 | `node logs\teamflow\tf-mxtxhuhx-psecz9\scripts\check-frame-stall-contract.mjs` | 0 | 25/25 asserts passed |
| Stall 看门狗运行时 harness | `powershell -NoProfile -ExecutionPolicy Bypass -File logs\teamflow\tf-mxtxhuhx-psecz9\scripts\check-stall.ps1` | 0 | failures=0；真实线程：idle 静默、主/worker 卡 5s 告警、每 5s 重报、恢复静默、WaitFence 1s 切片/错误码透传 |
| **D1 原检测命令（原样）** | `node logs\teamflow\tf-mxtxhuhx-psecz9\scripts\check-r6-hang-mitigation.mjs` | **0** | `GxRecording.h defaults: enabled=false reuseWorld=false` → `PASS: §4.2.4 默认止血已落地`（上轮 exit 1） |
| 止血执行式 harness（新） | `node logs\teamflow\tf-mxtxhuhx-psecz9\scripts\check-mitigation-runtime.mjs` | 0 | 11/11 asserts：4 个默认值成立；`mode=0`/`sceneMode=0` 时 `Pass::Run` 直接 `draw()`（10/10 次），`Begin` 调用 0、`draws/recorded=0`；反事实 `enabled=false` 但 policy=2 时第 66 次 Run 被 `Pass::Run` 重新置 `enabled=true` 进入录制 |
| Wow 目标构建 | `cmd /c logs\teamflow\tf-mxtxhuhx-psecz9\scripts\build-wow.bat` | 0 | 增量 up-to-date，无重链（exe 仍 13:41:02） |
| node 契约测试 | `node --test "Tools/__tests__/*.test.mjs"` | 1 | 12/13 pass；唯一 fail `delivery_contract.test.mjs:47` 缺 r6 `PRD.md`/`ACCEPTANCE.md`（既有 B3，非代码缺陷）；新增 `r6 hang mitigation` 子测试 pass |
| 全量构建真实状态 | `node logs\teamflow\tf-mxtxhuhx-psecz9\scripts\check-full-build.mjs` | 1 | `cmake --build` exit -1：CoATests 链接 16 个未解析符号（既有 B1，与 r6 改动无调用关系） |
| `Tools\coa\check.bat` | `cmd /c Tools\coa\check.bat` | 0 | 假绿：打印 BUILD OK / SKIP CoATests / ALL OK，python 30 tests OK；底层全量构建实为 -1（既有 B2） |
| 空白检查 | `git diff --check` | 0 | 无空白错误 |
| 提交面卫生 | `git status --porcelain` | 0 | 仅源码/文档改动；无构建产物、依赖目录、缓存、IDE 文件或密钥 |

补充：新 harness 源码 `scripts/check-mitigation-harness.cpp` 直接包含真实 `Engine/Source/Gx/GxRecording.h`，仅提供 `GxRecording::Begin/Drain/End` 桩；`cmd /c logs\teamflow\tf-mxtxhuhx-psecz9\scripts\build-mitigation-harness.bat` exit 0。

### D1 缺陷类命中数复算（与 dev 摘要对比）

- 旧默认值扫描（`GxRecording.h`：`enabled=true` / `mode=2` / `sceneMode=2` / `reuseWorld=true`）→ 上轮修前 4 处、修后 0 处（本轮实测 0，一致）。当前为 `:9 enabled=false`、`:49 mode=0`、`:106 sceneMode=0`、`:108 reuseWorld=false`。
- 主源码树 `WaitForFences(... UINT64_MAX)` → 0 处（仅 `races-extras` 未参与构建的参考快照 3 处）；`GxRecording::enabled` 无外部写者（仅 `Pass::Run` 内 `:74-75/:82` 保存/恢复）。

## 3 D1 复验：round-1 → 现状

| 编号 | round-1 级 | 功能模块 | round-1 发现 | 本轮复验（命令 / 断言） | 状态 |
|---|---|---|---|---|---|
| D1 | P1 | 架构 · 挂起交付（§4.2.4 止血/定案） | 挂起未实机定案，且 `GxRecording.h` 仍 `enabled=true`/`reuseWorld=true`，未按 §4.2.4 止血 | `check-r6-hang-mitigation.mjs` exit 0，输出 `PASS: §4.2.4 默认止血已落地`；`check-mitigation-runtime.mjs` exit 0，11/11；exe 13:41:02 晚于 header 13:39:08 且 5 个相关 obj 13:40:23 重编；TECH-CHANGE §9 已记录 | **已闭合** |

**修复核查**

- 仅改 inline 默认值（`git diff -- Engine/Source/Gx/GxRecording.h`：4 对 ± 行），`Run`/`Pass`/`WorldLayer` 函数体、Trial 逻辑、无 CVar 均未动。
- 为什么还要 `mode=0`/`sceneMode=0`：`GxRecording.h:69` 为 `if (!vulkan || policy == 0) { draw(); return; }`；policy=2 时 `:73-75` 的 `threaded = policy == 1 || trial.UseWorker(); enabled = threaded;` 会把 `enabled` 重新置真。harness 反事实验证：只保留 `enabled=false` 而 policy=2，第 66 次 Run 进入 `Begin` 时 `enabled==true`。故两者置 0 是让「恢复 r1 前实现」真正生效的必要默认值，属于同一「只改默认值止血」范围，已在 §9 记录理由，不记缺陷。
- 录音/世界层复用确实停用：`:69` 的 policy==0 提前返回使 `Pass::Run` 不进 `Scope`、不调 `Begin`；全部调用点（`CWorldSceneRender.cpp:294,300`、`World.cpp:2271`）的 policy 实参均为 `mode` 或 `sceneMode`；`mode`/`sceneMode` 无其它语义用途（仅 status 打印）。`reuseWorld=false` → `CWorldSceneRender.cpp:243` 的 `eligible` 为假，`:307` 世界层捕获与 `World.cpp:5208` 地形延迟均不触发。
- **残留（非开放缺陷，属既定风险声明）**：根因未定案；本轮满足的是上轮 D1 通过判据的第一分支（默认止血落地）。TECH-CHANGE §9 明确「临时措施、不是根因修复，根因定案并单点修复后再按证据恢复」。实测证据仍缺（部署 exe 旧版、vulkan.log 无 stall 行），见 §5。

## 4 接口一致性与架构核查（轻量 M3）

- 本轮复跑 `check-hd-sky-contract.mjs`（20/20）与 `check-frame-stall-contract.mjs`（25/25）：`ForeverAmbientsAt` 7 参仅在 `HdTerrain.cpp` 两处调用；`TerrainVertexConstants` 4 参唯一调用 `MapRenderChunk.cpp:2134` 传 `&consts.m_sunAmbient`；`stall::WaitFence/Scope/MainStage/WorkerStage` 声明与调用一致；`vulkan: stall:` 与 15 个阶段名齐全；`GxRecording.h` 不 include Vulkan 头。上轮结论保持。
- 本轮唯一源码改动是 `GxRecording.h` 的默认值：未新增跨模块调用、未改任何签名与函数体；蓝图「只允许临时改 `GxRecording.h` 默认值止血」被遵守。Stall 独立模块、HD clientSky 单一来源、无重复实现等架构判断未变。
- 偏离说明（可接受）：蓝图给的最小止血默认是 `enabled=false`、`reuseWorld=false`；dev 另将 `mode`/`sceneMode` 置 0，已执行验证为必要且已写入 §9，非缺陷。

## 5 人工补测清单（环境限制，非交付缺陷）

| # | 项 | 方法 | 工具 |
|---|---|---|---|
| M1 | HD 过曝实机目视 | 部署 `bin/Win/CoA64.exe`，visuals=1/2，同机位（上次 map 1 / -599 -4292 38）对比修复前：墙/地不再泛白粉；`hdTerrainHemi 1/0`、`hdTerrainLight 0` 对照；`hdForeverInfo` 应为 `85 ambient settings` | 实机客户端 + 截图 |
| M2 | Vulkan 挂起实机定位 | 部署新 exe，visuals=0 进同一地点；挂起 30–60s 后读 `D:\Game\ascension-copy\Logs\vulkan.log` 的 `vulkan: stall:` 行，按 main/worker stage 辨因 | 实机 + vulkan.log / WorldPerf.log |
| M3 | 止血后原版路径实机确认 | 部署新 exe（`enabled=false` / `mode=0` / `sceneMode=0` / `reuseWorld=false`），visuals=0 进同地点+下潜/上岸+视角横扫，确认不再无响应；逐项恢复默认做二分时每次只改一项并重编 | 实机 + 重编 |
| M4 | 30 min 三模式回归 | 挂起项闭合后回归 HD/原版 Vulkan/Lumenveil：无新挂起、无黑屏、无 device lost，帧时 p50 不劣于改前 +5% | 实机 |

当前部署机 exe 仍为 12:08:28 旧版（20,219,392 B，不含 Stall/HD/止血改动）；vulkan.log 无 `vulkan: stall:` 行，故 M1–M4 均未实机执行。

## 6 缺陷表（本轮 open）

未发现缺陷。

## 7 既有/基线问题（非本轮交付引入，不计入缺陷表）

- **B1 全量构建红（exit -1）**：`bin/CoATests.exe` 链接 16 个未解析符号（`ClientServices::InitLoginServerCVars`、`g_coaLogonBuild`、`s_localeCode`、`CMap::Load`、`FrameScript_Execute` 等）；`bin/Win/WowClient64.exe` 链接 10 个未解析 `Lumenveil::*`。与 r6 无调用关系。复现：`node logs\teamflow\tf-mxtxhuhx-psecz9\scripts\check-full-build.mjs`（exit 1）。
- **B2 `Tools\coa\check.bat` 假绿**：`cmake --build` 返回 -1（cmd 显示 4294967295），脚本 `if errorlevel 1` 不成立 → 打印 BUILD OK、SKIP CoATests，python 30 tests OK 后 ALL OK、exit 0。verifyScripts 中 `check.bat` 不能当回归门。
- **B3 行为契约测试 12/13**：`Tools/__tests__/delivery_contract.test.mjs:47` 断言 full-run 任务夹必须有 `PRD.md`+`ACCEPTANCE.md`，r6 为 tech 模式只有 `TECH-CHANGE.md` → 报缺 r6 两份。流程产物缺口，非代码缺陷。
- **B4 范围外改动 `CoA/Tests/CMakeLists.txt`**：移除 `Gx` 链接改用 `$<TARGET_FILE:Gx>`/`GxVulkan` 实路径等（修 `<version>` 遮蔽编译错后，CoATests 仍因 B1 链接失败）。不在 TECH-CHANGE 改动面内，提交前请 lead 处置。

## 8 结论

**可验收（P1 open ×0）。** 上轮阻断 D1 已按 TECH-CHANGE §4.2.4 以默认止血闭合并经执行式验证：默认值让 `Pass::Run` 走 policy==0 的 `draw()` 直通路径、不创建录制 Scope、不触发世界层复用；原检测命令 exit 0，新 harness 11/11；HD 与 Stall 回归检查全绿（20/20、4/4、25/25、Stall harness failures=0）；Wow 目标构建 exit 0、产物含修复且时间戳晚于 header。验收口径限于「止血版」：Vulkan 挂起根因仍未定案、无实机 `vulkan: stall:` 证据，M1–M4 需真机补测；基线 B1–B4 不影响判定但需 lead 处置。
