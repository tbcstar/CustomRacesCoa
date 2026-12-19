# r16 QA-REPORT — 「艾泽拉斯重置版」HD 雾/天空过曝：round 5 返修后 QA 复验

- 轮次：`docs/teamflow/20261219-r16-hd-fog-sky-overexposure/`（QA 复验，对象为 dev round-5 返修后的交付）
- 交付 exe：`bin/Win/CoA64.exe` = `D:\Game\ascension-live - 副本\CoA64.exe`，20,428,800 B，mtime 2026-12-19 21:22:34 +08:00，SHA256 `87E9778184AE3F2EBB62F0E1DE18725AB24FFE8940ED37EFD0B749330C3FEA6B`（两端一致，晚于最后源码改动）
- **结论：不可验收。** round-4 的两项 P1（R16-QA-05、R16-QA-06）已修并关闭；仍阻断的是 **R16-QA-02（P0）**：回退 raw 判据后过曝复现，本轮对当前 exe 的 4 张默认修后图 4/4 未达 AC-2（≥245 占比 8.0–10.2%，限值 ≤2%），且 4/4 的 bottom35 低于修前 90%。T2 真因修复未做，蓝图 G3/T4 门禁不成立，需 PRD 决策。

## 0. 范围与环境

本轮 diff（HEAD a19cebeb，branch CoA64）：`Frame.hpp`(+1 include) · `Frame/Readback.cpp`(+26) · `Ui/WorldFrame.cpp`(+4/−1，FFX::Finish 守卫) · `HD/HdFog.cpp`(+39) · `docs/teamflow/memory.md`(+3) · 新 `Engine/Source/Gx/CGxDeviceVulkan/Vulkan/FrameProbe.h`(12 行)；`git diff --stat` 5 files, 66 insertions, 9 deletions。`Fog.comp` 与 `Spirv.inc` 已回退到 HEAD（无 diff）。
round-5 相对 round-4 的变化：① `WorldFrame.cpp:1933` 的 `FFX::Finish()` 加 `if (!HD::Fog::DebugView())` 守卫（修 QA-05）；② `Fog.comp` L77 回退为 `ray.sky = ray.raw >= 0.998046875;`，`Spirv.inc` 用 glslang 16.6.0 重生且与 HEAD 字节一致（sha256 `0BD65AF9A224A65986B528FB094BE66FFE60CE7C02AF1B1F6EC128A99F2A1CCC`）；③ `HdFog.cpp.obj` 已删并重编（obj 21:21:58 > Spirv.inc 21:18:44），exe 21:22:34；QA 另行核对 exe 内嵌 5 个 kFog* SPIR-V 数组逐字节等于 Spirv.inc（inExe=true ×5）。
环境：Windows 10，CoA64 进程在跑；窗口 2416×1389 @ (512,1)，角色 Dasdsad，幽影谷 [44,73]；默认 cvar（hdFog=1、hdGrade=1、LUT 8248427、strength 1.00、hdDepthProbe=0、hdFogDebug=0、ffx=1）。量测用 bundled Python（numpy+Pillow），截图用 `shot-window.ps1`，控制台用 `game-console.ps1`。
口径：本轮 `check-r16-metrics.py` 只收**当前 exe**（21:22:34 之后）的默认截图 4 张（dev 2 + QA 2）；round-4 的 5 张属于旧 exe（z 判据期），不再混入（原 7 张合并口径曾给出 7/7 FAIL，数字同量级；现按当前 exe 口径 4/4 FAIL）。

## 1. 上轮缺陷复核（round-4 → round-5）

