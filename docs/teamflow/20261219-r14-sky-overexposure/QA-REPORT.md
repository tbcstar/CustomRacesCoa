# QA-REPORT · 20261219-r14 · 「艾泽拉斯重置版」天空过曝（ray.sky 改用深度带常量）

- runId: `tf-mxu64un9-kj50ot` · QA: agent-92 · 2026-12-19 17:12 +08 · 分支 CoA64 @ HEAD `016c4704`
- 交付：`Fog.comp:72`（单判据 + 注释，+3/−4）· `Spirv.inc`（801763 B，sha256 `fe953047…B12ED`）· `bin/Win/CoA64.exe`（20419072 B，sha256 `b8e5bdd1…F786`，17:03:58），已部署到 `D:\Game\ascension-live - 副本\CoA64.exe`（同 sha 同 mtime）。未提交。
- **结论：不可验收。** 代码侧可测项全过（SPIR-V 恰 4 个 kFog* 变、exe 内嵌一致、真实 Vulkan compute 边界带测试通过、架构遵循蓝图）；但无该 exe 产出的实机日志与截图 → **R14-QA-01 P0 证据缺失阻断（非代码缺陷，勿派 dev 返工）**，AC-2/3/6/7/8/9 未验。

## 1. 范围与环境

- **改动范围**（`git diff --name-only HEAD -- WoW`）：仅 `WoW/Source/WorldClient/HD/Shaders/Fog.comp` 与 `.../Shaders/Spirv.inc`；`Fog.comp` 单 hunk `@@ -67,10 +67,9 @@`，只删 3 行旧注释 + 旧判据、加 2 行注释 + 新判据。`docs/teamflow/memory.md` 的 M 在 QA 开工前已存在；未跟踪 `docs/teamflow/20261219-r14-sky-overexposure/`（本轮 QA-REPORT 写入该夹）。
- **环境**：Windows；AMD Radeon RX 9070 XT（Vulkan 1.4.367，真实 compute dispatch）；Node / Python 由宿主提供；glslang 16.6.0 在 `C:/Users/yuan/AppData/Local/Temp/glslang-16.6.0/bin/glslang.exe`。
- **未重跑 `Compile.py`**：它会重写 `Spirv.inc`、刷新其 mtime（现 09:02:33.914Z，早于 exe 09:03:58.742Z，构成 exe 新鲜度断言）；dev T2 已实测同 glslang 重跑 sha256 不变（`fe953047…`）并在还原 mtime 后复核，本轮沿用该结论并独立重跑 SPIR-V/exe checker。
- **实机启动**：沙箱内不启动游戏客户端、不与桌面交互取证；实机取证属 §5 人工补测。部署状态：新 exe 已就位（sha 相符），但游戏 `Logs/gx.log`、`vulkan.log` 最新 mtime 08:41:15Z，附件库最新 08:41:20Z（16:41，r13 会话）——没有任何 17:03:58 之后的实机日志或截图。

## 2. 已执行验证

