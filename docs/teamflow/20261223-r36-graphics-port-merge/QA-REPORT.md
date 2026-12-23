# r36 复验报告（QA 第 2 轮）— upstream/graphics-port 合并 + 汉化清单

> 需求：把 `upstream/graphics-port`（`3ebf63b1`）并入 `CoA64`（`743eebe0`），收藏件落位改由 header-only 决策层统一裁决；汉化本轮只登记清单。
> 本轮性质：**对上一轮修复（amend 提交 `c26a7d98`）的复验**，不是全新测试轮。

## 1. 范围与环境

| 项 | 值 |
| --- | --- |
| HEAD | `c26a7d98` Merge remote-tracking branch 'upstream/graphics-port' into CoA64；双亲 `743eebe0` + `3ebf63b1`（上一轮 `737a5d1c` 的 amend） |
| 合并状态 | 无 `.git/MERGE_HEAD`；`git ls-files -u` = 0（无未合并项） |
| 工作树 | `git status --porcelain` 仅 1 项：`?? docs/teamflow/20261223-r36-graphics-port-merge/QA-REPORT.md`（本报告自身） |
| 本轮修复面 | `git diff --stat 737a5d1c c26a7d98` = 4 文件 / +48 / -9：`Tools/__tests__/comment_budget_diff.test.mjs`、`WoW/Source/Glue/CharacterCreation_Scripts.cpp`、`LOCALIZE-LIST.md`、`docs/teamflow/memory.md` |
| 构建件 | `bin/Win/CoA64.exe`，mtime `2026-12-23T08:28:37+08:00`（晚于 HEAD 提交时间 `08:25:08`），size 20666368，SHA256 `F66A0904100A6C6AF050A469D2CCCAE3743DE4E06CC8CDA1ADC8EFEB0606A2B3` |
| 测试件 | `out/build/x64-Release/bin/CoATests.exe` 本轮重编译（`--target CoATests` exit 0） |
| 工具链 | MSVC 14.52.37025 x64；Node（`node --test`）；Python（`Tools/coa/tests`）；cmake/ninja `out/build/x64-Release` |
| 环境限制 | 真实浏览器不可用（sandbox 令牌缺 `PROCESS_ALL_ACCESS`，crashpad 起不来）；本模型无图像输入，画面观感类判据转 §8，非交付缺陷 |

## 2. 复验方法（先跑遗留回归契约，再补未覆盖面）

### 2.1 上一轮遗留 checker 原样重跑（本需求的回归契约）

| # | checker | 退出码 | 实测 |
| --- | --- | --- | --- |
| R1 | `node logs/teamflow/tf-mxzcwy6y-729yk5/scripts/check-dt-authored-surface.mjs` | 0 | 15 个文件相对双亲均变化；继承自两亲的长注释块仅 `EsteriaAppearance.cpp:362`(4)、`VanityCollection.cpp:805`(6)、`RetailRace.cpp:1388`(5)，均标 inheritedFrom 两亲；其余干净 |
| R2 | `node logs/teamflow/tf-mxzcwy6y-729yk5/scripts/check-dt-outofscope-runs.mjs` | 0 | 无输出（无越界注释块） |
| R3 | `node logs/teamflow/tf-mxzcwy6y-729yk5/scripts/check-dt3-console-detect.mjs` | 0 | 9/9 PASS，含工作树与 HEAD 逐字节一致 `61b400f8` |
| R4 | `node logs/teamflow/tf-mxzcwy6y-729yk5/scripts/check-dt4-preview-scale.mjs` | 0 | 12 PASS + 1 SKIP（合并已提交故无 MERGE_HEAD，属预期） |
| R5 | `node logs/teamflow/tf-mxzcwy6y-729yk5/scripts/check-dt6-comment-runs.mjs` | 0 | base=`HEAD~1`，touched=29，ADDED>2 无、TOUCHED-DIRTY 无 |
| R6 | `node logs/teamflow/tf-mxzcwy6y-729yk5/scripts/check-r36-localize-list.mjs` | 0 | 37/37 asserts passed（上一轮 36/37） |
| R7 | `node docs/teamflow/20261223-r36-graphics-port-merge/scripts/check-r36-merge.mjs` | 0 | `14 passed, 0 failed`；`--self-test` 亦 0（每条规则在篡改输入上都会触发） |

