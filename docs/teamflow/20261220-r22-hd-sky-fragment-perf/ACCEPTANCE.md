# r22 验收报告 · HD 天空碎块 P0（天空路径）+ 帧数优化

- 需求夹：`docs/teamflow/20261220-r22-hd-sky-fragment-perf/`（meta：req-22 / runId `tf-mxv6b3mf-h2bhyc` / mode=tech）
- 验收依据：本需求无 PRD.md（技术驱动）⇒ 契约 = 同夹 `TECH-CHANGE.md`（§4/§5/§6），基线 `e2572e40`，分支 CoA64
- 验收时间：2026-12-20 10:03–10:07（+08:00）。下表 PASS 均为验收环节独立复跑所得，不以 QA / DEV 自述代替证据。

## 0. 结论摘要

离线可验面全部通过：构建产物、契约闸、单测、白名单、不变量、Spirv 重编与架构蓝图一致；无 P0–P2 代码缺陷，仅 P3 观察。但**核心目的尚未实机取证**：T1 定因门未执行（默认 `hdSkyFix=1` / `hdFogFast=1` 已先改，与 §4.1「未定位不先改默认行为」顺序约束相悖）、V1–V5 画质、§6.3 性能 CSV、HdSky-* 模块重译均待人工实机验证，任务夹内无任何截图/CSV。判**有条件通过**；回填前不得称「已修复」。

## 1. 验收独立复跑证据

| # | 命令 / 检查 | exit | 结果 |
|---|---|---|---|
| 1 | `node --test Tools/__tests__/r22_sky_contract.test.mjs` | 0 | 7 tests / 7 pass / 0 fail |
| 2 | `node docs/.../r22-hd-sky-fragment-perf/scripts/check-r22-contract.mjs` | 0 | 29 passed / 0 failed（含 Compile.py 重跑对比 Spirv.inc） |
| 3 | `node --test "Tools/__tests__/*.test.mjs"` | 0 | 47 tests / 47 pass / 0 fail |
| 4 | `node Tools/comment_budget.mjs` | 0 | OK, 350 grandfathered files |
| 5 | `git diff --check` | 0 | 干净（仅 LF→CRLF 提示 warning） |
| 6 | `node logs/.../qa-r22-t1-gate.mjs` | 1 | T1 rows 6/6，pending 7（预期红：整表与根因待人工） |
| 7 | `node logs/.../qa-r22-exe-embed.mjs` | 0 | 31 数组 28 同 BASE；仅 kFogSingle/kFogMarch/kFogComposite 变；5 个雾数组整段在 exe；含 hdSkyFix/hdFogFast |
| 8 | `node logs/.../qa-r22-fog-math.mjs` | 0 | 覆盖到 D、步数≤32（D=20/range=200 32→11 步）；fast=0 原式 |
| 9 | `python logs/.../qa-r22-hlsl-compile.py` | 0 | d3dcompiler_47 4/4 hr=0：SkyVS 328B、SkyPS 1484B、CloudVS 396B、CloudPS 1248B |
| 10 | `python logs/.../qa-r22-hlsl-translate.py` | 0 | 4/4 glslang_ok；SkyPS cmax 28 / pext=96、CloudPS cmax 25 / pext=96、VS cmax 243 |
| 11 | `node logs/.../qa-r22-whitelist-negative.mjs` | 0 | 22/22 ok（pin 逐字节生效、越界路径两闸转红、临时文件已删） |
| 12 | `Get-FileHash` / `Get-Item` | — | exe `B95EA8C2E317DDE75C6F4C16D4FD6992BFFF32C89DBCF423284AF04A3E3D096F` / 20,494,848 B / 09:44:35；部署件 `9A5573FDB939AC8974A74FD8FA81B164B9262C9DB436C616A42CFB67BD48954E` / 09:17:03 未动 |
| 13 | `git diff --stat` + 契约闸 | 0 | 仅白名单内源码 4 个 + 新测试 + 任务夹 + 2 条 r21 pinned；HdStages.*、WorldFrame、DayNightRender、Client_CVar 零 diff |

