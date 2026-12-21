# r33 · Real ID 原生 BN 桥接 · 验收报告（ACCEPTANCE）

- 需求：把 CoA64 的 Real ID 好友从「自带 Lua 插件渲染」改为原生 BN* 桥接，让客户端已有的标准 Battle.net Lua 接口直接返回 CoA::RealId 协议真实数据（零插件可用）。
- 任务夹：`docs/teamflow/20261221-r33-realid-native-bridge/`（tech-driven rework，本轮无 PRD.md；验收基准 = TECH-CHANGE.md §8 完成定义 + §3.2/§3.4/§3.5/§3.6 + 架构蓝图 T1–T7）
- 基线：分支 CoA64，HEAD `9351502e`；工作树 17 处变更（11 M + 6 ?），与任务夹白名单一致。
- 产物：`bin/Win/CoA64.exe`，20,531,200 字节，mtime 2026-12-21 23:12:45，SHA256 `A7D7AFE456F9AF014EF11060D5F82A5C66258456EF3FB5507DEA32E66F0C9E01`（本地构建，未覆盖部署件；本次验收独立复算一致）。

## 1. 验收范围与结论口径

| 维度 | 结论 |
| --- | --- |
| 代码/契约/构建（离线可验） | 通过：构建 exit 0，策略单测 6/6、既有 RealId 48/48、桥契约 12/12、既有 RealId 契约 12/12、r33 门禁 exit 0、QA 独立探针 11/11 |
| 架构一致性（M3 质量门） | 通过：三段式（纯策略头 + 薄 BN* 适配器 + 命令层收敛）与蓝图一致，Store 单一权威，单一挂载点，插件降为可选覆盖层，回滚=删一行 |
| 用户可见行为（实机） | **未验**：仓库无 FrameXML/游戏数据，沙箱无法启动客户端与服务端；8 项实机项全部标注「待人工实机验证」，未回填前不得宣称功能已可用 |
| 缺陷等级 | 未发现 P0/P1/P2；7 项 P3 观察（含 2 项本次新增），均不阻断本轮离线交付 |

## 2. 本次验收的独立复核（不依赖 QA 自报）

| # | 复核项 | 命令/证据 | 结果 |
| --- | --- | --- | --- |
| V1 | 构建产物与 SHA | `Get-FileHash bin/Win/CoA64.exe` + `Get-Item` | 20,531,200 B / 23:12:45 / A7D7AFE4…9E01，与 QA 报告一致 |
| V2 | 策略层单测 | `out/build/x64-Release/bin/CoATests.exe RealIdBridge` | exit 0，6 tests / 0 failed checks |
| V3 | 桥源级契约 | `node --test Tools/__tests__/realid_native_bridge.test.mjs` | exit 0，12/12 |
| V4 | 既有 RealId 契约（不得删断言） | `node --test Tools/__tests__/realid_contract.test.mjs` | exit 0，12/12（含第 11 个 native `NativeBridgeActive` 已入名单） |
| V5 | 任务夹门禁 | `node docs/teamflow/20261221-r33-realid-native-bridge/scripts/check-r33-bridge.mjs` | exit 0：17 路径全在白名单、7 交付件齐、12+62+4 断言全绿 |
| V6 | 挂载时序（静态） | `WoW/Source/Ui/GameUI.cpp:1756-1761` | `FrameScript_Destroy` → `FrameScript_Initialize` → `LoadScriptFunctions()`(:1758) → `CoA::RealId::Bridge::Install()`(:1760) → `FrameScript_CreateEvents`(:1761)，次序正确且 Install 不发事件 |
| V7 | 状态通知唯一尾部 | `CoA/Source/Modules/RealId/RealIdClient.cpp:31` `GetStore().NotifyChanged()`；`RealIdState.cpp:258-267` 钩子实现 | 仅一处 Notify，覆盖 8 个入站 handler 与命令层 |
| V8 | stock 注册表规模 | grep `BattlenetUI_Scripts.cpp` 的 `{ "BN*"` | stock 共 56 个 BN*；桥接管 21 个（蓝图口径），其余保持 stock |
| V9 | 插件守卫同源 | `client/addons/CoARealID/Compat.lua:205-206`、`Chat.lua:27` | 两处均以 `CoARealID.NativeBridgeActive()` 单判据守卫 |
| V10 | 自捕获防护 | `RealIdBattleNet.cpp:513-524` | `captured != kScripts[i]` 才记为 stock，重复 Install 不会自我递归 |

