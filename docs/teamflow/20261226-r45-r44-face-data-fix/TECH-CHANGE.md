# r45 技术变更单 · 原十族花脸数据面定因与最小修复

> 类型：tech-driven rework（不改写 r44 PRD 功能 AC；仅 §5 登记唯一用户可见恢复项）｜阶段：tech｜分支：CoA64 @ a96bccca｜产物夹：docs/teamflow/20261226-r45-r44-face-data-fix/
> 基线依赖：docs/teamflow/20261226-r44-original-races-face/TECHNICAL.md、TECH-CHANGE.md。取代：无（r44 的 `verdictHint=unknown` 仅由本单 A1 实机回填为 data；r44 夹、artifacts 与历史 AC 均不修改）。
> 输入：用户 A1 实机对照结论——CoA32.exe 与 CoA64.exe 在原十族角色创建/自定义外观界面同样花脸（both_present）。

## 0. 目标（一句）
以 A1=both_present（32/64 同现→共享数据/缓存层）回填探针，沿 H1-flags（共享 FACE 行 6,245 行 flags 差异）或 H3（WTF/Cache/账号外观缓存）定因，只在命中的共享层做可回滚的最小修复并先红后绿，使 32/64 原十族脸部恢复、新种族与 r43 既有行为零回退。

## 1. 已确认事实（可复查）
- A1：32/64 同现 → H2（64 位独占 C++/渲染回归）不成立；本轮不改任何 C++ 源码，不重建 exe。
- 探针回填（本阶段已执行，只读客户端）：`python docs/teamflow/20261226-r44-original-races-face/scripts/r44_layer_probe.py --data-dir "D:/Game/ascension-live - 副本/Data" --out docs/teamflow/20261226-r45-r44-face-data-fix/artifacts/r45_layer_probe.json --independent-baseline-data-dir "D:/Game/ascension-live/Data" --a1-result both_present` → exit 0，`verdictHint="data"`、`manualA1.inputFlag/status="both_present"`、97 archives、`liveDbcProvider=patch-ZZZZZ.mpq`。r44 夹与其 `r44_layer_probe.json`（unknown）保持冻结，不覆盖。
- 现状指纹：`patch-ZZZZZ.mpq` 768,491,103 B / mtime 2026-12-25 20:45:56 / SHA256 `ce3f0a11d929010f9d748f038aae7496ef113e6f542e7ccb5a51eb5aa4b089c3`（=r43 改后值，之后未再改）；生效 `CharSections.dbc` raw 18,649,951 B / SHA256 `f782b2324d685646233de0540aadcce17df6ab0d554f736ac1a572424c178cec`；独立基线 `D:/Game/ascension-live/Data` 的 patch-M.MPQ raw 4,187,665 B / SHA256 `e33f3732f5a85046279de03b77cd94836d5d31f9f159ae9c924bc32bcad56a6e`。
- H1 贴图名/载荷子项已排除：原十族 FACE 键 12,957（raceID 1..11, sex 0/1, baseSection=1）两侧共享且贴图名 0 差异；24,034 个 FACE BLP 名中 23,301 同 SHA、0 不同、733 两档同缺（既有缺口）；相对上一档 patch-ZEZZI 原十族 FACE 0 行变化。
- H1-flags 子项未排除：共享 12,957 行中 **6,245 行 `m_flags` 不同**；老→现迁移：5→1 5765、1→1 6682、0→1 214、4→1 174、6→3 29、13→9 20、9→9 30、8→9 26、2→3 17。7 个 selection 通过数（老→现）：0: 6682→12881、1: 5765→0、2: 6699→12881、3: 5794→0、4: 12957→12957、5: 6913→12881、6: 5968→0。
- flags 参与 FACE 选取：`WoW/Common/ComponentCore/ComponentUtils.cpp:15-41` `ComponentFlagsMatch`；`WoW/Common/ComponentCore/CharacterComponent.cpp:760-778`（:773 `ComponentFlagsMatch(rec->m_flags, selection)`）`GetNumFacesForSkin`，`:2444/:2489/:2676` SetNext/Prev/RandomFace 同条件；selection 由 `GetSelectionFromContext`（`ComponentUtils.cpp:45-59`）决定。→ 现档 selection 1/3/6 全 0，可选脸集合被整体改写，是首要可证伪线索（尚未实机证实为根因）。
- H3 未检验：32/64 共用同一 Data 与 WTF/Cache；清缓存/新账号后是否消失尚无记录。
- 733 缺失 BLP（431 可达行，其中 63 行 live-only）、2,518 个 live-only FACE 键：既有差异，不在本轮修复范围。

