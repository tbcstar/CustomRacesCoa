# 技术变更单 · r40 · r39 贴图回归定因（上游合并回归假设）

- 阶段：tech；分支 `CoA64`；HEAD `6d758e88`；基线依赖 `docs/teamflow/20261224-r39-client-texture-white`（验收不通过，D2/D8）；本单不新增/不改写任何既有 PRD 的功能 AC，无「取代」项。
- 产物夹：`docs/teamflow/20261224-r40-r39-texture-regression/`，本单是 dev/QA/验收的唯一契约。

## 0. 目标（一句）
用旧构建 A/B + 提交二分，证明「12-23 拉取的上游合并是否、哪一处引入 r39 四现象」，再对根因做最小修复；不整包回滚 graphics-port，不靠关特效或改资产。

## 1. 已核实起点（可复查）
- `743eebe0`（12-23 07:44，merge upstream/races-port）相对第一父仅改 `RACES.md`，代码零变化 → 不列入候选。
- `c26a7d98`（12-23 08:10，`743eebe0`→，merge upstream/graphics-port）：40 文件 +3055/−178，落在 `Engine/Source/Model2/M2Model.cpp`(+144)、`CollectionFit.h`/`Collection*.inc`、`WoW/Common/ComponentCore/CharacterComponent.cpp`(+143)、`RetailRace.cpp`、`CoA/Source/Modules/ItemCollectionsClient.cpp`(+76)、`WoW/Source/Ui/DressUpModelFrame.cpp`、`Unit_C.cpp`、`ConsoleVar.cpp`；**唯一实质代码合并**，头号候选。
- `c621bf14` 相对该 merge 仅 2 篇文档；`7a31a4b5`（12-23 18:11 再 pull）相对 `c621bf14` 无代码 diff（`CharacterCreation_Scripts.cpp` 4 行来自另一父）。`66fd2eac`(r37)、`2d615263`(r38)、`6d758e88`(姿态条) 属同一窗口，一并纳入。
- 合并未触及 `Engine/Source/Services/Texture*`、`BLPFile/*`、`Gx/*`、shader、粒子/公告板路径（按路径过滤 0 命中）；r39 的 BLP 改动仍未提交。
- 盘上无合并前的旧 exe：部署件 `D:\Game\ascension-live - 副本\CoA64.exe` = 20,668,928B，mtime 12-24 12:38:45，SHA256 `4891033F496FF6ED16E23F72A7C271A42A26AF6591ADE26BD7EE6A40E4BD85FA`（**构建于合并之后**，即 r39 所称基线）；`bin/Win/CoA64.exe` = r39 新构建 `A1718FCF…A011`，12-24 14:14:10；`D:\Game\ascension-live`、`ascension-copy` 无旧 exe。
- 数据面同时段也有改动：`patch-ZZZZZ.mpq` 12-24 12:38:35（姿态条，备份 `.pre-realidbak` 12-23 00:46）；`patch-ZZZZZZZ.mpq` 12-22~23 多次。数据因素须与代码隔离（H3）。

## 2. 根因假设（按优先级，均可证伪）
- H1 graphics-port 合并回归（最可能）：`M2Model.cpp` 的 `IsDrawable` 纹理就绪判定改为 `!TextureGetGxTex(...) && !TextureIsLoaded(...)`、CollectionFit 贴图槽/挂点、`CharacterComponent.cpp` `Paste*` 的 `Coverage()` alpha 不再写 0xFF、`ItemCollectionsClient.cpp` 预览路径。
- H2 r39 未提交 BLP/Texture 改动：只在「部署基线 4891 正常、r39 exe A1718 白」时成立（§3 Case A）。
- H3 数据/环境：patch、WTF/Config/Addon、缓存；同存档换 Data 隔离。
- H4 窗口内其他提交（r37/r38/姿态条）：仅在二分落点落于它们时成立。
- H5 非回归（设计如此，如 01 幽灵坐骑发光）：沿用 r39 G0，不修；仅待人工确认。

