# QA-REPORT · r34 BN* 返回值契约收口（好友窗广播计数报错）

- 任务夹：`docs/teamflow/20261222-r34-bn-nil-return-contract/` · runId `tf-mxy14z90-xsjkwb` · **第 2 轮（修复后复核）**
- 结论：**可验收** —— 无 P0/P1/P2 阻塞缺陷；1 条 P3 契约外观察维持（已记 memory）；6 项实机待人工。

## 1. 范围与环境

| 项 | 值 |
|---|---|
| 交付面 | C++ 3 处：`WoW/Source/Ui/BattlenetUI.h`、`WoW/Source/Ui/BattlenetUI.cpp`、`WoW/Source/Ui/BattlenetUI_Scripts.cpp`、`CoA/Source/Modules/RealId/RealIdBattleNet.cpp`；测试 3 个：新 `Tools/__tests__/r34_bn_contract.test.mjs` + `realid_native_bridge.test.mjs` + `realid_contract.test.mjs`；门禁 2 个：`check-r34-contract.mjs`、`check-history-immutable.mjs`；口径 `docs/teamflow/memory.md` |
| 分支 / HEAD | `CoA64` / `9b947ce5` |
| 工具链 | Windows + VS18（vcvars64）、node v22.18.0、Release 目录 `out/build/x64-Release` |
| 交付件身份 | 客户端 `bin/Win/CoA64.exe` 2026-12-22 09:53:35 / 20,534,272 B / SHA256 `B26A8D235448D35D…C8C8AD37E`；`out/build/x64-Release/bin/CoATests.exe` SHA256 `D670BA6B5DEB1024…31C00BC0` |
| 构建时效 | 源 09:47:16–09:47:59 → `.obj` 09:52:57 → `CoA64.exe` 09:53:35 → `CoATests.exe` 09:54:00；修复轮未改 C++，二进制即当前源码产物 |
| 环境限制（非交付缺陷） | 无图形会话、无 BNet 登录服 ⇒ 好友窗刷新/上下线/`/reload` 端到端不可自动驱动；离线侧以**真实 Lua 5.1 运行时 + 生效 FrameXML 快照**替代（R5/R6/R16） |

## 2. 用例与结果

