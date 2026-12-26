# r44 技术交付 · 原十族脸部错乱定因（T5 回填）

> 阶段：dev-dt-5（交付自检）｜分支：CoA64 @ a96bccca5e25bfd689a3490fe14aa59982df9655｜产物夹：docs/teamflow/20261226-r44-original-races-face/
> 契约来源：TECH-CHANGE.md（SHA256 AB91C81E2252E62D6BFF0A14AA6C2BA0F0BA68D796F99083754AD7ECBF5DF276）。本文件只记录已核实的事实；未完成的实机项一律标『待人工实机验证』。

## 1. 结论（一句话）
**层尚未判定，因此当前既不能写『是 64 位客户端导致』，也不能写『已修复』。** 离线数据探针对上一档基线只证明「patch-ZZZZZ 未引入原十族 FACE 回归」；本轮再加入独立 32 位老客户端 `D:/Game/ascension-live`（Ascension.exe 2026-09-29、12-21 的 64 档 Data）作为已知良好数据基线：12,957 个共享 FACE 键的贴图名 0 差异；24,034 个 FACE BLP 名中 23,301 个 SHA256 与老客户端一致、0 个不同、733 个两侧同样缺失。因此 **H1 的「贴图名 / BLP 载荷被改错」子项可以排除**；但同一批共享 FACE 行还有 **6,245 行 `flags` 不同**（§3.1/§3.3），而 flags 经源码 `ComponentFlagsMatch` / `GetNumFacesForSkin` 决定哪些脸可选，**H1 的 flags 子项并未排除，不能写『数据层整体排除』**。A1 仍不能替代：32/64 同机位实机对照仍未完成，按 TECH-CHANGE A4，`verdictHint=unknown`，不进入 T2/T3，未改任何 C++/MPQ/默认 cvar/r43 Lua。
- 判层探针证据：`artifacts/r44_layer_probe.json`（`verdictHint: unknown`，`manualA1.inputFlag: pending`；`backup.usable=true` 指向独立老客户端基线，`independentBaseline` 与 `missingFaceTextureAssessment` 为 D2 复核块）。
- 已执行：T1 离线探针（含独立基线）、T4 离线夹具；未执行：T2（前置未满足，未创建 r44_apply_data_fix.py）、T3（前置未满足）、A1 实机对照。

## 2. 定层：32/64 同机位对照表（A1）
同目录 `D:\Game\ascension-live - 副本` 下 CoA32.exe 与 CoA64.exe 共存且共用 Data；两侧均**待人工实机验证**：

| 种族 | CoA32 | CoA64 |
|---|---|---|
| 兽人 | 待人工实机验证 | 待人工实机验证 |
| 矮人 | 待人工实机验证 | 待人工实机验证 |
| 暗夜精灵 | 待人工实机验证 | 待人工实机验证 |
| 牛头人 | 待人工实机验证 | 待人工实机验证 |
| 血精灵 | 待人工实机验证 | 待人工实机验证 |
| 人类(对照) | 待人工实机验证 | 待人工实机验证 |
| 亡灵(对照) | 待人工实机验证 | 待人工实机验证 |

二进制指纹（A1 开始前记录，见 `artifacts/r44_layer_probe.json` 的 `exe[]`）：

| exe | size | mtime | SHA256 |
|---|---|---|---|
| CoA32.exe | 7,694,848 | 2026-09-29 03:49:18 | E7C2A69CB86804EB9E21254B7B45C6A03E532D8B8F94451D9E0855F7535F97C6 |
| CoA64.exe | 20,668,928 | 2026-12-24 17:59:48 | E15BBF3DB911EFA7FFEA0B7A700B7F6CCB78F1516410E2140DC5E63332E216E0 |

A1 操作（与探针 `manualA1.steps` 一致）：关客户端 → 备份 WTF/Cache → 启动 CoA32.exe 进角色创建，按上表 7 行各截一张 → 退出，以同机位/同角色/同外观参数用 CoA64.exe 重复 → 对照。判读：32 同现→数据/缓存层（H1 或 H3）；仅 64 现→64 位代码层（H2）；两者都不成立→停手回澄清。完成后带 `--a1-result both_present|both_normal|only64_present` 重跑探针固化 `verdictHint`。

