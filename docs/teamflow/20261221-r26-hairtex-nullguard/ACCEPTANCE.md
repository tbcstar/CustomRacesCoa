# r26 · 镜像/变形外观触发的 CharSections 空槽崩溃 — ACCEPTANCE（验收报告）

- 阶段：acceptance（产品经理 / 验收负责人）｜日期：2026-12-21｜分支 `CoA64`｜HEAD `b5f24c78`（6 个文件改动仍在工作树）
- 任务夹：`docs/teamflow/20261221-r26-hairtex-nullguard/`（TECH-CHANGE.md / QA-REPORT.md / 本文件）；基线依赖 `docs/teamflow/20261221-r25-r24-anchor-rework/`
- 需求契约：本需求为 **tech 驱动返工，无功能 PRD、不新增用户可见 AC**（TECH-CHANGE 第 3 行）；验收项 = 需求原文（修掉「收到镜像/变形外观数据时崩溃」）+ TECH-CHANGE §2/§3/§4/§5/§7 的契约
- 输入：TECH-CHANGE（含 §8 返工处置）、QA-REPORT（第 2 轮复验：4 条旧缺陷关闭、2 条 P3 文档项 OPEN、实机 5 项待人工）、dev 三轮结果摘要

## 0. 结论摘要

**⚠️ 有条件通过（离线闭环；实机 4 项 + 2 条 P3 文档项收口待办）。** 三处 P0 空槽守卫（`CharacterComponent.cpp:1778` ReplaceExtraSkinTexture / `:1820` ReplaceHairTexture / `:1871` LoadBaseVariation）与 P1 `keepRec` 判空（`:2864` SetPrevFacialFeature）均已落位；按 QA R26-QA-02 把取址统一到 `GetSectionsRecord` 缝位，全文件 `m_color[` 直读 **0 命中**（基线 3），索引改写与 `ComponentValidateBase` 共用同一份（`ComponentUtils.cpp:129-152` 与 `:156-187`；改写规则 `RetailRace.cpp:2322-2326` 对 Retail 映射种族强制 `style=color=0`）；`LoadBaseVariation` 的 `TextureCacheDestroyTexture` 已移到判空之后（`:1880-1883`），空洞时旧贴图原地保留、不标脏。

崩溃链已就地闭合：`SetBeardStyle`（`:1984`）在胡须 geoset 触发时调 `ReplaceHairTexture(1)`（`:2001`），该调用现在会在 `:1822` 的 `if (!rec)` 处带一行 hole 日志返回，不再走到 `rec->m_textureName[0]` 的 0x10 读。

**未判「通过」的两项**：① `0xC0000005` 读 `0x10` 的同条件复现 / 不复发、hole 日志、贴图观感，只能在实机回填——按团队规范未验不写已修复；② R26-QA-05/06 两条 P3 文档项未闭合，且我另发现 closeout 表少登记 1 个文件。

## 1. 验收方式（本轮我本人复跑，exit code 为实测）