| # | 检查类 | 命令 | exit | 结果 |
|---|---|---|---|---|
| V1 | 范围 + SPIR-V 4 符号 + 常量一致 + 默认值 | `node logs/teamflow/tf-mxu64un9-kj50ot/scripts/check-r14-spirv.mjs` | 0 | **25/25 PASS**：30 符号，恰 4 个 kFog* 变：kFogSingle 4298→4302w、kFogMarch 3339→3343w、kFogBlur 1991→1995w、kFogComposite 2311→2315w；其余 26 逐字节同（含 kGradeComp）。`ray.sky = ray.raw >= 0.998046875;` 字面量 == `World.cpp:520 s_horizonMinZ`；cvar 默认 hdFog=1、Density=3、Sun=1、Ambient=4.75、Shadow=1 原样；HdFog.cpp:329 AR-only 守卫在；代码 diff 仅 Fog.comp+Spirv.inc。 |
| V2 | exe 内嵌 SPIR-V 与新鲜度 | `node logs/teamflow/tf-mxu64un9-kj50ot/scripts/check-r14-exe.mjs` | 0 | **36/36 PASS**：30 符号各嵌入 1 份；exe sha b8e5…、inc sha fe95…；exe mtime 晚于 Spirv.inc；部署 exe sha/mtime == 工作区 exe。 |
| V3 | SPIR-V 形状静态 diff（Blur/Composite） | `node logs/teamflow/tf-mxu64un9-kj50ot/scripts/check-r14-spirv-shape.mjs` | 0 | **8/8 PASS**：kFogBlur 441→442 instr，words +4，opcode delta `op43:+1 (OpConstant) / op186:−2 (OpFOrdGreaterThan) / op190:+2 (OpFOrdGreaterThanEqual)`，阈值字 `0x3f7f8000` 旧 0→新 1；kFogComposite 511→512 instr 同 delta，无其它 opcode 计数变化（无新增 load/store/控制流）。 |
| V4 | **真实 Vulkan compute 主路径（边界带）** | `python logs/teamflow/tf-mxu64un9-kj50ot/scripts/check-r14-fog-gpu.py` | 0 | **R14 FOG GPU CHECK PASS**（35 断言，AMD RX 9070 XT）。新旧 kFogSingle/kFogMarch 的 SPIR-V 由 harness 真实 dispatch，输出与 CPU 参考对照：见 §2.1。 |
| V5 | 既有单测 | `node --test "Tools/__tests__/*.test.mjs"` | 1 | 13 tests：12 pass / 1 fail = `Tools/__tests__/delivery_contract.test.mjs:47`（D4 缺 PRD/ACCEPTANCE，见 R14-QA-02 P3；非本轮改动） |
| V6 | 空白/格式 | `git diff --check` | 0 | clean |
| V7 | **验收门禁（实机证据）** | `node logs/teamflow/tf-mxu64un9-kj50ot/scripts/check-r14-acceptance-gate.mjs` | **1** | `R14 ACCEPTANCE GATE FAIL: 2 blocker(s)`：无晚于 exe 的 gx.log/vulkan.log；无晚于 exe 的截图附件。PASS 项：deploy sha==workspace；exe 晚于 Fog.comp/Spirv.inc。→ R14-QA-01 |
| V8 | 提交面卫生 | `git status --porcelain` | 0 | 仅 `M Fog.comp`、`M Spirv.inc`、`M docs/teamflow/memory.md`（开工前既有）、`?? docs/teamflow/20261219-r14-sky-overexposure/`；`bin/`、`out/` 被 ignore，`logs/` 由 `.gitignore:34 [Ll]ogs/` 忽略；无依赖目录/缓存/密钥。 |

### 2.1 真实 Vulkan compute 边界带（合成视口，非实机截图）

Harness：W=32 H=24，8 组深度带各 3 行（96 px）；uniform `r[36][4]` 取 `forever_data/hd_forever_fog.txt` 7516@1792 的真实 forever-fog 层与默认 cvar，太阳仰角 35°，scene=[76.3,46.5,73.6]（sRGB 分数），CPU 参考 = r12 sim 的 `nosun`（sky→emissive-only）。A1 假设下运行期 `c_vp.y=1.0` 跑主对比；另以 `c_vp.y=0.94` 做不变性对照。

| 深度带 raw | Single 旧均值 → 新均值 (0..255 RGB) | Single 对 CPU 参考 maxErr 旧 → 新 | March 对 CPU 参考 maxErr（新） | March meanL 旧 → 新 |
|---|---|---|---|---|
| 1.0（clear） | (197.1,152.1,198.1) → (59.1,36.5,71.6) | 0.61841 → 0.00025 | 0.00012 | 0.4663 → 0.0304 |
| 0.9995（sky 带） | (187.3,144.2,188.4) → (52.1,30.8,66.5) | 0.59255 → 0.00024 | 0.00006 | 0.4139 → 0.0280 |
| 0.9985（horizon 带） | (156.4,119.0,157.2) → (44.5,23.9,58.5) | 0.47969 → 0.00012 | 0.00003 | 0.2615 → 0.0219 |
| 0.998046875（恰等阈值） | (139.3,104.9,140.1) → (42.9,22.3,56.3) | 0.41574 → 0.00012 | 0.00003 | 0.1933 → 0.0202 |
| nextafter 下（0.9980468154） | 旧==新 逐位同（0/384 通道差） | — | 0/384 差 | — |
| 0.99（gap） | 同上 | — | 0/384 差 | — |
| 0.94（worldMax） | 同上 | — | 0/384 差 | — |
| 0.5（ground） | 同上 | — | 0/384 差 | — |

