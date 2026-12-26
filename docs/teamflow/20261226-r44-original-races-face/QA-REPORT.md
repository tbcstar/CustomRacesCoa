# r44 质量验证报告（第 3 轮复验）· 原十族脸部错乱定因

> 阶段：qa（复验）｜分支：CoA64 @ a96bccca（含未提交 r44 产物）｜产物夹：docs/teamflow/20261226-r44-original-races-face/

## 1. 结论摘要

**验收仍未就绪（FAIL）。** 本轮复验上一轮 D3 修复并重跑全部 QA 检查器：

- **D1（P1，仍开放）**：A1 的 CoA32/CoA64 同机位实机对照仍未完成，`verdictHint=unknown`、`manualA1.inputFlag=pending`；T2/T3 未触发，原十族花脸未定因、未修复，无「修复前红→修复后绿」断言。
- **D2（P2，已关闭，未回归）**：独立基线证据门仍 exit 0；QA 全量重算 86.4s，数字与 DEV 一致。
- **D3（P2，已关闭）**：TECHNICAL 已改正 flags 说法并量化选择影响，披露 431 个缺失 BLP 引用行中 63 个 live-only；D3 门禁由 exit 1 → exit 0，独立重算逐项复现（6,245 行 flags 不同；selection 1/3/6 通过数 5,765/5,794/5,968 → 0；63/368 行）。
- 本轮未发现新的功能/架构/接口缺陷；仅 D1 仍开放。

## 2. 范围与环境

- 被测交付：`docs/teamflow/20261226-r44-original-races-face/` 下的 `scripts/r44_layer_probe.py`、`artifacts/r44_layer_probe.json`、`TECHNICAL.md`、`TECH-CHANGE.md`，以及 `Tools/__tests__/r44_original_races_face.test.mjs`、`docs/teamflow/memory.md` 一行。
- 本轮 dev 改动仅 `TECHNICAL.md`（D3）；C++ 源未改（`git diff --name-only HEAD -- WoW CoA Engine` 为空），MPQ/Data/WTF/r43 Lua/默认 cvar 未改。
- `git status --porcelain --untracked-files=all`：仅 ` M docs/teamflow/memory.md`、`?? Tools/__tests__/r44_original_races_face.test.mjs`、`?? docs/teamflow/20261226-original-races-face-input/` 的 5 张输入截图、`?? docs/teamflow/20261226-r44-original-races-face/` 的交付文件；`scripts/__pycache__/*.pyc` 已被 `.gitignore:332` 的 `__pycache__/` 覆盖，未进入待提交清单。
- 环境：Windows 项目根 `D:/DSource/CustomRacesCoa`；客户端 Data 现档 `D:/Game/ascension-live - 副本/Data`（97 档），独立 32 位老客户端 `D:/Game/ascension-live/Data`（64 档）。
- 未运行 CoA32/CoA64 GUI（A1 需人工实机，见 §6）；本轮所有检查为离线只读，未改项目文件。

## 3. 执行验证（本轮实跑，一条命令一个检查）