## 3. 离线数据层证据（H1 检验，已执行）
- 探针：`scripts/r44_layer_probe.py`（只读 StormLib；`--data-dir <Data> --out <json> [--baseline-exclude patch-ZZZZZ.mpq] [--a1-result ...]`）；T1 实跑约 95s、exit 0，产出 `artifacts/r44_layer_probe.json`。
- 按加载顺序共 97 个 archive（排除 patch-ZZZZZ.mpq 的基线链 96 个）。

| 层 | 现状 | 结论 |
|---|---|---|
| 生效 CharSections.dbc | patch-ZZZZZ.mpq：raw 18,649,951B / archive 768,491,103B / mtime 2026-12-25 20:45:56 / SHA256 f782b2324d685646233de0540aadcce17df6ab0d554f736ac1a572424c178cec | — |
| 上一档 CharSections.dbc | patch-ZEZZI.MPQ：raw 33,296,563B / archive 15,808,633B / mtime 2026-11-02 20:59:48 / SHA256 02f09a5ad2878ff1a30423e05b2e9f7f83f513dd8c76e81f80d531ae5c3ba11f | 12-26 备份目录 D:/Game/ascension-live-hd-backup-20261226 仅有 move-log.txt，不可用；此档只用于「上一档→现档」回归比较 |
| 独立已知良好 CharSections.dbc | D:/Game/ascension-live/Data 的 patch-M.MPQ：raw 4,187,665B / SHA256 e33f3732f5a85046279de03b77cd94836d5d31f9f159ae9c924bc32bcad56a6e；配套 Ascension.exe（7,694,848B，SHA256 同 CoA32.exe，2026-09-29） | 32 位老客户端，作为 H1 的独立数据基线 |
| 原十族 FACE 行（raceID 1..11, sex 0/1, baseSection=1） | 15,475 行；相对基线变化 0、缺失键 0、重复 0 | 无回归 |
| FACE 引用 BLP（上一档） | 24,034 个唯一名；相对上一档哈希/大小/来源变化 0；缺失 733 个但上一档同样缺 733（BloodElf 130 / Draenei 354 / Human 84 / Orc 84 / NightElf 42 / Troll 27 / Dwarf 12） | patch-ZZZZZ 未引入回归 |
| FACE 引用 BLP（独立 32 位老客户端） | 共享 24,034 名：23,301 个 SHA256 完全一致、0 个不同、733 个老客户端同样缺失；textureScanErrors=[] | 只证明 FACE 引用贴图名与 BLP 载荷同源；共享 FACE 行的 flags 另有 6,245 行不同（§3.3），H1 的 flags 子项未排除 |
| BLP 生效来源 | patch-Q.MPQ 21,747；patch-CHA.MPQ 1,554；patch-ZZZZZ.mpq 承载 0 | 近期改动档未覆盖任何 FACE 贴图 |
| 原十族全部 baseSection 差异 | 仅 1 行：Human 男 SKIN（baseSection 0, flags 17, var 0, col 0, id 1）由基线三槽全空 → live 填入 `Character\Human\Male\HumanMaleSkin00_00.blp` | 补名，非回归；无行丢失基线贴图 |
| 全表差异（非原十族） | 基线 700,948 行，liveOnly 201、baselineOnly 366,391；基线独有行涉及 72 个 raceID≥12 的自定义种族 | 新种族走 Retail compositor，不读 legacy CharSections |

**判读**：相对上一档零变化只说明 patch-ZZZZZ 未引入原十族 FACE 回归，不能单独排除历史数据错位；独立 32 位老客户端基线补上了「贴图名/载荷」这一半（见 §3.1），但 flags 6,245 行差异仍有选择影响（§3.3）。离线证据仍不能证明 H2——H1（含 flags 子项）/H2/H3 的最终区分依赖 A1 与 §3.3 的后续验证。

