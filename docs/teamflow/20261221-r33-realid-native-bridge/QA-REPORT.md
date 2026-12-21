# r33 RealID 原生 BN 桥 · QA-REPORT

- 需求：`docs/teamflow/20261221-r33-realid-native-bridge/`（tech-driven rework：用 C++ 原生 BN* 桥接管 stock BattlenetUI 取数面）
- 结论：**离线可验部分全部通过，未发现 P0/P1/P2 缺陷**；4 项 P3 观察 + 8 项实机项待人工。判定「验收就绪（离线范围）」，实机项未通过前不宣称功能已可用。
- 基线：分支 CoA64，HEAD `9351502e`，工作树 17 处变更（11 M + 6 ?）；本轮新增/修改范围与任务夹白名单一致，无越界。
- 构建产物：`bin/Win/CoA64.exe`，20,531,200 字节，mtime 2026-12-21 23:12:45，SHA256 `A7D7AFE456F9AF014EF11060D5F82A5C66258456EF3FB5507DEA32E66F0C9E01`（本地构建产物，未覆盖任何部署件）。

## 1. 范围与环境

| 项 | 值 |
| --- | --- |
| 被测形态 | C++ 客户端（Wow/GameUI + CoA 模块）＋ Lua 插件；无可启动的游戏服务端环境 |
| 覆盖 | 3 态判定、21 个 BN* 注册与推栈形状、好友/Toon/邀请元组槽位、事件 diff 与顺序、命令层与票据、whisper 注入路径、插件双源/双行守卫、门禁与构建 |
| 不覆盖（实机） | 客户端内好友窗/邀请弹窗/聊天行实际渲染、三态运行时切换、/reload 重装、真实报文往返 |
| 环境限制 | 沙箱内无法启动游戏客户端与服务端，也无法驱动 UI；此为非交付缺陷，相关项列入 §6 |
| 验证方式 | 编译链接（Release）＋ CoATests 单测 ＋ node 源级契约 ＋ 任务夹门禁 ＋ QA 自建离线探针（真实编译 `RealIdState.cpp` 后驱动钩子） |

## 2. 架构核查（M3 质量门）

结论：**实现与蓝图三段式一致，未发现重复实现或该抽未抽**。

| 蓝图要求 | 落地证据 | 判定 |
| --- | --- | --- |
| 纯策略头（可离线测，不依赖 Lua/Engine/WoW） | `CoA/Source/Modules/RealId/RealIdBridgePolicy.h` header-only，仅 4 条 include，无 `lua_` 符号（由 r33 门禁断言） | 符合 |
| 薄 BN* 适配器（只解包→策略→push） | `RealIdBattleNet.cpp` 21 个 `Script_*`，Forward 全量 `CallStock`，无 `luaL_error`、无 `AddWait/SendPacket` | 符合 |
| 命令层收敛，Lua 与 BN 共用 | `RealIdClient.h/.cpp` 的 `CommandInvite/Respond/Remove/SetNote/Whisper`，Lua 包装只剩解包 | 符合 |
| Store 为唯一权威，桥只读 | 桥内无写 Store 的调用；`GetStore().NotifyChanged()` 仅在 `SignalState`（RealIdClient.cpp:28-32）一处 | 符合 |
| GameUI 单一挂载点，Install 在 LoadScriptFunctions 之后 | `WoW/Source/Ui/GameUI.cpp:1758 LoadScriptFunctions();` → `:1760 CoA::RealId::Bridge::Install();` → `:1761 FrameScript_CreateEvents(...)` | 符合 |
| 插件降级为可选覆盖层 | `Compat.lua` 首行 `if BridgeActive() then return end`；`Chat.lua` 同源守卫 | 符合 |
| 回滚 | 删 GameUI.cpp 的一行 Install ＋ `RemoveCompat()` 即可回到今日行为 | 符合 |

与蓝图的两处**有意偏离**（降低头依赖，已由 dev 交接说明记录，但未回写 TECH-CHANGE）：
1. T2 用 `SetNativeBridgeActive(bool)` 单标志握手，而非蓝图写的 `Bridge::Active()` 直调（原方案会让 T2 编译依赖 T4 的头）。
2. whisper 侧改为 `Store::SetWhisperHook`（RealIdState.h:42/:66/:97，RealIdState.cpp:152-156），替代蓝图「`RealIdClient.cpp` 直接调 `Bridge::OnWhisper`」。两种都保持单向依赖，未引入第二份渲染实现。