| # | 检查 | 实测结果 |
|---|---|---|
| A1 | `node docs/teamflow/20261221-r26-hairtex-nullguard/scripts/check-r26-contract.mjs` | exit 0，**19/19 PASS**（8 条负向 self-test + 3 守卫 + 形状 + 降级顺序 + raw 链 + P1 + 4 零 diff/允许面），`RESULT: PASS` |
| A2 | `python -m unittest discover -s Tools/coa/tests -t Tools/coa -p test_character_component_null_guards.py` | exit 0，**Ran 8 tests，OK** |
| A3 | 同目录全量 `python -m unittest discover -s Tools/coa/tests -t Tools/coa` | exit 0，**Ran 72 tests，OK** |
| A4 | `node --test "Tools/__tests__/*.test.mjs"` | exit 1：**62 tests / 61 pass / 1 fail**，唯一红 = `not ok 26 - r22 whitelist: only the sky/fog owners…`（r24 回滚的设计内预期红），**零新增失败** |
| A5 | `node Tools/comment_budget.mjs` | exit 0，`OK, 348 grandfathered files` |
| A6 | `node docs/teamflow/20261221-r24/scripts/check-r24-contract.mjs` | exit 0，**12 passed / 0 failed**；`bin/Win/CoA64.exe` mtime `2026-12-21T08:20:45.135Z`、20,496,384 B、sha256 `098E0699…C1F0`；部署件未被覆盖 |
| A7 | `node docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-contract.mjs` | exit 0，**10/10 PASS**（含 stray 形状、锚点形状、header deps unexplained=0） |
| A8 | `node logs/teamflow/tf-mxwz2rlz-0yz4kj/scripts/check-r26-degrade-fidelity.mjs` | exit 0，**10/10 PASS**（A 降级保贴图 / A2 孪生同形 ×2 / C Retail 分支 / D 非法索引 / B 缝位一致性 + 4 条变异自检） |
| A9 | `git diff --check` | exit 0，无空白错误 |
| A10 | `cmd /c …\scripts\build-wow.bat`（`cmake --build out\build\x64-Release --target Wow`，pin `vcvars64`） | exit 0（增量 7 步，仅重生成 `WaystoneVersion.h`）；时序 src `16:18:10` < obj `16:20:12`（3,052,421 B）< `bin/Win/CoA64.exe` `16:20:45`——产物确为本轮源码 |
| A11 | 依赖链复核（gr） | `GetSectionsRecord`（`CharacterComponent.cpp:425-426`）→ `ComponentGetSectionsRecord`（`ComponentUtils.cpp:156-187`）；`ComponentValidateBase`（`:129-152`）与之执行**同一份** `RetailRaceSectionArguments` + `Eata::SectionArguments` 改写 |
| A12 | 部署件只读校验 | `D:\Game\ascension-live - 副本\CoA64.exe` sha256 `B95EA8C2E317DDE75C6F4C16D4FD6992BFFF32C89DBCF423284AF04A3E3D096F`、20,494,848 B、mtime `2026-12-20`——与基线一致，**未被覆盖** |

## 2. 验收项逐条对照

| 验收项 | 要求（简） | 验收状态 | 证据 / 原因 |
|---|---|---|---|
| AC-R26-1 | 三处 P0 空槽守卫：validate 之后、`rec->` 之前判空并 `return` | **已离线验证（PASS）** | A1 三条 guard 判据 + A2 断言；源码 `:1778/:1820/:1871` 绑定，`:1780/:1822/:1873` 判空，deref 在 `:1787/:1829/:1885` |
| AC-R26-2 | 取址必须经 `ComponentGetSectionsRecord`，禁止 raw 索引链 | **已离线验证（PASS）** | A1「no raw CharSections chain」；全文件 `m_color[` 命中 0（基线 3）；`ComponentCore` 内残留 4 处均在 `ComponentUtils.cpp:206/228/250/282` 既有判空查询函数里 |
| AC-R26-3 | 空洞时降级为「保留旧贴图 + 一行日志」，不销毁、不标脏 | **已离线验证（PASS）** | A8 A/A2/D 判据（guard 偏移 < destroy 偏移）；源码 destroy 在 `:1880-1883`、`SetDirtySections` 在函数尾 |
| AC-R26-4 | P1：`SetPrevFacialFeature` 的 `keepRec` 判空，与孪生 `SetNextFacialFeature` 同形 | **已离线验证（PASS）** | `:2864 if (keepRec && ComponentFlagsMatch(keepRec->m_flags, selection))`；孪生 `:2794`；A1/A2 各一条判据 |
| AC-R26-5 | 非法索引路径统一为「不动贴图」（原先 destroy 早于 validate） | **已离线验证（PASS）** | A8 D 行（`if (!ComponentValidateBase(` 偏移 < destroy 偏移）；变异 M2 删 validate 即转红；TECH §4 已如实记录该行为变化 |
| AC-R26-6 | 零 diff 红线：`ComponentUtils.*`、`M2Model.*`、`BodyShape.h`、cvar 默认值、渲染/HD | **已离线验证（PASS）** | A1 三条零 diff 判据逐文件比对 `b5f24c78`；`git diff b5f24c78 --stat` 仅 6 文件 |
| AC-R26-7 | TECH §5 的 9 条门禁逐条记录结果，且回归地板不新增失败 | **已离线验证（PASS）** | A1–A9 自跑；A4 唯一红为 r22 预期红；4 条既有 C++ 红未触碰（本单零 C++ 测试改动） |
| AC-R26-8 | 门禁本身非空转（能失败） | **已离线验证（PASS）** | A1 8 条 self-test（删守卫/还原 raw 链/destroy 提前/守卫后置/keepRec/越界改动逐一转红）；A8 4 条变异；py 侧另有 negctl 16/16 |
| AC-R26-9 | 不新增用户可见 AC、不加开关/不钳制功能 | **已离线验证（PASS）** | 改动仅守卫 + 日志 + destroy 位置；无 cvar、无 UI、无滑杆/装备逻辑变更（A1 cvar 零 diff） |
| AC-R26-10 | 改动面不越界、可单 commit 回滚 | **已离线验证（PASS）** | 6 个已跟踪文件 + r26 任务夹，全部在 TECH §2 声明面内（含 3 行 closeout 登记）；无配置/数据/资产变更 |
| AC-R26-11 | 文档可追溯（源码锚点、closeout 登记如实） | **未闭合（P3 文档项）** | R26-QA-05：§7 Q3 仍写 `SetBeardStyle:1972-1973`（实际 `:1984` / `:2001`）；R26-QA-06：§2 称 r25 判据「未变」，实际 `clean` 判据由 Model2/Retail/Tools 白名单改为 render-face 黑名单；另 §2 closeout 行只提 `CharacterComponent.cpp`，未提同批加入的 `Tools/coa/tests/test_character_component_null_guards.py` |
| AC-R26-12 | 实机：镜像/变形外观到达不崩 + 出现 hole 日志、正常外观零差异、重登/切模型一致、机器人排本路径 | **待人工实机验证** | 本沙箱无法启动客户端（既有环境限制）；离线只证明同一条契约缝隙被堵，不能证明观感与耐久 |