验收未重跑：`cmake --build`（产物 hash/size/mtime 与 QA/DEV 记录一致，且 exe 内嵌数组已独立校验）；`Tools\coa\check.bat` 采信 QA 复跑（1125 tests / 2 既有环境红 `DxvkTest.cpp:92`、`StreamlineTest.cpp:111`，无新增）。

## 2. 契约逐条验收（依据 `TECH-CHANGE.md`）

| 契约项 | 判据 | 结果 |
|---|---|---|
| §0 基线与不取代 | r18 BoundSun kSun .85 / C1 肩部 kKnee .40 kCap .50 在；r19 阶段顺序 0,4,3,2,5,7,6 与雾 AfterLiquids/100；r20 hdPostfxFogRef 默认 "0" 与位语义不变 | ✅ 通过（契约闸 29/29、单测 7/7；相关文件零 diff） |
| §3 白名单 | 仅 HdSky.cpp / HdFog.cpp / Fog.comp / Spirv.inc + r22 测试 + 任务夹；r21 两条 pinned 原字节；禁区零 diff | ✅ 通过（git status + 反证探针 22/22） |
| §4.1 T1 定因门 | 先填 A0–A5 + hdFogDebug 2/5 表与根因一行，再写 T2 | ❌ 未完成（表 6/6 行与根因均「待人工实机验证」，门 exit 1；默认已先置 1，顺序违约） |
| §4.2 天空主修 | hdSkyFix 默认 "1"、仅 forever 分支、逐像素重建（c26–c28，kPsCount 6→9）、hdSkyFix 0 回 r21、hdSky 2 归零 look 不变 | ⚠️ 离线通过（静态/HLSL 翻译）；V1/V2/V3/V5 待人工实机 |
| §4.3 F1 天空停步进 | Scatter 返 vec4(0,0,0,1) + Composite 直通 sceneRGB，两处成对早退且保 c_vp.z<=2.5 守卫 | ⚠️ 离线通过（源码+单测）；观感/收益待 V1/§6.3 |
| §4.3 F2 步数自适应 | t1=(FastBit?c_range.x:D)*u²、t1>D 钳 D、t1>=D break、原 jitter/相位保留、hdFogFast 0 回原 32 步 | ⚠️ 离线通过（fog-math 覆盖到 D、步数≤32）；条带/V4/性能待人工 |
| §4.3 F3 不新增资源 | 不新增 RT/binding/全屏 pass/DLL；Parameters 仍 37×16，只用 flags.y；flags.x 不动 | ✅ 通过（static_assert/契约闸；无新 row/binding） |
| §5 行为兼容 | hdPostfxFogRef "0"、hdSky "1"、hdFog "1" 未动；非 HD / hdSky 0 / hdFog 0 不改；新 cvar 默认 1 | ✅ 静态通过；默认视图 V2/V4 待人工 |
| §6.1 机器门 | build exit0、node 无新增失败、comment_budget OK、契约闸 exit0、Spirv.inc 与 Compile.py 一致、git diff --check 干净、check.bat 既有红不新增 | ✅ 通过（离线；2 条既有环境红见 §1） |
| §6.1 改 HLSL 重译 | install_hd_shaders.py --client 写 manifest，记 4 模块 SHA256 | ⚠️ 未执行（无 hd-pending，未运行客户端）→ 待人工实机 |
| §6.2 V1–V5 画质门 | 碎块/斜带消失、r18 曝光阈值、去雾、hdSky 0/2/非 HD 无回归、hdSkyFix 0 复现 | ⚠️ 待人工实机（任务夹无截图） |
| §6.3 性能门 | p50 ≤A×1.01（目标 ≤0.95）、p99 ≤A×1.05、GPU 中位 ≤A×1.01；A/B 交替 3×60s CSV | ⚠️ 待人工实机（无 CSV） |
| §6.4 / §4 产物与指引 | exe 路径/mtime/SHA256；≤6 步取证指引可执行；验收副本另记；部署件不覆盖 | ✅ 记录吻合（hash 见 §1）；验收副本待人工；部署件未覆盖 |
| §7 回滚 | `/console hdSkyFix 0` + `/console hdFogFast 0` 运行期回 r21 | ✅ 静态（cvar 门存在）；实机复验待人工 |