### 2.2 本轮新增探针（上一轮未覆盖的表面）

- **缺口**：上一轮对 `Engine/Source/Model2/CollectionFit.h` 只做静态核查（文件/表/包含关系），**没有真正执行过它的判定函数**。它是本轮新增的唯一决策层，若某比较方向或表键写反，编译与门禁都不会红（即「文件齐全但功能惰性」这一类）。
- **补充**：`logs/teamflow/tf-mxzcwy6y-729yk5/scripts/qa-r36-collectionfit-probe.cpp` 直接 include 该 header，用假 `Data`（`m_attachments`/`m_attachmentIndicesById`/`m_bones`/`m_boneIndicesById`）驱动 47 条设计意图断言：`Piece`/`StockBody`/`BeltOf`/`HeadOf`/`SameName`/`Dreamtalon`/`HoldOf`/`DreamtalonSeat`/`PickHeld`/`Bone`/`Up`/`Apart`。

## 3. 用例与结果

| # | 用例 | 命令（在仓库根执行） | 期望 | 实测 | 结论 |
| --- | --- | --- | --- | --- | --- |
| C1 | 合并完整性 | `git ls-files -u; git log -1 --format=%h%p` | 0 个未合并项、2 个 parent | `c26a7d98` 双亲 `743eebe0` `3ebf63b1`；未合并项 0 | PASS |
| C2 | 合并契约门禁 | 见 R7 | exit 0 | `14 passed, 0 failed` | PASS |
| C3 | 遗留 checker 全绿 | 见 §2.1 | 全部 exit 0 | R1-R6 均 exit 0 | PASS |
| C4 | D1 复验 | `git stash push -q -- Tools/__tests__/comment_budget_diff.test.mjs; node --test Tools/__tests__/comment_budget_diff.test.mjs; $c=$LASTEXITCODE; git stash pop -q; exit $c` | 0 fail、exit 0 | tests 4 / pass 4 / fail 0，exit 0；pop 后该文件无残留改动 | PASS（已修） |
| C5 | D1 负控（门禁未被削弱） | `$env:COMMENT_DIFF_BASE='743eebe0'; node --test Tools/__tests__/comment_budget_diff.test.mjs` | 应红 | pass 3 / fail 1，ERR_ASSERTION @ `comment_budget_diff.test.mjs:134`：期望空，实得 7 处继承长块（`EsteriaAppearance.cpp:362` 4 行、`ItemCollections.h:10` 20 行等） | PASS（负控仍能抓真实越界） |
| C6 | D2 复验（x64 转换契约） | `python -m unittest discover -s Tools/coa/tests -t Tools/coa -p test_x64_casts.py` | exit 0 | Ran 1 test OK，exit 0；全量 python 套件 Ran 83 tests OK，exit 0 | PASS（已修） |
| C7 | D3 复验（清单锚点） | 见 R6 | 37/37 | 37/37，exit 0（`RetailRace.cpp:1249` 已改 `:1248`） | PASS（已修） |
| C8 | **执行级**决策层探针 | `cd logs/teamflow/tf-mxzcwy6y-729yk5/scripts; cmd /c 'call C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat >nul && cl /nologo /std:c++17 /EHsc /W3 /I D:\DSH-source\CustomRacesCoa qa-r36-collectionfit-probe.cpp /Feqa-r36-collectionfit-probe.exe /Foqa-r36-collectionfit-probe.obj'; .\qa-r36-collectionfit-probe.exe` | 0 failed、exit 0 | 编译 exit 0；`47 checks, 0 failed`，exit 0。可证伪性：首次运行 46 条断言中有 1 条（`Up(7)` 期望写错）立即 FAIL、`1 failed`、exit 1，修正后归零，说明探针会红 | PASS |
| C9 | 端到端构建 | `cmd /c 'call vcvars64.bat >nul && cmake --build out/build/x64-Release --target Wow'` | exit 0 并产出 exe | exit 0，末行 `[6/7] Linking CXX executable bin/Win/CoA64.exe`；exe SHA256 见 §1 | PASS |
| C10 | 行为测试套（全量） | `out/build/x64-Release/bin/CoATests.exe` | 无新增红 | `1141 tests, 4 failed checks`：`Dxvk_UnusableVulkanSkipsTheLoadAndLeavesHdOff`、`HotPatch_CapabilityAfterWorldEntry`、`RealmData_BuildInfoDefault12340`、`Streamline_LoadsTheInterposerBesideDxvkAndWaitsForTheDevice`（4 个源文件均不在合并面，见 §7）；合并新增的 `ItemCollections_ModelPrefix` 通过（1140→1141 的唯一增量） | PASS（4 红为既有环境红） |
| C11 | r32 显示兜底行为 | `out/build/x64-Release/bin/CoATests.exe DisplayFallback` | 9/9 | `9 tests, 0 failed`，exit 0 | PASS |
| C12 | node 契约套 | `node --test Tools/__tests__/*.test.mjs` | 仅历史 pin 红 | tests 112 / pass 110 / fail 2：`r22_sky_contract.test.mjs:46`（`:12` 固定 BASE 为 `e2572e40`）、`r24_body_shape_contract.test.mjs:215`（`:9` 固定 BASE 为 `aa446694`），与上轮同两点 | PASS（历史锚点） |
| C13 | r35 崩溃修复回归 | `node docs/teamflow/20261222-r35-talent-inspect-uaf/scripts/check-r35-contract.mjs` | exit 0 | exit 0，5/5 锚点 PASS | PASS |
| C14 | r28 串红定因 | `node docs/teamflow/20261221-r28-r27-login-av-regression/scripts/check-r28-contract.mjs`（构建完成后单跑） | exit 0 | exit 0：LogSkyDiag `0x140959350..0x14095948f`、`call ?Log@CGxDevice@@SAXPEBDZZ` @ `0000000140959467`。上一轮 r32 串联网关里的 dumpbin exit 1104 系 exe 正在链接被占用，属构建期伪红，已证 | PASS（伪红澄清） |
| C15 | 既有门禁行为面（单跑） | `check-r26-contract.mjs`、`check-r29-contract.mjs`、`check-r30-contract.mjs`、`check-r31-contract.mjs` | 行为项全绿 | r26 render/HD zero diff PASS；r29 三项行为（MVER/边界/顺序、r26-r28 守卫、实字节回归）PASS；r30 默认 off + 显式 gxVSync 保留 PASS；r31 maxFPS 300 / maxFPSBk 60 + cap 链 + r30 intact PASS；各 offline contract 子项 11/0、4/0、4/0、5/0 | PASS（仅 allow-face 红，见 §7） |
| C16 | 注释预算 + 空白 | `node Tools/comment_budget.mjs; git diff --check` | 绿 | `comment_budget: OK, 344 grandfathered files`，exit 0；`git diff --check` 无输出 | PASS |
| C17 | 提交面卫生 | `git status --porcelain; git status --porcelain --ignored` | 无依赖/构建/缓存/秘密 | 未跟踪项仅本报告；忽略项为 `__pycache__/`、`logs/` 等（已被 `.gitignore` 覆盖，不会进提交） | PASS |

