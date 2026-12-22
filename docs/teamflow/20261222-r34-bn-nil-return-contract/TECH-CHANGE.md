# r34 技术变更单：BN* 返回值契约补齐（修 `FriendsFrame.lua:368` 算术 nil）

基线依赖：`docs/teamflow/20261221-r33-realid-native-bridge/`（commit `9b947ce5`）。本单只定技术契约，不改写该夹 AC，也不新增用户可见验收项（§5 例外单列）。

## 1 背景与目标

实机验证 r33 原生 BN 桥后，每次刷新好友列表必弹 Lua 错：`FriendsFrame.lua:368 attempt to perform arithmetic on upvalue numOfflineBroadcasts (a nil value)`（栈 `:1250 FriendsFrame_OnEvent → :368 FriendsList_Update`），现场 `numBNetTotal/Online/Offline` 正常而两个 `num*Broadcasts=nil`。目标：**在不改架构、不回退 r33 的前提下，让每个被 FrameXML 消费的 BN* 在其所有状态分支上都返回消费点所需的元组个数**。

根因（取证脚本 `logs/teamflow/tf-mxy14z90-xsjkwb/scripts/`：probe/extract/audit_bn_calls/audit_stock_returns/show_guards/push_shapes）：

- 生效 FrameXML 在客户端 `patch-B.MPQ`（仓库内无 FrameXML 源码；已导出 262 个 lua 供审计）。
- `FriendsFrame.lua:1252` 三值赋值 `BNetBroadcasts, numOnlineBroadcasts, numOfflineBroadcasts = BNGetCustomMessageTable(BNetBroadcasts)`；`:365`/`:368` 把两个计数乘 `FRIENDS_BUTTON_LARGE_HEIGHT` 差。
- stock `WoW/Source/Ui/BattlenetUI_Scripts.cpp:479` 在 `:483` 守卫（非 BNet 登录服 / 试玩 / RID 未启用）后 `:484 return 0;` → 三变量全 nil；CoA 非 BNet 登录服必走此路。r33 桥未接管该接口，插件让位后即暴露。

## 2 影响面

| 文件 | 改动 |
| --- | --- |
| `WoW/Source/Ui/BattlenetUI_Scripts.cpp` | 18 个 value-returning `Script_BN*` 的早退 `return 0` 改为「先推契约缺省、再 `return 个数`」（见 §4）；新增静态缺省推栈 helper 复用 |
| `WoW/Source/Ui/BattlenetUI.cpp` | `BNGetFriendInfoHelper:527`、`BNGetToonInfoHelper:619` 越界分支同理补齐（`Script_BN*` 委派路径共用） |
| `CoA/Source/Modules/RealId/RealIdBattleNet.cpp` | 枚举/`kNames`/`kScripts` 各追加 2 名（`BNGetInfo`、`BNGetCustomMessageTable`）；修 5 处裸 `return 0`（`:253/:267/:293/:307/:330,336`） |
| `Tools/__tests__/r34_bn_contract.test.mjs` | 新增离线契约测试（§6）；`realid_native_bridge.test.mjs` 接管名单 21→23 同步，既有断言不删 |
| `docs/teamflow/20261222-r34-bn-nil-return-contract/scripts/check-r34-contract.mjs` | 新增本单门禁 |

## 3 技术方案要点

1. **契约层唯一收口在 stock**：每个早退分支先推「消费点可用空值」再 `return 契约个数`，一处覆盖所有状态（含 RealID 未启用、非 BNet 登录服），不依赖桥是否安装。
2. **缺省值按消费方语义**：数字 `0`、字符串 `""`、布尔 `false`、表 `nil`。**唯一例外是「记录不存在」**：`BNGetFriendInfo` 系的 `givenName`/`surname` 推 `nil`，让 `FriendsFrame.lua:436` 的 `if (not givenName or not surname)` 继续隐藏按钮（推空串会渲染出空行，属新缺陷）。
3. **桥与 stock 元组逐位对齐**：`PushFriend`/`PushToon`/`PushInvite` 已返回 14/14/5，只补越界分支；`BNGetInfo` 以 `Store::OwnAccountId()`（`RealIdState.h:74`）作 accountId，其余 `0/nil/false/false`。
4. **桥增接管 2 名**：`BNGetCustomMessageTable`（CoA RealID 无广播表 → `(nil,0,0)`）、`BNGetInfo`（仅 accountId 有真值）；两者在 `Forward` 模式仍原样转发 stock。
5. **静态空实现清单**（RealID 下无真实数据，保持 stock 但补齐元组；文档口径：**此接口在 CoA RealID 下为静态空实现**）：`BNGetNumFOF`/`BNGetFOFInfo`、`BNGetNumBlocked` 系与 `BNGetBlockedInfo`/`BNGetBlockedToonInfo`/`BNIsToonBlocked`、`BNGetConversationInfo`/`BNGetConversationMemberInfo`/`BNGetNumConversationMembers`、`BNGetMatureLanguageFilter`、`BNRequestFOFInfo`。
6. **范围外不动**：`GameUI.cpp:1760` 单挂载、插件 `CoARealID.NativeBridgeActive()` 让位、默认 cvar/API/分辨率/画质、r27 DBC 语义，不写 `Config.wtf`；`BNSet*/BNSend*/BNRemoveFriend/BNDeclineFriendInvite/BNInviteToConversation/BNLeaveConversation/BNListConversation/BNSendConversationMessage` 属动作型，`return 0` 合规不改。