| 编号 | round-4 级 | 本轮状态 | 复核结论 |
|---|---|---|---|
| R16-QA-02 默认修后仍不达 AC-2/AC-3 | P0 | **仍 OPEN** | 回退 raw 判据后，当前 exe 4 张默认图 top35 均值 <200、all255=0%，但 ≥245 占比 10.2/9.8/8.6/8.0% 全部 >2%；4 张 bottom35 均低于 90% 线 (30.4,32.4,36.7)：dev (34.1,34.4,34.1)/(32.1,32.6,34.3)，QA (30.0,30.5,32.4)/(28.3,28.2,30.0)。dev 自述：真 sky afterSceneDraw 仅 1.1%，亮度来自远树几何 sun in-scatter（Composite peak>0.7 压到 1.0）；hdFogSun=0 可降亮但 bottom 27 破 AC-3；G3/T4 门禁不成立，需 PRD 决策。 |
| R16-QA-05 debug5 图与探针日志矛盾 | P1 | **已关闭** | 根因=FFX::Finish 的 glow 在 Bloom/Grade 已早退后仍改写 debug5。修 `if (!HD::Fog::DebugView()) FFX::Finish();`。`check-r16-debugview-postfx.mjs` exit 0（9 passed），class sweep 3 处 post-fog screen rewrite 全部 DebugView 守卫。QA 本轮现场复测（默认 ffx=1）：`hdFogDebug 5` 独开解码 skyFrac 0.012（raw 中位 0.9381）→ 再开 `hdDepthProbe 1` 后 0.013；同会话 gx.log 21:26:54–21:27:09 的 fog rawInfo/afterFog skyFrac 0.011（frame 29923–29933、29985）。差 ≤0.02 → `check-r16-evidence-consistency.py` exit 0 PASS。 |
| R16-QA-06 生效 sky 阈值语义 | P1 | **已关闭** | Fog.comp 已回退到 `ray.sky = ray.raw >= 0.998046875;`，Fog.comp/Spirv.inc 与 HEAD 无 diff；`check-r16-sky-threshold.mjs` exit 0：Fog.comp 判据 raw，effective cutoff 0.9980469 == HdFog.cpp RawStats 0.998046875。 |

（R16-QA-01/03/04 在 round-4 已关闭，本轮不重开；旧 T1 契约 checker 的失败见 §2 Q1。）

## 2. 用例与结果