### 2.1 跨模块接口一致性（静态，已由编译链接复核）

| 调用点 | 被调成员定义处 | 结论 |
| --- | --- | --- |
| GameUI.cpp:1760 `Bridge::Install()` | RealIdBattleNet.h 声明 / .cpp 定义（`CoA::RealId::Bridge`） | 存在，参数形状一致 |
| Bridge.cpp `SetChangeHook/NotifyChanged` | RealIdState.h:61-63 / RealIdState.cpp:254-266 | 存在，函数指针签名一致 |
| Bridge.cpp `SetWhisperHook` | RealIdState.h:66 / RealIdState.cpp:152-156 | 存在 |
| Bridge.cpp `CommandInvite/Respond/Remove/SetNote/Whisper` | RealIdClient.h 声明 / .cpp 定义 | 存在，返回值语义与 Lua 包装一致 |
| Bridge.cpp `SetNativeBridgeActive` / `NativeBridgeActive` native | RealIdClient.h/.cpp，`COA_NATIVE` 已注册 | 存在 |
| `BridgePolicy::Diff/FromStore/Build*Info` | RealIdBridgePolicy.h | 存在（CoATests 直接实例化） |
| Lua `CoARealID.NativeBridgeActive()` | 第 11 个 native，`realid_contract.test.mjs` NATIVES 名单已同步 | 存在 |

复核方式：Release 目标 `Wow` 链接成功（`GameUI.cpp.obj` 对 `?Install@Bridge@RealId@CoA@@YAXXZ` 的外部引用被解析），说明上述跨模块调用**不是仅靠 grep 存在**，而是真实可链接。

## 3. 用例与执行结果

| # | 用例 | 命令 | 结果 |
| --- | --- | --- | --- |
| C1 | Release 构建（CoATests + Wow） | `vcvars64 && cmake --build out/build/x64-Release --target CoATests` / `--target Wow` | PASS exit 0（仅 stderr 噪音 `vswhere.exe is not recognized`） |
| C2 | 策略层单测（三态/元组/事件/索引） | `out/build/x64-Release/bin/CoATests.exe RealIdBridge` | PASS exit 0，6/6 |
| C3 | RealId 既有单测回归 | `out/build/x64-Release/bin/CoATests.exe RealId` | PASS exit 0，48/48 |
| C4 | python 工具套件回归 | `python -m unittest discover -s Tools/coa/tests -t Tools/coa` | PASS exit 0 |
| C5 | 21 名与 stock 源逐名交叉/元组序宽/捕获回退/Install 落点 | `node --test Tools/__tests__/realid_native_bridge.test.mjs` | PASS 12/12 |
| C6 | 既有 RealId 契约（native/opcode/事件/Compat 名单） | `node --test Tools/__tests__/realid_contract.test.mjs` | PASS 12/12（含 `NativeBridgeActive` 名单同步后转绿） |
| C7 | 任务夹门禁（白名单＋交付件＋新契约＋复用既有内容契约＋注释预算） | `node docs/teamflow/20261221-r33-realid-native-bridge/scripts/check-r33-bridge.mjs` | PASS exit 0（17 路径全在面内、7 交付件齐、12+62+4 断言） |
| C8 | 门禁负控（证伪能力） | 同上 `--self-test` | PASS exit 0 |
| C9 | 注释预算 | `node Tools/comment_budget.mjs` | PASS exit 0，`OK, 344 grandfathered files` |
| C10 | 全量 node 套件 | `node --test "Tools/__tests__/*.test.mjs"` | 103/104；唯一红为既有 run-bound `r22 whitelist`（与上轮 r32 QA 同一条，非本轮引入） |
| C11 | QA 独立离线探针（钩子/whisper/票据/事件序列） | `logs/teamflow/tf-mxxd5vw5-vppsdf/scripts/qa-r33-probe/build.bat` → `qa_r33_probe.exe` | PASS exit 0，11/11 |
| C12 | 提交面卫生 | `git status --porcelain` | PASS：17 项均为源码/测试/文档，无 `out/`、`node_modules/`、日志、IDE 或密钥 |

