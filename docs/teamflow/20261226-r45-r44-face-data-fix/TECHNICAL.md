# r45 技术记录 · 原十族花脸数据面定因与最小修复

> 任务夹：`docs/teamflow/20261226-r45-r44-face-data-fix/`｜阶段：dev（T5 交付收口）｜分支：CoA64｜技术方案真源：`TECH-CHANGE.md`｜
> 基线依赖：`docs/teamflow/20261226-r44-original-races-face/TECHNICAL.md`（r44 夹与 `r44_layer_probe.json` 冻结未改）。
> 本文只写技术事实与命令证据；QA 结论见 **QA-REPORT.md**，验收结论见 **ACCEPTANCE.md**（均属后续阶段，本轮未写）。

## 1. 结论摘要

- **改动面**：纯客户端数据面。只改 `patch-ZZZZZ.mpq` 内 `DBFilesClient\CharSections.dbc` 的 **6,245 条共享经典十族 FACE 行的 `m_flags`**（行偏移 `+0x1C`，uint32）；C++/shader/exe/CMake/r43 Lua 守卫 **0 改动**。
- **数据层根因确证（H1-flags）**：live 生效 DBC 与独立基线在老十族共享 FACE 五元键上，**贴图名 0 差异、key 字段 0 差异、但 `m_flags` 6,245 行不同**；修复前 live 的 7 个 selection 通过数中 1/3/6 为 0（基线为 5,765/5,794/5,968），即角色创建可选脸集合被整体改写。flags 直接参与 FACE 选取（`ComponentUtils.cpp:15-41` `ComponentFlagsMatch`、`CharacterComponent.cpp:773` `ComponentFlagsMatch(rec->m_flags, selection)`）。
- **已实施修复**：按五元键 `(raceID,sexID,baseSection,variationIndex,colorIndex)` 把 live 共享 FACE 行 `m_flags` 写为独立基线值，其它字节不变；`flagDiffsOnSharedKeys` **6,245 → 0**，7 个 selection 通过数与基线逐项相等。
- **H3（WTF/Cache/账号外观缓存）检验结论：尚未执行，待人工实机验证。** 清 WTF/Cache / 新账号的 32/64 对照尚无记录，故 H3 既未被证实也未被证伪。
- **根因判定（限定表述）**：**数据层差异已实证并已消除**（H1-flags 修复在 DBC/门禁/探针三层可复核）；**“修复 flags 后实机花脸消失”的因果闭环尚未取得**，按规则一律写作「待人工实机验证」，不得写成已修复验收。
- **范围外保留**：`live-only` FACE 键 2,518 行未动（修复后 live flags 直方图仍比基线多 1:2,492、9:26 行）；733 个缺失 BLP、经典非 FACE 行与基线仍不同（`classicNonFaceDigest.equal=false`，修复前后 live 摘要不变）；以上均为既有差异。

## 2. 唯一判定口径与复用边界

- `scripts/r45_face_flags_probe.py`：`face_flag_analysis(live_raw, baseline_raw)` 是 flags 的唯一判定口径（直方图、迁移表、7 个 selection 通过数、共享键其它字段差异、经典非 FACE 摘要）。
- `scripts/r45_face_flags_gate.py`：`evaluate()` 调用同一口径；只判共享 FACE 键的 flags / 贴图名 / selection 分布，**排除 row id 与两侧总行数**（实测共享 12,957 键的 id 全部不同、总行数 334,758 vs 42,354）。
- `scripts/r45_apply_face_flags.py`：`compute_patched_dbc()` 是纯函数，只写 live 共享 FACE 行偏移 `+0x1C` 的 uint32；`replace_member()` 在传入的 storm 对象上自注册 `SFileRemoveFile`，走 `RemoveFile → CreateFile → Write → Finish → Flush`；**未改**共享 `client/scripts/mpq_tool.py`。
- 三脚本均用 `importlib.util.spec_from_file_location` 按路径复用 r44 的 `archive_list/Arc/parse_charsections/row_key/face_rows`；未复制第二份 DBC 解析/归档排序。

## 3. flags 分布与迁移（修复前，只读快照）

产物：`artifacts/r45_face_flags_probe.json`（`generatedAt=2026-12-26T12:27:31+08:00`，`verdict=red`，由 S1 探针 `--out` 落盘，未手写）。

