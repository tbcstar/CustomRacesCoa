# 验收报告 · r34 BN* 返回值契约收口（`FriendsFrame.lua:368` 算术 nil）

- 任务夹：`docs/teamflow/20261222-r34-bn-nil-return-contract/` · runId `tf-mxy14z90-xsjkwb` · 分支 `CoA64` · HEAD `9b947ce5` · 终验轮次：QA 第 2 轮复核后
- 交付件身份：`bin/Win/CoA64.exe` 2026-12-22 09:53:35 / 20,534,272 B / SHA256 `B26A8D235448D35D…8C8AD37E`；4 个源文件 mtime 09:46–09:47 **早于** exe ⇒ 二进制即当前源码产物（修复轮只动测试/门禁/memory，未改 C++）
- 验收基线：本单为技术变更单（无独立 PRD.md），验收项取自 `TECH-CHANGE.md` §3 技术方案要点、§4 契约清单、§5 行为兼容性、§6 回归与验证计划、§7 风险，另加交付边界约束

## 1 结论

离线可验收项 **13/13 通过**；架构与蓝图一致（1 处文字级偏差已核销，见 §3）；无 P0/P1/P2 缺陷，P3 仅 1 条契约外观察（有判据不修）。全量地板 2 红为 r22/r25 run-bound 白名单（历史既有，非本轮引入）。实机 6 项**待人工**，本报告不代判通过。

## 2 验收项逐条核查