## 3. 架构一致性核查（M3 质量门）

| 蓝图要求 | 落地证据 | 判定 |
| --- | --- | --- |
| 纯策略头（可离线测，不依赖 Lua/Engine/WoW） | `CoA/Source/Modules/RealId/RealIdBridgePolicy.h`（290 行，header-only） | 符合 |
| 薄 BN* 适配器（解包→策略→push） | `RealIdBattleNet.cpp`（614 行）21 个 `Script_*`，Forward 全量 `CallStock` | 符合 |
| Lua 与 BN 共用命令层 | `RealIdClient.h/.cpp` 的 `CommandInvite/Respond/Remove/SetNote/Whisper` | 符合 |
| Store 唯一权威，桥只读 | 桥内无写 Store；Notify 仅 `SignalState` 尾部一处 | 符合 |
| GameUI 单一挂载点 | `GameUI.cpp:1760` 一行 | 符合 |
| 插件降为可选覆盖层 | Compat.lua / Chat.lua 首行守卫 | 符合 |
| 回滚 | 删 `GameUI.cpp:1760` 一行 + `UI.RemoveCompat()` | 符合 |

与蓝图的两处接口形状偏离（已在 dev 交接说明记录，不影响架构）：T2 用 `SetNativeBridgeActive(bool)` 单标志握手而非直调 `Bridge::Active()`（避免 T2 编译依赖 T4 头）；whisper 侧用 `Store::SetWhisperHook` 替代 `RealIdClient.cpp` 直调 `Bridge::OnWhisper`（同样保持单向依赖）。二者均为「减少头依赖」的实现细节，未引入第二份取数或渲染实现，**不构成需返工的架构偏离**。

未发现重复实现或该抽未抽：BN* 取数只有 C++ 桥一条路径（插件侧已守卫）、私聊只有一条渲染路径（CGChat 注入 + 插件守卫）、发送-票据只有命令层一条实现。

## 4. 逐条验收

