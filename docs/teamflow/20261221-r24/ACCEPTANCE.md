# r24 · 至高岭牛头人穿模（Body Shape 蒙皮）— ACCEPTANCE（验收报告）

- 阶段：acceptance（产品经理 / 验收负责人）｜日期：2026-12-21｜分支 `CoA64`｜HEAD `aa446694`
- 任务夹：`docs/teamflow/20261221-r24/`（PRD.md / TECHNICAL.md / QA-REPORT.md / 本文件）
- 输入：PRD（AC-1..AC-13）、TECHNICAL、QA-REPORT（第 3 轮返工复验，结论：不通过）、dev 结果摘要
- 本次运行在 QA 返工上限后由 host 停止，需求状态为 needs-human；本报告按 host 指令仍产出，供人工决策。

## 0. 结论摘要

**❌ 不通过（阻断验收）。** 主缺陷修复不成立：`Engine/Source/Model2/M2Model.cpp` 的 `BindAxisScale` 修正锚点取错（`at = joint * boneMatrix`，应为 `at = restPivot * boneMatrix`），真实模型离线复算 13/13 对 scaled parent-child 关节仍错位 1.0009 m（女）/ 1.1107 m（男），>5× 边仍 187/188 条（R24-QA-05，P0）。契约测试又把这个错误锚点写死为通过条件，TECHNICAL §0.4 与离线事实不一致（R24-QA-06，P2）。实机 AC 全部未验（本环境不能启动客户端）。

## 1. 验收方式与证据来源（自验 / 采信 QA 分列）

**我本人复跑 / 复查（acceptance 阶段自验）**
- `python logs/teamflow/tf-mxw539l0-89t1h1/scripts/qa_r24_pivot_anchor_check.py` → **exit 1**：`source anchors at joint (= parent-mapped pivot, already moved by the parent scale)`；female `jointGap=1.0009 m` worstPair (8,16)，male `jointGap=1.1107 m` worstPair (28,38)；`RESULT: FAIL - scaled joints tear: gap > 1e-4 m`。独立确认 P0 仍开放。
- `git diff aa446694 -- Engine/Source/Model2/M2Model.cpp` → 仅 +14 行 `bindAxisScale` 修正块，其中 `C3Vector at = joint * boneMatrix;` 确为错误锚点；`M2Shared.cpp` 相对 `aa446694` 0 diff。
- `Tools/__tests__/r24_body_shape_contract.test.mjs:158` 确有 `body.includes("C3Vector at = joint * boneMatrix;")` 断言（P2 自验成立）。
- 部署件只读哈希：`D:/Game/ascension-live - 副本/CoA64.exe` = `B95EA8C2E317DDE75C6F4C16D4FD6992BFFF32C89DBCF423284AF04A3E3D096F`（与基线一致，未被覆盖）。
- `bin/Win/CoA64.exe`：20,495,872 B，mtime 2026-12-21 08:44:55，SHA256 `C2C7E619B3BC722FC8270F84F1D42F6FD38275B049CC71EB1FF59E1C7105129D`（与 QA 记录一致）。

**采信 QA-REPORT（未在本阶段重跑 QA 全量套件）**
- 门禁实跑数字（check-r24 12/0、r24 Node 契约 7/7、Python 单测 17、全量 Node 61/61、comment_budget OK、build exit 0、git diff --check 干净、check.bat 1125 tests / 2 既有红）采信 QA §2 的实跑记录。
- 调色板局部索引语义、`boneCombos == dataIndex` 0 bad、有效索引越界 0、接缝顶点计数 3,936/4,734、`maxRatio 9.7×/31.2×`（anchored 应为 4.6×/15.0×）、twist 分支未覆盖等，均采信 QA 探针输出，未重新推导。
- 实机相关 AC 无任何截图 / 人工回填可查，QA 亦列为 BLOCKED（环境限制，非交付缺陷）。

## 2. PRD 验收项逐条对照

