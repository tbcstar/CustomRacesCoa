# r44 验收报告 · 原十族脸部错乱定因

> 阶段：acceptance（验收负责人）｜分支：CoA64 @ a96bccca（工作区含未提交 r44 产物）｜产物夹：docs/teamflow/20261226-r44-original-races-face/
> 契约来源：本需求为 tech 驱动（meta.json mode=tech），产物夹无 PRD.md；验收准则取自 TECH-CHANGE.md §6「验收底线 ①②③」与任务拆解 T1–T5、范围禁令，并对照用户原始诉求「是否 64 位客户端原因 + 原十族花脸恢复」。

## 1. 结论

**❌ 不通过（验收未就绪，FAIL）。** 交付仅完成 T1 只读探针与 T4 现状钉桩夹具：32/64 同机位实机对照（A1）未做，`verdictHint=unknown`、`manualA1.inputFlag=pending`；根因未定，原十族花脸未修复，T2/T3 未触发，没有「修复前红 → 修复后绿」断言。唯一开放阻断缺陷 D1（P1）仍未关闭。本结论不是对产品的处置决定，处置由人工裁定（见 §5）。

## 2. 验收项逐条核对

| # | 验收准则（出处） | 结果 | 证据 / 说明 |
|---|---|---|---|
| 1 | 明确回答「32 位是否同样 + 是哪一层」（TECH-CHANGE §6①、T1、用户原始问题） | ❌ 未达成 | 自跑 `artifacts/r44_layer_probe.json`：`verdictHint=unknown`、`manualA1.inputFlag=pending`；TECHNICAL §2 七行 32/64 对照全部「待人工实机验证」；自跑 D1 门 exit 1 |
| 2 | 原十族花脸恢复、症状消失（§6③、用户诉求） | ❌ 未达成 | 无任何 C++/MPQ 修复；自跑 `git diff --name-only HEAD -- WoW CoA Engine` 为空；肉眼复核输入截图 `docs/teamflow/20261226-original-races-face-input/01-orc.png`：CoA64 兽人面部仍为浅色人类五官状 |
| 3 | 先红后绿的回归断言：旧状态红、修复后绿（§6、T4） | ❌ 未达成 | 夹具仅钉现状：自跑 `node --test Tools/__tests__/r44_original_races_face.test.mjs` → exit 0，8 tests / 7 pass / 0 fail / 1 skip（live 项默认跳过）；无缺陷态红→绿，仅 T4 的负控（篡改哈希副本变红） |
| 4 | 证据可复查：exe 指纹、文件哈希/行号、命令 exit（§6②、T1） | ✅ 通过（离线部分） | 探针 JSON 实存：CoA32 `E7C2A69C…F97C6`、CoA64 `E15BBF3D…216E0`、`classicFaceRows` 15,475、`textureStatus` 24,034；TECHNICAL §3–§7 记录完整；自跑 D2 门 exit 0、D3 门 exit 0 |
| 5 | H1 数据层检验（TECH-CHANGE §3 A2 前置） | ◐ 部分完成、未定论 | 贴图名/BLP 载荷：12,957 共享 FACE 键 0 名称差、23,301 同 SHA、0 不同、733 两侧同缺（QA 独立重算，见 QA-REPORT §3）；但 6,245 行 FACE `flags` 不同且改变可选脸集合（selection 1/3/6 通过数 5,765/5,794/5,968→0），H1 flags 子项未排除；H3 未检验 |
| 6 | T2 数据面最小修复（仅 T1 判 data 且用户确认后） | — 条件不满足，未触发 | 未创建 `r44_apply_data_fix.py`；未改任何 MPQ/Data；该项不判通过也不判失败，但整体目标因此未达成 |
| 7 | T3 代码面最小修复（仅 T1 判仅 64 位 code/H2 后） | — 条件不满足，未触发 | C++ 零改动；无 revert/apply 二分结果 |
| 8 | 范围受控与既有行为零回退（§4 禁令、§6 全量 floor） | ✅ 仓库层面通过；实机零回退未验证 | 自跑 `git status --porcelain -uall`：仅 ` M docs/teamflow/memory.md`、r44 文档/测试、r44 输入截图，无 C++/MPQ/默认 cvar/r43 Lua/AGENTS.md 改动；QA 记录全量 node 126 tests / 123 pass / 2 既有白名单红 / 1 skip，CoATests 1149 / 4 既有环境红（引用 QA，未自跑） |
| 9 | 实机项（§6：世界内/理发店/收藏预览、gx.log、≥5 次创建切换） | ⏳ 待人工实机验证 | TECHNICAL §8 全部标注待人工；本轮未启动 CoA32/CoA64 GUI |
| 10 | 架构一致性（强制性质量门） | ✅ 无偏离、无重复实现 | 实施符合架构蓝图当前「T1 只读判层」范围：只新增只读探针与钉现状夹具，未改任何 C++，未复制索引链/贴图通道；蓝图中的 T2/T3 未执行是因为层未判定，非擅自换实现。架构项通过不能弥补核心目标未达成，故不改变结论 |