| 编号 | 用例 / 检查 | 命令 | 结果 |
|---|---|---|---|
| R1 | 本单门禁 10 步串联 | `node docs/teamflow/20261222-r34-bn-nil-return-contract/scripts/check-r34-contract.mjs` | **exit 0，PASS 10/10**：r34 契约 6、r33 桥 12、r33 realid 12、r30 4、r31 5、r32 11、注释预算棘轮、注释预算 diff 3、空白卫生、历史不可变 |
| R2 | 本单契约测试 | `node --test Tools/__tests__/r34_bn_contract.test.mjs` | **exit 0，6 pass / 0 fail**：全量 value-returning BN* 元组（:96）、元组单一作者（:123）、桥超集（:146）、FrameXML 消费形态（:185）、好友 helper 越界仍给元组（:197）、桥自报 presence 不造角色（:203） |
| R3 | 桥回归 + 既有 Real ID 契约 | `node --test Tools/__tests__/realid_native_bridge.test.mjs Tools/__tests__/realid_contract.test.mjs` | **exit 0，24 pass / 0 fail**（23 名接管表、去重、槽序逐位、单挂载点、NotifyChanged 单点） |
| R4 | C++ 单测（桥三态与槽位） | `out/build/x64-Release/bin/CoATests.exe RealIdBridge` | **6 tests / 0 failed**：三态分类、好友/角色/邀请槽位、索引守卫、事件差分 |
| R5 | 真实 Lua 5.1 契约探针（cwd 必须为探针目录） | `& ./qa_lua_probe.exe`（`logs/teamflow/tf-mxy14z90-xsjkwb/scripts/qa-lua-probe`） | **18/18** `OK <name> arity=N`：CustomMessageTable 3、BNGetInfo 5、friend 14×2、toon 14×2、invite 5、FOF 2/4、blocked 2×2、conversation 1/3、语言过滤 1、RequestFOF 1、IsFriend/IsSelf/IsToonBlocked 1 |
| R6 | 缺陷崩溃建模（同探针内） | 同上 | 契约前形态复现原报错 `attempt to perform arithmetic on local 'numOnlineBroadcasts' (a nil value)`；修复后 `FriendsFrame:365/:368` 差值=48，`:436` 以 nil `givenName` 隐藏空行，toon 元组建模 faction=-1 不越界 |
| R7 | 18 接口早退 arity 扫描 | `node logs/teamflow/tf-mxy14z90-xsjkwb/scripts/qa-r34-bn-arity-sweep.mjs` | `registered=57 functions=57 flagged=3`（三名见 D2；与交付自检同值，无分歧） |
| R8 | D2 三名消费方实测 | `git grep -n BNCreateConversation BNIsBlocked BNGetMaxPlayersInConversation -- *.lua *.xml` + 快照同名 grep | 仓库 tracked lua/xml **0 命中**（exit 1）；262 个 FrameXML 快照 **Count 0** ⇒ 无 Lua 消费方 |
| R9 | 既有 python 审计 4 支 | `audit_bn_calls.py` / `audit_stock_returns.py` / `push_shapes.py` / `show_guards.py` | 全部 **exit 0**；残留 `return 0` 仅动作型（`BNSend*`/`BNSet*`/`BNRemoveFriend`/`BNListConversation` 等），按定义 0 返回值 |
| R10 | 全量 node 地板 | `node --test "Tools/__tests__/*.test.mjs"` | exit 1，**111 tests / 109 pass / 2 fail**：`not ok 27 r22 whitelist`、`not ok 44 r25 T2 白名单`（与第 1 轮同两项 run-bound 白名单，非本轮引入） |
| R11 | 历史任务夹不可变（D1 回归） | `git diff --name-only HEAD -- docs/teamflow/20261221-r33-realid-native-bridge`；`node docs/teamflow/20261222-r34-bn-nil-return-contract/scripts/check-history-immutable.mjs` | diff **空**；门禁 **PASS**；阴性对照（临时放 `__negctl.mjs`）→ exit 1 并点名该路径 |
| R12 | 注释预算 | `node Tools/comment_budget.mjs`；`node --test Tools/__tests__/comment_budget_diff.test.mjs` | `OK, 344 grandfathered files`；**3 pass**（第 1 轮 3 fail） |
| R13 | 空白 / 提交面卫生 | `git diff --check`；`git status --porcelain` | exit 0；9 M + 2 ??，仅本单源码/测试/任务夹/`memory.md`，**无**构建产物、依赖、缓存、IDE 文件 |
| R14 | 接口一致性静态核查 | 见 §3.3（grep 头/实现/调用） | 4/4 成立 |
| R15 | 重复实现扫描 | `return 14;` 全库 grep | 仅 `BattlenetUI.cpp:540/:558/:660/:734` 与 `RealIdBattleNet.cpp:175/:193` ⇒ 早退分支无内联 14 槽 |
| R16 | 消费形态映射 | FrameXML 快照 grep `BNGetToonInfo` / `BNGetFriendToonInfo` | `FriendsFrame.lua:2222/:2456/:2538/:2896`、`RealId.lua:50` 解构 11/14 槽；槽 5=faction 与 `RealId.lua:43`「0 Horde / 1 Alliance」注释一致 |

## 3. 架构核查（M3 质量门）

### 3.1 蓝图对照

| 项 | 蓝图要求 | 实际 | 判定 |
|---|---|---|---|
| 缺省 pusher 声明位置 | `BattlenetUI.h` static 区，紧邻 :63/:64 | `BattlenetUI.h:66-68`，紧跟 `BNGetToonInfoHelper`；`struct lua_State;` 已在 :11，**无新 include** | 符合 |
| pusher 实现位置 | `BattlenetUI.cpp`，与真实 helper 相邻 | `:525 PushEmptyFriendInfo`、`:543 PushEmptyToonInfo`、`:561 PushEmptyInviteInfo`，紧接 `:572 BNGetFriendInfoHelper` | 符合 |
| 槽数 | 14 / 14 / 5 | 三处 `return 14/14/5`；friend 槽位 `number0,nil×5,bool,bool…`、toon `false + 12×string/number(-1.0) + false`、invite `0,"","",nil,0` | 符合 |
| 单一作者（禁内联 14 槽） | 任何文件不得内联 14 槽 | stock 早退 18 处一律 `PushEmpty*(L)` 或 inline 小元组；`return 14;` 只出现在 pusher 与两处真实 helper 尾部（R15） | 符合 |
| 桥复用 vs 新增 pusher | 不得复用 `PushFriend`（恒 pushstring givenName） | 5 处空记录分支用 `PushEmptyFriendInfo/ToonInfo/InviteInfo`（`RealIdBattleNet.cpp:257,:271,:297,:311,:334,:340`），`PushFriend` 仅服务真实记录 | 符合（adapter drift 已消除） |
| 桥接管面 | 21→23 名，成为 stock 超集 | enum 追加 `kBNGetInfo/kBNGetCustomMessageTable`（:48/:49）；`BNGetInfo` :451 Forward / :459 `return 5`；`BNGetCustomMessageTable` :464 / :471 `return 3`；Forward 仍 `CallStock` | 符合 |
| 挂载点 / 编译单元 | 不动 `Install/Uninstall`、不新增 .cpp | 单挂载点、`CMake` 无变化；pusher 落在既有 `BattlenetUI.cpp` | 符合 |