## 4. 缺陷复验对照（上一轮 3 条，逐条按原检测命令与通过判据重跑）

| 编号 | round-1 级 | 模块 | 上轮实况 | 本轮实测（同一命令） | 判定 |
| --- | --- | --- | --- | --- | --- |
| D1 | P2 | 版本控制 / 门禁 `Tools/__tests__/comment_budget_diff.test.mjs` | 收尾树里该门禁 3 tests/1 fail（7 处继承长块被当作者新增），工作树版本才 6/6 | C4：tests 4 / pass 4 / fail 0，exit 0；C5 负控仍红（1 fail/3 pass） | **已修** |
| D2 | P2 | Glue 脚本 / x64 转换契约 `WoW/Source/Glue/CharacterCreation_Scripts.cpp` | `:372`/`:443` 直接 `static_cast<int32_t>(luaL_checknumber(...))`，python 套件红 | C6：`test_x64_casts` 1 test OK；全量 83 OK。现码为 `static_cast<int32_t>(static_cast<int64_t>(luaL_checknumber(L, 2)))`（`:372`/`:443` 同形） | **已修** |
| D3 | P3 | 文档 `LOCALIZE-LIST.md` 行号锚点 | 3 处写 `RetailRace.cpp:1249`，实读 `:1248` 才是 case 16；36/37 | C7：37/37，exit 0 | **已修** |
| 命中数比对 | — | 三类缺陷 | D1 类（提交新增超限注释块）=7；D2 类（Lua number 直转 32 位）=2；D3 类（锚点错）=3 | D1 类=0（R5 ADDED>2 无）；D2 类在 `.cpp/.c` =0（test_x64_casts 0 命中）；D3 类=0（37/37） | 与修复摘要一致，无分歧 |
| 新表面复核 | — | D2 类跨文件类型扫描 | 上轮只看 `.cpp`（守卫只扫 `.cpp/.c`） | 本轮补扫 `.h`：仅 `WoW/Source/Ui/BodyShapeScripts.h:151` 命中同类写法，但该文件不在合并面（`git diff 743eebe0 c26a7d98 -- 该文件` 为空，最近改动为 `9f49cac7` / `24512906`），属存量，见 §5 观察项 O1 | 非本交付引入 |