## 3. 架构一致性检查（M3 质量门）

| 注入蓝图条目 | 实际落点 | 判定 |
|---|---|---|
| 改动收敛到 `CharacterComponent.cpp` 一个源码文件，不并入 `ComponentValidateBase`、不动 `ComponentUtils.*` | 仅该文件 +25/−4（相对基线净 +25/−4）；validate 与 `Esteria::DirectSection` 早退次序原样；`ComponentUtils.*` 零 diff | **符合** |
| 「守卫放在三处 raw 索引链 deref 前，**不切** `GetSectionsRecord` 缝位」 | 返工轮**已切**到 `this->GetSectionsRecord(...)`（`:1778/:1820/:1871`） | **与注入蓝图文字不一致**——见下方说明 |
| 不抽 helper、不新增注释、不扩大调用点 | 三处各自内联同形守卫 + 同一 hole 日志；未抽 helper；注释零新增（`comment_budget` OK） | **符合** |
| 日志：一行一条、仅命中时、非每帧 | 三条 `DebugLog("**** CharSections hole: …")`；触发点为镜像数据/外观变更路径 | **符合（观察项见 O2）** |
| 历史夹/AGENTS.md 边界 | `AGENTS.md` 零改动；closeout 只动 r24 白名单与 r25 两个门禁脚本的**面/措辞**，未删既有判据（A6/A7 实证） | **符合** |

**对「切缝位」这条偏差的判定**：原始蓝图担忧「换成缝位会把索引语义从原偏好索引改为改写后索引，在『Retail 映射但模型未激活』场景改变贴图选择」。QA R26-QA-02 证明反方向更危险——raw 链跨过改写会**越过行宽读到相邻指针槽**（非 nullptr，判空兜不住，是本单第二次崩溃面）。返工选择缝位后，取址语义与 `ComponentValidateBase` 完全一致（同两份改写函数），且与文件内其余 20+ 调用方同构；原蓝图担忧的「改变贴图选择」实际是**回到 validate 已批准的那个槽**，即把「同一件事的第二套实现」消除。该取舍已由 tech 写入 TECH-CHANGE §3.2/§3.5，QA 已按新契约复验通过，故判**契约内的一致化**，不构成结构破坏或应提取未提取；但注入蓝图文本仍是旧口径，后续轮次若再注入同一蓝图会误判，**记录为观察项 O1**。

**结构结论**：无重复实现（raw 链这条第二套取址已消失）、无模块边界破坏、无应提取未提取（helper 未抽与蓝图一致）；`LoadBaseVariation` 两处 destroy 块（Retail 分支 `:1856-1861` 与非 Retail 路径 `:1878-1883`）为 4 行重复，属可接受的最小改动。

## 4. 非阻断观察与遗留

