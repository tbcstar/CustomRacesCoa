# r45 验收报告 · 原十族花脸数据面 flags 最小修复

> 阶段：acceptance（验收负责人）｜分支：CoA64（未提交）｜任务夹：docs/teamflow/20261226-r45-r44-face-data-fix/
> 契约来源：本需求为 tech 驱动（任务夹无 PRD.md），验收准则取自 TECH-CHANGE.md §5 用户可见恢复项、§6 回归与验证计划、§4 范围与 §0 目标，并对照用户原始诉求「是 64 位客户端原因吗？原十族脸部花屏/异常」。基线依赖：docs/teamflow/20261226-r44-original-races-face/。

## 1. 结论

**⚠️ 有条件通过。** 自动化与数据面交付成立：S1/S2/S3 三脚本按架构蓝图实现并复用 r44 解析器、单一判定口径，无重复实现；门禁 `--check-live` 由修复前红（6,245 行 flags 差）转绿（0），修复只改 `patch-ZZZZZ.mpq` 内 `CharSections.dbc` 共享 FACE 行的 `m_flags`，整包备份可回滚，r43 UIParent 成员哈希不变；QA 复验通过（开放 P0–P2 缺陷 0，D1 已关闭）。**条件**：实机因果闭环未完成——H3 清缓存对照未做，32/64 原十族新截图与「花脸是否恢复」未回填，TECHNICAL §9 全部为「待人工实机验证」。在此之前只能表述为「数据层 flags 差异已消除并验证」，**不得宣称花脸已修复**。

## 2. 验收项逐条核对

| # | 验收项（出处） | 结果 | 证据 / 说明 |
|---|---|---|---|
| 1 | S1 只读定因探针：复用 r44 解析器、输出 flags 分布/迁移/selection、落盘（T1、§3） | ✅ 通过 | 探针产物 `artifacts/r45_face_flags_probe.json`（修复前 red 快照）仍为 `verdict=red`、live raw `f782b232…8cec`、`flagDiffs=6245`；r44 解析器经 importlib 复用，无第二份 DBC 解析/归档排序（QA §3） |
| 2 | S2 红绿门禁：只看共享 FACE 五元键 flags，不比 row id、不比总行数；修复前红→修复后绿；内存负控（T2、§6） | ✅ 通过 | 本轮自跑 `r45_face_flags_gate.py --check-live --json-out logs/.../accept-gate.json` → exit 0，`verdict=green totalRows=334758 classicFaceRows=15475 sharedFaceKeys=12957 flagDiffs=0 textureNameDiffs=0 selectionPassEqualsBaseline=True`；负控 `--mutate-one-flag` exit 1（flagDiffs=1，不写盘）、门禁自检与独立重算见 QA §5 #5/#7/#8 |
| 3 | S3 最小修复器：默认 dry-run、--apply 才写、整包备份、失败回滚、幂等（T3、§3/§7） | ✅ 通过 | 本轮自跑哈希核对：live 整包 `85C8DDB5…73E7`，备份 `CE3F0A11…89C3`（=`PRE_APPLY_ARCHIVE_SHA`）；live DBC `d2f61def…81f2`，r43 UIParent `e2b01a24…0a20` 不变；apply 默认为幂等 no-op（changedRows=0）；独立重算：差异 6,245 字节全部落在 flags 槽内、窗口外 0、非 FACE 行逐字节相同；回滚演练 PASS（QA §5 #6/#9、§5.1） |
| 4 | 红→绿夹具与证据钉桩；回归 floor 不回退（T4、§6） | ✅ 通过 | 本轮自跑 `node --test Tools/__tests__/r45_face_data_fix.test.mjs` → exit 0，6 tests / 6 pass / 0 fail；r44 默认 7 pass/1 skip、live MPQ 模式 8/8（D1 关闭，QA §5 #1/#2）；全量 node 132 tests/129 pass/2 既有白名单红(r22/r24)/1 skip；`comment_budget` OK、`git diff --check` 无错（QA §5 #10–#14） |
| 5 | 用户可见恢复项（§5 唯一）：原十族可选脸集合恢复为独立基线分布 | ✅ 数据层通过；实机未验证 | 共享 FACE 键 flags 逐行等于独立基线（12957/12957，差异 0），selection 1/3/6 从 0 恢复为 5,765/5,794/5,968，0/2/5 恢复 6,682/6,699/6,913；独立基线 `e33f3732…6a6e`；r45_layer_probe 已重跑回填 `verdictHint=data`、`manualA1.inputFlag=both_present`、`independentBaseline.flagDiffsOnSharedKeys=0` |
| 6 | S4 实机因果闭环：H3 清缓存对照、32/64 原十族截图、新种族、世界内/理发店/收藏预览、gx.log、≥5 次切换（§0/§6） | ⏳ 未完成（人工，验收条件） | 本轮未启动 CoA32/CoA64 GUI；TECHNICAL §9 六项全部「待人工实机验证」；H3 未先做即改 MPQ 已如实登记为流程偏差（TECHNICAL §4） |
| 7 | 范围受控与仓库卫生（§4） | ✅ 通过 | 本轮自跑 `git diff --name-only HEAD -- WoW CoA Engine` 为空（C++/shader/exe 0 改动）；`git status -uall` 21 项，仅 memory.md + r44/r45 文档/脚本/测试 + 输入截图，无依赖/构建产物；r44 任务夹与冻结 artifacts 未改；`client/scripts/mpq_tool.py` 未扩面 |
| 8 | 架构一致性（强制质量门） | ✅ 通过 | 三脚本有 `face_flag_analysis` 唯一 flags 口径、`evaluate()` 复用、`compute_patched_dbc` 纯函数；`SFileRemoveFile` 仅在 apply 自持 storm 对象上注册，Remove→Create→Write→Finish；无重复 DBC 解析/归档排序，无适配漂移或破坏既有结构（QA §3 + 蓝图对照） |

