# QA 报告 · 20261219-r10 · 艾泽拉斯重置版剩余过曝根因修复（QA 复验第 3 轮）

- 日期：2026-12-19（QA 复验轮 15:26–15:30）
- 工作区：`D:\DSH-source\CustomRacesCoa`；分支 `CoA64`；HEAD `38534ab1`（未变）
- 被测交付：`docs/teamflow/20261219-r10/`（PRD.md、TECHNICAL.md、TECH-CHANGE.md、QA-REPORT.md、meta.json）+ `logs/teamflow/tf-mxu2gcnb-hv2jjz/scripts/` 下检查脚本
- **结论：仍不可验收（阻断未解）。** 本轮为第 2 轮返工后复验：dev 仅追加 TECH-CHANGE §10 文档（15:25:59），0 源码改动、无新 commit、无新用户证据（run 镜像 `qaReworkRound=3`、`requirementSupplement=null`；最新附件仍为 15:11:15 的 7 张基线裁图；`r10-step*` 0 命中；无 CoA64 进程；游戏 Logs 止 15:00:48）。**R10-QA-01（P0 证据缺失阻断，非代码缺陷）仍开放**；R10-QA-02（P3）第 2 轮已关闭，本轮回归仍通过。

## 1. 范围与环境

- 判定依据：PRD.md 11 条 AC；TECHNICAL.md §2 判定门；TECH-CHANGE.md §2/§3/§6/§9/§10。
- 本轮为**返工后复验**：先重跑上一轮全部检查脚本作为回归契约，再核对 dev 的文档改动与是否到达新用户取证。
- 环境：Windows；`$PY`＝`C:\Users\yuan\.dsh\dsh-runtimes\dsh-primary-runtime\dependencies\python\python.exe`（has numpy/Pillow）；Node v22.18.0；glslang 16.6.0；VS18 cmake。
- 基线整屏截图 `B`＝`C:\Users\yuan\.dsh\attachments\v1\objects\8d\8d814dd18dade698b3bc87d0fc4aa847f9c4bc0dada00bde88019742d43780eb`（2402×1382，AR 幽影谷 (45,74)，14:56）。
- 证据新鲜度（15:26–15:27 核查）：attachments 最新 15:11:15（7 张裁图，均为基线）；`r10-step*` 0 命中；无 CoA64 进程；run 镜像 mtime 15:25:12、`requirementSupplement=null`、`qaReworkRound=3`；`Config.wtf` 的 `SET hd*` 仅 15 条 `*Info` 输出、无覆盖行；HEAD 未动。

## 2. 验收标准逐条判定

| AC | 判定 | 依据 |
|---|---|---|
| AC-1 修前基线 | **通过（复算）** | `$PY …/r10_shot_metrics.py B` → top35 `[210.13,174.98,208.52]`、hi245 `26.465%`、bottom35 `[43.55,39.85,38.82]`、top35_rows 484、白块 350/large 5/最大 163490px（4.925%）；`check-r10-baseline-metrics.py` 8/8 |
| AC-2 修后主判据 | **未达成** | 无修后截图；基线 `threshold_checks`：mean_all_lt200=false、hi245_le2pct=false、no_large_white_block=false |
| AC-3 不整体压暗 | **未验证** | 无修后截图；仅基线 bottom35 可作 90% 参照（`ac3_bottom35_ge_39_36_35=true`） |
| AC-4 根因+A/B 证据链 | **未达成** | TECH-CHANGE §2 七行仍为 `**未取证**`；§3 仅候选机制；无被指认 pass、无 diff/commit |
| AC-5 不靠关效果/降参 | **静态通过**（运行态未重测） | `check-r10-scope.mjs` 7/7：20 个 cvar 默认值、4 个 AR 守卫（HdFog.cpp:329 / HdSky.cpp:303 / HdBloom.cpp:238 / HdGrade.cpp:276）、WorldFrame 调用序 1879<1892<1893<1894<1905<1916 未变；0 源码改动 |
| AC-6 三模式回归 | **未验证** | 无修后截图/逐像素对照 |
| AC-7 夜/沙漠/转向 | **未验证** | 无修后截图 |
| AC-8 性能与稳定 | **未验证** | 无修后 p50 / 日志取证 |
| AC-9 部署与证据 | **未达成**（修前同哈希仍成立） | 工作区与部署 exe 均 14:46:53 / 20224512B / SHA256 `5A43281987321B901F84A081D251D41D668FD6AFB0D1DA3BFCBCE465B3C967A8`；无修后源码/截图 |
| AC-10 用户取证 ≤6 步 | **形式通过**（用户未执行） | TECH-CHANGE §2 六步单变量 `/console cvar …` + 截图/判读/还原，第 7 行收尾；不改 Config.wtf |
| AC-11 对用户说清 | **未达成** | 无根因/改动/修前后对比；TECH-CHANGE 未宣称「已修复」（正确） |

## 3. 本轮实跑（复验上一轮全部检查脚本）

