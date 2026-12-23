# r36 · upstream/graphics-port 合并冲突修复 — 技术变更单

基线依赖：`docs/teamflow/20261222-r35-talent-inspect-uaf/TECH-CHANGE.md`。合并基线 HEAD `743eebe0`（已含 `upstream/races-port`），被并入分支 `upstream/graphics-port` = `3ebf63b1`（`.git/MERGE_HEAD`，MERGE_MSG 已生成）。性质：tech 驱动返工（冲突裁决 + 编译 + 注释/汉化口径）。除 §4 两项外不新增用户可见 AC。

## 1. 背景与目标

一句话：把 `upstream/graphics-port`（48 文件、+3000/−196，Model2 14.5% / CoA Modules 18.7% / ComponentCore 10.4%）合入 CoA64——裁决 8 文件 11 处冲突、`cmake --build out/build/x64-Release --target Wow` exit 0、保留 merge 结构（两 parent）、我们改写的注释放中文、产出英文化清单。

## 2. 影响面（8 冲突文件 + 上游新增文件）

| # | 文件:行 | 裁决 | 理由 / 附加动作 |
| --- | --- | --- | --- |
| 1 | `CoA/Source/Modules/AppearanceInternal.h:42-49` | ours | 纯注释；ours 写全 0x699/0x69B/0x69C 与 GetCategoryMaxPages/GetCategoryAppearances 的关系 |
| 2 | `CoA/Source/Modules/ClientDbcPatchClient.cpp:291-295` | ours | 中文注释原样保留（SoundEntries/SpellVisualKit 批量覆盖导致声音重建冻结）；本仓口径=我们改的代码用中文注释 |
| 3 | `CoA/Source/Modules/ClientDbcPatchClient.cpp:320-324` | ours | 同上（5 秒未触发则重新武装定时器） |
| 4 | `CoA/Source/Modules/VanityCollection.cpp:40-47` | ours | 纯注释，ours 更完整（VanityCollectionUtil.lua 的 owned 缓存） |
| 5 | `CoA/Source/Modules/VanityCollection.cpp:766-772` | theirs | `if (previous.empty()) return 1;` 是真逻辑：登录首帧无 previous，缺此守卫会对全部已拥有物品误发 HOT_PATCH |
| 6 | `Engine/Source/Model2/M2Model.cpp:124-167` | theirs | HEAD 侧是旧 ResolveCollectionFrame；且其函数体被冲突边界截断（168-186 公共尾部用 `body`/`held`/`CollectionFit`），取 ours 不能编译 |
| 7 | `WoW/Common/ComponentCore/CharacterComponent.cpp:1921-1926` | theirs | `ComponentRawIndexValid`（ComponentUtils.h:18、.cpp:156）是 `ComponentValidateBase` 的超集，同文件 1827/1870 已在用 |
| 8 | `WoW/Common/ComponentCore/RetailRace.cpp:1183-1193` | 注释 theirs | 注释按上游（腰/衣橱件交 ResolveCollectionFrame）；`kKulTiranRace`/`kKulTiranTwinRace` 唯一使用点 1215 落在 #9 被删块内 → 一并删除，避免 unused |
| 9 | `WoW/Common/ComponentCore/RetailRace.cpp:1207-1281` | theirs（空） | 删除整块手工移除/落位（含 Kul Tiran、native 骨架、55-61 腿部件），交 upstream CollectionFit 接管（§3.1） |
| 10 | `WoW/Source/ConsoleDevice/ConsoleDetect.cpp:405-444` | ours | r32 DisplayPolicy（DisplayFallbackDecide/PickFallbackRecord/LogDisplayProbe）保留；upstream 在此 hunk 的 7 行通用 videoID 兜底已由 PickFallbackRecord:170-199 承接（kGenericIds{1,168,169,170} + vendorID==0xFFFF + synthetic 兜底），语义不丢且更强 |
| 11 | `WoW/Source/Glue/CharacterSelectionDisplay.cpp:512-516` | theirs 签名 + 保留 ours 特例 | 取 `RetailRacePreviewScale(raceID, sexID)`，但保留分支：`brotherKulTiran ? KulTiranPreviewScale() : RetailRacePreviewScale(raceID, sexID)`（等价性见 §3.3） |