### 3.1 独立已知良好基线（D2 复核，2026-12-26 追加）

- 资源：`D:/Game/ascension-live`（与 `ascension-live - 副本` 分开的旧客户端目录，Ascension.exe 7,694,848B / 2026-09-29 / SHA256 与 CoA32.exe 相同 `E7C2A69C…F97C6`，Data 64 档，最新 DBC provider 为 patch-M.MPQ）。
- 运行：`r44_layer_probe.py --data-dir "D:/Game/ascension-live - 副本/Data" --out artifacts/r44_layer_probe.json --independent-baseline-data-dir "D:/Game/ascension-live/Data"`（只读）。证据块：`independentBaseline`、`missingFaceTextureAssessment`；`backup` 现指向这份独立基线（`usable=true`、`kind=independent-stock-era-32bit-client`），原先的上一档比较仍保留在 `dbcBaseline`/`summary`。
- 结果：老客户端 DBC 共 42,354 行，其中原十族 FACE 12,957 行；现档 15,475 个原十族 FACE 键与老客户端 12,957 键**全部共享且贴图名逐槽相同**（`textureNameDiffsOnSharedKeys=0`），现档多出 2,518 个键（老客户端 0 个独有键）。**FACE flags 有 6,245 行不同**（老值 0/2/4/5/6/8/13 → 现 1/3/9），而 flags 会经 `ComponentFlagsMatch` 决定哪些脸可选（`GetNumFacesForSkin` 及 SetNext/Prev/RandomFace，见 §3.3）；贴图名与 BLP 载荷不受影响，但可选脸集合会变。
- FACE BLP：共享 24,034 个名字，老客户端 23,301 个 SHA256 与现档一致、0 个不同、733 个同样缺失（`scanErrors=[]`）。默认脸样本 44 张（22 个 race/sex × Upper/Lower）逐张同哈希；抽查 Orc/Human 的 SKIN 底图均为种族正确的 512×512 调色板贴图（Orc 为绿色皮肤、Human 为浅色皮肤），说明「原十族显示 Human 脸」不是这些数据文件的内容错误。
- 范围声明：这只是**独立数据基线**，不是丢失的 12-26 HD 备份；它只支持「贴图名与 BLP 载荷同源」，不支持「数据层整体排除 H1」（flags 子项见 §3.3），也不替代 A1 实机判层。`verdictHint` 仍为 `unknown`。另：该基线 `.version` 12-25、WTF 12-22、Extensions.dll 12-20，是 12-21 Data 的旧客户端安装，并非冻结的纯净 stock 安装（QA §6.5）。

### 3.2 733 个缺失 FACE BLP 的评估（D2）

- 733 个缺失名由 431 个可达 FACE 行引用（行内任一贴图名缺失即计入）：Human 男 33 / 女 9、Orc 男 21 / 女 49、Dwarf 男 3 / 女 11、NightElf 男 28、Troll 男 9 / 女 6、BloodElf 男 25 / 女 40、Draenei 男 177 / 女 20。`reachableRowsReferencingMissing=431`（按 `variationIndex < FACE 变体数` 且 `colorIndex < SKIN 颜色数` 判定），**不是完全不可达的僵尸行**。按来源拆分：431 行中 **63 行是 live-only 键**（只在现档 15,475 键里，不在老客户端 12,957 共享键中；即现档 2,518 个 live-only 键里有 63 个引用缺失 BLP），另 **368 行是共享键**（老客户端同样引用的 368 行）。两档各自引用缺失 BLP 的行数为现档 431 / 老客户端 368，多出的 63 行全部来自新增的 live-only 键，不是老客户端已有行被改坏。
- 但这些名字在上一档、独立老客户端 32 位数据中同样缺失（733/733），且老客户端 DBC 已引用它们；与本轮任何提交/r36/r39/r41 无关，属既有数据缺口。
- 结论：733 是**既有数据缺口**（用户若把肤色/脸选到高索引组合会出现缺贴图），但默认/低索引原十族 FACE 贴图全部存在且与老客户端同哈希，因此 733 不能解释截图里「所有原十族脸都像 Human」的普遍现象；本轮不修改 MPQ（无用户许可），仅登记为后续数据面候选。

