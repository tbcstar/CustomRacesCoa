# r16 技术设计 · 幽影谷天空仍泛白：depth 写者与取证口径的矛盾

- 基线依赖：docs/teamflow/20261219-r15-shadowglen-fog-depth/（HEAD a19cebeb）
- 变更单：TECH-CHANGE.md；机器蓝图：logs/teamflow/tf-mxucrpvc-6bhhpa/blueprint.json（24 模块 · 7 条漂移/重复风险 · 5 个任务）与 state/tech.json
- 性质：tech 驱动的诊断迭代。不新增模块、不抽公共层、不改渲染公式；默认路径（hdDepthProbe=0、hdFogDebug=0）零变化。
- 补记：本文件由「越界发现收口」任务按 host 契约补齐（任务夹此前只有 meta.json + TECH-CHANGE.md）；内容取自 r16 TECH-CHANGE 与 tech state 蓝图，不含新决策。

## 1. 架构判断

r16 不改架构骨架：问题在既有 `HD::Fog` 取证链与 frame 渲染 pass 边界的相互作用。`DepthProbe(tag)` 的 `CopyDepth → probe dispatch → BeginRead` 每次经 `Outside()` 断开并 LOAD 重开 pass，同帧 `hdFogDebug 5` 又对同一 `st.depth/st.probe` 另一次采样。先把探针做成零副作用并用 tag 在 afterWorld→afterOpaque 之间二分定位写者，再只修被证据指认的一处；不动 0.998 / LUT / 默认值。

## 2. 模块边界与既有契约（r16 只复用，不改名）

| 模块 | 职责 / r16 用到的接口 |
|---|---|
| `WoW/Source/WorldClient/HD/HdFog.h` | HD 雾 + 深度探针唯一对外契约：`RegisterCVars() / World() / DebugView() / DepthProbe(const char* tag)`。WorldFrame 只通过它装配。 |
| `WoW/Source/WorldClient/HD/HdFog.cpp` | `HD::Fog` 单例：cvar、programs/scatter/depth/probe、5 pass、pending 异步读回。r16 在此加 `frame=`/`passResumes=` 日志与 ProbeSuspend/ProbeRestore 接线。 |
| `WoW/Source/WorldClient/HD/HdShaders/...` → `Shaders/Fog.comp` | 5 pass GLSL 真源；L76 sky 阈值 0.998046875、L104 Scatter 天空支路、L169 debug5 编码。r16 非 T4 不触碰。 |
| `Shaders/Compile.py` / `Shaders/Spirv.inc` | glslang 16.6.0 唯一编译途径与生成物；只有 Fog.comp 变才一起提交。 |
| `WoW/Source/Ui/WorldFrame.cpp` | 一帧装配顺序：afterWorld(1794) → afterFootprints → afterPostAnimate → scene->Draw(M2PASS_0) → afterSceneDraw → RigidDepth::EndOpaque → afterOpaque(1834) → ... → afterTransparent → HD::Fog::World() → afterFog。r16 加 3 个诊断 tag（仅 hdDepthProbe=1 生效）。 |
| `Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Frame.hpp` | frame 公共 API。r16 公开声明 `ProbeStamp(uint64_t&, uint32_t&) / ProbeSuspend() / ProbeRestore()`（定义在 Frame/Readback.cpp），并保留既有 CopyTargetDepth / BeginImageRead 等。 |
| `Frame/Readback.cpp` | `CopyTargetDepth`（query 活跃时放弃快照）、`BeginImageRead`、以及 Probe 三函数的定义。 |
| `Frame/Uploads.cpp`、`Frame.cpp`、`Frame/Targets.cpp`、`Frame/Internal.hpp` | `Outside()` = Drain → EnsureFrame → EndPass；`BeginPass()` 依 clear 标志选 4 个 pass 变体；`DepthFor` 按 extent 共享 depth。r16 只读分析，未改。 |
| `Frame/Internal.hpp` | frame 单例 State 真相：open/passOpen/serial/passResumes/clear*Pending/depth.* 等。 |
| `Engine/Source/Gx/GxEffects.h`、`Vulkan/Effects.cpp` | Device 契约：CopyDepth→CopyTargetDepth、BeginRead→BeginImageRead、Dispatch/Draw/Upload 首句 Outside()。未改。 |
| `Vulkan/Pipelines.cpp`、`GxRecording.h` | Bound 状态缓存与 `GxRecording::Drain()`（Outside 第一句）。只读，属 P 面风险观察。 |
| `WoW/Source/WorldClient/RigidLayer.h`、`CWorldSceneRender.cpp` | RigidDepth 消费者：Layer()（:314 CopyDepth+Dispatch+BeginRead）、EndOpaque()（M2PASS_0 之后、afterOpaque 之前）。二分参与者。 |
| `Engine/Source/Lumenveil/Lumenveil.cpp` | AR(visuals=2) 下 Enabled()==false → OpaqueBegin/OpaqueDone 空转；排除项。 |

## 3. P / D 假设

- **P（探针扰动）**：`DepthProbe` 每个 tag 触发 `CopyTargetDepth` → `Outside()`（GxRecording::Drain + EndPass）、`Dispatch` 的 Outside/ForgetBound、`BeginImageRead` 的 Outside；下一次 `Pass()` 以 LOAD 变体重开。若此时 pass/clear/depth.initialised/RigidDepth 状态被改，读数或画面即失真。
- **D（真实写者）**：debug5 帧与日志帧状态或相机不同，或 afterWorld→afterOpaque 之间有 pass 改写 depth。二分坐标：afterFootprints / afterPostAnimate / afterSceneDraw / afterOpaque，以及 RigidDepth::EndOpaque / Lumenveil::OpaqueDone 段。