| 指标 | live（修复前） | 独立基线 |
|---|---:|---:|
| 总行数 | 334,758 | 42,354 |
| 经典十族 FACE 行 | 15,475 | 12,957 |
| 共享 FACE 键 | 12,957 | 12,957 |
| 共享键 flags 差异 | **6,245** | — |
| 共享键贴图名差异 / key 字段差异 | 0 / 0 | — |
| 共享键 row id 不同 | 12,957 | — |

**live 修复前 flags 直方图**：`1:15,327, 3:46, 9:102`。
**独立基线 flags 直方图**：`0:214, 1:6,682, 2:17, 4:174, 5:5,765, 6:29, 8:26, 9:30, 13:20`。

**7 个 selection 通过数（live 修复前 → 基线）**：

| selection | 0 | 1 | 2 | 3 | 4 | 5 | 6 |
|---|---:|---:|---:|---:|---:|---:|---:|
| live（修复前） | 12,881 | **0** | 12,881 | **0** | 12,957 | 12,881 | **0** |
| 独立基线 | 6,682 | 5,765 | 6,699 | 5,794 | 12,957 | 6,913 | 5,968 |
| live（修复后） | 6,682 | 5,765 | 6,699 | 5,794 | 12,957 | 6,913 | 5,968 |

**共享键 flags 迁移表（旧 → 新，修复前）**：`0->1:214, 1->1:6,682, 13->9:20, 2->3:17, 4->1:174, 5->1:5,765, 6->3:29, 8->9:26, 9->9:30`；合计 6,245 行由基线值被改写。修复后全部回到恒等映射 `x->x`。

**经典非 FACE 摘要哈希**（修复前后一致）：live `25e59abd47ec8b41aa678c9d5a3e4f6c72fc39bb137c119389254eb82e96407a`，基线 `1acb3dccb828ce29d567654393008a2ac321cf469b1f766b1ca0631d2ebb2600`，`equal=false`（既有差异，本轮不处理）。

## 4. 根因判定与假设状态

| 假设 | 状态 | 证据 |
|---|---|---|
| A1：32/64 同现 → 共享数据/缓存层 | 采信（用户实机） | r45 回填 `manualA1.inputFlag=both_present`、`verdictHint=data`；H2（64 位独占 C++）不成立，本轮不改 C++/exe |
| H1 贴图名/载荷 | 已排除 | 共享 FACE 键贴图名 0 差异；24,034 个 FACE BLP 中 23,301 同 SHA、0 不同、733 两档同缺 |
| **H1-flags** | **数据层确证并已修复；实机因果待验证** | 6,245 行 flags 差异；selection 1/3/6 修复前为 0、修复后恢复为基线的 5,765/5,794/5,968；门禁 6,245→0 |
| H3 WTF/Cache/账号外观缓存 | **未检验（待人工实机验证）** | 未执行清缓存/新账号对照，无记录。TECH-CHANGE §2 要求“先 H3 后改 MPQ”，本轮 H3 未先做即实施数据修复——如实登记为流程偏差，实机验证时必须补做 |

flags 选择语义的代码位置（只读引用，未改）：`WoW/Common/ComponentCore/ComponentUtils.cpp:15-41`（`ComponentFlagsMatch`）、`:45-59`（`GetSelectionFromContext`）；`WoW/Common/ComponentCore/CharacterComponent.cpp:760-778`（`:773` 参与判定）、`:2444/:2489/:2676`（SetNext/Prev/RandomFace 同条件）。

## 5. 最小修复实现

- 纯函数 `compute_patched_dbc(live_raw, baseline_raw)`：校验 live 记录数 334,758、经典 FACE 15,475、键唯一、共享键无缺失；只对共享 FACE 行把基线 `flags` 写入 live 行偏移 `+0x1C`；行数/键/非 flags 字节不变。
- 写盘前：整包备份到 `D:/Game/ascension-live - 副本/_addon-backups/20261226-r45-face-flags/patch-ZZZZZ.mpq.bak`（768,491,103 B，SHA256=`ce3f0a11…89c3`，与修复前整包指纹一致）；不符预期即停手。
- 写盘：`SFileRemoveFile` → `SFileCreateFile` → `SFileWriteFile` → `SFileFinishFile` → `SFileFlushArchive`；替换后回读成员并校验 SHA、行数、flags 差异、selection 分布；失败/读回不符即用备份覆盖还原（回滚演练见 §7）。不整包重打包。
- 幂等：写盘前 `changedRows==0` 即 `already fixed … no-op (no writes)`，exit 0。
- 护栏：r43 `Interface\FrameXML\UIParent.lua` 成员 SHA256 仍为 `e2b01a24a4f51d4a812bdab9dfbe5d9b86e8f0ca3aba2cbfc23200badf6c0a20`（129,270 B）。
- 范围：共享经典十族 FACE 行 12,957 中改动 6,245 行、其余 6,712 行未变；live-only FACE 键 2,518 行、SKIN 等其它 baseSection、贴图名槽位全部原样。