### 3.3 FACE flags 差异对可选脸集合的影响（D3 复核，2026-12-26）

- 结论：共享 FACE 键 12,957 行中 6,245 行 `flags` 与独立老客户端不同，且 **flags 直接决定哪些脸可选**；不能写「flags 不参与 FACE 层选取」。这是一项未被排除的数据面差异（H1 的 flags 子项），本轮未据此下根因结论，也没有改 DBC。
- 源码依据：
  - `WoW/Common/ComponentCore/ComponentUtils.cpp:15-41` `ComponentFlagsMatch(uint32_t flags, COMPONENT_SELECTION selection)`：按 7 个 selection 做位掩码过滤（如 selection 0 = `(flags & 0x1) && !(flags & 0xC)`，selection 1 = `(flags & 0x1) && (flags & 0x14) && !(flags & 0x8)`）。
  - `WoW/Common/ComponentCore/ComponentUtils.cpp:45-58` `GetSelectionFromContext(context, classID)`：context 0→0/1（classID==6→1）、context 1→2/3、context 2→4、context 3→5/6。
  - `WoW/Common/ComponentCore/CharacterComponent.cpp:760-778` `GetNumFacesForSkin`：遍历 variationIndex 取 `ComponentGetSectionsRecord(...CHARTEXTUREVAR_FACE, i, skinID...)`，`if (rec && ComponentFlagsMatch(rec->m_flags, selection)) count++`（:773）。
  - `WoW/Common/ComponentCore/CharacterComponent.cpp:2444`（SetNextFace）、`:2489`（SetPrevFace）、`:2676`（SetRandomFace）在同一条件里要求 `ComponentFlagsMatch(faceRec->m_flags, selection)`；`:2566/:2609/:2699/:2740/:2763` 等皮肤/发色选择同样受 flags 约束。
- 实测（`python logs/teamflow/tf-my3um4vd-gkmqsf/scripts/qa_r44_d2_flag_selection_impact.py`，按上述 7 个 selection 对 12,957 个共享键统计旧/新 flags 通过数）：

| selection | 老客户端通过 | 现档通过 | 翻转 |
|---|---|---|---|
| 0 | 6,682 | 12,881 | 6,199 |
| 1 | 5,765 | 0 | 5,765 |
| 2 | 6,699 | 12,881 | 6,182 |
| 3 | 5,794 | 0 | 5,794 |
| 4 | 12,957 | 12,957 | 0 |
| 5 | 6,913 | 12,881 | 5,968 |
| 6 | 5,968 | 0 | 5,968 |

- flags 迁移分布（`python logs/teamflow/tf-my3um4vd-gkmqsf/scripts/r44_flag_diff_check.py`）：老→现 = 1→1: 6,682；5→1: 5,765；0→1: 214；4→1: 174；6→3: 29；13→9: 20；9→9: 30；8→9: 26；2→3: 17。主导迁移是 5→1：原通过 selection 1/3/6 的 5,765 行被改成通过 selection 0/2/5，直接翻转 6,245 行中 5,765 行的可选性。
- 解读边界：selection 1/3/6 在现档对共享键通过数为 0（对应 `classID==6` 的 context 0/1/3，即 GetSelectionFromContext 的 classID==6 分支）；selection 0/2/5 的可选脸数由 6,682/6,699/6,913 增到 12,881。是否就是用户截图花脸的根因、以及 32 位客户端在同一份 live Data 上是否表现一致，**尚未实机验证**（A1 未做）；在 A1 之前不据此改 DBC、不宣称定因。
- 口径：TECHNICAL 中「与老客户端同源/一致」一律只指**贴图名与 BLP 载荷**；不得再写成整行数据一致，也不得再声称 flags 不参与选取。