### 3.2 重复实现 / 抽象缺失

- 无第二作者：三份 14/14/5 元组只在 `BattlenetUI.cpp` 出现一次，stock 早退与桥空记录均为**调用方**（grep `return 14;`、`PushEmpty*` 调用点已核）。
- 抽象已按需提取：此前「stock 早退」与「桥空记录」各自生产元组，本轮收敛到静态 pusher 后才消除双写；未引入多余抽象层（无新类/新文件）。
- 桥与 stock 的槽序双权威（`RealIdBridgePolicy.h` 字段序 vs stock 槽序）由 `r34_bn_contract.test.mjs:146` 与 `realid_contract.test.mjs` 双向锁定，未出现漂移。

### 3.3 接口一致性（静态，无需运行）

| 检查 | 证据 |
|---|---|
| (i) 被调符号确有导出 | `BattlenetUI.h:66-68` 三个 `static int32_t PushEmpty*(lua_State* L)` 声明；`BattlenetUI.cpp:525/543/561` 实现同签名 |
| (ii) 静态成员存在 | 跨模块调用方 `RealIdBattleNet.cpp` 于 `:12` `#include "WoW/Source/Ui/BattlenetUI.h"`，`BattlenetUI::PushEmptyFriendInfo/ToonInfo/InviteInfo` 均可解析（R4 链接、R2 断言） |
| (iii) 参数形状匹配 | pusher 一律 `(L)`；`Script_BNGetToonInfo` → `BNGetToonInfoHelper(L, static_cast<uint32_t>(lua_tonumber(L,1)))` 与 `BattlenetUI.h:64` 的 `(lua_State*, uint32_t)` 一致 |
| (iv) 蓝图 api 字段 | 蓝图列出的 23 名接管表、三个 pusher、`CallStock` 语义均按蓝图落地；`BNGetFriendInfoHelper` 越界分支由 `return 0` 改 `return PushEmptyFriendInfo(L)`（:572-575） |

### 3.4 与蓝图的一处文字偏离（已核销，非缺陷）

蓝图把 toon 缺省写成 `race/class=0、level="0"`；实现取 `""`（`BattlenetUI.cpp:549-550,:553`）。判据：真实 helper 对这三槽**恒 `pushstring`**（`:694,:697,:712`），`0` 会引入类型漂移；`""` 与真实路径的「字段缺失」分支逐位同型，消费侧（`FriendsFrame.lua:2456`、`RealId.lua:50`）只做展示/仅取 faction。故按实现口径接受，并已在交付自检中声明偏差。

## 4. 缺陷表（本轮仍 OPEN）

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
|---|---|---|---|---|---|---|---|---|
| D2 | P3 | BN* 契约（契约外观察） | 对 57 条 stock 注册函数全量扫描「主路径有 push、守卫块仍裸 `return 0`」 | 18 个 value-returning 契约全覆盖即可（本单口径），契约外若被消费才需补齐 | 仍有 3 个函数守卫块裸 `return 0`：`BNCreateConversation`（`WoW/Source/Ui/BattlenetUI_Scripts.cpp:556/563/573/585`）、`BNIsBlocked`（`:776`）、`BNGetMaxPlayersInConversation`（`:1359`） | 本单契约面 18/18 已覆盖 | `node logs/teamflow/tf-mxy14z90-xsjkwb/scripts/qa-r34-bn-arity-sweep.mjs` | 输出 `flagged=3` 且三名为上述（已由 `docs/teamflow/memory.md:40` 显式记为 P3 不修 + 出现消费方时按同一 pusher 口径收口；tracked lua/xml 与 262 个 FrameXML 快照均 0 命中） |

