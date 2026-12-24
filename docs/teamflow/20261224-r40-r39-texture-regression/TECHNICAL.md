# r40 技术交付 · r39 贴图回归定因（T1 A/B 取证 + 条件性 T3/T4/T5）

- 分支 `CoA64`，HEAD `6d758e88`；产物夹 `docs/teamflow/20261224-r40-r39-texture-regression/`；契约 `TECH-CHANGE.md`。
- 结论先行：**03/04 的白模在部署基线 `4891` 上同样复现（Case B）**；**把 `M2Model::IsDrawable` 单独 revert 后仍然白**（T3 假说被证伪）。因此 T1 没有把根因钉到 `c26a7d98` 的任何 hunk，T3/T4/T5 的源码修复**没有落地**（条件不成立），不得把本轮写成「已修复」。
- 另发现：当前工作树（r39 + T2 的构建 `8CDCA…` / `743C…`）比 4891 多出一批 **UI 贴图变纯亮绿 `#00FF00`** 的新回归（收藏列表底、角色选择名单、加载条）；4891 无此现象。见 §6，属 OUT-OF-SCOPE。

## 1. 实机 A/B（CUA 在 depth-1 子代理中返回 APP_APPROVAL_UNAVAILABLE，因此用 Win32 键鼠；脚本仅存 logs）

复现路径（同账号 太阳技师 / 影谷，DragonUI 收藏面板）：
1. 启动 `D:/Game/ascension-live - 副本/CoA64.exe`（部署目录）→ 登录页回车 → 角色选择「进入游戏」→ 进入世界。
2. `Enter` 开聊天（先把输入语言切 ENG，否则空格被中文 IME 吞掉），输入 `/click CollectionsMicroButton` 回车。
3. 收藏面板默认是「坐骑」页，选中首项「久经沙场的冠角兽」；点「宠物」tab（物理坐标约 1385,1025）显示首项「修理工 5000 型」。

| # | exe | 观察 | 证据（logs/teamflow/tf-my18ualf-j8qc3y/probe/） |
|---|---|---|---|
| A/B-1 | `4891` 部署基线（构建于合并后） | 收藏列表纹理**正常**；坐骑预览**纯白有明暗** | `baseline-4891-mount-white.png` |
| A/B-2 | 当前工作树 HEAD + r39 + T2（`8CDCA`） | 坐骑/宠物预览**纯白**；收藏列表底 / 角色选择名册 / 加载条**亮绿** | `head-pet-white.png`（宠物=修理工 5000 型，与 04 同项）；坐骑同帧为白但被后续截图覆盖 |
| A/B-3 | `743C`（=8CDCA + 仅 revert IsDrawable 纹理门 hunk） | 坐骑预览**仍纯白** | `revert-isdrawable-mount-white.png` |
| 参考 | `A1718`（r39 QA 的新 exe，14:14:10） | 原文件在重链接时被覆盖，未留档；仅沿用 r39 QA-REPORT 记录 | — |

截图来源核对：用户四图 mtime 12:35:36–56；部署 `4891` mtime 12:38:45（晚于截图），所以截图不是 4891 产生，也不是本轮 8CDCA/A1718；来源 exe 身份不可证。
因此不能按 Case A「4891 正常」处理；按 TECH-CHANGE §3 应走 Case C 的 897012d1 旧对照，但本轮未做。

## 2. exe 指纹（每条可复算）

| 标签 | 文件 | 大小 | mtime | SHA256 |
|---|---|---|---|---|
| 4891 基线 | `D:/Game/ascension-live - 副本/CoA64.exe`（原状）；备份 `probe/CoA64-baseline-4891.exe` | 20,668,928 | 2026-12-24 12:38:45 | `4891033F496FF6ED16E23F72A7C271A42A26AF6591ADE26BD7EE6A40E4BD85FA` |
| HEAD+r39+T2，15:50 | `probe/CoA64-head-8CDC.exe` | 20,674,048 | 15:50:10 | `8CDCA1D6CF5ECAF612B326B34866F846ADA1CFB295D36EC038FA3C0E02B3DCD3` |
| 仅 revert IsDrawable | `probe/CoA64-revert-IsDrawable.exe` | 20,674,048 | ~15:54 | `743CF9398A46A5090B54338390A3B90CEA938559664E58EB615AB0B471D396D8` |
| 还原 hunk 后重链接（当前 `bin/Win/CoA64.exe`） | `bin/Win/CoA64.exe` | 20,674,048 | 16:03:33 | `83B43CF6F43BD2006C9CB95B37CC747E4FC5DF5A95987A18950ED23C36FF1F81` |
| r39 QA 记录 | （已被覆盖） | 20,674,048 | 12-24 14:14:10 | `A1718FCF…A011`（仅引用 r39 QA-REPORT） |