| 用例 | 结果 | 证据（命令 / 断言） |
|---|---|---|
| Q1 旧 T1 静态契约三套 | FAIL（契约过时，非回归） | `check-r16-qa.mjs` exit 1，`QA R16 STATIC: 5 FAILED of 49 checks`；`check-r16-t1.mjs` exit 1，`1 FAILED`；`check-r16-delivery.mjs` exit 1，`2 FAILED`。断言仍写死 T1 期「Fog.comp/Spirv.inc 未动 / Frame.hpp 直接声明」等，已由 Q2 修后契约替代。 |
| Q2 修后静态契约 `check-r16-fix-contract.mjs` | PASS 22/22 | exit 0，`R16 POST-FIX CONTRACT: ALL PASS`：raw 判据回退、0.998046875 字面量仍在、FrameProbe.h 声明/无 Vulkan include、两处 include、无 extern 重复、query 守卫保留、Spirv.inc 可重现、WorldFrame FFX 守卫、Bloom/Grade DebugView 早退保留。 |
| Q3 生效 sky 阈值 `check-r16-sky-threshold.mjs` | PASS | exit 0，`R16 SKY THRESHOLD: PASS`（Fog.comp criterion raw >= 0.998046875；effective raw-depth sky cutoff = 0.9980469；RawStats 0.998046875）。 |
| Q4 debug5 后处理守卫 `check-r16-debugview-postfx.mjs` | PASS 9/9 | exit 0，`R16 DEBUGVIEW POSTFX: PASS (9 passed, 0 failed)`。 |
| Q5 G1 同帧门禁 `check-r16-acceptance-gate.mjs` | PASS | exit 0，`R16 ACCEPTANCE GATE PASS: 8 stamped stage snapshots + same-frame fog rawInfo + post-deploy screenshot exist`；hdDepthProbe 744 行、fog rawInfo 461 行、shared frames 93（6795–6862、29961–29985）；exe sha == 部署 sha。 |
| Q6 同帧证据自洽 `check-r16-evidence-consistency.py` | PASS | exit 0，`R16 EVIDENCE CONSISTENCY: PASS`。latest shared frame=29985：afterWorld .428 → afterFootprints .428 → afterPostAnimate .428 → afterSceneDraw .011 → afterOpaque .011 → afterHdOpaque .011 → afterTransparent .011 → fogRaw .011 → afterFog .011；解码 probe-off .012 / probe-on .013 vs log .011（abs diff .000，阈值 ≤.02）；共 5 张 debug5 图解码（含 QA 本轮 2 张）。 |
| Q7 AC-2/AC-3 指标门 `check-r16-metrics.py` | **FAIL** 4/4 | exit 1，`R16 QUALITY GATE FAIL: 4/4 default captures miss AC-2/AC-3`；见 §3 R16-QA-02。 |
| Q8 实机现场默认复现（QA 本轮 21:26:18 / 21:27:14） | FAIL（现象一致） | `qa-r5-now.png` top (58.8,85.2,127.6)、≥245 8.6%、all255 0%、bottom (30.0,30.5,32.4)，170 fps；`qa-r5-restored.png` top (58.2,83.0,125.2)、8.0%、bottom (28.3,28.2,30.0)。默认态仍偏紫蓝，远树亮蓝；与 dev 20:54 的 z 期数值不同，与回退后 dev 的 (60.9,91.1,134.7)/10.2% 同量级 → 回退后过曝复现。 |
| Q9 QA 独立复测 hdFogDebug 5 解码 | PASS | `decode_debug5.py`：`qa-r5-debug5.png` top frac≥0.998=0.012、raw 中位 0.9381；加 `hdDepthProbe 1` 后 `qa-r5-debug5-probe.png` 0.013；同会话 log 0.011。图呈橙黄 raw-depth 且无 glow。 |
| Q10 cvar 复位 | PASS | 已发 `/console hdDepthProbe 0`、`/console hdFogDebug 0`；`qa-r5-restored.png` 恢复默认画面；未手改 Config.wtf。 |
| Q11 二进制/部署/构建新鲜度 | PASS | 两端 SHA256 `87E97781…3FEA6B` 一致、size 20428800；exe mtime 13:22:34.948Z > 最后源码 13:18:39.404Z；HdFog.cpp.obj 21:21:58 > Spirv.inc 21:18:44；exe 内嵌 5 个 kFog* SPIR-V 数组逐字节 == Spirv.inc。 |
| Q12 接口一致性（静态） | PASS | `FrameProbe.h` 声明 `gxvk::vk::frame::ProbeStamp(uint64_t&, uint32_t&)` / `ProbeSuspend()` / `ProbeRestore()` ↔ `Readback.cpp` 定义 ↔ `HdFog.cpp` 调用一致；`Frame.hpp:11` 与 `HdFog.cpp:17` include 它；`HD::Fog::DebugView()` 在 HdFog.h 公有 static、HdFog.cpp:464 定义；`FFX::Finish()` 在 FFX.h 声明/FFX.cpp:368 定义。编译链接出 exe。 |
| Q13 蓝图符合性（架构） | PASS（本轮增量） | 未新增模块/新 cvar/新采样器；唯一入口仍是 `HD::Fog::RegisterCVars/World/DebugView/DepthProbe(tag)`；本轮只加 1 行 FFX 守卫（WorldFrame 既有调用点）+ 12 行 FrameProbe.h 声明头（无 Vulkan include）；T1-A/T1-B 同 round-4。T2 真因修复缺位归入 R16-QA-02。 |
| Q14 `node --test "Tools/__tests__/*.test.mjs"` | FAIL（既有） | 12/13 pass；唯一 fail `Tools/__tests__/delivery_contract.test.mjs:47`（旧任务夹 r6/r8/r11/r12/r14/r15 缺 PRD/ACCEPTANCE，既有）。 |
| Q15 diff 卫生 | PASS | `git diff --check` exit 0；`git status --porcelain`：5 M（Frame.hpp、Readback.cpp、WorldFrame.cpp、HdFog.cpp、memory.md）+ `?? FrameProbe.h` + `?? 任务夹`；无依赖/构建/缓存/IDE/密钥；logs 未跟踪。 |
| Q16 AC-6 / AC-7 / AC-8 | BLOCKED（未验） | 无 Lumenveil/原本 Vulkan 同机位修前后逐像素对；无夜晚/沙漠/转向截图；无 fps p50 采样（现场 HUD 158–170 fps 仅旁证）。列 §5 人工补测清单。 |
| Q17 可见 UI 工艺 | N/A | 无 UI 改动。 |