## 4 返回契约审计清单（18 个 value-returning 接口，行号= `BattlenetUI_Scripts.cpp`）

| 接口 | FrameXML 消费点 | 契约元组 | 改前 | 改后 |
| --- | --- | --- | --- | --- |
| `BNGetCustomMessageTable:479` | `FriendsFrame.lua:1252`（`:365`/`:368` 两次乘法） | 3 `(table|nil,num,num)` | `:483-484 return 0`（本次报错源） | `(nil,0,0)` |
| `BNGetInfo:43` | `FriendsFrame.lua:2416`（`:2417` 再 or 空串） | 5 `(num,num,str|nil,bool,bool)` | `:46-47 return 0` | `(0,0,nil,false,false)` |
| `BNGetFriendInviteInfo:223` | `FriendsFrame.lua:618` | 5 `(num,str,str,str|nil,num)` | `:223/:239 return 0` | `(0,"","",nil,0)` |
| `BNGetFriendInfo:1347` | `FriendsFrame.lua:435`（`:436` nil 判） | 14 | `:1347/:1359 return 0`、`BattlenetUI.cpp:527` | 14：名字 `nil`、数字 `0`、其余 `""`/false |
| `BNGetFriendInfoByID:1373` | `FriendsFrame.lua:2881` | 14 | `:1373/:1390` + helper `:527` | 同上 14 |
| `BNGetFriendToonInfo:1395` | `FriendsFrame.lua:2538` | 14 | `:1395/:1407` + `BattlenetUI.cpp:619` helper | 14：字符串 `""`、数字 `0`、false |
| `BNGetToonInfo:1455` | `FriendsFrame.lua:2222` | 14 | `:1455/:1459` | 同上 14 |
| `BNGetNumFOF:1078` | `FriendsFrame.lua:2774` | 2 `(num,num)` | `:1078 return 0` | `(0,0)` |
| `BNGetFOFInfo:1119` | `FriendsFrame.lua:2791`（`:2792 string.format`，名字必须是字符串） | 4 `(num,str,str,bool)` | `:1119 return 0` | `(0,"","",false)` |
| `BNGetBlockedInfo:1594` | `FriendsFrame.lua:553` | 2 `(num,str)` | `:1594 return 0` | `(0,"")` |
| `BNGetBlockedToonInfo:886` | `FriendsFrame.lua:562` | 2 `(num,str)` | `:886 return 0` | `(0,"")` |
| `BNGetConversationInfo:717` | `ChatFrame.lua:2038` | 1 `(str|nil)` | `:717 return 0` | `(nil)` |
| `BNGetConversationMemberInfo:1501` | `ChatFrame.lua:2038` 区 | 3 `(num,num,str)` | `:1501/:1505 return 0` | `(0,0,"")` |
| `BNGetMatureLanguageFilter:1279` | `InterfaceOptionsPanels.lua:1116` | 1 `bool` | `:1279 return 0` | `false` |
| `BNRequestFOFInfo:1624` | `FriendsFrame.lua:2892` | 1 `bool` | `:1624 return 0` | `false` |
| `BNIsFriend:1317` | `ChatFrame.lua:2331` | 1 `bool` | `:1317 return 0` | `false` |
| `BNIsSelf:1300` | `ItemRef.lua:123` | 1 `bool` | `:1300 return 0` | `false` |
| `BNIsToonBlocked:916` | `ChatFrame.lua:2334` | 1 `bool` | `:916 return 0` | `false` |

已合规对照（**勿改**）：`BNGetNumFriends:83`、`BNGetNumFriendInvites:201`、`BNGetNumBlocked:741`、`BNGetNumBlockedToons:864`、`BNGetSelectedBlock:839`、`BNGetSelectedToonBlock:992`、`BNGetNumConversationMembers:685`、`BNGetSelectedFriend:1234` 均已「先 push 默认、再 return 契约个数」。

## 5 行为兼容性