### 3.1 QA 独立探针（补上单测未覆盖的钩子面）

`grep` 显示 `CoA/Tests` 中 **没有任何** 用例覆盖 `SetChangeHook/NotifyChanged/SetWhisperHook`，因此我另建最小 C++ 探针（真实编译 `CoA/Source/Modules/RealId/RealIdState.cpp`，链接真实 Store），11 条断言全通过：

- 钩子每次 `NotifyChanged` 恰好触发 1 次；未装钩子时静默零开销；重复安装为**替换**而非叠加（单订阅者语义）。
- whisper：入站 `dir=0` 到达渲染钩子且**不**结算 `kWaitWhisper` 票据；回显 `dir=1` 到达钩子且**结算**对应票据；无钩子时静默。
- 真实 Store 上 `FromStore`→`Diff(firstConnect=true)`：首次连接事件序列恰为 `BN_CONNECTED, BN_FRIEND_LIST_SIZE_CHANGED, BN_FRIEND_INVITE_LIST_INITIALIZED#1, BN_FRIEND_INFO_CHANGED#1, BN_FRIEND_INFO_CHANGED#2, BN_FRIEND_INVITE_ADDED#77`；仅改一名在线好友备注 → 恰 1 条 `BN_FRIEND_INFO_CHANGED#1`；`SetFeature(false)` → `Mode::Forward` 且**零事件**。
（首轮 1 条失败是我把夹具写成了离线好友，Store `Normalize()` 会清空离线好友 level，属夹具错误而非缺陷；改在线好友后全绿。）

### 3.2 逐条行为核验（关键证据）

- **三态**：`!Enabled()` → Forward（含 `SetFeature(false)` 清列表），`Enabled && !ListLoaded` → Waiting（`BNConnected=false`、`GetNumFriends=(0,0)`），`Enabled && ListLoaded` → Connected（读 Store）。Forward 下 21 名全部转发 stock，且桥不产生任何事件 → 服务端未开启 RealId 时行为与今日一致。
- **接管数量口径**：`kNames[21]` 与 stock `s_ScriptFunctions` 逐名交叉通过；stock 注册表共 56 个 BN*，桥只取好友/邀请/私聊/选中这一组。
- **元组**：好友 14 槽对齐 `WoW/Source/Ui/BattlenetUI.cpp:526-614`（离线好友 toon 三槽为 nil，与 stock `:559-563` 一致）；Toon 14 槽对齐 `:619-689`；邀请 5 槽。越界返回 0（nil）与 stock helper 的 `return 0` 一致。
- **与 stock 的返回值语义核对**：`BNGetSelectedFriend` 返回 1-based 索引（stock `BattlenetUI_Scripts.cpp:1234-1251`，桥 `RealIdBattleNet.cpp:432-442` 同形，且桥内 `s_selected` 真实保存选中态）；`BNSetSelectedFriend`/`BNGetNumFriendToons` 收 1-based 索引（stock `:1201-1230`/`:116-149`，桥经 `FriendAtArg`）；`BNGetNumFriendToons` 只计在线 toon（stock `:147` push `online`，桥 `online?1:0` 等价，协议每账号 1 toon）。
- **私聊路径（推翻 dev T4 自报的 P1）**：交付树里 `Store` 已有 whisper 钩子并在 `RealIdState.cpp:152-156` 转发给桥（`dir==1` 才结算票据），桥在 `RealIdBattleNet.cpp:562` 注册；`Chat.lua` 在桥激活时首行 return。即「报文 → Store → 钩子 → CGChat 渲染」为唯一路径，不存在“两条都不显示”。
- **事件泵**：`Pump()` 无 Lua 依赖，`s_pumping/s_pending` 防重入；`Install` 内不发任何事件；`Uninstall` 回填 stock 指针。
- **状态变更覆盖**：`SignalState` 是全链路唯一共同尾部，8 个入站 handler + 9 个命令路径均经此调用 `NotifyChanged()`。

## 4. 缺陷表

未发现 P0/P1/P2 缺陷。以下为 P3 观察（不阻断验收）：