| AC | 判据 | 证据 | 结论 |
| --- | --- | --- | --- |
| AC-1 | Install 落在 `LoadScriptFunctions()` 之后且确定性接管 21 名；stock 指针可捕获可回退 | V5/V6/V8、`RealIdBattleNet.cpp:51/444-466/513-562` | 通过 |
| AC-2 | 三态可区分：①未启用全转发 stock 且零事件；②已启用未连上 `GetNumFriends=(0,0)`；③已连上读 Store，首连发 CONNECTED+LIST_SIZE；`SetFeature(false)` 立即回①不残留 | `CoATests RealIdBridgeClassifyThreeStates`、QA 探针 `Diff(firstConnect)` 序列断言、`RealIdBridgePolicy` `Classify` | 通过（离线） |
| AC-3 | 好友 14 槽、Toon 14 槽、邀请 5 槽与 stock 源逐槽一致，空值/边界口径明确 | `Tools/__tests__/realid_native_bridge.test.mjs` 对 `WoW/Source/Ui/BattlenetUI.cpp:526-615`、`:619-689` 交叉比对；`RealIdBridgeFriendTupleSlots/ToonTupleSlots/InviteTupleSlots` | 通过 |
| AC-4 | 接管数量口径统一（蓝图/lead 指定 21） | 实现 `kNameCount=21`；契约测试 21 名逐名命中 stock 注册表 | 通过（TECH-CHANGE 正文写 19 属文档漂移，见 P3-D3） |
| AC-5 | 唯一权威、无第二数据源 | V9；桥无写 Store 调用 | 通过 |
| AC-6 | 发送-票据只有一套规则（命令层），桥只解包 | `RealIdClient.cpp` 命令层；桥内无 `AddWait/SendPacket` | 通过（QA 已推翻 dev 早期「两条都不显示」误报） |
| AC-7 | 事件由 Ledger diff 产生，Install 内零事件，防重入 | `RealIdBattleNet.cpp:484-511`（`s_pumping/s_pending`）、`EmitEvents` | 通过 |
| AC-8 | whisper 只按 dir 注入 CGChat，`dir=1` 结算票据，未知 presenceId 不注入 | QA 独立探针 11/11（真实编译 `RealIdState.cpp` 驱动钩子） | 通过（离线） |
| AC-9 | 越界/参数非法不抛 Lua 错误、不崩、不越界 | 越界 `push 0`（`RealIdBridgeIndexGuards`）；`CaptureStock` 自捕获防护 | 通过（与 §3.5 契约一致；与 stock 的 `luaL_error` 差异为契约已声明的唯一显式差异） |
| AC-10 | 功能未启用时行为与今日一致；无新 cvar；Config.wtf 零写入；stock `BattlenetUI*` 零 diff | Forward 全量 `CallStock` + 零事件；`git status` 无 BattlenetUI/Config 变更 | 通过 |
| AC-11 | 回滚路径成立 | 删一行 + `RemoveCompat()`；新增文件不被调用即回归今日行为 | 通过 |
| AC-12 | 构建与回归全绿 | V1–V5；QA 另跑 `CoATests RealId` 48/48、python 套件、`comment_budget`（`OK, 344 grandfathered files`）、门禁负控 `--self-test` | 通过（全量 node 唯一红为既有 r22 run-bound 白名单，基线已有，非本轮引入） |
| AC-13 | 交付物齐：改动清单 + 映射表 + exe 路径/mtime/SHA + 命令结果 | 任务夹 4 件 + 门禁 7 交付件断言；V1 独立复算 | 通过 |
| AC-14 | 实机项一律待人工，不自判通过 | 本报告 §6 列出 H1–H8；dev/QA 均未宣称实机通过 | 通过（待人工回填） |

## 5. 缺陷与遗留（P3，不阻断）

| 编号 | 观察 | 处置建议 |
| --- | --- | --- |
| P3-D1 | 邀请事件参数量纲：桥发 `BN_FRIEND_INVITE_ADDED(id=inviteId)`、`REMOVED(index, inviteId)`（契约 §3.6 如此规定），stock 发 presenceId（`BattlenetUI.cpp:851/882`）；FrameXML 不在仓库，消费侧离线不可核 | 实机核对好友窗邀请弹窗；若 FrameXML 依赖 presenceId，下一轮改发并补契约断言 |
| P3-D2（本次新增，含 QA D-2） | 未接管名单：stock 56 名中有 `BNSendFriendInviteByID`、`BNReportFriendInvite`、`BNSetAFK/BNSetDND/BNSetCustomMessage/BNSetFocus`、Conversation 一组等 35 名仍走 stock BSN。若原生好友窗的「按 ID 邀请 / 举报邀请 / AFK·DND 下拉」走这些入口，在 RealId 服上会静默无效 | 蓝图口径固定 21 名，故本轮不算缺陷；实机 H2/H4 时逐个点用，若确实在用，下一轮把所需名纳入桥（策略头加对应组装） |
| P3-D3 | TECH-CHANGE 文档与实现 5 处不一致：§3.4 标题「19 个」而其表格列 21 名（实现 21）；`::51` 越界写「push 0」实现推 nil（与 stock 一致）；`:53` `BNGetNumFriendToons` 写 presenceId 实为 1-based index；`:65` `BNIsSelf` 写「恒 false」实为 `OwnAccountId` 比较；`:67` `BNGetSelectedFriend` 写 presenceId 实返 index；另未记录 WhisperHook 偏离 | 任务夹不可变（ADR-0008），本轮已记入 `docs/teamflow/memory.md`；下一轮技术单统一口径 |
| P3-D4 | 桥 `Uninstall()` 已实现但全仓库无调用点；登出时 `OnLeaveWorld → Store.Reset() → SignalState() → Pump()` 仍会在 `s_installed=true` 下尝试发事件 | 未见崩溃证据：`CoA::Events::Id()` 对未注册事件返回 -1 即返回，`FrameScript_SignalEvent` 对无事件表/无 Lua 态有判空；实机 H5 时覆盖「登出→重进」与 `/reload` 各一次 |
| P3-D5 | `note` 槽：桥恒 push 字符串（缺省 `""`），stock 无备注时 push nil（`BattlenetUI.cpp:603-607`）；Lua 中 `""` 为真值 | 契约 §3.4 规定 `note 无则 ""`，实现符合契约；实机看好友窗备注框是否出现空框，若依赖 nil 则下轮改 |
| P3-D6 | run-bound 白名单跨轮红：r26/r29/r30/r31 与 r22 白名单断言随每轮 changed-paths 失效（内容断言全 PASS） | 已由 r33 门禁用 `--test-skip-pattern=whitelist` 复用内容契约；建议 memory 记一行约定（本轮已记） |
| P3-D7 | `area/realmName/race/class/guild/gameText/broadcast/customMessage` 暂为空串（A3/A4 已承认） | 若好友窗需要显示区域/职业名，下一轮加 zoneId→AreaTable 等映射 |