## 4. 任务拆解与状态

### T1-A 探针零副作用化 + 同帧 P/D 取证（已实施，dev-dt-1）
- `Frame/Readback.cpp`：`CopyTargetDepth` 开头 `if (s.passOpen && s.queryActive) return false;`（query 活跃时 Outside 给 pre 缓冲，拷贝会读上一帧 depth）。文件尾新增 `ProbeStamp`（读 `Serial()` 与 `s.stats.passResumes`）、`ProbeSuspend`（记录 `s.open && s.passOpen`）、`ProbeRestore`（若挂起则 `s.open && BeginPass()` 立即 LOAD 重开）。
- `HdFog.cpp`：`PendingProbe` 增 `frame/resumes`；两条日志末尾加 `frame=%llu passResumes=%u`；`DepthProbe` 用 `ProbeStamp → ProbeSuspend → CopyDepth → ProbeDepth → ProbeRestore`（失败也 restore）；mode5 的 `ProbeDepth(info=true)` 前 `ProbeStamp`。
- `Frame.hpp`：公开三函数声明（越界收口补）。

### T1-B afterWorld→afterOpaque 分段 DepthProbe tag（已实施）
- `WorldFrame.cpp`：`afterFootprints`（RenderFootprints 后）、`afterPostAnimate`（nameplate 块后、scene 前）、`afterSceneDraw`（scene->Draw(M2PASS_0) 后、RigidDepth::EndOpaque 前）。hdDepthProbe=0 时 DepthProbe 首段 false 返回；无新 cvar、无 RsPush/RsPop 变化。

### T2 真因修复（门禁 G2 未过 → 未开工）
- 只改 T1 指认的一处（≤2 文件）。若修 depth 写者，按原语义恢复该 pass 的 DepthWrite/DepthTest（Gx appRenderStates + master enable，唯一来源），不设旁路。

### T4 Scatter 天空分支（门禁 G3 未过 → 未开工）
- 只有 T1 证实 raw≥0.998 的 sky 仍白才转查 `Scatter`（Fog.comp:104 `D = c_range.x` 的 5000m emissive 累积）；改 GLSL 须 glslang 16.6.0 经 Compile.py 重生 Spirv.inc。

## 5. 验证计划

- 静态：`git diff --check`；`node --test "Tools/__tests__/*.test.mjs"`；改注释须同步 Tools/comment_budget.json。
- 构建：`cmake --build out/build/x64-Release --target Wow` → `bin/Win/CoA64.exe`，记 SHA256/mtime；部署 `D:\Game\ascension-live - 副本\CoA64.exe` 后 SHA 一致且晚于最后改动。
- 诊断：同帧 hdDepthProbe 的 afterOpaque/afterFog `frame=` 与 mode5 rawInfo 一致；修后 afterOpaque skyFrac≈afterWorld（≥0.40）且 debug5 解 raw≥0.998。
- 实机默认设置：top35 三通道<200、≥245≤2%、bottom35≥(39,36,35)；三模式不过曝不全黑无新报错；AR 夜/沙漠/转向；p50 劣化≤5%。
- 回归底线：AC-2/3、AC-6 逐像素一致、AC-9 部署 SHA 可核。

## 6. 漂移与重复风险（只记录，r16 不改）

1. sky 阈值 0.998046875 散写 4 处（Fog.comp:76、HdFog RawStats、CWorld::s_horizonMinZ、DayNight::s_skyMinZ 0.9990234375）。
2. 两条 depth 证据通道同源不同帧，共用 `st.depth/st.probe` 与 pending 异步；不再引入第三套采样。
3. 帧中 EndPass 的拷贝消费者已有 3 个（CopyTargetDepth / BeginImageRead / Dispatch·Draw·Upload 的 Outside）且互不知情；RigidDepth 同款链路。
4. frame 层漂移：BeginPass 选 4 个 clear 变体之一，公开 `RenderPass()` 恒返回 pass[0]、`PassGeneration()` 只在 DestroyTargets 递增；`DepthFor` 按 extent 共享 depth；`FramebufferFor` key 只有 image+layer。
5. DepthWrite 两个来源：appRenderStates + master enable 与全局 ForceDepthWrite（仅 Lumenveil LiquidBegin 打开）。
6. RigidDepth 定义分两处（Gx/RigidDepth.h 与 RigidLayer.h），`Invalidate` 由 SetTarget/Clear/Pipelines::Record 触发。
7. GxRecording 耦合：`Outside()` 第一句即 `GxRecording::Drain()`（recorder.Flush）——探针开启本身改变录制节奏，是 16 vs 18fps 的可能来源之一。

## 7. 风险与回滚

- 风险：把仪器扰动当渲染真因去改渲染；探针 Dispatch/读回影响帧；Spirv.inc 误生；修 depth 写者致遮挡变化。
- 回滚：T1 诊断与 T2 修复分开 commit，逐 commit revert；回滚后部署 r15 exe（69e2f157…080f）并保留基线图；不碰 Config.wtf。
- 硬停止：T1 矛盾未分辨 → 不进入 T2；修后 top35 仍 ≥200 或 ≥245 占比 >2% → 上报未解决。