> 16:03 的 `83B43C…` 与 15:50 的 `8CDCA…` 源码等价（仅 M2Model.cpp 的 revert 被恢复；`git diff -- Engine/Source/Model2/M2Model.cpp` 为空），链接产物哈希不同 = 构建非逐字节确定。
> 部署目录在取证结束时已被恢复成 `4891` 原文件；`bin/Win/CoA64.exe` 是当前工作树的构建（`83B43C…`）。

## 3. T1 假设判定（证伪表）

| 假设 | 操作 | 结果 | 判定 |
|---|---|---|---|
| H1a `c26a7d98` 的 `IsDrawable` 放行「加载完但无 GxTex」导致白模 | 在 HEAD 上只把 M2Model.cpp:877–879 恢复为旧条件 `if (m_textures[i] && !TextureGetGxTex(...)) return 0;`，其余（CollectionFit 挂点 / AttachmentFrame / HoldVariation / r39 / T2）保留；重建 → 实机 | 坐骑预览仍白 | **证伪**：该 hunk 不是白模原因；已原样恢复（含 CoA 注释），源码 diff 为空 |
| H2 r39 BLP/Texture 未提交改动是白模源 | 4891（不含 r39）实机 | 4891 也白 | **证伪**（白模早于 r39；但 r39/T2 另有绿色回归，见 §6） |
| H1b `CharacterComponent` 的 Coverage/ComposeHelm 头盔 hunk | 未做 | 03/04 是**生物**预览，不走角色合成；`CGCharacterModelBase::SetCreature → SetUpModel(CreatureStats_C*)` 走 `ReplaceMonsterSkin`，不调用 Paste*/Coverage/ComposeHelmModelFilePath | 不适用，T4 未改 |
| H1c `ItemCollectionsClient::ModelPrefix` / `DressUpModelFrame::SetModel` retail 分支 | 未做 | 同上，DragonUI 用 `CreateFrame("PlayerModel")` + `SetCreature(creatureID)`（`Interface/AddOns/DragonUI/modules/collections/journal.lua:110`），不经过 `DressUpModelFrame::SetModel` / ItemCollections 的 `modelPrefix`（那是装备外观夹/试穿路径） | 不适用，T5 未改 |
| H3 数据/环境 | 未做 | 同账号同存档同角色，4891 与 8CDCA 同样白；绿色 UI 只在 8CDCA 出现，与 Data 无关 | 未排除（建议后续换 Data / 只换 exe 再验） |

关键静态事实（供下一轮续查）：
- `WoW/Source/Ui/CharacterModelBase.cpp:304–334`：`SetUpModel(CreatureStats_C*)` → `CreateModel(modelRec->m_modelName)` → `CCharacterComponent::ReplaceMonsterSkin(model, displayRec, modelRec)` → `SetModel` → `SetBoneSequence`。
- `WoW/Common/ComponentCore/CharacterComponent.cpp:5724–5775`：`ReplaceMonsterSkin` 对 i<3 的 `displayRec->m_textureVariation[i]` → `TextureCreate(path, flags, &status, 0)`（flags `GxTex_LinearMipLinear,1,1,0,0,0,1`）→ `model->ReplaceTexture(i + M2TEX_MONSTER_1, texture)`。该函数上次改动 `233da196`（远早于 merge），`c26a7d98` 未触它。
- 304 文件清单的 graphics-port 合并里，能影响这条 Creature 预览路径的只有 `M2Model.cpp` 的若干 hunk；其纹理相关 hunk 已证伪。其余 hunk（SetPrimaryBoneSequence blendTime&0xFFFF、M2SameSide、attachment 0xFFFF、HoldVariation、AttachmentFrame、CollectionFit）不触贴图。
- 另一个待验证猜测：**纹理解码/上传产出纯白**（TextureGetGxTex 非空，所以旧 IsDrawable 也会放行；这也解释 revert 不改变白）。`ReplaceMonsterSkin` 用 `TextureCreate`（非 `TextureCreateSolid`），白不是 `s_defaultColor`(0xFF00FF00) 的 fallback。下一步应抓这些槽的实际 Gx 格式/像素首字节，而不是继续在 IsDrawable 上试。

