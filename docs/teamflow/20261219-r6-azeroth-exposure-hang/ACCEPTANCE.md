# 验收记录 · 20261219-r6-azeroth-exposure-hang

- 验收基线：`TECH-CHANGE.md`（tech 模式，无独立 PRD 功能 AC）§4.1 过曝修复、§4.2.4 默认止血、§6 回归与验证；采信 `QA-REPORT.md` 复验（P1 open ×0）并独立复跑下列检查。
- 交付快照：分支 `CoA64`，HEAD `3e6b2ee0`，未提交。改动面：`HdForever.*`、`HdTerrain.*`、`MapRenderChunk.cpp`、`Stall.hpp/.cpp`（新）、`Frame.cpp`、`Frame/Images.cpp`、`Pipelines.cpp`、`GxRecording.h`、`Tools/comment_budget.json`、`Tools/__tests__/r6_hang_mitigation.test.mjs`（新）、`docs/teamflow/memory.md`、r6 任务夹；另有范围外 `CoA/Tests/CMakeLists.txt`（见条件 5）。
- 产物：`bin/Win/CoA64.exe` 2026-12-19 13:41:02，20,224,512 B，晚于 `GxRecording.h` 13:39:08；QA 记录 5 个含该头的 obj 13:40:23 重编。
- 本人本轮复跑：`check-hd-sky-contract` 20/20；`check-hd-ambient-runtime` 4/4（85 settings）；`check-frame-stall-contract` 25/25；`check-stall.ps1` failures=0；`check-r6-hang-mitigation` exit 0；`check-mitigation-runtime` 11/11；`node --test "Tools/__tests__/*.test.mjs"` 12/13。

## 逐项验收（TECH-CHANGE §4 / §6）

| # | 判据 | 结论 | 证据 |
| --- | --- | --- | --- |
| A1 | §4.1 band1(sky) 可选：`ForeverAmbientsAt` 7 参；无 band1 用 `clientSky`（null→1,1,1）；horizon/ground 仍取 band18/19，黑/缺失回退 sky；`LoadAmbient` 按含 18/19 的 setting 计数 | ✅ 通过 | 静态 20/20；运行时 4/4：85 ambient settings，sky=clientSky(0.25,0.5,0.75)，horizon=(0,0.243137,0.482353)、ground=(0,0.117647,0.227451)，nullSky→1,1,1，unknownLight→false |
| A2 | clientSky 唯一来源为 c25 `consts.m_sunAmbient`：`MapRenderChunk.cpp:2134` 第 4 参 → `TerrainVertexConstants` → `s_clientSky` → `LightAmbients`（slot0 与 storm slot2）/`CurrentHemisphere`/`RefreshHemisphere` | ✅ 通过 | 静态扫描：`TerrainVertexConstants` 唯一调用点传 `&consts.m_sunAmbient`；`ForeverAmbientsAt` 仅在 `HdTerrain.cpp` 两处调用；`TerrainVertexConstants` 先更新 `s_clientSky` 再 `RefreshHemisphere(s_clientSky)` |
| A3 | §4.1 不改消费端与调参默认值（`HdMapObj.cpp`/`HdDetailDoodad.cpp`、hdTerrainLight/hdTerrainHemi/hdLightAmbient、Cache/CMake/网络不动） | ✅ 通过 | 静态 20/20 确认两个消费端未触碰；diff 无这些文件、无 CVar 默认值改动 |
| A4 | §6 实机 A：同机位曝光对照（森林/建筑/沙漠），`hdForeverInfo` ambient 数 > 0，`hdTerrainHemi 1/0` 有可见差异 | ⏸ 未验证（环境） | QA-REPORT §5 M1；本会话无实机窗口/登录驱动，未取得截图 |
| B1 | §4.2 独立 Stall 模块：`gxvk::vk::stall` 契约（kStallMs=5000、Start/MainStage/WorkerStage/Scope/WaitFence、`vulkan: stall:` 前缀） | ✅ 通过 | `check-frame-stall-contract` 25/25；`check-stall.ps1` failures=0（真实线程：idle 静默、主/worker 卡 5s 告警、每 5s 重报、恢复静默、Scope 恢复、WaitFence 1s 切片/错误码透传） |
| B2 | Frame/Images/Pipelines 接入：15 个确定性阶段名；3 处 `UINT64_MAX` fence 等待改 `stall::WaitFence`；worker 标 `recorder:idle`/`recorder:Emit`；不改条件变量/队列语义；`GxRecording.h` 不 include Vulkan 头 | ✅ 通过 | 全树 `WaitForFences(...,UINT64_MAX)` 0 处；`stall::WaitFence` 3 处（Frame.cpp:187、:554，Images.cpp:173）；`GxRecording.h` 仅默认值改动；Stall 模块无反向依赖 |
| B3 | §4.2.4 默认止血：`GxRecording.h` `enabled=false`、`reuseWorld=false`（并 `mode=0`、`sceneMode=0` 使 `Pass::Run` 走 `policy==0` 直通 `draw()`），TECH-CHANGE §9 已记录 | ✅ 通过（止血版） | `check-r6-hang-mitigation` exit 0；`check-mitigation-runtime` 11/11：policy=0 不建 Scope、不调 Begin、recorded=0；反事实证明 policy=2 时 `enabled` 会被 `threaded` 重新置真，故 mode/sceneMode 置 0 属同一止血范围 |
| B4 | §4.2 先证后改：visuals=0 同地点复现、`vulkan: stall:` 取证、根因定案并单点修 | ⏸ 未完成（环境） | 子代理 CUA 返回 `APP_APPROVAL_UNAVAILABLE`（未重试、未绕过）；部署机 `D:\Game\ascension-copy\CoA64.exe` 仍 12:08:28 旧版，`Logs\vulkan.log` 无 `vulkan: stall:` 行。根因未定案；按 §4.2.4 走默认止血，§9 明确为临时措施、不得当根因修复结案 |
| B5 | §6 回归底线：三模式各 30 min 无挂起/无 device lost、帧时 p50 不劣于改前 +5%、无新崩溃 dump | ⏸ 未验证（环境） | QA-REPORT §5 M4 |
| C1 | Wow 目标构建 exit 0，产物含本轮改动 | ✅ 通过 | `build-wow.bat` exit 0；exe 13:41:02 晚于 header 13:39:08，5 个相关 obj 13:40:23 重编 |
| C2 | §6 门禁：check.bat、node --test 全绿 | ⚠ 既有基线红，非本轮引入 | 全量构建 exit -1（B1：CoATests 16 个 / WowClient64 10 个未解析符号）；`Tools\coa\check.bat` 假绿（B2，`errorlevel` 判断失效）；node --test 12/13（B3：`delivery_contract.test.mjs:47` 要求 full-run 任务夹有 PRD.md，r6 为 tech 模式只有 TECH-CHANGE.md） |
| C3 | 架构一致性 M3：按蓝图模块落位、装配正确、抽象在应去处 | ✅ 通过 | Stall 独立模块（GLOB 自动收录）；clientSky 单源 c25 经 `TerrainVertexConstants` 第4参注入，比例生成集中在 `HdTerrain`，消费端不动；`GxRecording.h` 仅 4 个 inline 默认值；无偏离蓝图、无重复实现、无该拆未拆 |