## 3. 架构一致性（强制检查）

- **符合蓝图**：只落两个既有 owner —— HdSky 内联 HLSL（c_fix c26 / c_zenith c27 / c_horizon c28，kPsCount 6→9、s_savedPs 自动覆盖 9 行）；Fog.comp `FastBit()` 读 `flags.y`，F1 成对早退 + debug3 守卫，F2 绝对二次分层；HdFog.cpp 仅 `BuildLayers:285` 写 `p.flags.y`，Parameters 仍 37×16。无新模块，编排未动（HdStages、WorldFrame、DayNightRender、Client_CVar 零 diff），HdSky.h / HdFog.h 公共接口零 diff。
- **无重复实现 / 适配漂移 / 结构破坏**：F1/F2 判据只在 Fog.comp 单一源点；Spirv.inc 为 Compile.py 重生且 exe 内嵌 5 个雾数组、3 个旧数组已不在 exe；c_fix 仅作用于 forever 分支。
- **偏差**：无架构偏差；存在流程偏差（§4.1 T1 未先做即改默认 1）→ 列条件 1。QA-R22-03（重建式丢 4 条中间带 + face highlight）与 QA-R22-04（F2 默认改所有非天空步进分层）为已知观感风险，待 V1/V2/V4。
- **判定：符合蓝图，无架构级返工项。**

## 4. 缺陷与开放观察（仅 OPEN）

| 编号 | 级 | 内容 | 处置 |
|---|---|---|---|
| QA-R22-02 | P2（流程门/人工前置） | T1 定因门未执行（rows 6/6、pending 7，qa-r22-t1-gate exit 1）而默认已改 1 | 非可离线修复的代码缺陷 → 条件 1；回填前不判通过、不记已修复 |
| QA-R22-03 | P3 | 重建式只用 band0/band5 + sqrt(d.z)，未含 4 条中间带与 face highlight | 待 V1/V2 观感 |
| QA-R22-04 | P3 | F2 对所有非天空像元改绝对二次分层（D=20/range=200：32→11 步） | 待 V1/V4 与 hdFogFast 0 对照 |
| QA-R22-05 | P3 | CoATests 非幂等（既有 R19-QA-05） | 既有，不阻断 |
| QA-R22-06 | P3 | 两闸 pin 为 LF 工作树字节，core.autocrlf=true | 当前吻合；换行符被改写会转红 |
| ACC-01 | P3 | TECH-CHANGE §3 禁区引用的部署件 hash 写 `A69803D2…51C`，实际现部署件是 r21 构建 `9A5573FD…8954E`（A69803D2 已备份为 .r20*.bak） | 文档口径，不影响「部署件未覆盖」事实 |
| ACC-02 | P3 | 任务夹无任何实机截图/CSV，visual re-check 无法执行 | 由条件 1–3 实机回填补齐 |

**开放 P0–P2 代码缺陷：未发现。** QA-R22-02 属流程门/环境限制，未计为已关闭。

## 5. 验收条件（满足前不判无条件通过、不得称已修复）

1. **人工实机完成 T1**：同机位 08:40 / 2402×1382 / hdPostfxFogRef 2 的 A0–A5 + hdFogDebug 2/5；填 TECHNICAL §2 六行与根因一行，`qa-r22-t1-gate.mjs` exit 0；若命中光晕/云层/ray 分类而非顶点色插值 → 按 §4.2 换主修并重做；用 `hdSkyFix 0` 证复现。
2. **重译 HdSky-* 4 模块**：新 exe 启动一次 → `python Tools/HdMaterials/install_hd_shaders.py --client "<验收客户端>"` → 记 4 模块与 manifest SHA256（未重译则 ShaderUsable 失败回退 Blizzard 天空，V5 不生效）。
3. **实机画质 + 性能 + 稳定性回填**：V1–V5 截图与度量（暗块 ≤1120、newDarkBlocks=0、r18 曝光阈值等）；§6.3 A/B 交替 CSV（p50/p99/GPU 中位、HUD FPS 截图）；Error.txt / gx.log / vulkan.log 无新错；记验收副本路径/mtime/SHA256，部署件保持未覆盖。
4. 若 V1/V2/V4 或性能不达标：按 §7 回滚 `hdSkyFix 0` / `hdFogFast 0` 或改主修后重验。