1. **O1（文档/流程）**：交付形态与注入蓝图不符（守卫位置），以 TECH-CHANGE §3.2 为准；建议下一轮若沿用 r26 蓝图，把「必须走 `GetSectionsRecord`」写进蓝图，避免旧口径被再次当作红线判定。
2. **O2（观感风险，需实机确认）**：`ReplaceHairTexture` 命中空洞时保留的是 `m_baseVariation[HAIR].m_texture[0]`，若该槽本身为空，可见结果可能是**头发不绘制**而非旧发色；这是 Q1 口径 A 的既定取舍，但必须在实机记录实际观感（§5 第 2/4 步），若出现白/黑头发需回退 Q1 口径 B 另立需求。
3. **O3（重复日志）**：`SetBeardStyle` 每次重新合成都可能再次触发 `ReplaceHairTexture(1)` → 空洞时每次一行日志。触发面是外观变更而非每帧，量级可接受；实机读日志时按此理解。
4. **O4（日志语义）**：hole 日志打印的是**偏好原值** race/sex/var/color，不含改写后的索引（TECH Q2 已声明），实机对表时勿按改写值核对。
5. **R26-QA-05 / R26-QA-06（P3）**：两条文档项属实（我逐条复核：`TECH-CHANGE.md:106` 与 `:21`），不影响功能判定，但会让后续轮次按错锚点/错判据工作，应在下次触碰该夹时一次性改掉（同夹不可变原则下，随下一轮需求或 host 收口处理）。
6. **closeout 登记不全（我新增，P3）**：TECH §2 closeout 表第 1 行只写 r24 `ALLOWED_PATHS` 追加 `CharacterComponent.cpp`，实际同批还追加了 `Tools/coa/tests/test_character_component_null_guards.py`（`r24_body_shape_contract.test.mjs:56`）。
7. **提交面**：6 个已跟踪修改 + 1 个未跟踪任务夹；`logs/`、`out/` 被 ignore；无 mpq/m2/blp 新增。commit 拆分按 r24/r25 同口径由 host 收口（TECH §6：单 commit 可 revert）。

## 5. 人工实机取证（6 步，每步一条操作 + 日志/截图 + 判读）

1. 用**验收副本** exe（不覆盖部署件 `B95EA8C2…096F`）启动客户端，进角色创建/游戏内，走「机器人排本」镜像路径（或等价的镜像/变形外观触发：队友镜像、变形形态）。判读：**不闪退**。
2. 读 `Error.txt` / `Logs/gx.log`，检索 `**** CharSections hole:`。判读：命中空洞时恰好**一行**、含 race/sex/var/color；无该行说明未命中空洞（不算失败，需换角色/外观组合再试）。
3. 同一角色做正常外观操作（换发色/发型/肤色/胡须各一次，再切回原值）。判读：外观与改前逐项一致，无白/黑贴图、无新错。
4. 对命中空洞的角色观察命中部位渲染（头发/extra skin/base variation）。判读：不出现白/空贴图或明显错色；若头发整体消失，按 O2 记录并回退 Q1 口径 B 讨论。
5. 重登 5 次 + 切换模型往返（创建预览→游戏内→返回）各 3 次。判读：外观无残留、无崩溃、日志无新错。
6. 机器人排本完整跑一遍（组队、进本、战斗、出本），同时观察帧时间与内存。判读：无新卡顿（>50ms）/无内存持续上涨/无崩溃。

## 6. 条件（全部关闭后再出「通过」）

- **C1（实质，人工）**：实机回填 §5 六步，重点是 AC-R26-12 的「同条件不崩 + hole 日志出现」与 Q2 场景（Retail 映射但 `RetailRaceActive=false`，即 `RetailRace.cpp:2322-2326` 会强制 `style=color=0` 的种族）。任一项仍崩即返工。
- **C2（文档）**：修掉 R26-QA-05 锚点残留、R26-QA-06 措辞宽于事实、以及本节 §4.6 的 closeout 登记遗漏。
- **C3（流程）**：host 按 TECH §6 收口单 commit 并记录 SHA，闭合可回滚声明。

## 7. 未验声明

本报告不把任何实机项写成「已修复 / 已通过」。离线证据只证明：①三条消费端契约缝隙已被同构守卫堵住；②取址回到与 validate 一致的唯一缝位；③空洞分支保留旧贴图且不标脏。**用户可见的崩溃消失、贴图观感、重登/切模型耐久、机器人排本路径稳定性，均以 §5 的人工实机回填为唯一终局证据。**

---

验收结论：⚠️ 有条件通过