## 条件 / 遗留（验收后闭合，不阻塞进入真机确认）

1. **M1 曝光实机目视**：部署新 exe，visuals=1/2 在用户截图同机位对照修复前；`hdForeverInfo` 应为 `85 ambient settings`；`hdTerrainHemi 1/0`、`hdTerrainLight 0` 对照。
2. **M2 挂起取证**：visuals=0 进同一地点，挂起 30–60s 后读 `Logs\vulkan.log` 的 `vulkan: stall:` 行（main/worker stage）按 §4.2 定位。
3. **M3 止血后原版路径**：新 exe 下 visuals=0 同地点 + 下潜/上岸 + 视角横扫，确认不再无响应；逐项恢复默认做二分时每次只改一项并重编（注意该构建目录 header 依赖为 0，须删 obj 重编）。
4. **M4 30 min 三模式回归**：HD / 原版 Vulkan / Lumenveil，无新挂起、无黑屏、无 device lost，帧时 p50 不劣于改前 +5%。
5. **根因续查**：挂起定案并单点修后，再按证据恢复 GxRecording 默认值；`TECH-CHANGE §9` 已声明止血是临时措施。
6. **提交前处置**：范围外改动 `CoA/Tests/CMakeLists.txt`（B4，TECH-CHANGE §2 写明不涉及 CMake）需 lead 决定 revert 或补说明；B1–B3 为既有基线，另立处理。

## 结论

- 代码级交付成立且符合蓝图：HD 过曝根因修复完整（静态 20/20 + 运行时 4/4）；Vulkan 侧按 §4.2.4 以默认止血落地（执行式 11/11），Stall 观测件齐全（25/25 + harness 0 failures）。
- 但 §6 的两项实机验收（M1、M2）与 30 min 回归（M4）因环境无实机会话未执行，Vulkan 根因仍未定案。判 **⚠️ 有条件通过**（止血版）：可进入真机确认；条件 1–5 闭合前不应把止血当作最终修复结案。
- 30 条 Real ID 功能 AC 不受影响：本轮无 Real ID 相关文件改动。

验收结论：⚠️ 有条件通过