## 3. 本轮缺陷表（仅列仍 OPEN 的缺陷）

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
|---|---|---|---|---|---|---|---|---|
| R16-QA-02 | P0 | HD雾/默认画面指标 | 部署 87E97781 exe → AR 幽影谷 [44,73] 默认 cvar（hdFog=1/hdGrade=1/LUT 8248427/strength 1.00，hdFogDebug=0、hdDepthProbe=0、ffx=1）→ 截图 → 跑 `check-r16-metrics.py` | G4/AC-2：top35 三通道均值<200、亮度≥245 占比≤2%、无成片 255；AC-3：bottom35 均值 ≥ 修前 90% | 回退 raw 判据后，当前 exe 4 张默认图（dev 2 + QA 现场 2）≥245=10.2/9.8/8.6/8.0% 全部 >2%（top 均值 (60.9,91.1,134.7)/(60.3,89.3,132.4)/(58.8,85.2,127.6)/(58.2,83.0,125.2) 均 <200、all255 0%）；4/4 bottom35 低于 90% 线 (30.4,32.4,36.7)。修前基线 top (87.7,132.0,186.7)、≥245 30.0%、bottom (33.8,36.0,40.8)。T2 真因修复未做；G3「raw≥0.998 sky 仍白」门禁不成立（afterSceneDraw 真 sky 仅 1.1%），亮度来自远树几何 sun in-scatter，需 PRD 决策（批准改 Scatter/tone-map 或批准 z 归一化口径并同步遥测与门禁） | AC-2、AC-3、G4 | `C:/Users/yuan/.dsh/dsh-runtimes/dsh-primary-runtime/dependencies/python/python.exe logs/teamflow/tf-mxucrpvc-6bhhpa/scripts/check-r16-metrics.py` | exit 0 且输出 `R16 QUALITY GATE PASS: all default captures meet AC-2/AC-3`（4 张当前 exe 默认图：topMean 三通道<200、≥245≤2.0%、bottom35≥修前 90%=30.4/32.4/36.7；新增当前 exe 默认截图需同过） |

未发现其他新缺陷。

## 4. 架构与接口一致性（强制项）

- 接口一致性：PASS。`FrameProbe.h` 的 3 个声明在 `Readback.cpp` 有定义、在 `HdFog.cpp` 被调用，形参/返回类型一致；`WorldFrame.cpp:1933` 的 `HD::Fog::DebugView()` 为 HdFog.h 公有静态、HdFog.cpp:464 定义；`FFX::Finish()` 存在（FFX.h / FFX.cpp:368）。Frame.hpp 与 HdFog.cpp 均 include FrameProbe.h，无重复 extern。
- 蓝图符合性：PASS（本轮增量）。仍是单例 + 四函数入口，未新增 cvar/私有探针导出/第三套采样器；本轮 FFX 守卫只占 WorldFrame 既有调用点 1 行，FrameProbe.h 为 12 行纯声明头（无 Vulkan include），不构成新模块/抽象层；`hdDepthProbe==0` 仍 early-return，8 个 tag 顺序与 round-4 相同，RsPush/RsPop 配对未动。
- 重复实现/漂移：未发现新增重复；z 判据回退后 shader 天空判据与 `HdFog.cpp` RawStats 同为 0.998046875；post-fog screen rewrite class sweep 3/3 DebugView 守卫（FFX::Finish、Bloom::World、Grade::World）。
- 残余缺口：蓝图要求的 **T2 真因修复**（≤2 文件，只改被证据指认的一处）未做，G3/T4 门禁不成立 → 不是新的架构缺陷，是 R16-QA-02 的内容；需 PRD 决策后才能继续。

## 5. 人工补测清单（环境限制，非交付缺陷）

| 项 | 方法 | 工具 |
|---|---|---|
| AC-6 Lumenveil / 原本 Vulkan 逐像素一致 | 同地点同机位修前/修后各截一张做像素 diff（静态：Fog.comp 仅 HD 路径，非 AR early-return；无实测 diff） | 游戏客户端 + 图像 diff |
| AC-7 夜晚 / r6 沙漠 / 转向 / 相邻场景不复发 | 同机位各场景截图核对（本轮只验幽影谷默认） | 游戏客户端 |
| AC-8 帧率 p50 劣化≤5% | 同机位 60s 采样修前/修后 p50（现场 HUD 158–170 fps 仅旁证） | 客户端帧率统计 |
| AC-2/3 视觉判读（远树是否恢复本色、天空/远树平涂深紫/亮蓝是否可接受） | 人眼对照修前图 | 修后默认截图 |

## 6. 结论