### 2.1 本轮自跑与本报告引用 QA 的边界

- **自跑**：探针 JSON 字段读取；r44 夹具（默认，exit 0，8/7 pass/1 skip）；`qa_r44_d1_layer_gate.mjs`（exit 1，stderr：`r44 layer undetermined: verdictHint=unknown a1=pending`）；D2 门（exit 0）、D3 门（exit 0）、`node Tools/comment_budget.mjs`（exit 0，`OK, 344 grandfathered files`）；`git diff --name-only HEAD -- WoW CoA Engine`（空）；`git status --porcelain -uall`；肉眼查看 `01-orc.png`。
- **未自跑、引用 QA-REPORT §3**：live MPQ 夹具（`R44_LIVE_MPQ=1`，8/8 pass）、全量 node 套件、CoATests 全量、独立老客户端基线全量重算（86.4s，f782b232…/02f09a5a… 指纹）、flags 选择影响与迁移分布重算。接受验收指令「不重跑 QA 全量套件」。

## 3. 开放阻断缺陷

| 编号 | 严重级 | 模块 | 影响（破坏了什么） | 检测命令 |
|---|---|---|---|---|
| D1 | P1 | 功能/定因：T1→T2/T3 链路（原十族 legacy CharSections→BLP 外观装配） | A1 未做、层未判、根因未定；原十族脸部仍花脸、像人类；无 T2/T3 修复，无修复前失败→修复后通过的断言；核心验收底线①②未满足、③原十族恢复未满足 | `node logs/teamflow/tf-my3um4vd-gkmqsf/scripts/qa_r44_d1_layer_gate.mjs`（现 exit 1，输出 `r44 layer undetermined: verdictHint=unknown a1=pending`；通过判据：exit 0 且 verdictHint 为 data/code、manualA1 不再 pending，并补齐红→绿） |

已关闭缺陷（不计开放）：D2（P2，H1 证据门）门 exit 0；D3（P2，flags 影响披露）门 exit 0——均本轮自跑复核。

**非阻断观察（P3，交人工）**：`.gitignore:65` 的 `artifacts/` 规则使 `artifacts/r44_layer_probe.json` 被忽略（`git check-ignore -v` 证实），仓库历史中所有任务夹 `artifacts/` 均 0 个被跟踪；而 r44 夹具 group 1–5、8 依赖该 JSON。若后续提交交付物，需人工决定 force-add 或把证据改存非忽略路径，否则干净检出上夹具会因证据缺失失败。此为本仓库既有约定问题，非 r44 引入。

## 4. 人工补测 / 返工路径（关闭 D1 所需）

1. 人工按 TECHNICAL §2 做 A1：关客户端 → 备份 WTF/Cache → `D:/Game/ascension-live - 副本/CoA32.exe` 进角色创建，对兽人/矮人/暗夜/牛头人/血精灵 + 人类、亡灵对照各截图 → 同机位用 `CoA64.exe` 重复 → 回填 `verdictHint`（`--a1-result both_present|both_normal|only64_present`）。
2. 按判定层执行 T2 或 T3（both_present 优先查 H3 与 flags；only64_present 走 H2/T3 的 r36 hunk 二分），修复后更新夹具为「旧红新绿」，补 CoA64 原十族、新种族、世界内/理发店/收藏预览、gx.log、≥5 次切换实机项，再送 QA 与复验。

## 5. 处置决定请求（人工裁定，验收负责人不代决）

请人工选择其一：**① 返工（推荐）**——先完成 A1 实机对照并回填，按判定层修复后重验，D1 关闭前不合并；**② 带已知问题接受**——仅接受当前「只读探针 + 现状夹具 + 未定因未修复」的阶段性交付，原十族花脸问题另立任务跟踪；**③ 放弃/关闭本需求**。在人工决定前，本报告不宣称交付已通过，本轮不提交、不合并。

验收结论：❌ 不通过