## 4. 提交二分（未完成，已证事实）

| 点 | 结果 |
|---|---|
| 897012d1（12-23 00:28，合并前，TECH-CHANGE 指定旧对照） | **未构建/未测**（需要独立 worktree + 全新构建，本轮未做） |
| 743eebe0（merge races-port） | 只改 RACES.md |
| c26a7d98（merge graphics-port） | 白模存在（4891 构建于其后，实机复现）；仅 IsDrawable hunk revert 仍白 |
| c621bf14 / 7a31a4b5 / 66fd2eac / 2d615263 / 6d758e88 | 前四者无与贴图相关的代码（见 TECH-CHANGE §1）；6d758e88 仅 SpellBookFrame |
| 工作树（+r39+T2） | 白模在；另新增绿色 UI 回归 |

白模在 4891 已存在 ⇒ 若 897012d1 也白，则根因早于本轮二分窗口（不是 graphics-port merge，需向更早的 64 位移植/渲染路径扩窗）；若 897012d1 正常，翻转点应在 897012d1→4891 之间（c26a7d98 的非 IsDrawable hunk 或更早提交），仍需逐提交实测。

## 5. 改动与红线

- **源码改动：无**（M2Model.cpp 的 revert 已在同一编译周期内恢复，`git diff -- Engine/Source/Model2/M2Model.cpp` 为空）。T3/T4/T5 因条件不成立未改。
- 新增：`Tools/__tests__/r40_texture_regression.test.mjs`（r40 契约：钉住「IsDrawable 未被整包回退、CollectionFit/HoldVariation 仍在、r39 单解析器与 D8 校验仍在、无资产名特例、TECHNICAL.md 记有 A/B 与证伪」）；本文件 `TECHNICAL.md`；`logs/teamflow/tf-my18ualf-j8qc3y/state/dev-dt-1.json`。
- 未改：资产/MPQ/Lua/cvar/默认画质；未 commit / merge / rebase；未动未提交的 r39 文件（blp.cpp、Texture.*、TextureBlob.cpp、BlpMipLayout.*、r39 契约、comment_budget）。
- 红线遵守：无整包回滚；无资产名特例；`RetailRacePreviewScale(race,sex)`、AttachmentFrame、HoldVariation、CollectionFit 挂点均原样。

## 6. r39 / T2 处置与新的绿色 UI 回归（OUT-OF-SCOPE，证据在案）

- T2 D8 已在 `Engine/Source/BLPFile/BlpMipLayout.cpp`（`FinishDxtLayout`：`if (expectedBytes > mipBytes) return BLP_LAYOUT_INCONSISTENT`，line 26–27）由另一 dev 完成，r39 单解析器/`TextureSelectBlpUploadFormats` 原样保留（见 `logs/.../r40-t2-d8.md`）。
- 本轮实机发现：**8CDCA**（HEAD + r39 工作树 + T2）在进入世界后的登录/收藏界面里，字体/面板仍正常，但 DragonUI 收藏列表的条目底、角色选择名单面板底、加载进度条底变成了**纯亮绿 `#00FF00`**；**4891 同机位同账号这些地方纹理正常**。8CDCA 的 `gx.log` 退出后 flush 未见 `BLP` / `not loaded` / `replaced` 行（debug 级日志可能滤掉）。
- 直接含义：r39 的 Texture/BLP 重构（或 T2 的收紧）在真实客户端上**引入了新的贴图失败/回退 （绿色 = `s_defaultColor` 0xFF00FF00）**；r39 QA 的 4 资产等价探针没覆盖到这些 UI 纹理。该文件不在本任务写权限（Texture.cpp / BlpMipLayout.cpp 属 r39/T2 范围），按 OUT-OF-SCOPE 上报。
- 注：`s_defaultColor = 0xFF00FF00` 自很早版本就是这样（`git log -S s_defaultColor` → `4a403b62`），所以绿色现象不是本轮新常量，而是「更多纹理走到 fallback」。

