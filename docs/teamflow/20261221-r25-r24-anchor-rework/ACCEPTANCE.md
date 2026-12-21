# r25 · r24 验收阻断项返工（BindAxisScale 锚点）— ACCEPTANCE（验收报告）

- 阶段：acceptance（产品经理 / 验收负责人）｜日期：2026-12-21｜分支 `CoA64`｜HEAD `af294381`（改动仍在工作树）
- 任务夹：`docs/teamflow/20261221-r25-r24-anchor-rework/`（TECH-CHANGE.md / QA-REPORT.md / 本文件）；本需求不新增功能 PRD，功能 AC 明文沿用 r24 PRD 的 AC-1..AC-13（TECH-CHANGE 第 4 行）
- 基线依赖：`docs/teamflow/20261221-r24/`；返工对象为 r24 ACCEPTANCE §4 的 R24-QA-05（P0 锚点）/R24-QA-06（P2 门禁与文档）
- 输入：TECH-CHANGE、QA-REPORT（第 2 轮复验：离线通过、实机待人工）、dev 结果摘要

## 0. 结论摘要

**⚠️ 有条件通过（离线闭环，实机与收口待办）。** r24 的 P0 已闭环：锚点改为 `C3Vector at = restPivot * boneMatrix;`（`Engine/Source/Model2/M2Model.cpp:6008`），真实模型离线复算 13/13 对 scaled 关节 jointGap **0.0000 m**（女/男）、>5× 边 **0/17**、maxRatio 4.6×/15.0×（r24 为 1.0009/1.1107 m、187/188、9.7×/31.2×）；twist 帧经 `M2ModelBone::m_proceduralFlags` bit0 并入同一条世界空间收尾；r22 白名单整份回滚（blob `dfd7c9e1` = `aa446694`）。门禁自跑全绿：r25 10/10、r24 契约 8/0、全量 node 61 过 + 1 条设计内 r22 预期红、python 66 OK、comment_budget OK、`git diff --check` 干净、部署件哈希未变。

**未判「通过」的三项**：① 实机画面（AC-2/3/4/5/7/8/9/10/12）0 回填 —— 主缺陷唯一终局证据仍在人工侧；② r25 夹未落 ≤6 步实机取证指引（仅基线 r24 `TECHNICAL.md` §9 有，本报告 §6 回指复述以保可用）；③ commit 拆分按 r24 同口径由 host 统一收口，当前 HEAD 仍 `af294381`、10 文件在工作树。另记 2 项非阻断：`check.bat` 既有红由 2 条变 4 条需固化基线；R25-QA-03（P3）三子项仍在。

## 1. 验收方式与证据来源（自验 / 采信 QA 分列）

**本轮我本人复跑（命令即证据，exit code 为实测）**

| # | 检查 | 实测结果 |
|---|---|---|
| A1 | `node docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-contract.mjs` | exit 0，10/10 PASS（r22 rollback、r22 expected red、stray shape、stray parity、r24 contract、anchor shape、cape/wheel zero diff、q25 支探针 ×2、header deps） |
| A2 | `node --test Tools/__tests__/r24_body_shape_contract.test.mjs` | exit 0，8 pass / 0 fail |
| A3 | `python …/scripts/q25_pivot_anchor_check.py` | exit 0：`source anchor: restPivot`；female/male `scaledBones=17 pairs=13 jointGap=0.0000 m`；`>3× 121/147`、`>5× 0/17`、`maxRatio 4.6x/15.0x`、`RESULT: PASS` |
| A4 | `python …/scripts/q25_stale_anchor_claims.py` | exit 0：`RESULT: PASS`（§0.4 旧声明 0 残留） |
| A5 | r22 回滚字节：`git rev-parse aa446694:Tools/__tests__/r22_sky_contract.test.mjs` vs `git hash-object <该文件>` | 两侧均 `dfd7c9e1a48bebfd7a9800a1fffc0767d932b129` |
| A6 | `node --test "Tools/__tests__/*.test.mjs"` | 62 tests / 61 pass / 1 fail；唯一红 = `r22 whitelist: only the sky/fog owners…`（设计内预期红）；单独复跑同一条，stray 21 条全落 r24/r25 面，check-r25 的 stray shape/parity 已断言 |
| A7 | `python -m unittest discover -s Tools/coa/tests -t Tools/coa` | Ran 66 tests，OK |
| A8 | `node Tools/comment_budget.mjs` | OK，348 grandfathered |
| A9 | `git diff --check` | exit 0 |
| A10 | `out\build\x64-Release\bin\CoATests.exe CapePhysics` | 25 tests / 0 failed（非目标 cape 未受影响） |
| A11 | 构建件 / 部署件哈希与 mtime | `bin/Win/CoA64.exe` 20,496,384 B、mtime `2026-12-21T07:39:11Z`、SHA256 `07CC8432…F715`；源 mtime M2Model.cpp/.h `06:43:31Z`、BodyShape.h `07:13:30Z`、check.bat `07:32:43Z` → 二进制晚于全部源；`D:/Game/ascension-live - 副本/CoA64.exe` SHA256 `B95EA8C2…096F`、20,494,848 B、mtime `2026-12-20T01:44:35Z`（未被覆盖） |
| A12 | `git diff aa446694 -- Engine/Source/Model2 Engine/Source/Retail/BodyShape.h` | 仅 3 文件：M2Model.cpp +23、M2Model.h +3/−1、BodyShape.h +7/−7；未含 `at = joint * boneMatrix` |