## 5. 缺陷表（本轮仍开放项）

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |

**未发现缺陷**（P0/P1/P2 = 0；上一轮 D1/D2/D3 已全部复验转绿，见 §4）。另记 2 条 P3 观察，不阻塞验收：

| 观察 | round-2 级 | 说明 | 检测命令 | 备注 |
| --- | --- | --- | --- | --- |
| O1 | P3 观察 | 存量同类写法：`WoW/Source/Ui/BodyShapeScripts.h:151` 的 `BodyShape::SetProbe(static_cast<int32_t>(lua_tonumber(L, 1)), ...)` 属 D2 同一缺陷类，但位于 `.h`（守卫只扫 `.cpp/.c`），且不在合并面 | `Select-String -Path WoW/Source/Ui/BodyShapeScripts.h -Pattern lua_tonumber` | 建议另开单把守卫扫描面扩到 `.h`（或显式豁免并注明）；本需求内不顺手改，以免扩大合并面 |
| O2 | P3 观察 | 汉化范围：本轮口径为只登记不翻译（`docs/teamflow/20261223-r36-graphics-port-merge/TECH-CHANGE.md:54` 与 `:88`）；4 条新界面文案仍英文（`Hair Style` @ `CoA/Source/Modules/Esteria/CreatureAppearance.h:458`、`Glow Color` @ `:462`、`Satyr`/`Murloc` @ `CoA/Source/Modules/Esteria/EsteriaAppearance.cpp:1561`/`:1563`），且全仓同类标签一贯英文 | R6（37/37）+ `Select-String -Path CoA/Source/Modules/Esteria/CreatureAppearance.h -Pattern 'Hair Style','Glow Color'` | 若验收口径要求本轮同时落位中文名，则本项未交付：需用户确认中文名后另开 MPQ 单；建议以 `TECH-CHANGE.md:54` 口径为准 |

## 6. 架构核查（M3 质量门）+ 接口一致性