- 4 个 sky 带：新 Single 均值全 <200、hi245 0%、新 max sRGB ≤73.3；旧 maxErr 0.42–0.62 → 新 ≤0.00025。**`>=` 含等号**：恰等 .998046875 命中 sky；下一 float32 仍按旧路径逐位同。
- 非 sky 4 带：Single/March old==new 逐位同（各 0/384 通道差）；alpha 全 `0x3c00`。sky 带 March 的 T 96/96 texel 旧≠新（新=CPU nosun）。
- **不再依赖 c_vp.y**：new 在 c_vp.y=1.0 与 0.94 下 sky 行差异 0 通道；old 差 1152 通道。
- 口径提醒：合成视口亮度偏低，旧 hi245=0%，**不能**与实机 54.9% 对比；此处只证明判据语义与 pass 行为（主路径可执行证据），**AC-2/3 的实机阈值仍待 §5 取证**。

## 3. 架构与接口一致性（轻量核查）

| 蓝图要求 | 实测 | 结论 |
|---|---|---|
| 不抽模块；只改 Fog.comp 的 ray.sky 判据，宿主/相机/帧/深度带 writer/cvar 全部不动 | diff 单 hunk 仅 `:72` 判据 + 2 行注释；WoW 代码只 Fog.comp、Spirv.inc 两文件；HdFog/HdCamera/WorldFrame/World/DayNight 无 diff | 符合 |
| 阈值 = World.cpp:520 `s_horizonMinZ`，覆盖 horizon+sky 带 | `0.998046875` 字面量相等（checker 解析 World.cpp 比对）；0.998046875..1.0 覆盖；注释引用 World.cpp:520 与 DayNight.cpp:199 | 符合（跨语言常量重复已按蓝图用注释引用） |
| r12 sky 归零保留；ray.sky 不再含 c_vp；:64 的 z 线性化不动 | 4 处归零在（:94–97），判据行不含 c_vp，z 线性化未改 | 符合 |
| 经 WoW HD `Compile.py` + glslang 16.6.0 重生 Spirv.inc；恰 4 个 kFog* 变，其余 26 同 | V1/V3 PASS；dev T2 幂等已验；`Spirv.inc` 仅被 HD 7 个 cpp include（HdFog.cpp:27） | 符合（TECH-CHANGE §3/§4.3 的「只 2 个变」是文档笔误，见 R14-QA-03） |
| exe 真正内嵌新 SPIR-V 并已部署 | V2 PASS；V4 用新旧 SPIR-V 真实 dispatch 有可测差异 | 符合 |
| 接口一致性：PixelRay 签名/struct Ray/bindings(set=0: DepthTex 0, Raw 1–3, Params 16, Frame 17, ScatterA 18, ScatterB 19)/Params 36×vec4 不变 | 本轮无新跨模块调用；GPU harness 按该布局建 descriptor 并成功 dispatch，输出与 CPU 参考一致 | 无接口失配 |
| 无重复实现/抽象缺失/结构破坏 | 未新增第二判据；ScreenRows(0.99999) 独立路径未动；只改原 PixelRay 一处 | 无 P1 架构缺陷 |

**架构结论：实现遵循蓝图，未发现 P1 架构或接口一致性问题。** 未实测风险：① `.998` 把 horizon 带（低模远景 RenderHorizon）也算 sky，可能偏暗（TECH §7 风险 A，回退 `.9990234375`）；② A1（c_vp.y=1.0）未经实机 `hdFogDebug 2` 读数证实，只由 16:41 旧图 top211 反推；③ `:64` 的 z 线性化仍用 c_vp.y（本轮范围外、未改）。

## 4. 验收项对照（本需求相关 AC）