| # | 验收项（来源） | 复跑判据 / 证据 | 结论 |
| --- | --- | --- | --- |
| AC-1 | 18 个 value-returning BN* 早退分支一律「先推契约元组再 return 个数」，不留裸 `return 0`（§4） | 门禁 r34 契约 6/6；抽查 `BattlenetUI_Scripts.cpp:488-492`（nil,0,0 / return 3）、`:46-52`（5 值）、`:232/:244`（invite 走 pusher） | 通过 |
| AC-2 | 报错主点 `BNGetCustomMessageTable` 在非 BNet 登录服返回 `(nil,0,0)` 3 值，满足 `:1252` 三值赋值与 `:365/:368` 两次乘法（§1/§4） | Lua 5.1 探针 18/18；同一探针对「修复前形态」复现 `attempt to perform arithmetic on local numOnlineBroadcasts (a nil value)`，修复后差值=48 | 通过 |
| AC-3 | 「记录不存在」时 `givenName/surname` 推 `nil`（保 `FriendsFrame.lua:436 not givenName` 判据，不得渲染空行）（§3.2/§5） | `BattlenetUI.cpp:527-528` nil；桥 5 处空记录统一走 `PushEmpty*`（`RealIdBattleNet.cpp:257/271/297/311/334/340`），未复用恒 pushstring 的 `PushFriend` | 通过 |
| AC-4 | 14/14/5 元组单一作者，stock 与桥只做调用方、禁止内联 14 槽（§3.1） | `PushEmptyFriendInfo/ToonInfo/InviteInfo` 实现仅 `BattlenetUI.cpp:525/543/561`；全库 `return 14;` 只余两处真实 helper（:660/:734）与两处 pusher，早退分支无内联 | 通过 |
| AC-5 | 桥元组与 stock 逐位对齐（14/14/14/5，类型同真实 helper）（§3.3） | 逐位核对：friend 槽 1 num/2-6 str·nil/7 bool/8 num/9-10 bool/11 str·nil/12 str/13 bool/14 num；toon 1 bool/2-4 str/5 num(-1.0)/6-12 str/13 num/14 bool；invite 1 num/2-3 str/4 str·nil/5 num —— 三组与 `BattlenetUI.cpp:572-661/:665-735`、`Scripts.cpp:253-280` 逐位同型 | 通过 |
| AC-6 | 桥接管 21→23（新增 `BNGetInfo`→`(OwnAccountId,0,nil,false,false)`、`BNGetCustomMessageTable`→`(nil,0,0)`），Forward 仍原样 `CallStock`（§3.4） | `RealIdBattleNet.cpp:48-50`（kNameCount=23）、`:449-472` 两实现、`:496-497` 注册、`:567/:597` Install/Uninstall 未改；`realid_native_bridge`+`realid_contract` 24/24 | 通过 |
| AC-7 | 数据语义零变化：真实取值路径不动，只补早退分支返回值（§5） | `git diff -U0` 删除行**仅**`return 0;` 与 1 个 `}`（`BNGetCustomMessageTable` 守卫/类型检查换序），无取值逻辑改动 | 通过 |
| AC-8 | 已合规 8 个接口与动作型 `BNSet*/BNSend*/BNRemoveFriend` 等不动；57 条注册表原样（§3.6） | 净增 76 行全部落在早退分支；`realid_contract` 断言注册表 57 行与函数集逐行一致（CRLF 容忍）12/12 | 通过 |
| AC-9 | 范围受控：不动 `GameUI.cpp:1760` 单挂载、不新增 .cpp/CMake、不动默认 cvar/API/分辨率/画质与 r27 致命面（§3.6/§5） | `git diff --stat HEAD -- WoW/Source/Ui/GameUI.cpp` 空；挂载点仍 `GameUI.cpp:1760 CoA::RealId::Bridge::Install()`；工作区仅 9 M + 2 ??，无构建产物/Config.wtf | 通过 |
| AC-10 | 回归与验证计划全部可复跑（§6） | 本单门禁 **10/10 PASS（exit 0）**：r34 契约 6、r33 桥 12、r33 realid 12、r30 4、r31 5、r32 11、注释预算棘轮 + diff 3、空白卫生、历史不可变 | 通过 |
| AC-11 | 全量地板如实报告（含既有红） | `node --test "Tools/__tests__/*.test.mjs"` → 111 tests / 109 pass / 2 fail：`not ok 27 r22 whitelist`、`not ok 44 T2 白名单` 均为整树 run-bound 白名单（历史既有，r22/r24 未含 r34 三文件），非本轮引入 | 通过（如实披露） |
| AC-12 | 构建与单测：Release exit0、CoATests 过、二进制可追溯到源码 | exe mtime 09:53:35 晚于全部源；`CoATests.exe RealIdBridge` 6/6（QA 记录，构建未再变更） | 通过 |
| AC-13 | 文档与口径：契约单落盘、历史夹不可变、memory 同主题替换、AGENTS.md 未越界（ADR-0008） | `git diff --name-only HEAD -- docs/teamflow/20261221-r33-realid-native-bridge` 为空；门禁 history immutability PASS；`memory.md` 为 r33 行就地替换 + r34 契约行 + r34 实机待办行，非 changelog 追加；AGENTS.md 未改 | 通过 |

## 3 架构一致性核查（M3）

| 项 | 蓝图要求 | 实测 | 判定 |
| --- | --- | --- | --- |
| 缺省 pusher 声明位置 | `BattlenetUI.h` static 区、紧邻既有 helper | `BattlenetUI.h:66-68`，紧随 `:63/:64`；`struct lua_State;` 已在 :11，无新 include | 符合 |
| pusher 实现位置 | `BattlenetUI.cpp`，与真实 helper 相邻同文件 | `:525/:543/:561`，紧接 `:572 BNGetFriendInfoHelper` | 符合 |
| 唯一作者 / 无重复实现 | 任何文件不得内联 14 槽 | 早退与桥空记录全部调用 pusher；`return 14;` 仅 helper 与 pusher | 符合 |
| 桥 vs stock 适配漂移 | 空记录不得复用恒 pushstring 的 `PushFriend` | 已改专用 pusher，adapter drift 消除；真实记录仍 `PushFriend/PushToon/PushInvite` | 符合 |
| 挂载点 / 编译单元 | 不动 Install/Uninstall、不新增 .cpp | `GameUI.cpp:1760` 未变，无 CMake 变更 | 符合 |
| 抽象缺失 | 不应出现「stock 早退」与「桥空记录」各自生产元组 | 已收敛到静态 pusher，未引入多余抽象层 | 符合 |