## 4. 代码层（H2）核对与二分证据
- **状态：未执行二分，未改代码。** A1 未判出『仅 CoA64 现』，按契约不得动 C++。`git status --porcelain` 无源码改动；`CharacterComponent.cpp` / `ComponentUtils.cpp` / `RetailRace.cpp` 与 HEAD 一致。
- T1 只读核对 r36 c26a7d98（相对 743eebe0）：
  - `WoW/Common/ComponentCore/ComponentUtils.cpp`：仅新增 `ComponentRawIndexValid`（与 Validate 同用改写后的索引，不改写 raw 索引）。
  - `WoW/Common/ComponentCore/RetailRace.cpp`：162 行变更集中在 CollectionFit/头盔/肩甲，不动 `RetailRaceId` / `RetailRaceSectionCount` / `RetailRaceSectionArguments`。
  - `WoW/Common/ComponentCore/CharacterComponent.cpp`：143 行中与 legacy 取脸相关的只有三处新增 `!ComponentRawIndexValid(...)` 闸（`ReplaceExtraSkinTexture`、`ReplaceHairTexture`、`LoadBaseVariation`），以及 Paste*/Coverage alpha 合并、`PasteFromSkin`/`ClearCoverage`、`GeosRenderPrep`；`:1908-1919` 的 Retail 早退与 `:1926-1949` 的 `rec->m_textureName[textureIndex]`→`TextureCacheCreateTexture` 主干未变。
- **若 A1 判 only64_present（H2）**：优先对上述三处 `ComponentRawIndexValid` 闸与覆盖度 hunk 做最小 revert/apply 双向验证，再按需扩到 `ComponentUtils.cpp`/`RetailRace.cpp`。当前无任何二分命中结果可填。

## 5. 根因
**尚未定根因。** H1 中「贴图名 / BLP 载荷改错」已被独立老客户端基线排除（§3.1）；**H1 的 flags 子项（共享 FACE flags 6,245 行不同 → 可选脸集合改变，§3.3）尚未排除**，是新的数据面线索；H2（64 位 C++）待 A1 确认；H3（WTF/Cache/账号外观缓存）未检验；H4 已被用户截图否定。
- 待验证线索（非结论）：用户截图中原十族脸部呈浅色、带 Human 五官的贴图，与 HumanMaleSkin 头部区域一致，而现档默认 FACE BLP 与老客户端同哈希且内容种族正确；问题更可能落在 FACE 层的读取/合成/缓存路径，而不是数据文件。按契约须等 A1 后才动该层。
- 不得据此宣称已修复或归因 64 位。

## 6. 改动文件与哈希（r44 工作区）
| 文件 | 状态 | SHA256 / 说明 |
|---|---|---|
| `docs/teamflow/20261226-r44-original-races-face/TECHNICAL.md` | 本轮更新（D3：修 flags 措辞、补 §3.3 选择影响量化与 63 live-only 披露；D1 仍未关闭） | 本文件 |
| `docs/teamflow/20261226-r44-original-races-face/TECH-CHANGE.md` | 未跟踪、未改 | AB91C81E2252E62D6BFF0A14AA6C2BA0F0BA68D796F99083754AD7ECBF5DF276 |
| `docs/teamflow/20261226-r44-original-races-face/scripts/r44_layer_probe.py` | D2 轮更新（本轮未改：`--baseline-data-dir` 修复、`--independent-baseline-data-dir`、`independentBaseline`、`missingFaceTextureAssessment`） | 0D03DE8599A1567FDACFAFBA754D0C09C7E25AF31243052278BE8A48A2DE8FE2 |
| `docs/teamflow/20261226-r44-original-races-face/artifacts/r44_layer_probe.json` | D2 轮重生成（本轮未改；generatedAt 2026-12-26T11:56:01；上一档字段、独立基线与缺失评估） | 56ABB25175CC2BDB73941849B11FB77FDFB16CC3F8057D1257F7065337CD451F |
| `Tools/__tests__/r44_original_races_face.test.mjs` | D2 轮更新（本轮未改；group 8 钉独立基线、733 评估、verdict 仍 unknown） | 4D23FC2B72416E40C4FC87E8C70E3189BF9A36CC6657A46589AF16B7547214E5 |
| `docs/teamflow/20261226-original-races-face-input/01-orc.png … 05-bloodelf.png` | 未跟踪用户截图输入 | 未改 |
| `docs/teamflow/memory.md` | 已修改（非 T5 写入） | 未改 |