## 6. 修复前后哈希（SHA256）

| 对象 | 修复前 | 修复后 |
|---|---|---|
| `patch-ZZZZZ.mpq`（768,491,103 B → 787,141,054 B；mtime 12-25 20:45:56 → 12-26 12:31:45） | `ce3f0a11d929010f9d748f038aae7496ef113e6f542e7ccb5a51eb5aa4b089c3` | `85c8ddb52739a96a4e31917a6c38f24aa5873275f07556b8217e8f02124973e7` |
| 生效 `CharSections.dbc` raw（18,649,951 B） | `f782b2324d685646233de0540aadcce17df6ab0d554f736ac1a572424c178cec` | `d2f61defb72763189ef0a0ef445f4ccd07688f8ea246c7ac0e929165f8d781f2` |
| 独立基线 `patch-M.MPQ` raw（4,187,665 B） | `e33f3732f5a85046279de03b77cd94836d5d31f9f159ae9c924bc32bcad56a6e` | 未改 |
| 备份 `patch-ZZZZZ.mpq.bak`（768,491,103 B） | 同 `ce3f0a11…89c3` | 未改 |
| r43 `UIParent.lua` 成员（129,270 B） | `e2b01a24a4f51d4a812bdab9dfbe5d9b86e8f0ca3aba2cbfc23200badf6c0a20` | 未变 |
| r44 冻结 `artifacts/r44_layer_probe.json` | `56abb25175cc2bdb73941849b11fb77fdfb16cc3f8057d1257f7065337cd451f` | 未改 |

修复后重跑探针到日志快照 `logs/teamflow/tf-my3wsmxh-4slxza/r45-face-flags-probe-after.json`（`generatedAt=2026-12-26T12:45:52+08:00`，`verdict=green`）：live 直方图 `0:214, 1:9,174, 2:17, 4:174, 5:5,765, 6:29, 8:26, 9:56, 13:20`，`flagDiffsOnSharedKeys=0`，`migration` 全恒等，`selectionPassEqualsBaseline=true`，`classicNonFaceDigest` 与修复前一致。
（任务夹内 `artifacts/r45_face_flags_probe.json` 保留修复前 `red` 定因快照；`node:test` 的 S1 用例同时钉 red/green 两套快照，按 `verdict` 选对应断言。）

## 7. 红 → 绿命令与 exit 记录