- **用户可见**：唯一变化是好友窗刷新不再弹该 Lua 错；广播区、FOF、拉黑、会话面板在 CoA 下**仍是空**（此前也是空，只是先报错）——不新增功能，不冒充命中。
- **数据语义零变化**：命中数据仍来自 `Store` 真实值；真实 BNet 登录服（`GetLoginServerType()==1` 且 RID 启用）分支逻辑未动，只补早退分支的返回个数。
- **两处可感知差异**（均为放宽）：① 桥越界由「0 个值」改为 14 位 nil 名，Lua 判 nil 后仍隐藏按钮 → 视觉不变；② `BNGetCustomMessageTable` 因契约缺省置于参数类型检查之前，CoA 下传非 table 不再 `luaL_error` 而直接得空元组。
- 不改默认 cvar/API/分辨率/画质；不动 r27 DBC 致命面与 r30/r31/r32 默认值。

## 6 回归与验证计划

离线（dev 自证，必跑并报结果）：

1. `node --test Tools/__tests__/r34_bn_contract.test.mjs`：① 解析 `BattlenetUI_Scripts.cpp`，断言 §4 的 18 个接口每个 `return` 分支返回值个数 == 契约元组长度（早退分支不得再有裸 `return 0`）；② 断言导出 FrameXML 的消费形态（`:1252` 三值 + `:365`/`:368` 两次乘法）以锁定契约；③ 三态（非 BNet 登录服+RealID 未启用 / 已启用未连上 / 已连上）× FrameXML 真实调用序（`BNGetNumFriends` → `BNGetConnected`/`BNGetNumFriendInvites` → `BNGetCustomMessageTable` → `BNGetFriendInfo`/`BNGetFriendToonInfo` 循环）序列模拟，断言「该是数字的位置恒为 number」；④ `BN_FRIEND_INFO_CHANGED` 用例：以 `Store → Signal → FriendsList_Update 取值 → totalScrollHeight` 建模，断言无 nil 参与算术。
2. 回归地板：`node --test Tools/__tests__/realid_native_bridge.test.mjs`（23 名）、`node docs/teamflow/20261221-r33-realid-native-bridge/scripts/check-r33-bridge.mjs`、`node --test Tools/__tests__/realid_contract.test.mjs`、r30/r31/r32 契约测试全绿；既有断言不删。
3. 本单门禁：`node docs/teamflow/20261222-r34-bn-nil-return-contract/scripts/check-r34-contract.mjs`。
4. 卫生：`node Tools/comment_budget.mjs`、`git diff --check`。
5. 构建与单测：`cmake --build out/build/x64-Release --target Wow`、`--target CoATests`、`out/build/x64-Release/bin/CoATests.exe RealIdBridge`、`python -m unittest discover -s Tools/coa/tests -t Tools/coa`（`Tools/coa/check.bat` 需 VCVARS；既有红 `DxvkTest.cpp:92`/`StreamlineTest.cpp:111` 与本单无关，报告不修）。

实机（**待人工实机验证，不得自判通过**）：用新构建（记录 exe 路径/mtime/SHA256，不覆盖部署件）启动一次 → 开好友窗连点刷新 ≥5 次，不再弹 `:368` 错；好友在线/离线切换、增删、备注、私聊入口与 `/reload` 后仍正常；取证：`gx.log` 一次 + 报错窗截图。

## 7 风险与回滚

- R1：14 位里若某位类型与消费点不符（如数字位推成 nil），问题会从「算术 nil」变成「比较/格式化错」——由 §6 的静态断言 + `string.format`/乘法建模兜住。
- R2：`CallStock` 在 stock 指针缺失时仍返回 0 个值（r33 既有设计）；stock 层修好后正常转发必得契约元组，仅当未来 stock 函数改名才可能重现，届时安装期告警可见（本轮不扩范围加断言）。
- R3：`BNGetCustomMessageTable` 的契约缺省置于类型检查前（见 §5 第二处差异），属放宽、无崩溃面。
- 回滚：注释 `GameUI.cpp:1760` 的 Install 一行即回原版 Lua 路径；stock 契约改动为「只增分支返回值」，单独 revert `BattlenetUI_Scripts.cpp`/`BattlenetUI.cpp` 亦可（桥退化为纯转发）。**不回退 `9b947ce5`**。

## 8 假设与待澄清

- A1（已选型，可改）：桥是否接管 `BNGetCustomMessageTable`。默认「接管并返回 `(nil,0,0)`」→ 契约不依赖 stock 守卫；若改为不接管，则完全依赖 §4 的 stock 修复，行为等价，仅接管名单 23 vs 22。
- A2（已选型，可改）：`BNGetFriendInfo` 系越界分支名字推 `nil`（保留隐藏按钮）。若改成全空串，只需改 2 行，但离屏好友行会从隐藏变成空行。
- A3（待澄清）：`BNGetInfo` 的 toonId 无 Store 真实来源（`RealIdState.h` 仅有 `OwnAccountId()`）→ 固定 `0`；后续 Store 补 own toon id 再取真值。
- A4（已选型）：`BNGetMatureLanguageFilter` 属全局设置而非 RealID 域 → 只补契约个数（`false`），不接管、不与 `Config.wtf` 交互。