未创建：`docs/teamflow/20261226-r44-original-races-face/scripts/r44_apply_data_fix.py`（T2 条件未满足）。未改：任何 C++/CMake、MPQ/Data、WTF/Cache、r43 Lua 守卫、默认 cvar、AGENTS.md。

## 7. 验证命令与 exit code（T5 自检实跑，2026-12-26）
> 下表是 T5 原记录；D2/D3 修复轮的实跑见 §7.1、§7.2（`r44` 夹具现为 8 tests）。
| 命令 | exit | 结果 |
|---|---|---|
| `node --test "Tools/__tests__/r44_*.test.mjs"` | 0 | 7 tests / 6 pass / 0 fail / 1 skipped（group 7 live 默认 skip） |
| `$env:R44_LIVE_MPQ="1"; node --test "Tools/__tests__/r44_original_races_face.test.mjs"` | 0 | 7 tests / 7 pass / 0 fail（实时 StormLib 复读生效 DBC 与 22 张 BLP，live 组 11,564ms） |
| `node Tools/comment_budget.mjs` | 0 | `comment_budget: OK, 344 grandfathered files` |
| `git diff --check` | 0 | 仅 `docs/teamflow/memory.md` LF→CRLF 提示，无空白错误 |
| `node --test "Tools/__tests__/*.test.mjs"` | 1 | 125 tests / 122 pass / 2 fail / 1 skip；红为历史 whitelist：`Tools/__tests__/r22_sky_contract.test.mjs:46`（BASE e2572e40 起的累计 diff）与 `Tools/__tests__/r24_body_shape_contract.test.mjs:215`（BASE 起的累计 diff，报 `delivered files outside the registered r24 face` 含 AttachFixes.cpp/ItemCollections.cpp 等前序任务文件）——属既有基线红，非 r44 引入 |
| `out/build/x64-Release/bin/CoATests.exe` | 4 | 1149 tests / 4 failed checks：`CoA/Tests/DxvkTest.cpp:92`（Dxvk_UnusableVulkanSkipsTheLoadAndLeavesHdOff）、`CoA/Tests/HotPatchTest.cpp:216`（HotPatch_CapabilityAfterWorldEntry）、`CoA/Tests/RealmDataTest.cpp:27`（RealmData_BuildInfoDefault12340）、`CoA/Tests/StreamlineTest.cpp:111`（Streamline_LoadsTheInterposerBesideDxvkAndWaitsForTheDevice）。四条与 r36 QA-REPORT 记录的既有环境红完全一致（当时 1141 tests 同 4 failed），r44 未改源码 |
| `cmd /c 'call "C:/Program Files/Microsoft Visual Studio/18/Community/VC/Auxiliary/Build/vcvars64.bat" >nul && cmake --build out/build/x64-Release --target CoATests && cmake --build out/build/x64-Release --target Wow'` | 0 | 两个 target 均 `ninja: no work to do.`（无源码改动，增量空跑） |

注：T4 记录的负控（复制证据并翻转 HumanMaleFaceLower00_00.blp sha256 首字符 → group 4 红、exit 1）由 T4 执行，T5 未重复；当前夹具不存在『修复前红、修复后绿』的缺陷态，因为没有任何修复层被触发。