| 编号 | 严重级 | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| D-1 | P3 | 架构（事件口径） | 构造首次连接 + 1 条邀请后观察 `BN_FRIEND_INVITE_ADDED/REMOVED` 第二参数 | 与 stock 一致：第一/第二参数语义应以 FrameXML 消费处为准 | 桥 `ADDED(id=inviteId)`、`REMOVED(index, inviteId)`（RealIdBattleNet.cpp:474-477）；stock 用邀请者 presenceId（BattlenetUI.cpp:851,882） | AC-30/TECH §3.6 | `node logs/teamflow/tf-mxxd5vw5-vppsdf/scripts/qa-r33-probe/qa_r33_probe.exe`（观察事件序列）+ 仓库内 `FrameXML` 为 0 命中，消费侧离线不可核 | 实机核对后若 FrameXML 依赖 presenceId，则桥改发 presenceId 并补契约断言 |
| D-2 | P3 | 桥覆盖范围 | `BNSendFriendInviteByID` 是否被接管 | 若 FrameXML 存在按 ID 邀请入口，桥对 RealId 应同样有效 | stock 有该名（BattlenetUI_Scripts.cpp 注册表），桥 21 名未含 → 该入口落回 stock BSN 路径，RealId 服务器下无效 | 蓝图 T4 21 名口径 | `Select-String -Path CoA/Source/Modules/RealId/RealIdBattleNet.cpp -Pattern BNSendFriendInviteByID` → 0 命中 | 桥纳入该名（或 TECH-CHANGE 显式声明排除并给出 UI 入口证据） |
| D-3 | P3 | 文档一致性 | 对比 TECH-CHANGE.md 与实现 | 文档与实现同口径 | `TECH-CHANGE.md:44` 标题「19 个」而其 47-67 行列 21 名、实现注册 21；`:51` 写越界「push 0」实现推 nil（与 stock 一致）；`:53` `BNGetNumFriendToons` 写 presenceId 实为 index；`:65` `BNIsSelf` 写「恒 false」实为 `OwnAccountId` 比较；`:67` `BNGetSelectedFriend` 写 presenceId 实返 index；全文未记录 WhisperHook 偏离 | 架构蓝图/TECH-CHANGE | `Select-String -Path docs/teamflow/20261221-r33-realid-native-bridge/TECH-CHANGE.md -Pattern '19 个|恒 false|push 0'` | 后续修订技术单（任务夹不可变，记入 memory.md 或下一轮技术单） |
| D-4 | P3 | 门禁（run-bound 白名单） | 逐个跑既有门禁 | 既有产品级断言全绿；白名单断言随本轮扩展或显式跳过 | r26/r29/r30/r31 与 r32（内含 r29）exit 1，但**唯一失败项均为**「changed paths fit the rNN allow-face」，内容断言全 PASS；r33 门禁已用 `--test-skip-pattern=whitelist` 复用内容契约 | AC-14（既有门禁） | `node docs/teamflow/20261221-r29-r28-terrain-missing-fix/scripts/check-r29-contract.mjs` | 各轮白名单按本轮 13 路径扩展，或在 `docs/teamflow/memory.md` 记一行「run-bound 白名单由当轮门禁接管，跨轮用 skip」 |
| D-5 | P3 | 元组一致性（细节） | 离线好友 `BNGetFriendInfo` 的 note 槽 | 与 stock 同为 nil（BattlenetUI.cpp:603-607 无 note 时 push nil） | 桥恒 push 字符串（缺省 `""`）；Lua 中 `""` 为真值，若 FrameXML 用 `if note then` 判断会多出一个空备注框 | TECH §3.5 | `out/build/x64-Release/bin/CoATests.exe RealIdBridge`（当前断言的是空串语义） | 实机确认 FrameXML 判空方式；若依赖 nil，改为缺省 push nil |
| D-6 | P3 | 既有基线（非本轮） | 全量 node 套件 | 除 run-bound 白名单外无红 | `r22 whitelist` 单独红（上轮 r32 QA 同一条，基线已有越界路径） | - | `node --test "Tools/__tests__/*.test.mjs"` | 该测试按当轮需求扩展白名单或将其纳入 skip 口径 |

## 5. 覆盖缺口的说明（非缺陷）