## 6. 意见与遗留

- 离线交付完整可复验，实现面在既有 owner 内；无新增 binding/RT/pass 的持久风险。
- 当前仅为「离线静态通过 + 有条件通过」；默认 `hdSkyFix=1` 的真实观感与帧率收益无实机证据，用户可见变化（天空亮度/色相相对 r21 变）须 V2 阈值兜底。
- 回滚成本低：`/console hdSkyFix 0` + `/console hdFogFast 0`；部署件未被覆盖（实际现值 `9A5573FD…8954E`，验收副本另建）。
- `docs/teamflow/memory.md` 已由 tech 记录本单约定与待办，本次验收无新约定 → 不改。

验收结论：⚠️ 有条件通过

## 7. 实机回填（2026-12-20 17:07–17:08，用户 m02682–m02690、m02807）

8 张截图（2402×1375，AR 幽影谷，HUD 170 fps）按用户确认的命令顺序：

| 图 | 命令 | 天空 top35 | ≥245 | 碎块 |
|---|---|---|---|---|
| 1 | 默认（hdSkyFix 1、hdFogFast 1、hdPostfxFogRef 0） | 162.8 | 0.57% | 无 |
| 2 | `/console hdPostfxFogRef 2` | 162.1 | 0.56% | **有**（碎块框差 6.73） |
| 3 | `/console hdSkyFix 0` | 160.6 | 0.41% | **有**（7.20） |
| 4 | `/console hdSkyFix 1`（ref 仍 2） | 162.1 | 0.54% | **有**（6.85） |
| 5 | `/console hdPostfxFogRef 0` | 162.2 | 0.53% | **有**（6.90） |
| 6 | `/console hdFog 0` | — | 0.34% | 整帧暗（mean 47.5），去雾视图 |
| 7 | `/console hdFog 1` | 162.1 | 0.51% | **有**（7.07） |
| 8 | `/console hdFogFast 0` | 141.4 | 0.01% | 无（被雾盖住），天空暗一档 |

（碎块框 x1400..1620, y230..420 对图1 的平均绝对差；图2/3/4/5/7 彼此在该框内互差 0.06–0.55，即同一状态。）

- **默认（图1）干净**：不过曝、无碎块。`hdSkyFix 0`（图3）复现碎块 → 顶点色插值这条路径成立。
- **但切回默认没有回到图1**：图4（hdSkyFix 1）→ 图5（ref 0）→ 图7（hdFog 1）仍带同一碎块；图2（ref 2）也照旧暴露碎块。图5 之后三者与 图2/3 同状态。**待定因：是 cvar 切回不生效/状态残留，还是碎块随时间出现（图1 只是尚未出现）。**
- **帧数未见收益**：默认 HUD 170 vs hdFogFast 0 HUD 170；FrameBudget.log 17:05–17:09 每 10 s total 恒 5.9–7.1 ms，无台阶（fog 字段 0.000，不含 GPU 雾耗时）。图8 显示 hdFogFast 1 让天空跳过雾（视觉变化明显）但没换回帧数。
- 日志：Error.txt 0 B；gx.log 无 error/warn；vulkan.log 无新错（skipped/refused=0）；Fatal.txt 两行 `Unhandled packet: unknown (2292)/(2293)`（17:05:44 登录时，与渲染无关）。

**结论：不通过。** 默认视图干净与 `hdSkyFix 0` 复现只能证因果前半段；恢复默认后仍碎块、ref 2 仍暴露碎块、性能无收益 → 本单未达 §5 条件，已开返工单定位。