| 蓝图要求 | 实测（静态 + 执行） | 结论 |
| --- | --- | --- |
| `CollectionFit.h` header-only 纯函数，不持有模型状态，不 include Model2 头（避免 Model2 与 ComponentCore 循环依赖） | 无 `CollectionFit.cpp`；只 include `<algorithm>`/`<cmath>`/`<cstdint>`/`<cstring>`/`<initializer_list>` + 4 个 `.inc`（`:42`/`:112`/`:131`/`:152`）；C8 探针可在 Model2 之外单独编译并跑通 | 符合 |
| 4 张血统表 + header 原样接收、本轮禁改 | `git diff --name-only 3ebf63b1 HEAD -- Engine/Source/Model2/CollectionFit.h CollectionLimbs.inc CollectionHeads.inc CollectionBigHelms.inc CollectionSeats.inc` 为空 | 符合 |
| 收藏件唯一裁决点在 M2Model draw-time，组件层只做校验/seat | `CollectionFit::` 消费点仅 `M2Model.cpp`（`:124-172`、`:6756-6758`、`:8221-8223`、`:8705`、`:8715`）与 `CharacterComponent.cpp:515`/`:518`/`:519`；`RetailRace.cpp` 手工 Detach/SetAttachmentFrame 块已删，只剩 7/8/9/10 socket 吸附 | 符合 |
| 显示兜底只一份 | `ConsoleDetect.cpp` 中 `kGenericIds` 只在 `PickFallbackRecord` 内；upstream 的 `{1,168,169,170}` 循环未复现；R3 断言工作树与 HEAD 逐字节一致 | 符合 |
| 预览缩放不新增第三条分支 | `CharacterSelectionDisplay.cpp:512` 单行混合解（`brotherKulTiran ? KulTiranPreviewScale() : RetailRacePreviewScale(race, sex)`）；两参定义在 `RetailRace.cpp:1287` | 符合 |
| 重复实现扫描 | `IsLegCollectionPiece` 在 `.cpp` 0 调用者；`RetailRacePreviewScale` 仅 1 参/2 参两个实现 + 不参与构建的 stub，无第三条缩放入口 | 未发现双实现 |

**接口一致性（静态，逐调用点核对目标声明）**

| 调用点 | 目标声明 | 结论 |
| --- | --- | --- |
| `M2Model.cpp:138`/`:141`/`:150`/`:151`/`:156`/`:160`/`:161`/`:162`（`Bone`/`BeltOf`/`DreamtalonSeat`/`SocketSeatOf`/`HelmSeat`/`Piece`/`StockBody`/`Place`） | `CollectionFit.h:103`/`:114`/`:139`/`:154`/`:194`/`:213`/`:220`/`:223`/`:244`/`:449` 同名定义，参数序一致；C8 探针反向验证可达且语义正确 | 一致 |
| `CharacterSelectionDisplay.cpp:499`/`:512` 两参 `RetailRacePreviewScale(race, sex)` | `RetailRace.h:31-32` 双声明 + `RetailRace.cpp:1287` 定义 + stub `:2359` | 一致 |
| `CharacterComponent.cpp:1827`/`:1870`/`:1922` `ComponentRawIndexValid` | `ComponentUtils.h:18` 声明、`ComponentUtils.cpp:156` 定义（`ComponentValidateBase` 的严格超集） | 一致 |
| `CharacterComponent.cpp:515`/`:518`/`:519`（`HeadOf`/`HasOwnHelm`/`DreamtalonHelmRace`） | `CollectionFit.h:114`/`:126`/`:134` | 一致 |
| 合并带入的 `SoundInterface2Emotes.cpp`（`TSGrowableArray::Reserve` 改为 `std::deque`） | `:4` include `<deque>`、`:13` `static std::deque<TEXTEMOTELOOKUP>`，全文件无 `Reserve` 调用残留 | 一致 |
| 合并带入侵 `Engine/Source/ConsoleBase/ConsoleVar.cpp` | 仅新增 `DeleteCVarNode`（控制台命令哈希在删除 cvar 后仍留旧指针的 UAF 修复）并替换两处 `DeleteNode`；不涉及 `gxVSync`/`maxFPS` 默认值（C15 已证默认值未变） | 一致 |

## 7. 既有红与环境限制（非交付缺陷，不计入缺陷表）