## 6. 待人工实机验证（未回填前不得宣称功能可用）

| # | 判据 | 方法 |
| --- | --- | --- |
| H1 | 服务端启用 RealId 且已登录时，原生好友窗（stock FriendsFrame）列出好友，在线/离线/等级/区域与 `CoARealID` 面板一致 | 双账号互加好友，逐行比对 |
| H2 | 邀请到达弹窗正常；接受/拒绝/按 ID 邀请/举报邀请各一次行为符合预期 | 一端发邀请，另一端逐个操作 |
| H3 | 私聊只显示一行（对方一行、自己回显一行），无插件 `COA_REALID_WHISPER` 重复行 | 双端互发 3 条数行数 |
| H4 | 三态切换：服务端关 RealId（回 stock）／开启未连上（连接中）／已连上（真实好友）；AFK/DND 设置若由 stock UI 触发是否生效 | 依次切换服务端开关与登录态 |
| H5 | `/reload` 与「登出→重进」后桥重装正常：无重复事件、无自递归、无 Lua 报错 | 连按两次 `/reload` 后看好友窗与 `gx.log` |
| H6 | 选中好友高亮与右键菜单指向正确行（`BNSetSelectedFriend`/`BNGetSelectedFriend` 1-based 语义） | 逐个点选 3 名好友 |
| H7 | 删除/备注/whisper 失败码文案与限流提示不重复、不卡等待（≤5s 恢复） | 删除、改备注、连续私聊 6 条 |
| H8 | 回滚验证：临时注释 `GameUI.cpp:1760` 一行重编后行为回到今日（插件或空窗），再恢复 | 本地构建对照 |

## 7. 与 QA 报告的差异

- QA 结论「离线可验部分全部通过、无 P0/P1/P2」经本次独立复核（V1–V10）成立；其 §3.1 独立探针是本轮最有价值的补充证据（`CoA/Tests` 原本零覆盖钩子面）。
- QA 对 dev T4 自报 P1（私聊两条都不显示）的推翻结论正确：`RealIdState.cpp:152-156` 的 whisper 钩子在交付树中已存在并被桥注册。
- 本次新增两项 QA 未列的观察：D4（`Uninstall()` 无调用点）与 D2 的扩展（`BNReportFriendInvite`/`BNSetAFK` 等仍为 stock），二者均为 P3，列入下一轮/实机核对。

## 8. 验收结论

离线可验范围（构建、策略单测、源级契约、门禁、命令层、钩子面）全部通过，架构与蓝图一致，无 P0/P1/P2 缺陷，7 项 P3 属契约已声明差异或实机待核，不构成返工。**本结论的适用范围是代码与契约层面**：用户可见行为（原生好友窗渲染、邀请弹窗、私聊单行、三态切换、`/reload` 重装）必须由 §6 的 H1–H8 实机验证回填后，才能对外宣称功能可用。

验收结论：✅ 通过