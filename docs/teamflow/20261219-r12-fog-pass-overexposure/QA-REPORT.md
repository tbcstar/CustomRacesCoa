# QA-REPORT · 20261219-r12 · 「艾泽拉斯重置版」剩余过曝 → Fog pass F1

- runId `tf-mxu48mrq-yjusqs` ・ QA agent-82 ・ 2026-12-19 16:12 +08 ・ 分支 CoA64 @ HEAD `98e20f0b`
- 交付：`WoW/Source/WorldClient/HD/Shaders/Fog.comp`（+5/−4，1 行注释 + Scatter 内 ray.sky 四条守卫）、`WoW/Source/WorldClient/HD/Shaders/Spirv.inc`（802475→804875 B，sha256 `6ce0cfe0…a7e3f6ec`）、`bin/Win/CoA64.exe`（20419584 B，sha256 `018b48611db3b5d3ebf372bea9a2929997cbda8eee12b90fb3bcbf42d0b8d6e1`，16:00:43）。未 commit。
- **结论：不可验收。** 代码、构建、SPIR-V 一致性、真实 Vulkan compute 实跑全部通过；但**新 exe 未部署**（`D:\Game\ascension-live - 副本\CoA64.exe` 仍是 14:46 的修前 exe），无修后实机截图、无新 exe 游戏日志 → **R12-QA-01（P0，证据缺失阻断，非代码缺陷）开放**，AC-2/3/6/7/8/9 未验。非代码缺陷，不建议再派 dev 返工。

## 1 范围与环境

- 改动范围（`git diff HEAD -- WoW`）：仅 `Fog.comp` + `Spirv.inc`。`HdFog.cpp/h`、`HdFrame.h`、`WorldFrame.cpp`、`Compile.py`、Engine/Tools 均未动。`docs/teamflow/memory.md` 的 M 状态在 QA 开工前已存在（非本轮 QA 所写）；r11/r12 任务夹未跟踪。
- 环境：Windows；AMD Radeon RX 9070 XT（Vulkan api 1.4.367）；Node + Python（numpy/PIL）；glslang 16.6.0（`C:/Users/yuan/AppData/Local/Temp/glslang-16.6.0/bin/glslang.exe`）；VS18 14.52.37025（`build-wow.bat` 负责 vcvars64 环境）。
- 部署现状（16:11 复核）：部署 exe = `5a43281987321b901f84a081d251d41d668fd6afb0d1da3bfcbce465b3c967a8`（20224512 B，14:46:53，= 修前基线）≠ 工作区 exe；无 CoA64 进程；游戏 Logs 最新 15:46:43（早于构建 16:00:43）；附件最新 15:50:20（早于构建）；r12 夹无截图（仅 meta.json、TECH-CHANGE.md）。
- 环境限制（非交付缺陷）：未在实机运行游戏客户端、未替换用户游戏目录中的 exe 做取证。实机启动/截图属 §5 人工补测。

## 2 已执行验证（本轮实跑）