**采信 QA-REPORT（本阶段未重跑）**：全量构建 exit 0（QA 15:39 产出上表二进制）、`check.bat` 1125 tests / 4 red、E14 头依赖分类（objects=2146 / zero=62 / explained=62 / blind=0）、E15 改头后消费者重建、E16 白名单对抗性负测（两个门禁真会红）、E19 R25-QA-03 三子项。

## 2. PRD 验收项逐条对照（AC-1..AC-13；AC-18..AC-30 不属本需求 face）

| AC | 要求（简） | 验收状态 | 证据 / 原因 |
|---|---|---|---|
| AC-1 | 根因归属有可复算证据 | **已离线验证（PASS）** | A3 复算锚点=restPivot 且 gap=0；`TECHNICAL.md §0.4` 已就地改口（A4），失败机制写明（父链已放大后仍绕 rest pivot 缩放，混权接缝被拉开） |
| AC-2 | 修复前后同条件对照无尖刺/拉丝 | **待人工实机验证** | 实机截图 A/B 未做；离线同机制代理判据成立（13/13 对 gap=0）；PRD AC-2 明文允许实机基线暂缺时记待人工、但离线须覆盖同一机制 —— 已覆盖 |
| AC-3 | 滑杆全 0/50/100/单项极值/混合矩阵 | **待人工实机验证** | 环境不能启动客户端；离线只覆盖 scaled 关节几何，不覆盖画面矩阵 |
| AC-4 | 显示装备开/关、逐槽 10 类、切换 ≥3 次 | **待人工实机验证** | 同上 |
| AC-5 | 创建预览/游戏内/重登一致；男女同矩阵 | **待人工实机验证** | 同上；离线复算男女两模型均 gap=0，但三处一致需实机 |
| AC-6 | 不靠禁用/隐藏/钳制滑杆或强关装备规避 | **离线 PASS** | A2 契约 test 3 逐项 pin 37 项滑杆名表与 AutoMesh 系数；无新 cvar、无开关；`CapePhysics*` 零 diff |
| AC-7 | ≥5 种动画蒙皮正常、切模型无残留 | **待人工实机验证** | twist 通道离线已覆盖（`BodyShape.h:601-613` `anchorPivot=true`，乘序 `A·(R·M)` 不变，A1 anchor shape PASS）；动画帧表现只能实机 |
| AC-8 | 其它种族零回归；HD/斗篷等无关文件零 diff | **部分（离线）** | 无关面零 diff：A1 cape/wheel zero diff、stray 面不含 HD/渲染/斗篷；其它种族与默认外观实机未验 → 见 §7 C1（修正在共享 `BindAxisScale`/twist 路径，风险最大项） |
| AC-9 | 无 NaN/Inf/离群顶点；100 次切换/重登 5 次/5 分钟稳定 | **待人工实机验证** | 离线复算无 NaN（探针按引擎公式蒙皮），但切换耐久与 `Error.txt`/`gx.log` 需实机 |
| AC-10 | 无每帧堆分配；p50 劣化 ≤2%；无卡顿/内存不涨 | **待人工实机验证** | 改动为逐帧常数次浮点运算（+10 行），无分配、无新分支外的结构变化；无帧时间 A/B 数据 |
| AC-11 | 根因回归测试 + build + node + comment_budget + check.bat + diff --check | **离线通过（判据边界见 §4.2）** | A1/A2/A6–A9 自跑全绿；build exit 0 与 `check.bat` 1125 tests 采信 QA；`check.bat` 4 red = 2 条既有环境红（`DxvkTest.cpp:92`、`StreamlineTest.cpp:111`）+ 2 条零 diff 面上的 HEAD 既有红（`HotPatchTest.cpp:216`、`RealmDataTest.cpp:27`） |
| AC-12 | ≤6 步实机取证指引；已验/待验分列；未验不冒充 | **部分满足** | 分列已满足（QA-REPORT §7–§8、本报告 §6–§8）；≤6 步指引只在基线 r24 `TECHNICAL.md` §9，r25 夹未复述 → 本报告 §6 回指补齐，条件 C3 要求落回交付夹 |
| AC-13 | 构建路径/mtime/SHA256；不覆盖部署件；按逻辑项拆 commit | **构建与部署件通过；commit 未做** | A11（路径/mtime/SHA256/部署件哈希一致）；提交由 host 统一收口（r24 同口径），当前 HEAD 仍 `af294381` → 条件 C2 |