### 7.1 D2 修复轮实跑（2026-12-26，本轮）
| 命令 | exit | 结果 |
|---|---|---|
| `python docs/teamflow/20261226-r44-original-races-face/scripts/r44_layer_probe.py --data-dir "D:/Game/ascension-live - 副本/Data" --out docs/teamflow/20261226-r44-original-races-face/artifacts/r44_layer_probe.json --independent-baseline-data-dir "D:/Game/ascension-live/Data"` | 0 | 重生成证据；`verdictHint=unknown`、`manualA1=pending` 不变；`independentBaseline`: sharedFaceKeys=12,957 / textureNameDiffsOnSharedKeys=0 / sharedFaceTextures=24,034 / sameSha=23,301 / differentSha=0 / missing=733；`missingFaceTextureAssessment`: 431 reachable rows / 733 names |
| `node --test Tools/__tests__/r44_original_races_face.test.mjs` | 0 | 8 tests / 7 pass / 0 fail / 1 skip（live 组默认 skip） |
| `node logs/teamflow/tf-my3um4vd-gkmqsf/scripts/qa_r44_d1_layer_gate.mjs` | 1 | `r44 layer undetermined: verdictHint=unknown a1=pending`（D1 仍开放，真实缺陷） |
| `node logs/teamflow/tf-my3um4vd-gkmqsf/scripts/qa_r44_d2_h1_evidence_gate.mjs` | 0 | `H1 exclusion now grounded: knownGood=true verdict=unknown missing=733`（修复前 exit 1） |
| `node Tools/comment_budget.mjs` | 0 | `comment_budget: OK, 344 grandfathered files` |
| `git diff --check` | 0 | 仅既有 `docs/teamflow/memory.md` LF→CRLF 提示，无空白错误 |

D2 类扫：`qa_r44_d2_h1_evidence_gate.mjs` 1 → 0；推理缺陷位置（TECHNICAL §1/§3、probe baseline 选链、fixture 未钉独立基线）均已落地门禁。D1 门禁 1 → 1（A1 未做，不能伪造）。

### 7.2 D3 修复轮实跑（2026-12-26）
| 命令 | exit | 结果 |
|---|---|---|
| `node logs/teamflow/tf-my3um4vd-gkmqsf/scripts/qa_r44_d3_baseline_residual_gate.mjs` | 1 → 0 | 修复前：`D3 open`（TECHNICAL 仍写 flags 不参与、未记录选择影响）；修复后：`D3 closed: FACE flag-diff impact documented and 63 live-only missing-BLP rows assessed` |
| `$env:PYTHONIOENCODING='utf-8'; python logs/teamflow/tf-my3um4vd-gkmqsf/scripts/qa_r44_d2_flag_selection_impact.py` | 0 | selection 0..6 通过数（老→现）：6682→12881、5765→0、6699→12881、5794→0、12957→12957、6913→12881、5968→0；liveRowsReferencingMissing=431、indep=368 |
| `$env:PYTHONIOENCODING='utf-8'; python logs/teamflow/tf-my3um4vd-gkmqsf/scripts/r44_flag_diff_check.py` | 0 | flags 迁移分布：5→1:5765、1→1:6682、0→1:214、4→1:174、6→3:29、13→9:20、9→9:30、8→9:26、2→3:17 |
| `node --test Tools/__tests__/r44_original_races_face.test.mjs` | 0 | 8 tests / 7 pass / 0 fail / 1 skip（live 组默认 skip） |
| `$env:R44_LIVE_MPQ="1"; node --test Tools/__tests__/r44_original_races_face.test.mjs` | 0 | 8 tests / 8 pass / 0 fail / 0 skip（live 组 11,529ms，证据 JSON 与夹具 pin 仍一致） |
| `node --test "Tools/__tests__/*.test.mjs"` | 1 | 126 tests / 123 pass / 2 fail / 1 skip；两条红仍为既有白名单：`r22 whitelist: only the sky/fog owners, the r22 test + task folder and memory changed` 与 `T2 deliverables stay inside the whitelist and only the pivot fix differs in Model2`，与 T5 记录一致，非 r44 引入 |
| `node logs/teamflow/tf-my3um4vd-gkmqsf/scripts/qa_r44_d1_layer_gate.mjs` | 1 | `r44 layer undetermined: verdictHint=unknown a1=pending`（D1 仍开放，真实缺陷，本轮未变） |
| `node logs/teamflow/tf-my3um4vd-gkmqsf/scripts/qa_r44_d2_h1_evidence_gate.mjs` | 0 | 未回归（`knownGood=true verdict=unknown missing=733`） |
| `node Tools/comment_budget.mjs` | 0 | `comment_budget: OK, 344 grandfathered files` |
| `git diff --check` | 0 | 仅既有 `docs/teamflow/memory.md` LF→CRLF 提示，无空白错误 |