| # | 检查类 | 命令 | exit | 结果 / 断言 |
|---|---|---|---|---|
| 1 | 范围与 F1 契约 | `node logs/teamflow/tf-mxu48mrq-yjusqs/scripts/check-r12-f1-scope.mjs` | 0 | 24/24 PASS：WoW 只 Fog.comp+Spirv.inc；diff 恰 +5/−4；F1 语义（sun0..2、useShadow、S、shadow 读、d、col）；hdFog=1/hdFogDensity=3/hdFogSun=1/hdFogAmbient=4.75/hdFogShadow=1；HdFog.cpp 同 HEAD；r[8]={5000,1/5000}；Compile.py 含 4 个 Fog 输出 |
| 2 | SPIR-V 逐符号 | `python logs/teamflow/tf-mxu48mrq-yjusqs/scripts/check-r12-f1-spirv.py` | 0 | HEAD 802475 B → WORK 804875 B，30 符号全部 MAGIC 有效；changed 2 = `kFogSingle` 4255→4351 words（symhash c54737c0…→93283211…）、`kFogMarch` 3287→3383（f93854ed…→9efc4242…）；其余 28 个逐字节同（含 kFogBlur、kFogComposite、kGradeComp） |
| 3 | 生成器幂等 | `python WoW/Source/WorldClient/HD/Shaders/Compile.py C:/Users/yuan/AppData/Local/Temp/glslang-16.6.0/bin/glslang.exe` | 0 | 重跑前后 SHA256 同为 `6CE0CFE0BAD8D36BDCF3E7E00DDB1683FCDE38224C1D78A50CE7B742A7E3F6EC`（804875 B）；⚠ 重跑仅刷新了 Spirv.inc 的 mtime（16:04:27），内容未变；exe 内嵌一致性由 #4 证明 |
| 4 | exe 内嵌数组 | `node logs/teamflow/tf-mxu48mrq-yjusqs/scripts/check-r12-f1-binary.mjs` | 0 | exe 含新 kFogSingle/kFogMarch 且不含 HEAD 版；kFogBlur/kFogComposite/kGradeComp 同 HEAD；exe mtime 16:00:43 ≥ Fog.comp 15:58:03；输出 DEPLOYED match false |
| 5 | 构建 | `cmd /c logs\teamflow\tf-mxu48mrq-yjusqs\scripts\build-wow.bat` | 0 | up-to-date（[0/2][1/2] 仅 GenerateWaystoneVersion，无重编译）；dev 构建产物 exe mtime 16:00:43 |
| 6 | 真实 Vulkan GPU 实跑 | `$env:PYTHONIOENCODING='utf-8'; python logs\teamflow\tf-mxu48mrq-yjusqs\scripts\check-r12-f1-gpu.py` | 0 | `R12 FOG GPU CHECK PASS`（AMD Radeon RX 9070 XT，compute）：kFogSingle 与 kFogMarch 的 old=HEAD / new=worktree SPIR-V 均实际 dispatch 并回读；见 §2.1 |
| 7 | 全量 node 测试 | `node --test "Tools/__tests__/*.test.mjs"` | 1 | 13 tests: 12 pass / 1 fail —— `Tools/__tests__/delivery_contract.test.mjs:47` D4 断言：缺 20261219-r11 PRD.md+ACCEPTANCE.md、20261219-r12 PRD.md+ACCEPTANCE.md、r6/r8 PRD.md（文档阶段产物缺口，非 shader 引入；见 R12-QA-02） |
| 8 | 空白/冲突标记 | `git diff --check` | 0 | clean（仅 git 提示 Spirv.inc LF→CRLF 的未来转换 warning，不失败） |
| 9 | 验收门禁 | `node logs/teamflow/tf-mxu48mrq-yjusqs/scripts/check-r12-acceptance-gate.mjs` | 1 | `R12 ACCEPTANCE GATE FAIL: 3 blocker(s)`：部署 exe sha ≠ 工作区 exe；附件/ r12 夹无晚于 exe 的实机截图；最新游戏日志 15:46:43 早于构建。**R12-QA-01 检测命令** |
| 10 | 仓库卫生 | `git status --porcelain` | 0 | 仅 `M Fog.comp`、`M Spirv.inc`、`M docs/teamflow/memory.md`（先于 QA）、`?? r11/`、`?? r12/`；无 bin/out/node_modules/缓存/密钥（`bin/` 由 `.gitignore:31 [Bb]in/` 忽略；bin/Win/CoA64.exe 未被跟踪） |

### 2.1 GPU 实跑细节（kFogSingle = FOG_PASS 0，kFogMarch = FOG_PASS 1）

合成视口 W=32×H=24，上半 y<12 raw depth 1.0（天空）下半 0.5（地面）；uniform r[36][4] 按真实 `hd_forever_fog.txt` setting 7516 t=1792（14:56）三层 + 默认 cvar 装配，太阳仰角 35°，r33.z=1（无阴影贴图 → SunVisible 直接 1），场景底色常量 [76.3,46.5,73.6]。CPU 参考来自既有 `r12_fog_sim2.cjs`（default / no-sun）。