**不可验收。** 本轮关闭 R16-QA-05（FFX 守卫；现场 debug5 解码 .012/.013 ≈ log .011）与 R16-QA-06（raw 判据回退；阈值口径一致）。仍阻断：**R16-QA-02（P0）** —— 当前 exe 4/4 张默认图 ≥245 为 8.0–10.2%（>2%），4/4 bottom35 未过修前 90% 线（AC-3）；T2 真因修复未做，G3/T4 门禁不成立，需 PRD 决策（允许改 Scatter/tone-map，或批准 z 归一化口径并同步遥测与门禁）。另 AC-6/AC-7/AC-8 未验（环境限制，列人工补测清单）。

下一步建议：PRD 对 R16-QA-02 给出路线决策 → 按新口径实现并重测 AC-2/AC-3（同时补 AC-6/7/8 证据）→ 再交 QA 复验。

## 7. 验证证据

- cmd: `node logs/teamflow/tf-mxucrpvc-6bhhpa/scripts/check-r16-acceptance-gate.mjs` → exit 0，`R16 ACCEPTANCE GATE PASS: 8 stamped stage snapshots + same-frame fog rawInfo + post-deploy screenshot exist`（hdDepthProbe 744 lines、fog rawInfo 461、shared frames 93：6795–6862、29961–29985；exe sha==部署 87E97781…）
- cmd: `node logs/teamflow/tf-mxucrpvc-6bhhpa/scripts/check-r16-fix-contract.mjs` → exit 0，`R16 POST-FIX CONTRACT: ALL PASS`（22 项）
- cmd: `node logs/teamflow/tf-mxucrpvc-6bhhpa/scripts/check-r16-sky-threshold.mjs` → exit 0，`R16 SKY THRESHOLD: PASS`
- cmd: `node logs/teamflow/tf-mxucrpvc-6bhhpa/scripts/check-r16-debugview-postfx.mjs` → exit 0，`R16 DEBUGVIEW POSTFX: PASS (9 passed, 0 failed)`
- cmd: `…/python.exe logs/teamflow/tf-mxucrpvc-6bhhpa/scripts/check-r16-evidence-consistency.py` → exit 0，`R16 EVIDENCE CONSISTENCY: PASS`（latest shared frame=29985；probe-off .012 / probe-on .013 vs log .011）
- cmd: `…/python.exe logs/teamflow/tf-mxucrpvc-6bhhpa/scripts/check-r16-metrics.py` → exit 1，`R16 QUALITY GATE FAIL: 4/4 default captures miss AC-2/AC-3`（≥245 10.2/9.8/8.6/8.0%；bottom 34.1,34.4,34.1 / 32.1,32.6,34.3 / 30.0,30.5,32.4 / 28.3,28.2,30.0）
- cmd: `node logs/teamflow/tf-mxucrpvc-6bhhpa/scripts/check-r16-qa.mjs` → exit 1，`QA R16 STATIC: 5 FAILED of 49 checks`（旧 T1 契约）
- cmd: `node logs/teamflow/tf-mxucrpvc-6bhhpa/scripts/check-r16-t1.mjs` → exit 1，`1 FAILED`（旧 T1 契约）
- cmd: `node logs/teamflow/tf-mxucrpvc-6bhhpa/scripts/check-r16-delivery.mjs` → exit 1，`2 FAILED`（旧 T1 契约）
- cmd: exe 内嵌 SPIR-V 核对（node 读 Spirv.inc → LE buffer → includes(bin/Win/CoA64.exe)）→ kFogSingle/March/Blur/Composite/Probe 全 inExe=true
- cmd: `git diff --check` → exit 0；`git status --porcelain` → 5 M + `?? FrameProbe.h` + `?? 任务夹`
- cmd: `node --test "Tools/__tests__/*.test.mjs"` → exit 1，12/13；唯一 fail `delivery_contract.test.mjs:47`（旧任务夹缺 PRD/ACCEPTANCE，既有）
- 实机（QA 本轮，默认 cvar，幽影谷 [44,73]）：21:26:18 `probe/qa-r5-now.png`（170 fps）→ `/console hdFogDebug 5` 截 `qa-r5-debug5.png`（16 fps，解码 .012）→ `/console hdDepthProbe 1` 截 `qa-r5-debug5-probe.png`（.013；gx.log 21:26:54–21:27:09，frame 29923–29933、29961–29985，skyFrac .011）→ `/console hdDepthProbe 0`、`/console hdFogDebug 0` → `qa-r5-restored.png`（21:27:14）。