| AC | PRD 要求（简） | 验收状态 | 证据 / 原因 |
|---|---|---|---|
| AC-1 | 根因归属有可复算证据 | **FAIL（阻断）** | 根因归属本身已复算（`weighted influences 281356 / mismatches 0`；调色板映射契约成立，QA 探针），但对应修正锚点错误，失败机制未闭合（R24-QA-05）；FAIL 依据：自跑 `qa_r24_pivot_anchor_check.py` exit 1。 |
| AC-2 | 修复前后同条件对照，无尖刺拉丝 | **FAIL / 待人工实机** | 离线同机制代理判据不成立：13/13 对 scaled 关节仍错位 1.0009/1.1107 m、>5× 边 187/188（自跑与 QA 一致）；真实截图 A/B 未做，只能记「待人工实机验证」。 |
| AC-3 | 滑杆全 0/50/100/单项极值/混合矩阵 | **待人工实机验证** | 沙盒不能启动客户端；离线关节判据已先失败，实机矩阵未测。 |
| AC-4 | 显示装备开/关、逐槽 10 类、切换 ≥3 次 | **待人工实机验证** | 同上，无实机记录。 |
| AC-5 | 创建预览/游戏内/重登一致；男女 | **待人工实机验证** | 同上。 |
| AC-6 | 不靠禁用/隐藏/钳制滑杆或强关装备规避 | **PASS（采信 QA）** | 契约测试 3/7：BodyShape 37 滑杆与 AutoMesh 系数未改、cvar 无改动；共享路径仅保留正确调色板映射。 |
| AC-7 | ≥5 种动画下蒙皮正常、切模型无残留 | **FAIL 风险 / 待人工实机** | 离线接缝顶点 3,936/4,734 落在仍错位的 scaled parent-child 对上（QA）；twist 分支未套用修正（R24-QA-07，P3）；实机动作未测。 |
| AC-8 | 其它种族零回归；HD/斗篷等无关文件零 diff | **部分（离线）** | 无关文件零 diff 已离线证；共享路径修复范围与其它种族实机未验。另：为过全量 Node 套件修改了 r22 白名单（R24-QA-08，P3）。 |
| AC-9 | 无 NaN/Inf、无离群顶点、100 次切换/5 分钟稳定 | **待人工实机验证** | 无实机记录；离线关节撕裂属先决失败。 |
| AC-10 | 无每帧堆分配；p50 劣化 ≤2%；无卡顿/内存不涨 | **待人工实机验证** | 无 PresentMon 性能 A/B 记录；+14 行逐帧浮点运算不构成堆分配，但未实测。 |
| AC-11 | 根因回归测试 + build + node + comment_budget + check.bat + diff --check | **部分通过（门禁绿，但断言错误）** | 采信 QA：build exit 0、contract 7/7、py 17、node 61/61、comment_budget OK、diff --check 干净；但契约测试把错误锚点写死（R24-QA-06，P2）且 r22 白名单被改动（P3），门禁不能证明正确性。 |
| AC-12 | ≤6 步实机指引；QA/ACCEPTANCE 分列已验/待人工实机；未验不冒充 | **部分** | TECHNICAL §9 有 6 步指引；QA 报告与本文均分列已离线/待人工；但 TECHNICAL §0.4 写「真实根因已定位并修复」并把 rest-pose 残差只归因 twist，与离线证据不符（R24-QA-06，P2）。 |
| AC-13 | 记录新构建路径/mtime/SHA256；不覆盖部署件；按逻辑项拆 commit | **通过（离线）/ commit 未做** | 已复核：构建件路径/mtime/SHA256 见 §1；部署件哈希仍为基线 `B95EA8C2…096F`；改动仍在工作区（未提交），本 run 停止在 needs-human，不会提交或合并。 |

## 3. 架构一致性检查（M3 质量门）