| 断言 | old = HEAD | new = worktree | 结果 |
|---|---|---|---|
| kFogSingle 天空 0..255 均值 RGB | [211.6,162.7,228.1] | [49.6,28.4,63.2] | 三通道均 <200 → PASS |
| kFogSingle 天空亮度 ≥245 占比 / 最大 | 23.4% / 250.5 | 0.0% / 73.3 | ≤2% → PASS |
| kFogSingle 天空 ≈ CPU default / CPU no-sun | maxErr 0.00049 | maxErr 0.00025 | PASS（证明 F1 = 去太阳、留 emissive） |
| kFogSingle 地面 old vs new、new vs CPU default | 384 像素 0 差异（逐位同）；maxErr 0.00049 | — | PASS（非天空不动） |
| kFogSingle alpha | 全 1.0 | 全 1.0 | PASS |
| kFogMarch 天空 {L,T} ≈ CPU default / CPU no-sun | maxErr 0.00097 | maxErr 0.00012 | PASS |
| kFogMarch 天空 T、地面 old vs new | 逐位 0 差异 | — | PASS（透射率、地面不动） |

**边界**：这是 32×24 合成视口的 shader 级 GPU 证据，不是游戏内截图；旧值均值与实机 14:56 基线 top35 `[210.13,174.98,208.52]`、hi245 `26.465%` 同量级，但**不得替代 AC-2/AC-3 的实机判定**（AC-2/3 仍未验）。

## 3 架构与接口一致性核查（轻量）

| 蓝图要求 | 核对结果 | 判定 |
|---|---|---|
| 只在共享 `Scatter()` 内对 `ray.sky` 归零 sun0..2 与 useShadow | `Fog.comp` diff 仅 4 条守卫 + 1 行注释；scope 24/24 | PASS |
| FOG_PASS 0/1 共用 Scatter → 两条路径都覆盖 | kFogSingle 与 kFogMarch 均在真实 GPU 上执行并观测到天空变暗、T 不变 | PASS |
| 不抽新模块、不新建重复实现 | 无新增/删除文件；未碰其它同名 Compile.py 副本；无接口/数据/默认值改动 | PASS |
| Spirv.inc 仅由 WoW HD 的 `Compile.py` + glslang 16.6.0 重生，只有 kFogSingle/kFogMarch 变 | 生成器幂等（#3）；逐符号 2 changed / 28 same（#2） | PASS |
| 宿主侧不动：HdFog.cpp/h、HdFrame.h、WorldFrame.cpp、Compile.py | `git diff HEAD` 为空；hd* 默认值未变；AR-only 守卫仍在 HdFog.cpp | PASS |
| 接口一致：uniform `Params` r[34]+viewport+extra=36 行 std140；fog set0 binding16；Frame=17、ScatterA=18、ScatterB=19；DepthTex=0、Raw0..2=1..3；`vec4 Scatter(vec2 vpos, Ray ray)` 签名与调用点不変 | HdFog `static_assert(sizeof(Parameters)==36*16)` 未动；shader 源码仅 Scatter 内表达式变；SPIR-V 在真实 Vulkan compute 上取到正确 uniform 与图像绑定（#6） | PASS（静态 + GPU 执行）；宿主整链 `WorldFrame.cpp:1879 → HD::Fog::World()` 未实机跑，列 §5 |
| 重复实现 / 结构破坏 | 未发现 | PASS |

**架构结论**：实现遵循蓝图，无 P1 架构/接口缺陷。`Spirv.inc` 的 889/865 行 diff 来自 SPIR-V id 重编号（逐符号比对确认 28 个数组不变），属预期现象。

## 4 验收项对照（本需求 AC-1..AC-11；AC-12..30 属其它需求，不适用）