| 步骤 | 命令 | exit | 结果 |
|---|---|---:|---|
| T1 修复前探针 | `python docs/teamflow/20261226-r45-r44-face-data-fix/scripts/r45_face_flags_probe.py` | 0 | 落盘 `artifacts/r45_face_flags_probe.json`，`verdict=red`，`flagDiffs=6245` |
| T2 红门禁 | `python .../r45_face_flags_gate.py --check-live` | **1** | `failures`: flags differ on 6245 shared FACE keys；selection 1/3/6 为 0；快照 `logs/.../r45-gate-before.json` |
| T2 红灯负控（内存翻 1 行） | `python .../r45_face_flags_gate.py --check-live --mutate-one-flag` | **1** | 修复前快照 `logs/.../r45-gate-mutate.json`：6245→6246；不写盘 |
| T3 dry-run（修复前） | `python .../r45_apply_face_flags.py` | 0 | `changedRows=6245`，不写盘（T3 state 记录） |
| T3 执行修复 | `python .../r45_apply_face_flags.py --apply` | 0 | 备份校验通过 → 替换 member → 回读 `d2f61def…`；整包 `85c8ddb5…`；`changedRows=6245`（T3 state 记录） |
| 修复后绿门禁 | `python .../r45_face_flags_gate.py --check-live --json-out logs/teamflow/tf-my3wsmxh-4slxza/r45-gate-after.json` | **0** | `verdict=green totalRows=334758 classicFaceRows=15475 sharedFaceKeys=12957 flagDiffs=0 textureNameDiffs=0 selectionPassEqualsBaseline=True` |
| 修复后负控 | `python .../r45_face_flags_gate.py --check-live --mutate-one-flag` | **1** | 仅内存翻 `(1,0,1,0,0)` recordIndex=26 byteOffset=1088 flags 1→0：`flagDiffs=1`，FAIL |
| 修复后 dry-run | `python .../r45_apply_face_flags.py` | 0 | `changedRows=0 unchangedRows=12957`，`already fixed … no-op (no writes)` |
| 修复后幂等 --apply | `python .../r45_apply_face_flags.py --apply` | 0 | `already fixed … no-op (no writes)`；整包 SHA 仍 `85c8ddb5…73e7` |
| 修复后探针快照 | `python .../r45_face_flags_probe.py --out logs/teamflow/tf-my3wsmxh-4slxza/r45-face-flags-probe-after.json` | 0 | `verdict=green flagDiffs=0`；selectionLive 与基线全等 |
| T5 门禁自检（红/绿/负控） | `python logs/teamflow/tf-my3wsmxh-4slxza/scripts/r45_gate_selfcheck.py` | 0 | `before: red flagDiffs=6245 → in-memory repaired(6245 rows): ok=True flagDiffs=0 → mutate: ok=False flagDiffs=1`。修复后 live 已绿，脚本改从整包备份读取修复前 raw |
| T5 修复器契约/回滚演练 | `python logs/teamflow/tf-my3wsmxh-4slxza/scripts/check_r45_apply_contract.py` | 0 | `changedRows=6245`、`diffBytes=6245 allowedFlagBytes=24980 outside=0`、幂等、4 类 ValueError；注入替换失败后 `rollback OK: restored archive sha256=ce3f0a11…` |
| T4 红绿夹具 | `node --test Tools/__tests__/r45_face_data_fix.test.mjs` | 0 | 6 tests / 6 pass / 0 fail（约 41.6 s） |
| r44 冻结夹具 | `node --test Tools/__tests__/r44_original_races_face.test.mjs` | 0 | 7 pass / 1 skip / 0 fail |
| 回归 floor 全量 | `node --test "Tools/__tests__/*.test.mjs"` | （输出经管道截尾，未取 exit） | 132 tests / 129 pass / 2 fail / 1 skip；2 fail 为 TC 已登记的既有 whitelist 累计 diff 断言（`r22_sky_contract.test.mjs` 1 条、`r24_body_shape_contract.test.mjs` 1 条），与本单无关 |
| 语法 | `python -m py_compile <r45 三脚本>` | 0 | — |
| 注释预算 | `node Tools/comment_budget.mjs` | 0 | `comment_budget: OK, 344 grandfathered files` |
| 空白检查 | `git diff --check` | 0 | 仅既有 memory.md LF→CRLF 提示 |

说明：`--mutate-one-flag` 的负控计数随基线状态不同：修复前在 6,245 行差异上再翻 1 行得到 6,246；修复后为 1。二者都使门禁 exit 1 且不写盘。

## 8. 自动化验证内容（`Tools/__tests__/r45_face_data_fix.test.mjs`，6 用例）

1. S1 探针产物钉桩：live/baseline 计数、直方图、selection、迁移表、非 FACE 摘要；按 `verdict` 选择 red 或 green 快照；直方图合计=各行数。
2. r44 探针重算：`r44_layer_probe.json` 冻结 SHA=`56abb251…` 且 `verdictHint=unknown/inputFlag=pending/flagDiffs=6245` 不变；`artifacts/r45_layer_probe.json` 为 `verdictHint=data`、`manualA1.inputFlag=both_present`、`independentBaseline.flagDiffsOnSharedKeys=0`、贴图名 0 差异。
3. S2 门禁：live 实际 exit 0 绿；`--mutate-one-flag` exit 1 且失败原因为 `flags differ from baseline on 1 shared FACE keys`；无 `--check-live` 为用法错误 exit 2。
4. S3 dry-run 默认：exit 0、不创建备份目录、整包字节/size/mtime 不变，并断言 live 为修复后 SHA `85c8ddb5…`；已修则 no-op。
5. r43 `UIParent.lua` 成员（自 MPQ 提取）SHA/大小及 r43 两个 artifact 哈希不变。
6. 共享 `client/scripts/mpq_tool.py` 无 tracked 改动；r44 任务夹无 tracked 修改。

## 9. 人工实机清单（逐项未回填 = 待人工实机验证）