## 3. 技术方案（先定分支，再二分，再最小修复）
**A. 先分支（0 次构建，先确认截图来源 exe）**
- Case A 部署基线 4891 正常、r39 exe A1718 白 → 嫌疑收敛为 r39 未提交 diff：HEAD `git stash -u` 后重建，与 r39 构建对比，红→绿即定因。
- Case B 基线 4891 也白、更早版本正常 → 执行 B~F。
- Case C 说不清哪个 exe 正常 → 要用户给正常 exe/日期；无则 `897012d1`（12-22 末，合并前）源码重建作旧对照。
**B. 固化 A/B**：不覆盖部署件；旧对照在独立 worktree + 独立构建目录（如 `out/build/x64-Release-r40base`）用同一 vcvars64/MSVC 构建；同账号同角色同机位截 03/04/02，附 `gx.log`，记录 exe 路径/mtime/SHA256。
**C. 逐提交二分**：`897012d1 → 743eebe0 → c26a7d98 → 7a31a4b5 → 66fd2eac → 2d615263 → 6d758e88 → 工作树`；每步只重建受影响 target，看现象是否在该提交前后翻转。
**D. 合并内定位（翻转在 c26a7d98 时）**：在现行 HEAD 上按组反向应用差异（不整包回滚）：G1 `Engine/Source/Model2/M2Model.cpp,M2Model.h`；G2 `WoW/Common/ComponentCore/CharacterComponent.cpp,RetailRace.*`；G3 `CoA/Source/Modules/ItemCollectionsClient.cpp,ItemCollections.cpp,h,Esteria/*`；G4 `WoW/Source/Ui/DressUpModelFrame.cpp,Glue/CharacterSelectionDisplay.cpp,Object/ObjectClient/Unit_C.cpp`；G5 `ConsoleVar.cpp`。组反转后白消失即缩到 hunk。命令形状：`git diff 743eebe0 c26a7d98 -- <组> | git apply -R`（在草稿 worktree）。
**E. 因果闭环**：对嫌疑 hunk revert→白消失、再 apply→白复现（双向截图）；随后在 HEAD 做通用根因修复（非资产名特例、不关特效、不改默认 cvar）。
**F. 数据面隔离（H3 才做）**：同 exe 对 `.pre-realidbak` 与现行 patch 作对比；只备份/恢复，不覆盖资产。

## 4. r39 未提交改动处置（明确）
- 不整包回退。`BlpMipLayout` 单一解析器保留（QA T14 已证 03/04 新旧等价，不是其根因）；r40 补 D8：legacy 分支强制 `byteCount ≤ mipBytes`，越界返回 `BLP_LAYOUT_INCONSISTENT`，补单测并让 `qa_r39_legacy_bounds_scan.py` 归零。
- 若 Case A 证明 r39 改动就是白屏源：先 `git stash -u` 复现基线，再按 §3-A 回退/修正该 diff；解析器价值另案，不阻塞修复。
- r39 代码与 r40 修复分开 commit，便于单独回滚。

## 5. 影响范围（文件/模块）
- 主嫌（待验证）：`Engine/Source/Model2/M2Model.cpp/.h`、`CollectionFit.h`/`Collection*.inc`、`WoW/Common/ComponentCore/CharacterComponent.cpp`、`RetailRace.cpp/.h`、`CoA/Source/Modules/ItemCollectionsClient.cpp`、`ItemCollections.cpp/.h`、`Esteria/*`、`WoW/Source/Ui/DressUpModelFrame.cpp`、`WoW/Source/Glue/CharacterSelectionDisplay.cpp`、`WoW/Source/Object/ObjectClient/Unit_C.cpp`、`Engine/Source/ConsoleBase/ConsoleVar.cpp`。
- r39 携带面：`Engine/Source/BLPFile/BlpMipLayout.h/.cpp`、`blp.cpp`、`Engine/Source/Services/Texture.cpp/.h`、`TextureBlob.cpp`、`CoA/Tests/BlpMipLayoutTest.cpp`、`Tools/__tests__/r39_texture_contract.test.mjs`、`Tools/comment_budget.json`。
- 测试/文档：`Tools/__tests__/r40_*.test.mjs`、`CoA/Tests/*`、`docs/teamflow/20261224-r40-r39-texture-regression/`、`docs/teamflow/memory.md`。
- 禁止：资产/MPQ/Lua/默认 cvar/部署件；整包 revert 合并；资产名特例。