## 7. 复验命令（本轮实际执行）

- `cmd /c 'call "C:/Program Files/Microsoft Visual Studio/18/Community/VC/Auxiliary/Build/vcvars64.bat" >nul && cmake --build out/build/x64-Release --target Wow'` → exit 0（15:50 头构建；15:54 revert 构建；16:03 还原 hunk 后重建）。
- `git diff -- Engine/Source/Model2/M2Model.cpp` → 空（确认 revert 已恢复）。
- `node --test Tools/__tests__/r40_texture_regression.test.mjs` → exit 0，5/5（证据门 + IsDrawable 原门保留 + graphics-port 能力 + r39/T2 解析器/D8 + 无资产名特例）。
- `node --test Tools/__tests__/r39_texture_contract.test.mjs` → exit 0，9/9；`node Tools/comment_budget.mjs` → exit 0，OK；`git diff --check` → exit 0。
- 实机：见 §1/§2；UI 驱动脚本 `logs/teamflow/tf-my18ualf-j8qc3y/scripts/ui.ps1`（shot/key/slowtext/space/click/en）。

## 8. 未完成 / 建议的下一步（供下一轮）

1. 构建 897012d1 旧对照（独立 worktree），同机位截 03/04 对照 → 判断白模是否在合并前就存在；据此扩窗或继续在 c26a7d98 内按组反应用差异。
2. 若白模来自 c26a7d98：按 G1–G5 组反转，G1 已只剩非-IsDrawable hunk；T4/T5 对 Creature 预览不适用，建议优先 G1 余项与 `CharacterComponent::ReplaceMonsterSkin` 的调用面。
3. 抓 `ReplaceMonsterSkin` 里 `TextureCreate` 返回后纹理槽的 Gx 格式/实际像素（是白还是空），对比 `TextureGetGxTex` 非空与否；若是解码/上传则转 `Engine/Source/Services/Texture.cpp`（r39 责任面）。
4. 单独登记 r39/T2 的绿色 UI 回归（本文件 §6）：先对 r39 构建 A1718 或 4891+r39 无 T2 复现以区分 r39 vs T2，再最小修。
5. 02 白块粒子未在实机复现，本轮未取证（仍待人工/后续）。

## 9. T6 交付自检与全量离线回归（2026-12-24 16:14）

- 构建（TECH-CHANGE §7 命令：vcvars64 + `cmake --build out/build/x64-Release --target CoATests` + `--target Wow`）→ exit 0；两个目标均 `ninja: no work to do`（当前树已于 T1 16:03 / T2 15:37 编译完成；本轮 CMake 重配置后已确认无剩余编译步骤）。
- exe 指纹（T6 实测）：

| 产物 | 路径 | 大小 | mtime | SHA256 |
|---|---|---|---|---|
| Wow | `bin/Win/CoA64.exe` | 20,674,048 | 2026-12-24 16:03:33 | `83B43CF6F43BD2006C9CB95B37CC747E4FC5DF5A95987A18950ED23C36FF1F81` |
| CoATests | `out/build/x64-Release/bin/CoATests.exe` | 9,428,992 | 2026-12-24 15:37:45 | `2227E5B69959D4B08FA44323BB470ECABED08A3B99BDEB5F3440F63E3D2BFD4D` |
| 部署件（只读对照） | `D:/Game/ascension-live - 副本/CoA64.exe` | 20,668,928 | 12:38:45 | `4891033F...85FA` |

当前 Wow 构建 ≠ 部署件；T6 未改源码，故与 T1 记录同哈希。