**偏差核销（非返工项）**：蓝图文字把 toon 缺省写作 `race/class=0、level="0"`；实现取 `""`（`BattlenetUI.cpp:549-555`）。判据：真实 `BNGetToonInfoHelper`（`:693-713`）对这三槽**恒 `pushstring`**，取 `0` 会引入类型漂移；`""` 与真实路径「字段缺失」分支逐位同型，消费侧（`FriendsFrame.lua:2456`、`RealId.lua:50`）只展示/取 faction。故按实现口径接受，属「更贴合契约」而非偏离蓝图意图。

## 4 QA 缺陷复核

- D1（P2，改写 r33 历史脚本）：**已关闭** —— r33 夹 diff 为空；根因改为 `Tools/comment_budget.mjs` EXCLUDE + `comment_budget_diff` 永久门禁（3 pass）+ `check-history-immutable.mjs`。
- D3（P3，契约测试依赖 runId 快照会静默 SKIP）：**已关闭** —— 消费形态已内联为夹具，快照缺失仅 diagnostic：6 pass / 0 skipped。
- D2（P3，契约外 3 个函数守卫块仍裸 `return 0`：`BNCreateConversation`/`BNIsBlocked`/`BNGetMaxPlayersInConversation`）：**维持 P3、判据不修** —— tracked lua/xml 与 262 个 FrameXML 快照均 0 消费；已在 `docs/teamflow/memory.md` 显式登记，下轮不得当新缺陷重报，出现消费方时按同一 pusher 口径收口。

## 5 实机待验（不计入离线通过，不得自判通过）

取证前置：用 `bin/Win/CoA64.exe`（mtime 2026-12-22 09:53:35、SHA256 `B26A8D23…AD37E`）启动一次并留存 `Logs/gx.log` + 报错窗截图。M1 连点刷新好友窗 ≥5 次不再弹 `FriendsFrame.lua:368`；M2 好友增删/上下线刷新正常无空白行；M3 `/reload` 无重复条目；M4 非 BNet 登录服（试玩/RID 未启用）不报错且空列表；M5 邀请行与私聊行渲染可点；M6 选中/删除备注（note 槽 `""` vs nil 的实际显示）。

## 6 遗留与后续

- A3：`BNGetInfo` 的 toonId 无 Store 真值来源，固定 `0`；待 `RealIdState` 补 own toon id 再取真值（`RealIdBattleNet.cpp:454-455`）。
- A1/A2 为已选型可改项：若后续要求桥不接管 `BNGetCustomMessageTable`（23→22）或越界名字改空串（会渲染空好友行），属策略变更而非缺陷。
- 全量地板 r22/r25 两红属跨轮 run-bound 白名单；若要求全绿，应单列「白名单随 r34 扩展」任务，不在本单内改历史断言。

## 7 本轮复核复跑证据

- `node docs/teamflow/20261222-r34-bn-nil-return-contract/scripts/check-r34-contract.mjs` → exit 0，PASS 10/10
- `node --test Tools/__tests__/r34_bn_contract.test.mjs Tools/__tests__/realid_native_bridge.test.mjs Tools/__tests__/realid_contract.test.mjs` → exit 0，30 pass / 0 fail
- `node --test "Tools/__tests__/*.test.mjs"` → exit 1，111 tests / 109 pass / 2 fail（r22、r25 白名单）
- `git status --porcelain` / `git diff --stat HEAD` / `git diff -U0` 删除行审计 / `git diff --name-only HEAD -- docs/teamflow/20261221-r33-realid-native-bridge`（空）
- 源码逐位核对：`BattlenetUI.cpp:525-568`、`:572-735`；`BattlenetUI_Scripts.cpp:43-53 / 228-245 / 484-503`；`RealIdBattleNet.cpp:245-344 / 445-497 / 567-618`；`WoW/Source/Ui/GameUI.cpp:1760`

验收结论：✅ 通过