上游新增（不改不重排，视为原样）：`Engine/Source/Model2/CollectionFit.h`、`CollectionBigHelms.inc`、`CollectionHeads.inc`、`CollectionLimbs.inc`、`CollectionSeats.inc`；CoA Modules 侧 `ItemCollections*.{h,cpp}`、`Esteria/*` 为自动合并，不属冲突面。

## 3. 技术方案：三处必须带回核对

### 3.1 M2Model + RetailRace：旧移除行为现在由谁接管
- Kul Tiran（16 / 双胞胎 124）：旧=手工 `DetachFromParent` 隐藏（RetailRace.cpp 原 1207-1279）；新=CollectionFit 按显式骨架表吸附——`CollectionLimbs.inc:56-57`（kultiranfemale/kultiranmale 九组落位）、`CollectionHeads.inc:4-5`（头盔骨/缩放）。行为不等价（隐藏 → 正确显示），见 §4。
- native 骨架：`CollectionFit::StockBody(...) && CollectionFit::Bone(body, own) >= 0`（M2Model.cpp:180）→ 返回 false，保留模型自挂点；旧逻辑的「socket 不可信则移除」由 `Place` 判定。
- 无处可挂：`Seat::Drop` → frame scale `.0001`（M2Model.cpp:183，画不出），等价旧 Detach，但对象与日志仍在。
- 腰带：`own == 53 && \waist\` 走 `BeltOf`（:155-163），含 dreamtalon 绕尾的四元数与大身材 `height/2.45`；经典种族 `height < 2.5f` 返回 false 走自挂点。
- 结论：旧块不再需要，不补回；仅 §4 的可见差异进验收。

### 3.2 ConsoleDetect：upstream 新增 7 行是否被连带丢掉
- `git diff 743eebe0...3ebf63b1 -- WoW/Source/ConsoleDevice/ConsoleDetect.cpp` = 仅 7 insertions（`kGenericIds` 循环），且该 7 行正落在本冲突 theirs 侧（:434 注释起）。取 ours 后其意图由 HEAD 的 `PickFallbackRecord`（:170-199）实现：同一组 id、额外 `vendorID == 0xFFFF` + `DisplayVideoHwRecordSafe` 校验、再加合成记录，比 upstream 更严；DB 空/读失败仍有 r32 分支。

### 3.3 CharacterSelectionDisplay：新签名下的全仓调用点
- 已是 2 参：`CharacterCreateClient.cpp:437,541`、`CharacterCreation.cpp:290`、`CharacterSelectionDisplay.cpp:499`；无需改。
- 冲突点 :513 改 2 参，并保留 `brotherKulTiran`（`kBrotherKulTiran` 仍被 :279 使用，函数 `KulTiranPreviewScale` 仍被 :382 使用）。
- 等价性证据：`CreatorFitScale` 无 124（RetailRace.cpp:1328-1369，case 16 在 :1332），2 参对 124 返回 `min(1.0, 1.0) = 1.0`；而 `KulTiranPreviewScale()` 默认 0.8（:122-125，env `WOW_KULTIRAN_SELECT_SCALE` 可调）。upstream 未按 sex 覆盖双胞胎 → 保留特例，否则预览放大约 25% 会裁切。
- :446 单参 `RetailRacePreviewScale(info.m_raceID)` 有意保留：外部/怪物展示模型不应吃创建器身高上限；改它会引入额外视觉变化。

## 4. 行为兼容性（用户可见变化）

| 项 | 旧 | 新 | 依据 |
| --- | --- | --- | --- |
| Kul Tiran 收藏件（腰/腿/护腕/领口等） | 隐藏（避免漂浮） | 由 CollectionFit 骨架表吸附并显示 | 取代：RetailRace.cpp:1207-1279 旧手工移除（本仓既有，非任务夹 AC） |
| 双胞胎 Kul Tiran 预览缩放 | 0.8 | 0.8（保留） | §3.3 |
| r32 显示设备策略 / r30 vsync / r31 maxFPS / r27 读失败非致命 | — | 不变 | 冲突 #10 取 ours；其余文件未触及 |
| 注释语言 | 中文 | 我们改写的仍中文；upstream 原样英文注释不动 | 本单口径，不做批量翻译 |

汉化：本轮只产出 `LOCALIZE-LIST.md`（清单初版随本单交付），**不翻译、不动 `client/` 下 MPQ 与 DBC**；MPQ 汉化另开单，需用户先确认中文名。

## 5. 回归与验证计划（dev 交付门槛）

| 命令 | 判定 |
| --- | --- |
| `cmake --build out/build/x64-Release --target Wow`（Ninja） | exit 0；记录 `bin/Win/CoA64.exe` mtime + SHA256，不覆盖部署件 |
| `git diff --check` + `Select-String -Pattern '^(<<<<<<<\|=======\|>>>>>>>)'` 扫 8 文件 | 0 命中（冲突标记 0 残留） |
| `node --test Tools/__tests__/comment_budget.test.mjs Tools/__tests__/comment_budget_diff.test.mjs` | 全绿；本次新增注释只对本文件同步基线，不批量放宽 |
| `node docs/teamflow/20261222-r32-display-device-fallback/scripts/check-r32-contract.mjs`、`node docs/teamflow/20261222-r35-talent-inspect-uaf/scripts/check-r35-contract.mjs` | 不回退 |
| 新增 `docs/teamflow/20261223-r36-graphics-port-merge/scripts/check-r36-merge.mjs` | 断言：提交两 parent、8 文件无冲突标记、11 处裁决符号面（PickFallbackRecord 在 / kKulTiranRace 不在 / KulTiranPreviewScale 仍在 / CollectionFit.h 与 5 个 .inc 未改写 / OnList 的 previous.empty 守卫在） |
| `cmd /c Tools\coa\check.bat`（先 VCVARS） | 既有基线两红 `DxvkTest.cpp:92`、`StreamlineTest.cpp:111` 不计入；其余不得新增红 |

回归底线：默认 cvar/API/分辨率/画质零变化；无 shader/MPQ/DBC diff；无新依赖、不降优化等级；既有 r26/r27/r29/r30/r31/r32/r35 门禁全在。

## 6. 风险与回滚

- 风险 A（中）：CollectionFit 吸附 ≠ 旧隐藏，Kul Tiran 外观有可见变化 → 实机验收单列；回滚可单点恢复 RetailRace 移除块，或 `git revert -m 1 <merge>`。
- 风险 B（低）：4 处注释取 ours 可能丢 upstream 措辞，无功能影响。
- 风险 C（低）：中文注释行数增长触发 comment_budget ratchet → 只同步本次新增行。
- 回滚：未提交时 `git reset --hard 743eebe0`；已提交用 `git revert -m 1 <merge>`（保留两 parent 历史）。禁止 `merge --abort` / `stash` / 切分支 / 重排 `Collection*.inc`。

## 7. 交付物与提交

1. 8 文件冲突解决 + `Wow` 构建通过（含 §3 三处带回核对）。
2. `docs/teamflow/20261223-r36-graphics-port-merge/LOCALIZE-LIST.md`：初版已给，dev 按 §4 口径补全到「文案原文 / 文件:行 / C++ 或 FrameXML/DBC」三列。
3. 合并提交（parent1 `743eebe0`、parent2 `3ebf63b1`）：标题 `Merge remote-tracking branch 'upstream/graphics-port' into CoA64`；正文列 8 文件 11 处裁决摘要（取 ours/theirs 与理由）。
4. `docs/teamflow/memory.md` 同步（本单已写一行约定 + 一条待办）。

## 8. 假设与待澄清

- 双胞胎 Kul Tiran 预览是否保持 0.8：裁决=保持（upstream 未覆盖 124）。若用户要 upstream 的 1.0，改 :512-516 一行并删特例，同时接受预览变大。
- `CharacterSelectionDisplay.cpp:446` 是否统一 2 参：裁决=保留单参（外部/怪物模型不应受创建器身高上限）。若统一，该处展示模型会额外缩小。
- `Collection*.inc` 是否允许本地后续修订：裁决=本轮视为上游原样，不改不重排；若后续要调表，另开 tech 单并记录血统。
- LOCALIZE-LIST 何时定稿中文名：本轮只清单；翻译/打包另开 MPQ 单，需用户确认。