- 注入蓝图的 T1「删除 `skin->m_bones[j]` 覆盖」已在第 2 轮被离线证据证伪（调色板局部索引才是引擎契约）；dev 保留该映射属有证据的合理偏离，非偏离蓝图的结构缺陷。T2 的 `audit_skin_binding.py` 复用 `audit_cape_chains.parse_m2`，无第二套解析器；5 个公开接口在位。T3 门禁 `check-r24-contract.mjs` 已交付，白名单只在契约测试维护，无两套列表。
- 接口存在性：`CM2Model::BindBodyShapeVertices()`、`CM2Shared::SetVertices(uint32_t,bool)`、`CM2Model::SetVertices(int32_t,M2SkinSection*,int32_t)` 均在位且编译链接通过。
- 结论：**未发现独立的 P1 架构缺陷或结构破坏**；R24-QA-05 / 06 属算法正确性与门禁断言问题，不是架构问题。

## 4. 仍开放的阻断缺陷

| 编号 | 级别 | 模块 | 破坏了什么 | Check 命令 |
|---|---|---|---|---|
| R24-QA-05 | **P0** | 引擎 / 蒙皮 · BodyShape `BindAxisScale`（`Engine/Source/Model2/M2Model.cpp`） | 修正锚点取 `joint`（已被父链放大），应为 rest pivot 的世界像；scaled parent-child 关节仍撕裂 1.0009 m（女，(8,16)）/ 1.1107 m（男，(28,38)），13/13 对未闭合，>5× 边 187/188，maxRatio 9.7×/31.2×；AC-1、AC-2、AC-7 不能通过 | `python logs/teamflow/tf-mxw539l0-89t1h1/scripts/qa_r24_pivot_anchor_check.py`（期望 exit 0：`source anchor: anchored`、两模型 `jointGap=0.0000 m`、`RESULT: PASS - scaled joints stay welded (gap <= 1e-4 m)`） |
| R24-QA-06 | **P2** | 技术记录 / 门禁 · TECHNICAL §0.4 与 `Tools/__tests__/r24_body_shape_contract.test.mjs` | 契约测试把错误锚点写死为通过条件（正确修复会先让它判红）；TECHNICAL 声称已修复并把 rest-pose 残差只归因 twist；AC-1、AC-11、AC-12 | `python logs/teamflow/tf-mxw539l0-89t1h1/scripts/qa_r24_stale_anchor_claims_check.py`（期望 exit 0：不含 `at = joint * boneMatrix` 断言、改为 restPivot 锚点；TECHNICAL §0.4 撤回不实声明） |

非阻断观察（P3，不阻断验收但应随返工处理）：R24-QA-07 twist 分支未套用修正（仅转身帧，实机重点观察）；R24-QA-08 r22 白名单被扩入 r24 文件（+14/-2）。

## 5. 待人工实机验证清单（未测，不得写成已修复）

AC-2 / AC-5：至高岭 female 创建预览 12 项滑杆 100% + 装备 ON 同条件截图对照，游戏内与重登各一次，male 同矩阵；AC-3 滑杆矩阵；AC-4 装备槽与开关；AC-7 ≥5 动作 + 切模型往返（重点转身 twist 帧）；AC-8 其它种族回归；AC-9 数值/切换 100 次/重登 5 次/5 分钟；AC-10 60 秒 p50 性能与内存；AC-12 的 ≤6 步取证指引见 TECHNICAL §9。本环境不能启动游戏客户端，以上无任何回填。

## 6. 人工决策请求（产品经理决定权在此，本报告不替其裁定）

需求已停在 needs-human。请人工在以下选项中决策：**（A）带已知问题接受到当前范围**（不推荐：P0 关节仍撕裂，主缺陷未修好）／**（B）返工**（推荐：把 `at` 改为 `restPivot * boneMatrix`，同步改契约测试与 TECHNICAL §0.4，重跑 R24-QA-05/06 的检测命令，再做实机 AC）／**（C）放弃本需求**。本报告仅给出验收事实与建议，不代替该决策；若选返工，需明确是否还采纳「保留调色板映射」这一偏离。

---

验收结论：❌ 不通过