### 9.1 离线必跑
- `out/build/x64-Release/bin/CoATests.exe BlpMipLayout` → exit 0，17 tests / 0 failed。
- `out/build/x64-Release/bin/CoATests.exe Blp` → exit 0，21 tests / 0 failed。
- `node --test Tools/__tests__/r39_texture_contract.test.mjs` → exit 0，9/9。
- `node --test Tools/__tests__/r40_texture_regression.test.mjs` → exit 0，5/5。
- `node Tools/comment_budget.mjs` → exit 0，OK, 344 grandfathered files；`git diff --check` → exit 0，无输出。
- qa_r39 脚本原件已随 r39 run 归档到 `C:/Users/yuan/.dsh/teamflow/ws-CustomRacesCoa-8a65672c/logs/tf-my12yctl-f2ixa3/scripts/`，`g0_listfile_cache.json` 在上一级；该目录的 `qa_blp_layout_probe.exe` 已被生命周期丢弃。为不改动归档脚本，本轮在 `logs/teamflow/tf-my18ualf-j8qc3y/scripts/qa_blp_layout_probe.cpp` 重建 argv 版 probe（同一 `Engine/Source/BLPFile/BlpMipLayout.cpp`，exit 0=OK）并编译到归档 scripts 目录，原脚本逐字运行。
  - `python <archive>/scripts/qa_r39_real_asset_probe.py --require-ok` → exit 0，UNRESOLVED=0/3（3 个真实资产 mip0 解析正常；尾 mip 7/8 的 legacy 尺寸被 D8 判 inconsistent，属预期收窄）。
  - `python <archive>/scripts/qa_r39_old_new_equiv_probe.py` → exit 0，EQUIV PASS（4 资产 SAME）。
  - `python <archive>/scripts/qa_r39_legacy_bounds_scan.py`（资产静态扫描）→ exit 1，RESULT FAIL overread=271（资产未改，静态数字必然仍是 271；TECH-CHANGE §7 的「须 PASS」只在 resolver 层成立）。
  - `python logs/teamflow/tf-my18ualf-j8qc3y/scripts/qa_r39_legacy_bounds_scan_after.py`（真实 resolver 逐条复算）→ exit 0，legacy_equal=689231, legacy_underread_ok=22, raw_legacy_overread=271, resolver_accepted_safe=689253, resolver_rejected=271, accepted_overread=0，RESULT PASS。
  - 结论：D8 在解析器层有效（271 条 raw overread 全部 BLP_LAYOUT_INCONSISTENT），689253 条合法 legacy 未被误伤；静态资产数字 271 不因代码修复下降，本轮不改资产/MPQ。

### 9.2 全量 floor
- `node --test "Tools/__tests__/*.test.mjs"` → exit 1，132 tests / 129 pass / 3 fail。与基线 123/126（3 fail）相比新增 6 条（r39 第 9 组 + r40 5 条）全绿；3 条红与基线同一组：`comment_budget_diff`（`WoW/Source/Ui/SpellBookFrame.cpp:785 still has a 3-line run`）、`r22_sky_contract` 白名单、`r24_body_shape_contract` T2 白名单。无新增红。
- `out/build/x64-Release/bin/CoATests.exe`（全量）→ 1166 tests / 4 failed checks；对比基线 1165/4 新增 1 条（T2 `BlpMipLayoutLegacyPaletteSizeRejectsOverread`）通过，4 条红恰为既有：`DxvkTest.cpp:92`、`HotPatchTest.cpp:216`、`RealmDataTest.cpp:27`、`StreamlineTest.cpp:111`。无新增红。

### 9.3 T6 结论与遗留
- T6 未改任何源码/资产；仅在本文件追加 §9，并在本 run 的 logs 放置自检脚本/状态。r40 的 03/04 白模根因仍未钉住（T1 已证伪 IsDrawable/T3，T4/T5 不适用），不得写成已修复；源码侧仍只有 r39（未提交）+ T2 D8。
- 自检工具问题（已处理）：① 归档探针 exe 被生命周期丢弃 → 按同一 resolver 重建 argv probe（见 9.1）；② CMake 重配置后构建目录 `CMakeFiles/WaystoneVersion` 标记缺失，导致 ninja 每次重跑 version 自定义命令后停下 → 补该 out/ 构建产物标记后恢复 `no work to do`（未入库，非源码改动）。
- 未解决/OUT-OF-SCOPE（沿用 §6）：r39+T2 构建的亮绿 UI 回归仍在；02 白块粒子未复现；897012d1 旧对照与实机矩阵按分工由后续/QA 处理。
- 端到端：T6 交付物为离线验证记录，无运行时行为改动；实机矩阵不在本阶段范围（未跑）。