## 6. 行为兼容影响
- 预期无新增用户可见行为：修复目标是把 03/04/02 恢复为旧版外观（恢复既有行为）；01 幽灵坐骑倾向设计性发光，保持不动、待人工。
- 不改 CVar 默认值、API、分辨率、画质；不动 graphics-port 已落地的 CollectionFit/种族外观能力，只修其中有害分支。
- 若根因修复必须改默认 cvar 或画质档才生效 → 停手回澄清，不默认采纳。

## 7. 回归与验证计划（先红后绿）
- 先红夹具：r40 新契约测试/探针钉住定因 hunk（旧代码红、修复后绿），优先离线。
- 构建：`cmd /c 'call "C:/Program Files/Microsoft Visual Studio/18/Community/VC/Auxiliary/Build/vcvars64.bat" >nul && cmake --build out/build/x64-Release --target CoATests && cmake --build out/build/x64-Release --target Wow'`（exit 0；记 exe 路径/mtime/SHA256，≠部署件）。
- 离线必跑：`out/build/x64-Release/bin/CoATests.exe BlpMipLayout`；`… Blp`；`node --test Tools/__tests__/r39_texture_contract.test.mjs`；`python logs/teamflow/tf-my12yctl-f2ixa3/scripts/qa_r39_legacy_bounds_scan.py`（须 PASS）；`node logs/teamflow/tf-my12yctl-f2ixa3/scripts/qa_r39_old_new_equiv_probe.py`；`node logs/teamflow/tf-my12yctl-f2ixa3/scripts/qa_r39_real_asset_probe.py --require-ok`；`node Tools/comment_budget.mjs`；`git diff --check`。
- 全量 floor：`node --test "Tools/__tests__/*.test.mjs"`（基线 123/126）；`CoATests` 全量 1165/4（既有红：DxvkTest.cpp:92、HotPatchTest.cpp:216、RealmDataTest.cpp:27、StreamlineTest.cpp:111）；不得新增红。
- 实机（待人工）：新 exe 与旧对照同机位各截 03/04/02（+01 定性）；`gx.log` 无新增 Error；≥5 样本无新崩溃；同场景帧率降幅 ≤10%。未回填不得写「已修复」。
- 验收底线：r39 D2（02 贴图/入口、after 截图）、D8 闭合；旧/新 A/B + revert/apply 双向证据。

## 8. 风险与回滚
- 旧 exe 缺失：以源码重建旧对照会有工具链/依赖噪声 → 同日重复构建与基线 exe 作锚；仍不稳定则请用户提供旧 exe。
- 二分构建多（≤7 个点 × Wow 链接）：用独立构建目录增量构建，避免污染主 `out/`；不引入新依赖。
- 把数据面误当代码面：先做 H3 换 Data/同存档隔离；patch 备份只读。
- 修出新回归：按 §7 全量 floor + ≥5 样本；回滚 = 只回滚 r40 commit（不合并回滚），部署 exe 始终不覆盖。
- 无法复现：立即停下向用户澄清（§9），不猜结论。

## 9. 假设与待澄清
1. 「之前正常」指哪个 exe/日期？盘上唯一部署基线 4891 的 mtime 12-24 12:38 在合并之后；若它在 12-22 前被验证为正常，H1 直接被否。— 用户给出旧 exe 或日期可省一次重建并直接缩窗口。
2. 白屏是否在部署基线 4891 上复现？是 → 排除 r39；只在 r39 exe → 收敛到 r39 diff。— 决定 §3 Case A/B。
3. 是否接受「897012d1 源码重建」当旧对照（旧 exe 已不在盘上）。— 不接受就只能请用户提供旧 exe。
4. r39 未提交改动去留：本单选保留并补 D8；若要求最小 diff，可改为先 stash、另案。
5. 02 白块粒子与 03/04 是否同根因未知；若二分显示不同根因 → 同单分两处修、分别取证，不强行归一。
6. 是否允许改 Data/MPQ（仅在证明缺资产时）：默认不改，需用户批准。

## 10. 交付物（dev/QA/验收）
- `TECHNICAL.md`：根因证据链（A/B 截图、二分表、revert/apply 双向、命令与 exit）、改动文件清单、r39 处置与 D8 结论。
- `QA-REPORT.md` / `ACCEPTANCE.md`：§7 命令实跑结果、exe 指纹、待人工实机项（未回填=未过）。