| AC | 结果 | 证据 / 说明 |
|---|---|---|
| AC-1 修前基线 | 已有（沿用） | TECH §2：16:41 r13 图 top35 (210.9,156.3,211.9)、hi245 54.9%、bottom35 (44.5,36.8,40.1)；本轮未重测实机 |
| AC-2 修后同机位 AR 阈值 | **未验（阻断）** | 无修后实机截图；仅合成 GPU 证据（§2.1） |
| AC-3 不得整体压暗 | **未验（阻断）** | 同上；合成中 ground 4 带 old==new 逐位同仅作参考 |
| AC-4 根因 + 改前单变量 A/B 表 | 已交技术单（待验收裁量） | TECH-CHANGE §2/§3；QA 不重复裁定 |
| AC-5 不关效果/不降 strength/LUT | **PASS（静态）** | V1：hdFog=1、Density=3、Sun=1、Ambient=4.75、Shadow=1；仅 2 文件 diff，无 LUT/strength/cvar 改动 |
| AC-6 Lumenveil 逐像素一致 / 三模式 | **未验（阻断）** | 静态：HdFog.cpp:329 AR-only 守卫仍在；无实机对照 |
| AC-7 夜晚 / 沙漠 / 转身 | **未验（阻断）** | 无实机截图 |
| AC-8 帧率 p50 劣化 ≤5% | **未验（阻断）** | 无实机 FPS 采样；本次仅一行判据 +4 word，无新增 pass |
| AC-9 验收 exe SHA / 晚于最后改动 / 截图出自该 exe | **部分：SHA+新鲜度 PASS；截图出处 FAIL** | V2/V7：sha `b8e5…` == 部署；exe 晚于 Fog.comp/Spirv.inc；无 17:03:58 后日志或截图 |
| AC-10 用户配合 ≤6 步 | 待 lead | §5 M1–M7 每条一步命令 + 截图判读，结束恢复默认、不手改 Config.wtf |
| AC-11 最终回复口径 | 交 lead | QA 结论：不得写「已修复」，实机未验 |

## 5. 人工补测清单（环境限制，非交付缺陷）

| # | 目标 | 方法（聊天栏，一次一条） | 通过判据 |
|---|---|---|---|
| M1 | A1 诊断（可选，确认假设） | `/console hdFogDebug 2` → 天空截图；灰像素 raw=1−G/200；`/console hdFogDebug 0` 恢复 | 天空为蓝（raw≥.998046875）；若亮区仍灰且 raw<.998 → 修法不成立（风险 B），停并回炉 |
| M2 | AC-2 / AC-3 修后同机位 | 启动部署 exe → AR → 幽影谷(45,74) 14:56 同机位面向太阳、默认 cvar 截图；`python logs/teamflow/tf-mxu64un9-kj50ot/scripts/shot_metrics.py <shot.png>` | top35 三通道均值<200；亮度≥245≤2%（太阳盘/HUD 不计）；无成片 255；bottom35 ≥ 修前 90%≈(39,36,35)，暗部可辨 |
| M3 | 风险 A：horizon 远景 | 同机位看 RenderHorizon 低模远景是否偏暗 | 明显偏暗 → 按 TECH §7 回退 `.9990234375` 重测 |
| M4 | AC-6 三模式 | 同地点 Lumenveil / 原本[Vulkan] 修前后同机位逐像素对比；AR 查报错 | 逐像素一致；三模式不过曝不全黑；无新报错 |
| M5 | AC-7 | AR 夜晚、r6 沙漠、转身相邻场景各 1 张 | 不过曝、不全黑、不复发 |
| M6 | AC-8 | 同机位新旧 exe 各跑一段，比 FPS p50 | p50 劣化≤5%，无新卡顿/崩溃/启动错误 |
| M7 | AC-9 复验 | 关闭重开后确认 `Logs/gx.log`/`vulkan.log` mtime 晚于 17:03:58，截图由该 exe 产出；再跑 `node logs/teamflow/tf-mxu64un9-kj50ot/scripts/check-r14-acceptance-gate.mjs` | exit 0 且末行 `R14 ACCEPTANCE GATE PASS` |