## 2. 根因假设与定因门（按序执行，证伪即回退并转下一项）
| # | 假设 | 判别（红/绿） | 证伪后动作 |
|---|---|---|---|
| H1-flags（主） | 共享 FACE 行 flags 被改写致可选脸集合错乱 | 仅恢复 flags 后 32/64 原十族脸恢复且 selection 1/3/6 恢复；不恢复则仍花脸 | 回滚 DBC，不再改其它行 |
| H3（先查、零改动） | WTF/Cache/账号外观缓存 | 备份 WTF/Cache 后空缓存（或新账号）启动 32/64，花脸消失→H3 | 清缓存后仍现→H3 伪，转 H1-flags |
- 顺序：先做 H3 的无损清缓存对照（人工，记操作与截图）；H3 伪且 H1-flags 具备可测条件后才允许改 MPQ。H3 为真→不改 DBC，交付根因与配置修复；二者皆伪→回滚并保留证据回澄清，不猜。

## 3. 技术方案（数据面最小修复）
- **S1 定因脚本（dev 新增，只读）**：`scripts/r45_face_flags_probe.py` 经 StormLib 读生效链的 CharSections.dbc 与独立基线 patch-M，按 `(raceID,sexID,baseSection,variationIndex,colorIndex)` 对共享 FACE 键输出 old/new flags 分布、7 个 selection 通过数、非 FACE/自定义种族行哈希；钉住 §1 数字。
- **S2 红夹具先写（dev）**：`scripts/r45_face_flags_gate.py --check-live` 对修复前生效 DBC 必 exit 1（6,245 行 flags 差、selection 1/3/6=0）；修复后 exit 0（共享 FACE flags 与基线逐行相等、行数/贴图名/其它字段 0 差异、selection 分布=基线）；自检负控（翻 1 行→exit 1）。`Tools/__tests__/r45_face_data_fix.test.mjs` 钉 r45 探针证据（verdictHint=data / inputFlag=both_present / independentBaseline.flagDiffsOnSharedKeys 修复前 6,245、修复后 0）与门禁红→绿记录。
- **S3 最小修复（仅 H1-flags 命中后，dev）**：
  1. 关游戏；整包备份 `patch-ZZZZZ.mpq` 到 `D:/Game/ascension-live - 副本/_addon-backups/<date>-r45-face-flags/patch-ZZZZZ.mpq.bak`，记 size/mtime/SHA256，校验与 §1 指纹一致。
  2. 只改 `patch-ZZZZZ.mpq` 成员 `DBFilesClient\CharSections.dbc` 中共享 FACE 键的 `m_flags`（偏移 +0x1C，40B/行）＝独立基线值；不删/增行，不改 textureName 槽位、不改 SKIN/其它 baseSection、不改 live-only 2,518 键、不改自定义种族行；raw 行数保持 15,475。
  3. 用仓库 StormLib（`D:/DSH-source/CoA-Client/build-stormlib/Release/StormLib.dll`）替换该成员写回（`SFileRemoveFile`→`SFileCreateFile` 或等价 replace，沿用 r43 写法与幂等检测）；脚本 `scripts/r45_apply_face_flags.py` 默认 dry-run，`--apply` 才写，已修则幂等 no-op；写失败即还原备份并停手，不改走整包重打包路线。
  4. 回读校验：从 MPQ 重读生效 DBC，SHA256=脚本输出；S2 门禁 exit 0；重跑 r44 探针命令行（输出到 `artifacts/r45_layer_probe.json`）得 `independentBaseline.flagDiffsOnSharedKeys=0`、`verdictHint=data`；`Interface\FrameXML\UIParent.lua` 成员 SHA256 仍 `e2b01a24a4f51d4a812bdab9dfbe5d9b86e8f0ca3aba2cbfc23200badf6c0a20`（r43 未动）。
- **S4 因果闭环（人工实机，待回填）**：修复后 32/64 各进角色创建核对原十族 5 族+人类/亡灵对照；新种族各 1 张；≥5 次创建/切换无崩溃；gx.log/Error.txt 无新增 Error；旧态截图（已有）vs 新态截图对照。未回填一律写「待人工实机验证」。