**未发现 P0 / P1 / P2 缺陷。** D2 为范围外观察，其三名在生效 FrameXML 与本仓库 lua/xml 中均无消费方（R8），不影响本单验收。

### 4b. 第 1 轮缺陷复核对比（severity 列名为「round-1 级」，非本轮缺陷）

| 编号 | round-1 级 | 模块 | 第 1 轮结论 | 本轮复核命令 | 本轮结果 | 状态 |
|---|---|---|---|---|---|---|
| D1 | P2 | 文档边界/版本控制 | 为消解注释预算红，把 `docs/teamflow/20261221-r33-realid-native-bridge/scripts/check-r33-bridge.mjs` 头部 5 行注释删成 2 行 | `git diff --name-only HEAD -- docs/teamflow/20261221-r33-realid-native-bridge`；`node docs/teamflow/20261222-r34-bn-nil-return-contract/scripts/check-r34-contract.mjs` | diff 为空；`Tools/comment_budget.mjs:18` 的 `EXCLUDE` 改为 `^docs/teamflow/[^/]+/scripts/`，并在 `Tools/__tests__/comment_budget_diff.test.mjs` 加永久门禁（3 pass）；门禁 10/10 | **已关闭** |
| D2 | P3 | BN* 契约 | 3 个函数守卫块裸 `return 0` | 同上（R7/R8） | 三名不变，`flagged=3`；0 消费方；`memory.md:40` 有显式记录 ⇒ 维持 P3 | **维持（P3，按判据不修）** |
| D3 | P3 | 测试耐久性 | 契约测试把快照路径硬编码到 runId，下轮起静默 SKIP | `$env:R34_FRAMEXML='logs/teamflow/tf-mxy14z90-xsjkwb/framexml/__missing__.lua'; node --test Tools/__tests__/r34_bn_contract.test.mjs` | 消费形态四条语句已内联为 `CONSUMPTION` 夹具（`Tools/__tests__/r34_bn_contract.test.mjs:164-170`），快照缺失时只 `diagnostic` 不 skip：**6 pass / 0 skipped**（第 1 轮同命令为 1 SKIP） | **已关闭** |

## 5. 人工补测清单（环境限制，非交付缺陷）

取证前置（一次）：新 exe `bin/Win/CoA64.exe`（mtime 2026-12-22 09:53:35、SHA256 `B26A8D23…AD37E`）启动一次后取 `Logs/gx.log` 留存；下列各项为该 exe 上的观测。

| # | 验收口径 | 方法 / 工具 |
|---|---|---|
| M1 | 打开好友窗（`O`/好友按钮）后连点刷新 ≥5 次，**不再**抛 `Interface\FrameXML\FriendsFrame.lua:368` 错误 | 游戏内 + `/console scriptErrors 1`；`WTF/Logs` 报错窗口 |
| M2 | 好友增删、上下线触发 broadcast 变化后好友窗正常刷新，无空白行/无错行 | 双客户端互加/删好友、切在线/离线 |
| M3 | `/reload` 后好友列表无重复条目、状态列正确 | 游戏内 `/reload` ×2 |
| M4 | 非 BNet 登录服（试玩账号或 RealID 未启用）打开好友窗不报错、显示空列表 | 试玩账号或 `FEATURE` 关闭态登录 |
| M5 | 邀请行（`BNGetFriendInviteInfo`）与私聊行（`:1252` 三值）渲染正常、可点击 | 发/收一封 Real ID 邀请与一条私聊 |
| M6 | 好友窗选中项与「删除备注」交互仍正常（note 槽 `""` vs nil 的实际显示） | 选中好友 → 设/清备注 |

## 6. 结论

- **可验收**：本单契约（18 个 value-returning BN* 早退 arity + 三份元组槽序 + 桥 23 名超集）离线全绿；R1 门禁 10/10、R2 6/6、R3 24/24、R4 6/6、R5 18/18、R15/R16 静态核实。
- 第 1 轮 D1（P2）与 D3（P3）**复核关闭**，并各有永久门禁/夹具防回归；D2 维持 P3 且已落 `memory.md`。
- 全量地板 2 红为 r22/r25 run-bound 白名单（历史既有），非本轮引入；不影响本单验收。
- 实机 M1–M6 待人工，本轮**不代判通过**。