### 2.1 本轮自跑与引用 QA 的边界

- **本轮自跑**：`r45_face_flags_gate.py --check-live`（exit 0，字段见 #2）；`node --test Tools/__tests__/r45_face_data_fix.test.mjs`（exit 0，6/6）；读取 `artifacts/r45_layer_probe.json` 与 `artifacts/r45_face_flags_probe.json` 关键字段；`Get-FileHash` 核对 live 整包/备份；`git diff --name-only HEAD -- WoW CoA Engine` 与 `git status -uall`。
- **引用 QA-REPORT 未重跑**：独立重算、apply 纯函数/回滚演练、门禁负控自检、r44 live 模式夹具、全量 node 套件与 comment_budget（按验收指令不重跑 QA 全量套件，数值取自 QA-REPORT §5）。

## 3. 遗留 / 非阻断观察（交人工）

1. **验收条件（必须先做）**：人工按 TECHNICAL §9 执行——备份 WTF/Cache 后做空缓存 32/64 对照（H3 判别），再以 CoA32.exe / CoA64.exe 各自进角色创建，回填原十族 5 族+人类/亡灵新截图、新种族各 1 张、世界内/理发店/收藏预览各 1 次、≥5 次创建/切换无崩、gx.log/Error.txt 无新增 Error。
2. **条件回填后的处置**：① 花脸消失且 32/64 一致 → H1-flags 实机闭环成立，可改判 ✅ 通过并关闭实机项；② 仍花脸 → H1-flags 因果不成立，按 §7 用备份回滚（核对整包 SHA256=`ce3f0a11…89c3`）并回澄清，不得转向改贴图/源码；③ 清缓存后消失 → H3 为真，同样回滚 MPQ 并只记配置修复。
3. **流程偏差登记**：TECH-CHANGE §2 要求先 H3 后改 MPQ，实际先实施数据修复；已完成整包备份可回滚，实机验证时必须补做 H3 对照并如实记录。
4. **既有非目标（不在本轮修）**：733 个缺失 BLP（431 可达行，63 live-only）、2,518 个 live-only FACE 键、7 个 selection 通过数中 live-only 键差异；属既有缺口，另立数据任务。
5. **P3 观察（QA §6）**：探针默认 `--out` 会覆盖修复前 red 快照（建议后续带 `--out` 到 logs）；`.gitignore` 的 `artifacts/` 规则使两个证据 JSON 不进提交，干净 checkout 上 r45 夹具 test 2 可能因缺 `r45_layer_probe.json` 失败——既有仓库约定，非 r45 引入，提交交付物时需人工决定 force-add 或调整证据路径。

## 4. 验收结论

自动化范围与架构质量均通过，无开放 P0–P2 缺陷；因实机因果闭环（H3 对照、32/64 原十族新截图）未回填，判定为有条件通过：数据层 flags 差异已消除并验证，用户在游戏内肉眼可见的「花脸恢复」仍待人工实机确认。

验收结论：⚠️ 有条件通过