| AC | 状态 | 依据 |
|---|---|---|
| AC-1 修前基线 | 已有（上轮实机，沿用未重拍） | 14:56 AR 基线 top35 `[210.13,174.98,208.52]`、hi245 `26.465%`、bottom35 约 `(43.55,39.85,38.82)`；TECH §2 复核 step7 `214.6,170.8,213.6` / 56.1% |
| AC-2 修后同机位 AR 数值 | **未验** | 无修后实机图；合成 GPU harness 达阈（三者 <200、hi245 0.0%），仅辅证 |
| AC-3 底部不压暗 | **未验** | 无修后实机图；合成 GPU harness：地面 old vs new 逐位相同（辅证） |
| AC-4 根因 + 改前 A/B | 部分 / 待验收裁量 | TECH-CHANGE §3 有 文件:行+机制；§2 有 r10 七图改前 A/B 表，但技术单自述七图非严格同机位单变量（2–6 叠在 hdFog 0、1–6 背阳 vs 7 面向太阳），靠用户现场观察+step7+离线复算三证合一；是否满足 AC-4 的『改前单变量 A/B 表』由验收阶段裁定 |
| AC-5 不关效果/不降参/LUT 不动 | 静态 PASS | scope 24/24：hdFog=1、hdFogDensity=3、hdFogSun=1、hdFogAmbient=4.75、hdFogShadow=1 与 HEAD 同；未改 Grade/LUT/strength；FOG_PASS/Composite 未动 |
| AC-6 Lumenveil/原本 逐像素一致 + 三模式 | **未验** | 需实机；静态 AR-only 守卫仍在，本改动只在 AR 分支使用的 Fog.comp |
| AC-7 夜/沙漠/转身 | **未验** | 需实机截图 |
| AC-8 帧率 p50 ≤5% 无新崩溃 | **未验** | 需实机用新 exe 跑并比 WorldPerf.log；GPU harness 不计 FPS |
| AC-9 部署 exe 指纹/晚于改动/截图出处 | **FAIL** | 部署 5a432819…（14:46:53 修前）≠ 工作区 018b4861…（16:00:43）；gate blocker |
| AC-10 用户配合 ≤6 步 | 待 lead 发出 | 取证步骤见 §5；未手改 Config.wtf |
| AC-11 最终回复口径 | 待验收/lead 阶段 | 本 QA 报告给出可验/未验边界；最终回复不得以已修复掩盖未实机验证 |

## 5 人工补测清单（环境限制，非交付缺陷）

| 编号 | 项目 | 方法 / 工具 | 通过判据 |
|---|---|---|---|
| M1 | 部署新 exe（AC-9） | 将 `bin/Win/CoA64.exe` 复制到 `D:\Game\ascension-live - 副本\CoA64.exe`；`Get-FileHash -Algorithm SHA256` 比对两文件 | 两者 = `018B4861…D0B8D6E1`，部署 exe mtime > Fog.comp 15:58:03，`check-r12-acceptance-gate.mjs` exit 0 |
| M2 | AC-2 / AC-3 同机位修后 | 启动该 exe → AR → 幽影谷 (45,74) 14:56 面对太阳、默认 cvar，同机位修前（上轮 14:56 基线）与修后各 1 张；`python logs/teamflow/tf-mxu48mrq-yjusqs/scripts/r12_shot_metrics.py <shot.png>` 度量 | top35 三通道均值 <200；亮度 ≥245 占比 ≤2%；无成片 255 白块；bottom35 ≥ 修前同机位 90%（≈(39,36,35)）；不得拿 hdFog 0 的 bottom35 当参照 |
| M3 | hdFog 0 同机位对照 | 同一机位面向太阳 hdFog 0 拍 1 张 | 只作对照收口 r10 七图朝向混杂，不设为交付标准；判读后恢复默认 |
| M4 | AC-6 两模式逐像素 | 同地点分别用 Lumenveil、原本[Vulkan] 在修前/修后 exe 同机位截图，逐像素比较；AR 三模式查新报错 | 两模式逐像素一致；画面不过曝不全黑；无新报错 |
| M5 | AC-7 | AR 夜晚、沙漠、转身各 1 张 | 不过曝、不全黑 |
| M6 | AC-8 | 同机位新旧 exe 各跑一段，比较 FPS p50（WorldPerf.log / 性能工具）；查崩溃/启动错误 | p50 劣化 ≤5%；无新卡顿、崩溃或启动错误 |

取证后重跑 `check-r12-acceptance-gate.mjs` 与 `r12_shot_metrics.py` 即可复验。