## 3. 架构一致性检查（M3 质量门，对注入蓝图逐项）

| 蓝图层 | 实际落点 | 判定 |
|---|---|---|
| `M2ModelBone::m_proceduralFlags`（`00AC`，bit0=后乘路径收尾） | `M2Model.h:467`；构造清零 `M2Model.cpp:4197`；写入仅 3 处（构造、setter `:2294`、legacy boneId 入口 `:2115` 显式清零），读取 1 处（`:5979`） | 符合，且不是第二套并行意图通道 |
| 意图与矩阵**同一次**写入，默认 `false` | `SetBoneProceduralTransformByIndex(index, matrix, anchorPivot=false)`（`M2Model.h:287` / `.cpp:2282`）；2 参写者（cape/轮子）天然清旧意图 | 符合 |
| 0x100 前乘 / 0x80 后乘共用一条世界空间收尾 | `M2Model.cpp:6003-6012` 唯一 `at = restPivot * boneMatrix`，`bindAxisScale || anchorJoint` 一段收尾；未出现第二条 weld | 符合（无重复实现） |
| twist 由 BodyShape 声明意图、乘序不变 | `BodyShape.h:601-613`：`matrix = twistBase[t] * matrix`、`flags = ProcedurallyDriven`、`anchorPivot = true` | 符合 |
| cape/轮子默认不锚定、零改动 | `CapePhysics.h:498` 仍 2 参；A1 第 7 检 cape/wheel zero diff PASS | 符合 |
| 门禁：r24 契约改断言/白名单、r22 整份回滚、r25 检查脚本 | A1/A2/A5/A6 实测；`check-r25-contract.mjs:77-81` 从 r24 测试源码读 `ALLOWED_PATHS`/`TASK_PREFIX`/`R25_PREFIX`，不重写第二份 diff 扫描 | 符合（无白名单漂移） |
| 历史夹就地更正、AGENTS.md 不动 | `git status` r24 夹仅 `TECHNICAL.md` §0.4；AGENTS.md 零改动 | 符合 |

**结构风险（不构成返工）**：① `check.bat` 内嵌单行约 60 行 PowerShell 头依赖守卫，可读性差、每次构建都跑一次（见 §4.1）；② `Tools/WowClient/CMakeLists.txt` 补 `Lumenveil` 是既有潜伏断链（不补则全量重编必然 LNK2001），已在 TECH-CHANGE §2 声明，属「不修就无法重建」的必要基础设施修复，非越界夹带。**结论：符合蓝图；未发现模块边界破坏、重复实现或应提取而未提取的抽象。**

## 4. 非阻断观察（不阻碍本次交付，下次迭代收口）