## 4. 影响范围
- 数据（仅客户端，不入 git）：`D:/Game/ascension-live - 副本/Data/patch-ZZZZZ.mpq` 的 `DBFilesClient\CharSections.dbc` 成员（仅 m_flags）；整包备份在 `_addon-backups/<date>-r45-face-flags/`。仓库 C++/shader/CMake：0 改动。
- 仓库新增/修改：`docs/teamflow/20261226-r45-r44-face-data-fix/`（TECH-CHANGE.md、TECHNICAL.md、QA-REPORT.md、ACCEPTANCE.md、scripts/r45_*.py、artifacts/*）；`Tools/__tests__/r45_face_data_fix.test.mjs`（新增）；`docs/teamflow/memory.md`（r45 行）。
- 禁改：r44 任务夹与其 artifacts（只读冻结；`Tools/__tests__/r44_original_races_face.test.mjs` 继续 pin unknown，不改其断言）；r43 的 UIParent.lua 守卫；patch-B.MPQ；默认 cvar/API/分辨率/画质；AGENTS.md（除托管区）；新增 C++/依赖；`Data\` 其它 MPQ/DBC/BLP。

## 5. 行为兼容影响
- 用户可见恢复项（唯一）：原十族在角色创建/自定义外观中可选脸集合恢复为独立老客户端分布（selection 1/3/6：0→5,765/5,794/5,968；0/2/5：12,881→6,682/6,699/6,913）。这是把被改写的 flags 还原，不新增功能、不改历史 AC。
- 非目标：新种族/Retail compositor（不读 legacy CharSections）0 改动；733 缺失 BLP 与 live-only 键不修；不改脸贴图名/内容；不改 64 位 exe。

## 6. 回归与验证计划（先红后绿）
- 红（修复前，dev 实跑记 exit）：S2 门禁 `--check-live` exit 1（6,245 行）；r45 测试红态（预期失败）与门禁红输出落盘。
- 绿（修复后）：S2 门禁 exit 0；`node --test "Tools/__tests__/r45_*.test.mjs"` exit 0；探针重跑 exit 0 且 `flagDiffsOnSharedKeys=0`、`verdictHint=data`；`node --test "Tools/__tests__/r44_*.test.mjs"` exit 0（沿用冻结 r44 证据）；r43 守卫成员 SHA256 不变；`node Tools/comment_budget.mjs` exit 0；`git diff --check` exit 0（仅既有 memory.md LF/CRLF 提示亦可）。
- 回归 floor：`node --test "Tools/__tests__/*.test.mjs"` 不新增红（既有红：r22_sky_contract 与 r24_body_shape_contract 的 whitelist 累计 diff 断言；r44 组 1 skip；以本单基线实跑为准，不得回退）。无源码改动故不跑 Wow/CoATests 构建；若 dev 改了源码即越界。
- verifyScripts 见 state extra（与本节同列）。
- 实机清单（≤6 步，全部待人工）：①关游戏；②CoA32.exe 进角色创建，原十族 5 族+人类/亡灵对照截图；③CoA64.exe 同机位重复；④新种族各 1 张；⑤世界内/理发店/收藏预览各 1 次；⑥≥5 次创建/切换无崩，gx.log/Error.txt 无新增 Error。回填前=未过。

## 7. 风险与回滚
- 改 MPQ 后读不出/崩溃：只替换一个成员且保留整包备份；失败=关游戏，把 `.bak` 放回 `Data/patch-ZZZZZ.mpq`，核对 SHA256=`ce3f0a11...`，重跑 r44 夹具/探针证明回到旧态。
- patch-ZZZZZ 含 r43 Lua 与 r41 等历史补丁：禁止重新生成/压缩整包；替换成员失败或 SHA 与预期不符立即回滚，不覆盖备份。
- 仅改 flags 仍花脸（H1-flags 伪）：回滚到备份并如实记录，不转向改贴图/源码/其它行；回澄清。
- 733 既有缺失 BLP 可能在选到高索引时仍缺图：属既有缺口，登记后续数据任务，不混入本单。
- H3 若为真：不改 MPQ，仅记录清缓存步骤与证据，避免把缓存问题误记为数据修复。

## 8. 假设与待澄清
1. A1=both_present 按用户实机结论采信（无逐族新截图落盘）；探针只固化 verdictHint=data，不代表 flags 已实证为根因。
2. 独立基线 `D:/Game/ascension-live/Data` 的 patch-M（老 32 位安装，非冻结纯净 stock）作为「已知良好 flags」来源；若维护者有更新权威基线，替换后重跑 S1，计数变化则按新基线重定。
3. 是否允许改客户端 Data/MPQ：任务已授权「改 DBC/MPQ 前先备份」，默认只改 patch-ZZZZZ 的一个成员；若用户拒绝落盘，只交离线红绿证据与补丁文件。
4. 733 缺失 BLP / 63 live-only 缺失行 / 2,518 live-only FACE 键是否本轮修：默认不修（既有、非回归）；要修则另立数据任务。
5. H3 清缓存对照需人工操作；若用户不做，则仅当 H1-flags 的恢复-复现闭环成立才可写「根因=flags」，否则保留为「高度疑似」。
6. MPQ 成员替换的实现方式（SFileRemoveFile→SFileCreateFile vs 等价 replace）属实现细节，dev 可选；若 StormLib 替换写失败即回滚停手，不改换整包重建路线。

## 9. 交付物（dev/QA/验收写回本夹）
- TECHNICAL.md：定因结论（H3 检验、flags 分布、恢复前后 32/64 实机证据）、改动文件/哈希、命令与 exit。QA-REPORT.md / ACCEPTANCE.md 按 §6 逐条实跑；未回填实机项标「待人工实机验证」。