| # | 命令 | exit | 结果/断言 |
|---|---|---|---|
| 1 | `$PY logs/teamflow/tf-mxu2gcnb-hv2jjz/scripts/r10_shot_metrics.py B` | 0 | top35 `[210.13,174.98,208.52]`、hi245 `26.465%`、bottom35 `[43.55,39.85,38.82]`、白块 350/large 5/最大 163490 `[728,31,1073,614]`；AC-2 三阈值 false |
| 2 | `$PY …/scripts/check-r10-baseline-metrics.py B` | 0 | **8/8 PASS**（含 #8「TECH-CHANGE §6 #1 quotes current metrics」） |
| 3 | `$PY …/scripts/check-r10-metrics-cli-qa.py` | 0 | `R10 METRICS CLI CONTRACT PASS: 8/8`（bands、hi245、白块、`--json`、`--sun`、`--exclude-hud`、`--split`、`--compare`） |
| 4 | `node …/scripts/check-r10-scope.mjs` | 0 | `R10 SCOPE CHECK PASS: 7/7; branch=none untrackedDocs=5 trackedChanged=0 HEAD=38534ab1 current=CoA64`；cvar 默认/AR 守卫/调用序未变 |
| 5 | `$PY …/scripts/check-r10-spirv.py <glslang.exe>` | 0 | `R10 SPIRV CHECK PASS: byte_identical=True`；802475B、30 数组、sha256 `ea5935de…c92b5`（基线自洽，非改动后重生） |
| 6 | `$PY …/scripts/check-r10-acceptance-gate.py` | **1** | `R10 ACCEPTANCE GATE FAIL: 3 blocker(s)`：① tracked HD render change none；② A/B pending_rows=7；③ no `--after` screenshot（**R10-QA-01 检测命令，仍失败**） |
| 7 | `node --test Tools/__tests__/delivery_contract.test.mjs` | 1 | 6 tests：5 pass / 1 fail；失败 `delivery_contract.test.mjs:34`：缺 `20261219-r10/ACCEPTANCE.md`（验收阶段产物）+ r6/r8 历史 `PRD.md` |
| 8 | `node --test "Tools/__tests__/*.test.mjs"` | 1 | 13 tests：**12 pass / 1 fail**，与上轮一致（同一缺件） |
| 9 | `cmake --build out/build/x64-Release --target Wow`（VS18 绝对路径） | 0 | 仅 `[0/2] Re-checking globbed directories` + GenerateWaystoneVersion；无重编译/重链（0 源码改动） |
| 10 | `git diff --check` / `git diff --stat` / `git status --porcelain` / `git check-ignore` | 0 | diff 空、check exit 0；status 仅 `?? docs/teamflow/20261219-r10/`；HD tracked 改动 0；logs 由 `.gitignore:34 [Ll]ogs/` 忽略 |

## 4. 返工复验对比（上轮缺陷 → 本轮）

| 缺陷 | round-1 级 | round-2 级 | round-3 级 | 本轮复验结果 | 证据 |
|---|---|---|---|---|---|
| R10-QA-01 证据缺失阻断 | P0（未关闭） | P0（仍开放） | P0（仍开放） | **复现，未变**：gate 3 blockers、pending_rows 7→7、tracked HD 改动 0→0、`--after` 仍缺 | 命令 #6 exit 1；命令 #4 trackedChanged=0；运行镜像 `requirementSupplement=null` |
| R10-QA-02 文档数字与脚本输出不一致 | P3 | **已关闭** | 已关闭（保持） | **保持修复**：TECH-CHANGE §6 #1 仍为 `[210.13,174.98,208.52]` / `[43.55,39.85,38.82]` / `26.465%`，`check-r10-baseline-metrics.py` 8/8 含 #8 断言 | 命令 #2 |

- 缺陷类命中数：gate blockers 3 → 3；TECH-CHANGE A/B 未取证行 7 → 7；tracked HD 改动文件 0 → 0；cvar/守卫/调用序违例 0 → 0。与 dev 返工摘要一致，无分歧。
- dev 本轮（15:25:59）仅追加 TECH-CHANGE §10「QA 复验第 2 轮后 dev 复核」，并更新 `logs/.../state/dev.json`（未入库）；`git status` 未见其它跟踪文件改动，`git diff --stat` 空，符合返工范围。§10 只是复核记录，不构成新 A/B 证据。
- 上轮已关闭的 R10-QA-02 不再列入 §6 缺陷表。

## 5. 架构 / 接口一致性 / 重复实现 / 仓库卫生

- **架构蓝图核对**：蓝图「不新增模块；A/B 指认后只改 F/S/B/G 一支，每支独立 commit」。本轮 0 源码改动 → 无违背，无新模块/公共 helper。
- **跨模块接口一致性**：本轮无 import/调用改动（host 侧接口核对 0 个，skip）；候选机制引用（`Fog.comp:97`、`HdSky.cpp:318-320`）仍存在，候选≠根因。
- **重复实现**：无新增；度量口径只有 `r10_shot_metrics.py` 一份，检查脚本均调用该 CLI。
- **仓库卫生**：`git status --porcelain` 仅 `?? docs/teamflow/20261219-r10/`；无依赖目录/构建产物/缓存/密钥入库；logs 由 `.gitignore` 忽略。
- **交付形态**：C++/shader GPU 渲染修复，属需实机运行类；无修后二进制/截图 → 运行路径不可执行验证。可执行部分（度量 CLI、scope、SPIR-V、build、node 测试）已实跑，见 §3。
- **Craft 观察**：本交付为渲染结果而非新 UI 组件，无新增可见界面元素可评 → 不适用。