1. **R25-QA-03（P3）**：`check.bat` 守卫在 `STILL BROKEN` 时只打印不退出，仍继续构建（仅构建 errorlevel 判失败被修）；`%TEMP%\coa_showincludes_probe` 残留 `out.txt/p.cpp/p.h/p.obj`；`chcp 65001` 污染调用者代码页。守卫失效时静默继续，正是 r24 「二进制可能不含源码改动」的成因，建议改硬退出并清理。
2. **既有红基线漂移**：A6/A11 之外，我复跑 `CoATests.exe HotPatch` → 10/1（`HotPatchTest.cpp:216` 能力包期望字节）、`RealmData` → 6/1（`RealmDataTest.cpp:27` `BuildInfo==12340`）。两文件零 diff、断言依赖客户端数据/HEAD 期望，与本改动无关；成因是头依赖修复后首次全量重编让测试二进制反映 HEAD（r24 记录的「2 红」来自陈旧测试二进制）。AC-11 按「既有/环境红」判通过，但 4 条清单必须固化，否则既有红边界继续漂移。
3. **r22 预期红常驻**：TECH-CHANGE Q1 采用 A（保留红 + check-r25 断言 stray 形状，A1 已证明能区分「预期红」与「新增越界」）。Q1-B（改为字节 pin 自身以恢复全绿）留人工下次拍板。

## 5. 交付面与工作区洁净

`git status`：10 个已跟踪修改（M2Model.cpp/.h、BodyShape.h、`Tools/WowClient/CMakeLists.txt`、r22/r24 契约测试、`Tools/coa/check.bat`、`Tools/comment_budget.json`、r24 TECHNICAL、memory.md）+ 3 个未跟踪（r25 夹 QA-REPORT/TECH-CHANGE/scripts），全部在 TECH-CHANGE §2 声明的影响面内；`logs/`、`out/` 被 ignore；`AGENTS.md` 零改动；无 mpq/m2/blp 新增、`races-extras/.../wowdecomp` 上游副本未触碰。`comment_budget.json` 是**收紧**（删 `BodyShape.h: 3` 祖父条目，A8 通过），非放松。

## 6. 人工实机取证（≤6 步；回指并复述基线 `docs/teamflow/20261221-r24/TECHNICAL.md` §9；每步一条聊天栏/控制台操作 + 截图或连续帧 + 判读）

1. 用**验收副本** exe 启动（不覆盖部署件）→ 角色创建选「至高岭牛头人」女性，Extra Customization: ON / Body Sliders: ON / 显示装备 ON → 全 100% → 截图；判读：无横跨画面的尖刺/拉丝，本体可见。
2. 同角色把 `BreastSize`、`ButtSize` 拉回 50（其余 100）→ 截图；判读：同样无尖刺（证明修复不靠关滑杆）。
3. 全 0 → 全 50 → 单项 100 → 全 0 再回全 100，各一张；判读：外观随滑杆变化且稳定、无穿模。
4. 显示装备逐槽（头/肩/背/胸/手/腰/腿/脚/主手/副手）各开一次 → 静置 + 原地跑 3 秒连续帧；判读：装备贴身、无拉丝。
5. 进游戏出生点同外观同镜头截图 → 静置/原地转 360°/跳/拔收武器 → 判读；`/reload` 重登后再截一张 → 判读三处一致。
6. 换男性至高岭 + Nightborne / Centaur / Ethereal / Sylvari / Slime Giant（女、全 100%）各一张，最后恢复默认 50 → 判读零新增穿模；记录 `Logs/BodyShape.log` 无新错。

## 7. 条件（三项全部关闭后再重出验收）

- **C1（实质，人工）**：实机回填 AC-2/3/4/5/7/8/9/10/12（对应 §6 六步与 QA-REPORT §7 M1–M10），任一项出现尖刺/拉丝即返工。重点是 AC-8 其它种族：修正落在共享 `BindAxisScale` 与 twist 路径，离线只覆盖至高岭女/男两模型。
- **C2（流程）**：host 按 `TECH-CHANGE §6` 拆三个独立可 revert 的 commit（C1 锚点 / C2 twist / C3 门禁+文档+memory）并记录 SHA，闭合 AC-13。
- **C3（文档/门禁）**：r25 夹补一行回指 r24 §9（或直接搬入六步）；把「既有红清单」固化进基线；`check.bat` 守卫改硬退出 + 清理 TEMP + 不污染调用方代码页（R25-QA-03）。

## 8. 未验声明

本报告不把任何实机项写成「已修复 / 已通过」。离线证据只证明**同一失败机制**（scaled 关节的锚点偏移）已闭合；用户可见的穿模消失、滑杆/装备矩阵、动作蒙皮、其它种族回归、帧时间与内存，均以 §6 的人工实机回填为唯一终局证据。

---

验收结论：⚠️ 有条件通过