| 检查 | 命令 | 退出码 | 结果 |
|---|---|---|---|
| r44 夹具（默认） | `node --test Tools/__tests__/r44_original_races_face.test.mjs` | 0 | 8 tests / 7 pass / 0 fail / 1 skip（live 默认跳过） |
| r44 夹具（live MPQ） | `$env:R44_LIVE_MPQ='1'; node --test Tools/__tests__/r44_original_races_face.test.mjs` | 0 | 8 tests / 8 pass / 0 fail / 0 skip，11.7s |
| probe 语法 | `python -m py_compile docs/teamflow/20261226-r44-original-races-face/scripts/r44_layer_probe.py` | 0 | 通过 |
| 注释预算 | `node Tools/comment_budget.mjs` | 0 | `OK, 344 grandfathered files` |
| 空白检查 | `git diff --check` | 0 | 无空白错误（仅既有 memory.md LF→CRLF 提示） |
| 源码差异 | `git diff --name-only HEAD -- WoW CoA Engine` | 0 | 空（无 C++ 改动） |
| 全量 node 测试 | `node --test "Tools/__tests__/*.test.mjs"` | **1** | 126 tests / 123 pass / 2 fail / 1 skip；两条红为既有白名单测试 |
| 失败复核 r22 | `node --test Tools/__tests__/r22_sky_contract.test.mjs` | **1** | 7 tests / 6 pass；`r22 whitelist: only the sky/fog owners, the r22 test + task folder and memory changed` |
| 失败复核 r24 | `node --test Tools/__tests__/r24_body_shape_contract.test.mjs` | **1** | 8 tests / 7 pass；`T2 deliverables stay inside the whitelist and only the pivot fix differs in Model2` |
| D1 层判定门 | `node logs/teamflow/tf-my3um4vd-gkmqsf/scripts/qa_r44_d1_layer_gate.mjs` | **1** | `r44 layer undetermined: verdictHint=unknown a1=pending`（仍开放） |
| D2 证据门 | `node logs/teamflow/tf-my3um4vd-gkmqsf/scripts/qa_r44_d2_h1_evidence_gate.mjs` | 0 | `H1 exclusion now grounded: knownGood=true verdict=unknown missing=733` |
| D3 门 | `node logs/teamflow/tf-my3um4vd-gkmqsf/scripts/qa_r44_d3_baseline_residual_gate.mjs` | 0 | `D3 closed: FACE flag-diff impact documented and 63 live-only missing-BLP rows assessed`（修复前 exit 1） |
| 探针证据复核 | `$env:PYTHONIOENCODING='utf-8'; python logs/teamflow/tf-my3um4vd-gkmqsf/scripts/qa_r44_evidence_review.py` | 0 | verdict unknown / manualA1 pending；classicFaceRowCount 15475、uniqueFaceTextures 24034、texturesMissingInLive 733、origTenRowsDiffering 1、archiveCount 97；backup usable=true |
| 上轮 QA 独立链探针 | `$env:PYTHONIOENCODING='utf-8'; python logs/teamflow/tf-my3um4vd-gkmqsf/scripts/qa_r44_independent_probe.py` | 0 | 主链数字未漂移：live provider `patch-ZZZZZ.mpq` f782b232…78cec，上一档 `patch-ZEZZI.MPQ` 02f09a5a…3ba11f，CoA32/CoA64 指纹一致 |
| 独立基线全量重算 | `$env:PYTHONIOENCODING='utf-8'; python logs/teamflow/tf-my3um4vd-gkmqsf/scripts/qa_r44_d2_independent_baseline.py` | 0 | 86.4s：live provider patch-ZZZZZ.mpq / indep patch-M.MPQ；sharedFaceKeys 12957、nameDiffs 0、**flagDiffs 6245**；sharedFaceTextures 24034、sameSha 23301、diffSha 0、missingInBoth 733；liveOnlyKeysReferencingMissing **63**、sharedKeysReferencingMissing **368** |
| flags 选择影响 | `$env:PYTHONIOENCODING='utf-8'; python logs/teamflow/tf-my3um4vd-gkmqsf/scripts/qa_r44_d2_flag_selection_impact.py` | 0 | sel0 6682→12881、sel1 5765→0、sel2 6699→12881、sel3 5794→0、sel4 12957→12957、sel5 6913→12881、sel6 5968→0；live 431 / indep 368 行引用缺失 BLP |
| flags 迁移分布 | `$env:PYTHONIOENCODING='utf-8'; python logs/teamflow/tf-my3um4vd-gkmqsf/scripts/r44_flag_diff_check.py` | 0 | 1→1:6682、5→1:5765、0→1:214、4→1:174、6→3:29、13→9:20、9→9:30、8→9:26、2→3:17 |

来自源码的静态核对：`WoW/Common/ComponentCore/CharacterComponent.cpp:773` 使用 `ComponentFlagsMatch(rec->m_flags, selection)` 统计可选脸，`:2444/:2489/:2676` 的 SetNext/Prev/RandomFace 同样使用；`ComponentUtils.cpp:15-58` 的 selection 规则与映射决定了「现档 selection 1/3/6 对共享键通过数为 0」这一后果成立。TECHNICAL §3.3 的表格与 QA 重算逐行一致。

## 4. 缺陷复验对照表（仅供审计，不计入开放缺陷）

| 编号 | round-2 级 | 复验结论 | 证据 |
|---|---|---|---|
| D1 | P1 | **仍开放** | `qa_r44_d1_layer_gate.mjs` 仍 exit 1：`r44 layer undetermined: verdictHint=unknown a1=pending`；无 A1 结果、无 T2/T3 修复 |
| D2 | P2 | **已关闭（未回归）** | `qa_r44_d2_h1_evidence_gate.mjs` exit 0；独立基线全量重算数字与 TECHNICAL 一致（12957 共享键、0 名称差、23301 同 SHA、733 双缺） |
| D3 | P2 | **已关闭** | `qa_r44_d3_baseline_residual_gate.mjs` exit 1→0；§3.3 已记录 flags 经 `ComponentFlagsMatch`/`GetNumFacesForSkin` 影响可选脸；独立重算 6245 行 flags 不同、7 个 selection 的通过数、63 live-only / 368 shared 行全部复现；旧断言「FACE flags 不参与」0 处 |