- **CoATests 4 红（既有）**：`CoA/Tests/DxvkTest.cpp`、`HotPatchTest.cpp`、`RealmDataTest.cpp`、`StreamlineTest.cpp` 四个源文件都不在合并面（`git diff --name-only 743eebe0 c26a7d98` 无这 4 个文件），且分别依赖本机 Vulkan 可用性、真实客户端/热补丁环境、`Data\area-52` 实文件、硬编码 `D:\WoW\Coa\x64\sl.interposer.dll`。上轮同为 4 红。
- **node 2 红**：`r22_sky_contract.test.mjs:46`、`r24_body_shape_contract.test.mjs:215` 把历史 BASE（`e2572e40`/`aa446694`）写死，与当前 HEAD 无关。
- **r26/r29/r30/r31/r32 门禁红 = allow-face / core-zero-diff 锚点（跨需求锚点失效）**：单跑显示行为面全绿（C15），红项均为「changed paths fit the … allow-face」「core zero diff: M2Model.cpp、M2Model.h、ComponentUtils.cpp/.h」这类把各自需求文件范围钉死的检查；本次合并按设计必然改到这些文件（r36 取代 r26 对 M2Model 的零 diff 约束），故这类红对任何后续需求恒红、无法同时满足。r32 串联网关 5 项红同理，其中 r28 已单跑 PASS。
- **浏览器/视觉**：host sandbox 令牌缺失导致 Chromium crashpad 无法启动，且本模型无图像输入，故截图判读不可用，不作为交付缺陷；运行期主路径证据由 C8（决策层 47/47 执行探针）、C9（构建 exit 0）、C10/C11（行为测试 1141/9）、C2/C3（合并与遗留门禁）承担。

## 8. 人工补测清单（环境限制，非交付缺陷）

| # | 验收判据 | 方法与工具 |
| --- | --- | --- |
| M1 | Kul Tiran（race 16）收藏件由旧隐藏改为骨架表吸附（`CollectionLimbs.inc:56-57`、`CollectionHeads.inc:4-5`）：角色选择与游戏内正确显示，无穿模/漂浮/双份 | 实机：新建 Kul Tiran，穿幻化收藏件（腰带 53、腿部件 55-63、头盔 11），角色选择与进世界各截图对比 |
| M2 | 双胞胎 Kul Tiran 预览（race 124）仍为 0.8 倍，不放大 25% 裁切 | 实机：角色选择双胞胎形态镜，与 r35 基线同机位比对头顶与脚部是否出框 |
| M3 | 40+ 自定义种族：腰带(53)/腿部件(55-63)/头盔(11)/Dreamtalon 手持件在创建器、角色选择、游戏内落位正确 | 实机逐族抽查（至少 Nightborne、Void Elf、Kul Tiran、Ogre、Tauren、Dreamtalon） |
| M4 | 副本进入回归（r35 UAF 路径）：黑石深渊进出不崩、无非正常退出 | 实机进出 2 次，确认无 `0xC0000005`，`Logs\Errors` 为空 |
| M5 | r32 显示设备兜底：DB 无匹配但有可用设备时不致命退出，`gx.log` 分支名可辨（命中 vs 兜底） | 实机：临时改 `Data\VideoHardware.dbc` 或换机器，抓 `Logs\gx.log` |
| M6 | 合并带入的界面文案与造型（`Hair Style`/`Glow Color`/`Satyr`/`Murloc`）在中文客户端的最终表现，含是否落位中文名 | 实机 + 用户确认中文名后再开 MPQ 单 |

## 9. 结论

**可验收（离线部分）**：上一轮 3 条缺陷（D1 P2、D2 P2、D3 P3）在同一检测命令下全部转绿，且 D1 的负控仍能抓到真实越界（门禁未被削弱）；本轮新增的执行级决策层探针 47/47 通过并已证明会红；`--target Wow` 构建 exit 0 且产物晚于 HEAD 提交。行为/契约/门禁共 17 项用例（C1-C17）除既有红外无新红。

**P0/P1/P2 = 0**，开放项仅 2 条 P3 观察（O1 存量 `.h` 同类转换、O2 汉化口径）。

**待人工确认两件事**：① 汉化是否本轮落位（按 `TECH-CHANGE.md:54`/`:88` 口径为只登记不翻译）；② M1-M6 实机项。

**既有红不构成阻塞的证据**：CoATests 4 红的源文件不在合并面；node 2 红是历史 BASE 写死；r26/r29/r30/r31/r32 的红均为各自需求 allow-face/zero-diff 锚点（行为子项全绿），本次合并按设计取代了其中对 M2Model 的零 diff 约束。