## 6. 缺陷表

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
|---|---|---|---|---|---|---|---|---|
| R14-QA-01 | P0（证据缺失阻断，非代码缺陷） | 渲染 / 交付完整性（实机取证） | 1) `node logs/teamflow/tf-mxu64un9-kj50ot/scripts/check-r14-acceptance-gate.mjs`；2) 看游戏 `Logs` 与附件库最新时间戳 | 部署 exe SHA256==工作区 exe 且晚于最后改动；有该 exe 产出的同机位修后实机截图与新游戏日志 | exit 1，`R14 ACCEPTANCE GATE FAIL: 2 blocker(s)`：无晚于 exe(09:03:58Z) 的 gx.log/vulkan.log（最新 08:41:15Z）；无晚于 exe 的截图附件（最新 08:41:20Z）；deploy sha==workspace、exe 晚于 Fog.comp/Spirv.inc 已 PASS | AC-2、AC-3、AC-6、AC-7、AC-8、AC-9 | `node logs/teamflow/tf-mxu64un9-kj50ot/scripts/check-r14-acceptance-gate.mjs` | exit 0 且末行 `R14 ACCEPTANCE GATE PASS`（sha 相等、exe 晚于 Fog.comp/Spirv.inc、存在晚于 exe 的游戏日志与实机截图）；AC-2/3 数值另按 §5 M2 判 |
| R14-QA-02 | P3（观察，非阻塞） | 文档 / 交付契约（流程产物） | `node --test "Tools/__tests__/*.test.mjs"` → `Tools/__tests__/delivery_contract.test.mjs:47`（D4） | 每个任务夹含 PRD.md + ACCEPTANCE.md | 缺 r11 PRD+ACCEPTANCE、r12 PRD、r14 PRD+ACCEPTANCE、r6/r8 PRD；r14 走 tech 模式只落 TECH-CHANGE，ACCEPTANCE 属验收阶段；历史缺件非本轮改动引入 | — | `node --test "Tools/__tests__/*.test.mjs"` | exit 0、13/13 pass |
| R14-QA-03 | P3（观察，非阻塞，文档） | 文档 / TECH-CHANGE | 读 `docs/teamflow/20261219-r14-sky-overexposure/TECH-CHANGE.md:20,28` | 符号变更预期与蓝图/实测一致（PixelRay 被 4 个 Fog pass 共用 → 4 个 kFog* 变） | 写「只应 kFogSingle、kFogMarch 变（其余 28 符号同）」，实测/蓝图 = 4 个 kFog* 变、其余 26 同 | AC-4 文档准确性 | - | - |

未发现 P1/P2 功能代码缺陷；未发现架构/接口缺陷。**R14-QA-01 是实机取证缺口，勿派 dev 返工**：shader/SPIR-V/exe/部署与自检均已对齐，缺的是该 exe 产出的实机截图与新日志。请 lead/操作者按 §5 M1–M7 取证；数值不达 AC-2/3 或风险 A 出现时按 TECH §7 回退 `.9990234375` / 回炉。

## 7. 结论

**不可验收（R14-QA-01 P0 开放，证据缺失阻断；非代码缺陷）。** 可测部分全过：范围仅 `Fog.comp:72` + `Spirv.inc`；SPIR-V 30 符号 = 4 个 kFog* 变 / 26 同；Blur/Composite 只多 1 个 OpConstant 并把 OpFOrdGreaterThan 换成 OpFOrdGreaterThanEqual；exe 30 符号各 1 份、sha 与部署一致且晚于源码；真实 Vulkan compute 边界带（含恰等阈值与 nextafter 下）新判据把 4 个 sky 带 Single 均值从 197/187/156/139 降到 59/52/45/43，≈CPU no-sun；非 sky 带与旧版逐位同；新版对 c_vp.y（1.0 vs 0.94）零差异；架构遵循蓝图，无 P1。**未验：AC-2/3/6/7/8 需实机截图与日志，AC-9 截图出处缺失。** 补齐 §5 并达阈值后方可复验判过；此前不判过，也不以合成视口数字冒充实机结果。

## 8. 本轮新增/改写脚本（logs/teamflow/tf-mxu64un9-kj50ot/scripts/）

- `check-r14-fog-gpu.py` + `r14_gpu_params.cjs`：真实 Vulkan compute 边界带 harness（新旧 kFogSingle/kFogMarch，c_vp.y 不变性）。
- `check-r14-spirv-shape.mjs`：Blur/Composite 的 opcode/常量级静态 diff（8 断言）。
- `check-r14-acceptance-gate.mjs`：部署身份 + exe 新鲜度 + 实机证据门禁（当前 exit 1 = R14-QA-01）。
- check-r14-spirv.mjs / check-r14-exe.mjs：dev 既有 checker，QA 独立重跑（25/25、36/36）。
- `shot_metrics.py`：实机截图度量（§5 M2）。