## 5. 缺陷表（仅列仍开放缺陷）

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
|---|---|---|---|---|---|---|---|---|
| D1 | P1 | 功能/定因 | 1) 查看用户截图 `docs/teamflow/20261226-original-races-face-input/01-orc.png`…`05-bloodelf.png`（CoA64 原十族脸部仍错乱）；2) 读 `artifacts/r44_layer_probe.json`：`verdictHint=unknown`、`manualA1.inputFlag=pending`；3) `git diff --name-only HEAD -- WoW CoA Engine` 为空，T2/T3 未执行 | 完成 A1 同机位 CoA32/CoA64 对照并回填，明确归属层（data/code 等）；原十族脸部恢复；具备修复前失败→修复后通过的回归断言 | 交付止于只读探针与夹具：A1 未做、层未判、症状未修、无红→绿对照 | T1/T2/T3；TECHNICAL §8 全部待人工 | `node logs/teamflow/tf-my3um4vd-gkmqsf/scripts/qa_r44_d1_layer_gate.mjs`（现 exit 1：`r44 layer undetermined: verdictHint=unknown a1=pending`） | 该命令 exit 0（`verdictHint` 为 data 或 code 且 `manualA1.inputFlag` 不为 pending）；r44 夹具补齐并跑通修复前失败→修复后通过断言 |

P3 观察：无（r44 无可见 UI 改动，craft 不适用）。

## 6. 人工补测清单（环境限制，非交付缺陷）

1. **A1：同机位 CoA32/CoA64 对照（关闭 D1 的前置）**：按 `TECHNICAL.md` §2 与 `manualA1.steps`，关客户端→备份 WTF/Cache→启动 `D:/Game/ascension-live - 副本/CoA32.exe` 进角色创建，对兽人、矮人、暗夜精灵、牛头人、血精灵各截一张 + 人类/亡灵对照→退出后以 `CoA64.exe` 同机位重复→填 7 行结果。32 同现→data/H1 或 H3；仅 64 现→code/H2；都不成立→停手澄清。回填 `--a1-result both_present|both_normal|only64_present` 重跑 probe，并同步夹具 group 1。
2. CoA64 原十族 5 张 + 人类/亡灵对照、新种族至少 1 张实机截图。
3. 世界内、理发店、收藏预览各至少 1 次外观确认；`gx.log` / `Error.txt` 无新增 Error；至少 5 次角色创建/切换不崩溃。
4. 若 A1 判 only64_present（H2/T3）：按 r36 `c26a7d98` 在 CharacterComponent 的三处 `ComponentRawIndexValid` 闸与覆盖层 hunk 做最小 revert/apply 二分；若判 both_present：优先查 H3，再验证 §3.3 flags 数据差异，需用户明确许可后才走 T2。
5. **独立基线口径人工确认**：`D:/Game/ascension-live` 是 12-21 Data 的旧客户端安装（`.version` 12-25、WTF 12-22、Extensions.dll 12-20），不是冻结的纯净 stock 安装；它只能证明「贴图名/载荷与较早独立安装一致」，不能自证该安装当时显示原十族正常。

## 7. 验收项核对

| 验收点 | 结果 | 证据 |
|---|---|---|
| T1 判层（CoA32/CoA64 同 Data 对照 + 数据探针） | **部分完成**：离线探针与独立基线复算通过；A1 实机对照未执行，判层未完成 | `verdictHint=unknown`、`manualA1=pending`；§3 重算一致 |
| T2 数据面最小修复 | 不适用（前置未满足） | 未创建 `r44_apply_data_fix.py`，未改 MPQ/Data |
| T3 代码面最小修复 | 不适用（前置未满足） | C++ 零改动，`git diff --name-only HEAD -- WoW CoA Engine` 为空 |
| T4 回归夹具 | 通过（冻结现状 + live 复核；红→绿仍不适用） | 默认 8 tests / 7 pass / 1 skip；live 8/8 pass |
| T5 交付自检 | 通过 | `TECHNICAL.md` §3.3 与 QA 重算一致；注释预算、语法、空白检查通过 |
| 架构蓝图遵循 / 接口一致性 | 通过（无 C++ 改动，无新增重复实现） | 无源码 diff；probe CLI 与 JSON 字段 `independentBaseline`/`missingFaceTextureAssessment` 未被改动，夹具 group 8 正常读取；本轮无跨模块调用变更 |
| 核心验收底线 | **未达成** | D1 仍开放 |

## 8. 结论

**验收未就绪（FAIL）。** 上一轮 D2/D3 均经门禁与独立重算确认关闭；本轮未发现 D3 修复引入的新缺陷。当前唯一开放缺陷是 D1（P1）：必须由人工完成 A1 的 32/64 同机位实机对照并回填 verdict，随后按判定层执行 T2/T3 并补齐红→绿断言，才能关闭验收。