## 6 缺陷表

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
|---|---|---|---|---|---|---|---|---|
| R12-QA-01 | P0（证据缺失阻断，非代码缺陷） | 渲染 / 交付完整性（实机取证） | 1. 运行 `node logs/teamflow/tf-mxu48mrq-yjusqs/scripts/check-r12-acceptance-gate.mjs`；2. `Get-FileHash` 对比部署 exe 与 `bin/Win/CoA64.exe`；3. 看 r12 夹/附件/游戏 Logs 时间戳 | 部署 exe SHA256 == 工作区 exe 且晚于最后源码改动；有该 exe 产出的同机位修后实机截图（达 AC-2/3）与新游戏日志 | exit 1，3 blockers：deploy `5a432819…` ≠ work `018b4861…`；`attachmentsNewerThanExe=0`、`r12ScreenshotsNewerThanExe=0`；最新游戏日志 `gx.log` 15:46:43 早于构建 16:00:43；无 CoA64 进程 | AC-2、AC-3、AC-6、AC-7、AC-8、AC-9 | `node logs/teamflow/tf-mxu48mrq-yjusqs/scripts/check-r12-acceptance-gate.mjs` | exit 0 且末行 `R12 ACCEPTANCE GATE PASS`（shaMatch=true、exeNewerThanFog.comp=true、有晚于 exe 的实机截图与游戏日志）；AC-2/3 数值另按 §5 M2 判 |
| R12-QA-02 | P3（观察，非阻塞） | 文档 / 交付契约（流程产物） | `node --test "Tools/__tests__/*.test.mjs"` → `Tools/__tests__/delivery_contract.test.mjs:47`（D4） | 每个非 patch 任务夹含 PRD.md + ACCEPTANCE.md | 缺 r11 与 r12 的 PRD.md+ACCEPTANCE.md、r6/r8 的 PRD.md：r12 走 tech 模式无 PRD、ACCEPTANCE 属后续验收阶段；r6/r8 为历史缺件；非本轮 shader 改动引入 | — | `node --test "Tools/__tests__/*.test.mjs"` | exit 0、13/13 pass（含该断言） |

> R12-QA-01 的成因是**实机取证未进行**：dev 已把 shader、SPIR-V、exe 全部做完并自检通过；缺的是部署 + 由该 exe 产出的同机位修后截图。**不要派 dev 返工**。请 lead/操作者按 §5 M1–M6 取证；若同机位修后数值不达 AC-2/3，才按 TECH §4/§6 判 F1 不成立转 F2。

## 7 结论

**不可验收（R12-QA-01 P0 开放，证据缺失阻断）。** 可测部分全部通过：范围 24/24、SPIR-V 2 changed/28 same、生成器幂等、exe 内嵌新数组、build exit 0、真实 Vulkan compute 中 kFogSingle/kFogMarch 天空变暗（均值 211.6/162.7/228.1 → 49.6/28.4/63.2，hi245 23.4% → 0.0%）、地面与透射率逐位不变；架构遵循蓝图，无 P1 接口缺陷。但 AC-2/3/6/7/8 需实机截图/日志而当前没有；AC-9 的部署 exe 仍是修前版本。补齐 §5 M1–M6 并达阈后可复验判过；在此之前不判过、也不以合成视口数字冒充实机。

## 8 本轮新增/使用脚本（logs/teamflow/tf-mxu48mrq-yjusqs/scripts/）

- `check-r12-f1-scope.mjs`、`check-r12-f1-spirv.py`、`check-r12-f1-binary.mjs`：范围/契约、SPIR-V 逐符号、exe 内嵌（本轮复用，均 exit 0）。
- `check-r12-f1-gpu.py`、`r12_gpu_params.cjs`：真实 Vulkan compute harness（old=HEAD / new=worktree），生成参数来自真实 fog 文件；本轮新建，exit 0。
- `check-r12-acceptance-gate.mjs`：本轮新建的验收门禁（部署指纹 / 新 exe 后是否有实机截图与日志），当前 exit 1 = R12-QA-01。
- `build-wow.bat`、`r12_shot_metrics.py`、`r12_fog_sim2.cjs` 等沿用既有。
