# r45 质量验证报告（QA）· 原十族花脸数据面 flags 修复

> 阶段：qa（复验轮）｜分支：CoA64（未提交）｜任务夹：`docs/teamflow/20261226-r45-r44-face-data-fix/`｜被测：S1 探针 / S2 门禁 / S3 最小修复器 / r45 node 夹具 / r44 夹具 live 模式复验 / TECHNICAL.md / 客户端 `patch-ZZZZZ.mpq` 实改结果。
> 契约来源：tech 阶段 `TECH-CHANGE.md`（任务夹无 PRD.md/DESIGN.md，以 §5 用户可见恢复项 + §6 验证计划为准）与 QA 任务书；基线依赖：`docs/teamflow/20261226-r44-original-races-face/`。

## 1. 结论摘要

- **复验通过（自动化范围）**：上轮唯一开放缺陷 D1（P2，r44 夹具 live MPQ 模式在 r45 数据修复后变红）已由 dev 返修，本轮按原检测命令实跑 exit 0、8 tests / 8 pass / 0 fail，D1 关闭；**未发现仍开放的 P0–P2 缺陷**。
- **D1 根因与修复**：r45 只改共享 FACE 行 `+0x1C m_flags` 后，生效 `CharSections.dbc` SHA256 由 `f782b232…8cec` 变为 `d2f61def…81f2`，而 r44 夹具只接受修复前快照。[r44_original_races_face.test.mjs:38](<D:/DSH-source/CustomRacesCoa/Tools/__tests__/r44_original_races_face.test.mjs#L38>) 新增 `DBC_LIVE_POST_R45`（`patch-ZZZZZ.mpq` / `d2f61def…81f2`），group 7 在 [:410](<D:/DSH-source/CustomRacesCoa/Tools/__tests__/r44_original_races_face.test.mjs#L410>) 按实测 SHA 在修复前/修复后两套快照中二选一，再校验 provider、row id、flags、贴图槽、BLP 哈希；r44 冻结 artifact 与默认模式未动。
- **QA 上轮附注更正**：上轮报告猜测“放开 SHA 后 `:412` 旧 flags 断言也会失败”**未复现**——本轮 live 实测 11 个固定 FACE 键 flags 仍均为 1，row id/贴图名/BLP 哈希未变，放开 SHA 后即 8/8 全绿；该附注不构成额外缺陷。
- **旧快照残留扫描（缺陷类命中数）**：`Tools/__tests__/*.mjs` 与 r45 三脚本中 `f782b232`/`768491103`/`18649951`/`ce3f0a11`/`85c8ddb5` 命中均为有意保留的修复前定因 pin（r44 `DBC_LIVE` 作为二选一快照、r45 apply `PRE_LIVE_DBC_SHA`、r45 夹具 pre-fix 快照）；失效的 live 旧快照 pin 由 1 处 → **0 处**。
- **数据面保持修复后状态**：本轮未写 MPQ。live 整包 `85c8ddb5…73e7`、整包备份 `ce3f0a11…89c3`、live DBC `d2f61def…81f2`、独立基线 DBC `e33f3732…6a6e`、r43 `UIParent.lua` `e2b01a24…0a20` 均与上轮一致；Data 目录 12:00 之后仍仅 `patch-ZZZZZ.mpq` 一个文件（12:31:45）。
- **回归重跑**：gate `--check-live` exit 0（绿，flagDiffs=0）；`--mutate-one-flag` exit 1（红，flagDiffs=1）；apply 默认 dry-run exit 0 幂等 no-op；r45 夹具 6/6；r44 默认 7 pass/1 skip；全量 node 132 tests / 129 pass / 2 fail / 1 skip（2 红为既有白名单红 r22/r24，与 dev 报告一致）。
- **实机因果闭环仍未完成（人工，不判交付缺陷）**：H3 清缓存对照未做、32/64 新截图未回填；TECHNICAL §9 逐项仍为「待人工实机验证」。回填前**不得宣称“花脸已修复”**，只能写“数据层 flags 差异已消除并验证”。
- **QA 判定：复验通过（自动化范围）；验收尚未就绪，待人工实机回填。**

## 2. 范围与环境

- 被测交付：`scripts/r45_face_flags_probe.py` / `r45_face_flags_gate.py` / `r45_apply_face_flags.py`；`artifacts/r45_face_flags_probe.json`（修复前 red 快照，保留未覆写）、`artifacts/r45_layer_probe.json`（修复后重跑：`verdictHint=data`、`manualA1.inputFlag=both_present`、`independentBaseline.flagDiffsOnSharedKeys=0`、sharedFaceKeys=12957）；`TECHNICAL.md`（含 §12 返修记录）、`TECH-CHANGE.md`；`Tools/__tests__/r45_face_data_fix.test.mjs`；`docs/teamflow/memory.md` r45 一行。
- 本轮返修改动面（dev 交付，QA 复核）：仅 `Tools/__tests__/r44_original_races_face.test.mjs`（新增 `DBC_LIVE_POST_R45` + group 7 二选一）、`TECHNICAL.md` §12、`docs/teamflow/memory.md` r45 行补记；未改 C++/exe/Lua/共享 `client/scripts/mpq_tool.py`，r44 冻结任务夹无 tracked 修改，未再写 MPQ。
- 客户端数据：live `D:/Game/ascension-live - 副本/Data`（生效 `patch-ZZZZZ.mpq`）；独立基线 `D:/Game/ascension-live/Data`（`patch-M.MPQ`）；整包备份 `D:/Game/ascension-live - 副本/_addon-backups/20261226-r45-face-flags/patch-ZZZZZ.mpq.bak`。
- 仓库改动（`git status --porcelain --untracked-files=all`）：`M docs/teamflow/memory.md`、`?? Tools/__tests__/r44_original_races_face.test.mjs`、`?? Tools/__tests__/r45_face_data_fix.test.mjs`、`?? docs/teamflow/20261226-original-races-face-input/`（5 图）、`?? docs/teamflow/20261226-r44-original-races-face/`、`?? docs/teamflow/20261226-r45-r44-face-data-fix/`；无依赖目录/构建产物/IDE 文件/缓存入库（`scripts/__pycache__/` 已被 `.gitignore` 忽略）。
- 环境：Windows 项目根 `D:/DSH-source/CustomRacesCoa`；Python 3.8；Node.js `node --test`。本轮未启动 CoA32/CoA64 GUI（人工项见 §7）。QA 既有检查器 `logs/teamflow/tf-my3wsmxh-4slxza/scripts/{qa_r45_independent_verify.py,r45_gate_selfcheck.py,check_r45_apply_contract.py}` 本轮全部重跑，未新建重复检查器。

## 3. 架构与接口一致性（静态 + 执行）

- **遵循蓝图**：S1 `face_flag_analysis(live_raw, baseline_raw)` 为唯一 flags 判定口径，S2 `evaluate()` 调用它，S3 复用 r44 解析器与 S1 常量；三脚本以 `importlib.util.spec_from_file_location` 按路径加载 r44/r45 探针，**未复制第二份 DBC 解析或归档排序**；`client/scripts/mpq_tool.py` 未扩面，`SFileRemoveFile` 在 apply 自己持有的 storm 对象上 `set argtypes/restype` 后调用（`r45_apply_face_flags.py:165-199`）。本轮返修仅动测试夹具，不改变任何接口或既有结构，未新增重复实现。
- **接口核对（实际执行通过）**：探针 `face_flag_analysis` / `build_probe(live_data_dir, baseline_data_dir, locale='enUS', stormlib=None)` / `main(argv=None)`；门禁 `evaluate(live_raw, baseline_raw)` / `mutate_one_flag` / `main(argv=None)`；修复器 `compute_patched_dbc` / `extract_member` / `replace_member` / `sha256_file` / `main(argv=None)`；常量 `PRE_APPLY_ARCHIVE_SHA`、`PRE_LIVE_DBC_SHA`、`EXPECTED_LIVE_RECORDS=334758`、`EXPECTED_CLASSIC_FACE_ROWS=15475`、`R43_UIPARENT_SHA`、`FLAGS_OFFSET=0x1C`、`RECORD_SIZE=40` 与蓝图一致。对 r44 的调用 `archive_list` / `Arc.read/close` / `parse_charsections` / `row_key` / `face_rows` / `load_storm` / `H` / `DEFAULT_STORM` 均存在（grep 定位 + 本轮实跑）。
- **判定口径核对**：`evaluate()` 不比较两侧总行数、不按 row id 比较（共享键 idDiff=12957 不影响转绿）；`--mutate-one-flag` 仅改内存副本 `bytearray`，门禁前后 live DBC SHA 仍 `d2f61def…`、整包 SHA 未变。**架构缺陷：未发现**。

## 4. 上轮缺陷复验对照（仅历史对照，非开放缺陷表）

| 编号 | round-3 级 | 功能模块 | 上轮检测命令 | 本轮实跑结果 | 状态 |
|---|---|---|---|---|---|
| D1 | P2 | 测试/回归 · `Tools/__tests__/r44_original_races_face.test.mjs`（group 7 live MPQ） | `$env:R44_LIVE_MPQ='1'; node --test Tools/__tests__/r44_original_races_face.test.mjs` | exit 0，`# tests 8 / # pass 8 / # fail 0`（group 7 用时 11.5s，row id/flags/贴图槽/BLP 哈希全通过）；r44 默认模式 exit 0（7 pass / 1 skip）；r45 夹具 exit 0（6/6）；冻结 `r44_layer_probe.json` SHA256 仍 `56abb25175cc2bdb73941849b11fb77fdfb16cc3f8057d1257f7065337cd451f` | **已关闭** |

缺陷类扫描复算：上轮失效 live 旧快照 pin 命中 1 处（r44 group 7 只接受 `f782…`），本轮 0 处；剩余旧哈希引用均为有意保留的修复前定因/回滚 pin（见 §1）。

## 5. 用例与结果（本轮实跑；一条命令一个检查）

| # | 检查 | 命令 | exit | 结果 / 断言 |
|---|---|---|---:|---|
| 1 | **D1 原检测命令**（r44 live MPQ 模式） | `$env:R44_LIVE_MPQ='1'; node --test Tools/__tests__/r44_original_races_face.test.mjs` | 0 | 8 tests / 8 pass / 0 fail（修复前为 exit 1、7 pass / 1 fail、`:406` SHA drifted） |
| 2 | r44 冻结夹具（默认模式） | `node --test Tools/__tests__/r44_original_races_face.test.mjs` | 0 | 8 tests / 7 pass / 1 skip（live opt-in 跳过；默认模式未变） |
| 3 | r45 红→绿夹具 | `node --test Tools/__tests__/r45_face_data_fix.test.mjs` | 0 | 6 tests / 6 pass / 0 fail（含 gate 实测 exit 0、`--mutate-one-flag` exit 1、dry-run 幂等、UIParent 成员 SHA、共享 mpq_tool 未改） |
| 4 | 绿门禁（live 生效 DBC） | `python docs/teamflow/20261226-r45-r44-face-data-fix/scripts/r45_face_flags_gate.py --check-live --json-out logs/teamflow/tf-my3wsmxh-4slxza/qa-gate-live.json` | 0 | `verdict=green totalRows=334758 classicFaceRows=15475 sharedFaceKeys=12957 flagDiffs=0 textureNameDiffs=0 selectionPassEqualsBaseline=True`；live DBC `d2f61def…`；`otherFieldDiffs={id:12957,textureNames:0,keyFields:0}` |
| 5 | 内存负控 | `python docs/teamflow/20261226-r45-r44-face-data-fix/scripts/r45_face_flags_gate.py --check-live --mutate-one-flag --json-out logs/teamflow/tf-my3wsmxh-4slxza/qa-gate-mutate.json` | 1 | `verdict=red flagDiffs=1`；`key=(1,0,1,0,0) recordIndex=26 byteOffset=1088 flags 1->0`；selection 0/2 各少 1；`judgedRawSha256` 变化但 `rawSha256` 仍 `d2f61def…`，不写盘 |
| 6 | apply 默认 dry-run | `python docs/teamflow/20261226-r45-r44-face-data-fix/scripts/r45_apply_face_flags.py` | 0 | `changedRows=0 unchangedRows=12957`；`already fixed: 0 shared FACE rows need a flags change; no-op (no writes)` |
| 7 | QA 独立重算（自写解析/flags 语义，不经 dev 判定函数） | `python logs/teamflow/tf-my3wsmxh-4slxza/scripts/qa_r45_independent_verify.py` | 0 | `verdict=PASS`；见下方数值 |
| 8 | 备份红→内存绿→翻行红 自检 | `python logs/teamflow/tf-my3wsmxh-4slxza/scripts/r45_gate_selfcheck.py` | 0 | `live is green; using pre-fix raw from backup`；`before: red flagDiffs=6245 → in-memory repaired(6245 rows): ok=True flagDiffs=0 → mutate (1,0,1,0,0): ok=False flagDiffs=1` |
| 9 | apply 纯函数 + 回滚演练 | `python logs/teamflow/tf-my3wsmxh-4slxza/scripts/check_r45_apply_contract.py` | 0 | `changedRows=6245 diffBytes=6245 allowedFlagBytes=24980 outside=0`；幂等 `changedRows=0 identical=True`；4 类 `ValueError` 负控；注入替换失败 → `rollback OK` 恢复 `ce3f0a11…`；`OVERALL: PASS` |
| 10 | 全量 node 回归（floor） | `node --test "Tools/__tests__/*.test.mjs"` | 1 | 132 tests / 129 pass / 2 fail / 1 skip（与 dev 报告一致；2 红为既有白名单断言，见 #11/#12） |
| 11 | 既有红复核 r22 | `node --test Tools/__tests__/r22_sky_contract.test.mjs` | 1 | 7 tests / 6 pass / 1 fail：`r22 whitelist: only the sky/fog owners, the r22 test + task folder and memory changed`（既有红，非 r45 引入） |
| 12 | 既有红复核 r24 | `node --test Tools/__tests__/r24_body_shape_contract.test.mjs` | 1 | 8 tests / 7 pass / 1 fail：`T2 deliverables stay inside the whitelist and only the pivot fix differs in Model2`（既有红，非 r45 引入） |
| 13 | 注释预算 | `node Tools/comment_budget.mjs` | 0 | `comment_budget: OK, 344 grandfathered files` |
| 14 | 空白检查 | `git diff --check` | 0 | 无错误（仅既有 memory.md LF/CRLF 提示） |
| 15 | 提交面卫生 | `git status --porcelain --untracked-files=all` | 0 | 仅预期 docs/tests（见 §2），无依赖/构建产物/IDE/缓存入库 |
| 16 | 旧快照 pin 扫描 + 哈希/写入核对 | PowerShell：Select-String 扫 `Tools/__tests__/*.mjs`、r45 `scripts/*.py`；Get-FileHash；Get-ChildItem Data 过滤 12:00 后 | 0 | 旧哈希引用仅有意 pin；live 整包 `85c8…73e7`；备份 `ce3f…89c3`；r44 冻结 artifact `56abb251…451f`；Data 12:00 后仅 `patch-ZZZZZ.mpq`（12:31:45） |
| 17 | 探针/证据字段复核（沿用上轮读取，本轮 artifact 未变） | 读取 `artifacts/r45_layer_probe.json` / `r45_face_flags_probe.json` | 0 | layer：`verdictHint=data`、`manualA1.inputFlag/status=both_present`（逐族行仍「待人工实机验证」）、`independentBaseline.flagDiffsOnSharedKeys=0`、shared 12957；probe artifact：`verdict=red`、live raw `f782…`、flagDiffs 6245（修复前快照保留） |

### 5.1 QA 独立重算数值（#7，本轮实跑）

- 来源：live 当前整包、整包备份、`D:/Game/ascension-live/Data` 链上首个 `CharSections.dbc`（`patch-M.MPQ`）。
- 行数：live 334,758 / 备份 334,758 / 基线 42,354；经典 FACE 行：live 15,475 / 基线 12,957；共享键 12,957。
- flags：live-vs-基线差异 **0**；备份-vs-基线差异 **6,245**；共享键贴图名差异 0；row id 差异 12,957（仅记录，不参与判定）。
- selection 通过数（0..6）：live `[6682,5765,6699,5794,12957,6913,5968]` = 基线；备份 `[12881,0,12881,0,12957,12881,0]`。
- live 经典 FACE flags 直方图：`0:214, 1:9174, 2:17, 4:174, 5:5765, 6:29, 8:26, 9:56, 13:20`（合计 15,475）；备份直方图 `1:15327, 3:46, 9:102`。
- 备份→live 字节差异：变更行 6,245（= 期望 flags 需改行数，逐键集合相等）；差异字节 6,245，全部落在各自 flags 4 字节槽内，允许窗口 24,980 B，窗口外 **0**；非 FACE 行逐字节相同；live-only FACE 行不变；字符串块相同。
- 归档/成员哈希：备份整包 `ce3f0a11…89c3`；live 整包 `85c8ddb5…73e7`；备份 DBC `f782b232…8cec`；live DBC `d2f61def…81f2`；基线 DBC `e33f3732…6a6e`；live 与备份的 `UIParent.lua` 均 `e2b01a24…0a20`。

## 6. 缺陷表（仍开放）

**未发现缺陷。**（P0–P2 开放 0 条；D1 已关闭，见 §4。）

**非阻塞观察（不计入缺陷表，不阻塞本轮判定）**：
1. 探针默认 `--out` 是任务夹 `artifacts/r45_face_flags_probe.json`（当前为修复前 red 定因快照）。修复后若按 verify 列表无参数运行 `python .../r45_face_flags_probe.py` 会将其覆盖为 green（测试按 verdict 兼容 red/green 两种快照，不会红，但修复前快照丢失）。建议 verify 列表带 `--out` 到 logs 或给默认输出加保护。（P3）
2. `.gitignore:65` 的 `artifacts/` 覆盖 `docs/teamflow/**/artifacts/`（全仓 0 个 tracked artifact，沿用既有约定），故 r45 两个证据 JSON 不进提交；`r45_face_data_fix.test.mjs` 的 test 2 在缺 `r45_layer_probe.json` 时硬失败（r44 夹具为 skip/可传 env），干净 checkout 上会红。当前工作区产物在位、不影响本轮。（P3）
3. TECH-CHANGE §2 要求「先 H3 后改 MPQ」，实际先改了数据（dev 已在 TECHNICAL 登记流程偏差，备份可回滚）；H3 清缓存对照未做，根因因果闭环未建立。按人工补测处理。（观察）

## 7. 人工补测清单（环境限制，非交付缺陷）

1. 关闭客户端；记录 `CoA32.exe`/`CoA64.exe` path、mtime、SHA256；备份并清空/改名 `WTF` 与 `Cache`（H3 对照前置）。
2. 以**空缓存或新账号**启动 `D:/Game/ascension-live - 副本/CoA32.exe`，进角色创建/自定义外观，对兽人、矮人、暗夜精灵、牛头人、血精灵各 1 张 + 人类/亡灵对照截图；记录花脸是否消失（H3 判别）。
3. `CoA64.exe` 同机位重复第 2 步；对比 32/64 是否一致。
4. 自定义新种族在 32/64 各 1 张，确认未回退。
5. 世界内、理发店、收藏预览各 1 次；≥5 次创建/姿态/外观切换不崩；`Logs/gx.log`、`Errors/Error.txt`（或等价路径）无新增 Error。
6. 回填结论：① 清缓存后花脸消失 → H3 为真，按 TECH-CHANGE §7 回滚 MPQ（用备份覆盖 `Data/patch-ZZZZZ.mpq`，核对 SHA256=`ce3f0a11…89c3`）并只记录配置修复；② 清缓存后仍花脸或可复现 → H1-flags 因果不成立，同样回滚并回澄清（不转向改贴图/源码）；③ 花脸消失 → 记「H1-flags 修复生效」并附 32/64 新截图。

## 8. 验收点核对与最终结论

| 验收点（TECH-CHANGE / 任务书） | 结果 | 证据 |
|---|---|---|
| S1 只读定因探针（复用 r44、单一判定口径、落盘产物） | **通过** | 探针实跑（dev 记录 + §5.1 复算一致）；产物 red 快照字段核对（§5 #17） |
| S2 红绿门禁（修复前红 6245、修复后 0、内存负控、不比 id/总行数） | **通过** | 修复前红见 `logs/.../r45-gate-before.json` 与 #8；修复后绿 #4；负控 #5 |
| S3 最小修复器（dry-run 默认、--apply 才写、回读、幂等、失败回滚） | **通过** | #6、#9；§5.1 独立字节级核验；备份与当前整包/成员哈希 |
| T4 回归夹具与证据钉桩（含 r44 live 模式） | **通过** | r45 6/6（#3）、r44 默认 7 pass/1 skip（#2）、r44 live 8/8（#1，D1 已关闭） |
| S4 实机因果闭环（H3、32/64 原十族恢复、新种族、世界内等） | **未完成（人工）** | §7；TECHNICAL §9 逐项「待人工实机验证」 |
| 范围受控 / 仓库卫生 | **通过** | §2 git status；Data 仅 1 文件且本轮未写；C++/exe/Lua/r44 冻结夹 0 改动；r43 UIParent SHA 不变 |
| 架构蓝图 / 接口一致性 | **通过** | §3；无重复实现；跨模块调用实跑命中 |

**最终结论：本轮 QA 复验通过（自动化范围，未发现仍开放的 P0–P2 缺陷）。** 数据层修复在 DBC/门禁/探针/独立重算四层成立且可回滚；D1 修复经原检测命令验证关闭；但 H3 清缓存对照与 32/64 实机回填仍未完成，**验收尚未就绪**，须由人工按 §7 回填后由 acceptance 判定；在此之前根因表述只能写「数据层 flags 差异已消除并验证」，不能写「花脸已修复」。