D3 类扫：TECHNICAL 中「flags 不参与 FACE 选取」的旧断言已清除（0 处，门禁正则不再命中）；「数据内容层排除 H1 / 数据内容层可排除 H1」的过度表述已全部限定为「贴图名与 BLP 载荷」；门禁 `qa_r44_d3_baseline_residual_gate.mjs` 1 → 0。D1 门禁仍 1 → 1（A1 未做，不能伪造 verdict，也不改 C++/MPQ）。

## 8. 待人工实机验证 / 未完成（均未计为通过）
1. A1 同机位 CoA32/CoA64 对照（上表 7 行）与 `verdictHint` 固化 —— 待人工实机验证。
2. CoA64 原十族 5 张截图 + 人类/亡灵对照、新种族各 1 张、CoA32 同角色对照 —— 待人工实机验证。
3. 世界内、理发店/收藏预览各 1 次 —— 待人工实机验证。
4. `gx.log` / `Error.txt` 无新增 Error —— 待人工实机验证。
5. ≥5 次角色创建/切换不崩溃 —— 待人工实机验证。
6. T2（数据面）或 T3（代码面）的触发、修复与红→绿复验：待 A1 结果。独立基线只排除 H1 的「贴图名 / BLP 载荷」子项；若 A1 判 both_present，应优先查 H3（WTF/Cache/运行时配置）并验证 §3.3 的 flags 数据差异，不要未经验证直接改 DBC；若 only64_present → H2/T3。
7. **D1 仍开放**：本轮无法代替人工实机 A1 判层，`verdictHint=unknown`、`manualA1=pending`、`qa_r44_d1_layer_gate.mjs` 仍 exit 1；原十族花脸未修，「修复前红→修复后绿」仍不适用。
8. **flags 子项待验证**：共享 FACE flags 6,245 行不同（§3.3）且会改变可选脸集合（现档 selection 1/3/6 通过数为 0）；是否造成用户截图的花脸、32 位是否同样表现，待 A1/实机确认，未确认前不改 DBC/MPQ。

## 9. 交付自检结论
- **D3 已修（本轮）**：TECHNICAL 不再声称 flags 不参与 FACE 选取；新增 §3.3 记录 `ComponentFlagsMatch` / `GetNumFacesForSkin` / SetNext|Prev|RandomFace 的 flags 过滤与 7 个 selection 的量化影响（6,245 行 flags 不同；selection 1/3/6 通过数 5,765/5,794/5,968 → 0）；§3.2 披露 431 行缺失 BLP 引用中 63 行为 live-only（老客户端 368 行），并将「同源/一致」限定为贴图名与 BLP 载荷。`qa_r44_d3_baseline_residual_gate.mjs` 由 exit 1 → exit 0。
- **D2 已修（上轮，未回归）**：`qa_r44_d2_h1_evidence_gate.mjs` 仍 exit 0，fixture 8 tests / 7 pass / 1 skip。
- **D1 仍开放（确认为真实缺陷）**：没有 A1 的 32/64 同机位实机结果，层不能判定、症状未修、无红→绿断言；`qa_r44_d1_layer_gate.mjs` 仍 exit 1。A1 需人工操作 CoA32/CoA64 GUI 与用户确认，本轮不伪造 verdict、不改 C++/MPQ。
- C++ 零改动；两条 node 全量红与四条 CoATests 红为既有历史/环境红（§7 T5 记录），未回退基线红。
- **对用户问题的当前答复**：原十族 FACE 的 DBC 贴图名与 BLP 载荷在独立老客户端基线上一致，这部分 H1 可排除；但共享 FACE flags 有 6,245 行不同且会改变可选脸集合（§3.3），H1 的 flags 子项未排除，也不能确认是 64 位导致，需完成 A1 的 32/64 同机位实机对照后再定层与修复。