| # | 步骤 | 状态 |
|---|---|---|
| 1 | 关闭客户端并确认 Data 与 32/64 exe 状态；记录 exe path/mtime/SHA | 待人工实机验证 |
| 2 | 备份 WTF/Cache 后做**空缓存（或新账号）** 32/64 对照，记录花脸是否消失（H3 检验） | 待人工实机验证 |
| 3 | CoA32.exe 进角色创建/自定义外观，原十族 5 族 + 人类/亡灵对照截图 | 待人工实机验证 |
| 4 | CoA64.exe 同机位重复第 3 步 | 待人工实机验证 |
| 5 | 新种族（自定义种族）在 32/64 各 1 张，确认未回退 | 待人工实机验证 |
| 6 | 世界内/理发店/收藏预览各 1 次；≥5 次创建/切换不崩；`gx.log`/`Error.txt` 无新增 Error | 待人工实机验证 |

回滚预案：关客户端，将备份 `D:/Game/ascension-live - 副本/_addon-backups/20261226-r45-face-flags/patch-ZZZZZ.mpq.bak` 覆盖回 `Data/patch-ZZZZZ.mpq`，核对 SHA256=`ce3f0a11…89c3`。若实机仍花脸或 H3 为真，按 TECH-CHANGE §7 回滚或只记录配置修复，不转向改贴图/源码。

## 10. 交付文件清单

- `scripts/r45_face_flags_probe.py`（S1，只读探针 + 唯一判定口径）
- `scripts/r45_face_flags_gate.py`（S2，只读红绿门禁 + 内存负控）
- `scripts/r45_apply_face_flags.py`（S3，默认 dry-run 的最小修复器）
- `artifacts/r45_face_flags_probe.json`（修复前 red 定因快照）
- `artifacts/r45_layer_probe.json`（r44 探针在 r45 的回填产物，修复后重跑 `flagDiffs 6245→0`、`verdictHint=data`）
- `Tools/__tests__/r45_face_data_fix.test.mjs`（T4 夹具）
- `docs/teamflow/memory.md`（仅更新 r45 行）
- 未写 `QA-REPORT.md` / `ACCEPTANCE.md`；未改 `AGENTS.md`。

## 11. 遗留与未决

- H3 清缓存对照未执行（人工），因果闭环未完成；根因目前只到“数据层已确证并已消除差异”。
- 733 缺失 BLP（431 可达行，其中 63 行 live-only）与 2,518 个 live-only FACE 键为既有缺口，未纳入本轮。
- 经典非 FACE 行与独立基线仍存在差异（摘要不等），未纳入本轮。
- 实机截图（新态）与实机回填尚未提供。

## 12. QA 返修（D1，P2 · r44 夹具 live 模式）

- **确认**：修复前 `R44_LIVE_MPQ=1 node --test Tools/__tests__/r44_original_races_face.test.mjs` exit 1（7 pass / 1 fail），`r44_original_races_face.test.mjs:406` 报 `effective CharSections.dbc SHA256 drifted`：期望 `f782b232…8cec`、实际 `d2f61def…81f2`。根因为 r45 只改写共享 FACE 行 `+0x1C` 的 m_flags 后 live DBC 快照变化，夹具仍只接受修复前旧快照。
- **复核 QA 附注**：QA 称“放开 SHA 后 `:412` 旧 flags 断言也会失败”未复现——用 r44 解析器实测 live 当前与独立基线的 11 个固定 FACE 键 flags 均仍为 1，row id/贴图名/BLP 均未变；返修后 8/8 全绿。
- **修复**：`Tools/__tests__/r44_original_races_face.test.mjs` 新增 `DBC_LIVE_POST_R45`（`patch-ZZZZZ.mpq` / `d2f61def…81f2`），group 7 按实测 DBC SHA 在修复前 `DBC_LIVE` 与修复后快照二选一，再校验 provider、row id、flags、贴图名与 BLP 哈希；group 2 对冻结 r44 artifact 的旧快照 pin、默认模式与 r44 冻结证据均未改。
- **返修验证**：`R44_LIVE_MPQ=1` 跑 r44 夹具 exit 0（8/8）；r44 默认模式 exit 0（7 pass / 1 skip）；`node --test Tools/__tests__/r45_face_data_fix.test.mjs` exit 0（6/6）；`node Tools/comment_budget.mjs` exit 0；`git diff --check` exit 0（仅既有 memory.md LF/CRLF 提示）。r44 冻结 artifact `r44_layer_probe.json` SHA256 仍 `56abb251…`。
- **未变**：未再写 MPQ、未改 C++/exe/Lua/共享 mpq_tool.py；人工实机项仍全部待人工实机验证（§9）。