- 桥本体（`RealIdBattleNet.cpp`）依赖 Lua/Engine/WoW，`CoATests` 链接的是 CoA 而非 Wow，**无法离线单测**；本轮以「编译链接（跨模块调用真实解析）＋ 21 名/元组/事件源级契约 ＋ 策略层真实链接探针」作为可离线钉住的最强证据，运行时渲染留 §6。
- AC-30（与 32 位 `Extensions.dll` 同名的 Lua 接口 / `COA_REALID_RESULT`）在本轮 PRD/技术单中被明确列为另一条路径、本轮不做，未纳入验收。
- 交付无可见 UI 组件（游戏内窗口由 stock FrameXML 渲染），故无 craft 分项可评。

## 6. 人工补测清单（环境限制，非交付缺陷）

| # | 验收判据 | 方法 | 工具 |
| --- | --- | --- | --- |
| H1 | 服务端启用 RealId 且已登录时，好友窗（stock FriendsFrame）列出 RealId 好友，在线/离线/备注/等级/区域与 `CoARealID` 面板一致 | 双账号互加好友后开好友窗逐行比对 | 实机 CoA64.exe |
| H2 | 邀请到达弹窗正常（`BN_FRIEND_INVITE_ADDED` 驱动），接受/拒绝后列表与票据行为正确 | 一端发邀请，另一端接受/拒绝各一次，观察两窗与 `gx.log` | 实机 + gx.log |
| H3 | 私聊只显示一行：对方消息一行、自己的回显一行（不出现插件 `COA_REALID_WHISPER` 重复行） | 双端互发 3 条，数行数 | 实机截图/聊天日志 |
| H4 | 三态切换：服务端关 RealId（回 stock 行为）、开启未连上（连接中）、已连上（真实好友） | 依次切换服务端开关与登录态，观察好友窗 | 实机 + 服端配置 |
| H5 | `/reload` 后桥重装正常（stock 指针重捕获、无敌对自递归、无重复事件） | 连按两次 `/reload` 后看好友窗与 `gx.log` | 实机 |
| H6 | 选中好友高亮与右键菜单（`BNSetSelectedFriend`/`BNGetSelectedFriend`）指向正确行 | 逐个点选 3 名好友 | 实机 |
| H7 | 删除/备注/邀请发送实测与 `SMSG_RESULT` 归属（AC-24 面） | 连发私聊+邀请交错，观察提示码归属 | 实机 + 服端日志 |
| H8 | 未装 CoARealID 插件时好友窗仍完整（覆盖层被移除后唯一权威仍是 C++ 桥） | 禁用插件目录后启动 | 实机 |

## 7. 结论

- 离线可验部分：**全部通过**（构建、单测、源级契约、任务夹门禁、注释预算、提交面卫生、钩子探针 11/11）。
- 缺陷：无 P0/P1/P2；6 条 P3 观察（2 条实机可判、3 条文档/门禁口径、1 条既有基线）。
- 建议：**可进入验收**，但 H1–H8 未完成前不对外宣称“好友窗/邀请/私聊已可用”；D-1/D-2 建议在实机 H1/H2 时一并判定。

## 8. 复跑指引（verifyScripts）

```text
node docs/teamflow/20261221-r33-realid-native-bridge/scripts/check-r33-bridge.mjs
node docs/teamflow/20261221-r33-realid-native-bridge/scripts/check-r33-bridge.mjs --self-test
node --test Tools/__tests__/realid_native_bridge.test.mjs
node --test Tools/__tests__/realid_contract.test.mjs
node Tools/comment_budget.mjs
cmd /c 'call "C:\\Program Files\\Microsoft Visual Studio\\18\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul && cmake --build out/build/x64-Release --target CoATests && cmake --build out/build/x64-Release --target Wow'
out/build/x64-Release/bin/CoATests.exe RealIdBridge
out/build/x64-Release/bin/CoATests.exe RealId
python -m unittest discover -s Tools/coa/tests -t Tools/coa
node --test "Tools/__tests__/*.test.mjs"
logs/teamflow/tf-mxxd5vw5-vppsdf/scripts/qa-r33-probe/build.bat && logs/teamflow/tf-mxxd5vw5-vppsdf/scripts/qa-r33-probe/qa_r33_probe.exe
git status --porcelain
```