## 6. 缺陷表（仅列仍开放的缺陷）

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
|---|---|---|---|---|---|---|---|---|
| R10-QA-01 | P0 | 渲染 / 交付完整性（证据缺失阻断，非代码回归） | 1) 运行下方检测命令；2) `git diff --name-only HEAD -- WoW/Source/WorldClient/HD` 为空；3) 读 TECH-CHANGE §2（7 行均为 **未取证**）；4) 对 14:56 整屏复算 AC-2 阈值 | 交付被 A/B 指认的那一支 HD pass 源码改动，同机位修后截图满足 AC-2/AC-3 | 根因未定案、0 源码改动、无 commit、无修后截图；AR 过曝仍在：top35 `[210.13,174.98,208.52]`、hi245 `26.465%`、large 白块 5 个（最大 163490px） | AC-2、AC-4（连带 AC-3/6/7/8/9/11 未验证） | `& "C:\Users\yuan\.dsh\dsh-runtimes\dsh-primary-runtime\dependencies\python\python.exe" logs/teamflow/tf-mxu2gcnb-hv2jjz/scripts/check-r10-acceptance-gate.py` → exit 1（3 blockers） | 同命令 exit 0：存在 tracked HD 改动 + TECH-CHANGE A/B 无「未取证」+ 提供 `--after <修后截图>`（可带 `--exclude-hud`、`--sun cx,cy,r`）时 AC-2 三阈值与 AC-3 均通过 |

> R10-QA-01 成因是**用户 A/B 输入缺失**，不是 dev 代码缺陷：TECH §2 硬门规定 A/B 未指认前不得改渲染代码，dev 已连续两轮遵守门禁正确。第 3 轮仍无新用户取证 → **不建议再派 dev 返工**；由 lead 把 TECH-CHANGE §2 六步发给用户取证，回传后重派 T2；若用户无法配合，按 TECH §2/§7 以「未定位根因、未实机验证」收口。

## 7. 人工补测清单（环境限制，非交付缺陷）

| 项目 | 关联 AC | 方法 / 工具 | 状态 |
|---|---|---|---|
| 用户 6 步 A/B：按 TECH-CHANGE §2 逐条 `/console cvar … 0` → 整屏截图 `r10-stepN-*.png` → 还原；末补默认确认图 | AC-4、AC-10 | AR、幽影谷 (45,74)、14:00–15:00、同机位；回传后 `$PY …/r10_shot_metrics.py <shot> --exclude-hud --sun cx,cy,r` 并用 `check-r10-acceptance-gate.py --after` | **未补，阻断** |
| 修后同机位整屏并算 AC-2/AC-3 | AC-2、AC-3、AC-9 | `$PY …/r10_shot_metrics.py <after> --exclude-hud --sun cx,cy,r --compare <before>`；`threshold_checks` 三项 AC-2 true 且 bottom35≥基线 90% | **未补** |
| 三模式回归：Lumenveil / 原本[Vulkan] 逐像素一致（除 HUD 动态像素），三模式无过曝/全黑/新报错 | AC-6 | 同机位修前/修后整屏 + 像素 diff（`--compare` mean_abs_diff≈0） | **未补** |
| AR 夜晚、r6 沙漠、原地转向/相邻场景 | AC-7 | 同机位截图 + 目视/度量 | **未补** |
| 帧率 p50 劣化 ≤5%、无新卡顿/崩溃/启动错误 | AC-8 | `WorldPerf.log` 多次采样；`Error.txt` / `gx.log` / `vulkan.log` | **未补** |
| `hdGradeInfo` 运行态 `LUT 8248427 (100%)`、`strength 1.00`；`hdSky/hdFog/hdBloom` 默认非 0 | AC-5 | 游戏内 `/console cvar hdGradeInfo` 等截图 | **未补** |

## 8. 结论

**仍不可验收（阻断未解，第 3 轮）。** 可测部分全部通过：基线度量与 8/8 基线检查、CLI 8/8、scope 7/7、SPIR-V byte-identical、build exit 0、delivery_contract 5/6 与全套 node 测试 12/13（唯一失败为缺 r10 ACCEPTANCE.md 与 r6/r8 历史 PRD.md，非本轮引入）。但 **R10-QA-01（P0）仍开放**：无用户 6 步 A/B 证据 → 无根因、0 源码改动、无修后实机验证，AC-2/3/4/6/7/8/9/11 未达成；本轮唯一变化是 dev 追加 TECH-CHANGE §10 文档。

下一步：lead 按 TECH-CHANGE §2 发用户 6 步取证 → 回填 A/B 表并重派 T2 只修被指认的一支 → QA 重跑 `check-r10-acceptance-gate.py --after <修后截图>` 与 AC-3/6/7/8/9 复测。若用户无法配合，按 TECH §2/§7 以「未定位根因、未实机验证」收口。
