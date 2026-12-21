# 技术变更单 · r33 Real ID 原生桥接（TECH-CHANGE）

- 任务夹：docs/teamflow/20261221-r33-realid-native-bridge/（夹建后不可变，重试/续做写回本夹）
- 基线依赖：docs/teamflow/20261221-r32-display-device-fallback/；协议与状态来源 r5 commit c7e3f27b
- 分支：CoA64。范围：仅客户端；服务端 Social.RealIdFriends=1 已具备，本单不改服务端仓库
- 取代：无（新增能力，不改写任何旧任务夹 PRD 的 AC）

## 1. 背景与目标（一句话）
让 CoA64 的标准 BN* Lua 接口直接返回 CoA::RealId 协议的真实数据，使随游戏数据发布的 Real ID/好友窗口零插件即可显示好友、邀请、备注、whisper 与在线/AFK/DND 状态。

## 2. 影响范围（文件/模块）
| 文件 | 改动 |
| --- | --- |
| CoA/Source/Modules/RealId/RealIdBridgePolicy.h（新增） | 纯策略：三态判定 + 19 个 BN* 的返回值组装（不依赖 Lua，可离线测） |
| CoA/Source/Modules/RealId/RealIdBattleNet.cpp（新增） | 安装/卸载同名 BN*、stock 指针捕获与回退、事件泵、whisper 注入 |
| CoA/Source/Modules/RealId/RealIdState.h/.cpp | 变更通知槽（单订阅者），仅在入站成功后 Notify |
| CoA/Source/Modules/RealId/RealIdClient.cpp | 各 On* 入站末尾 Notify；补齐 Bridge 只读所需的 Store getter |
| WoW/Source/Ui/GameUI.cpp | +1 行：LoadScriptFunctions()（:1757）之后 CoA::RealId::Bridge::Install()（在 :1702 InitializeFrameXML 内） |
| client/addons/CoARealID/Compat.lua | 仅在 CoARealID.NativeBridgeActive()==false 时才覆盖 BN*（默认不覆盖） |
| CoA/Tests/RealIdBridgeTest.cpp（新增） | COA_TEST 用例：三态与 19 个元组 |
| Tools/__tests__/realid_native_bridge.test.mjs（新增） | 契约：注册名集合、stock 捕获与回退、元组序宽与 stock 源交叉比对、Install 落点 |
| docs/teamflow/20261221-r33-realid-native-bridge/scripts/check-r33-bridge.mjs（新增） | 任务夹门禁：范围白名单 + 契约 + 既有门禁重跑入口 |

CMake 无需改：CoA/Source/CMakeLists.txt:1 用 GLOB_RECURSE 自动收录新 .cpp。
不改动：Engine/ 任意文件、WoW/Source/Ui/BattlenetUI.{h,cpp} 与 BattlenetUI_Scripts.cpp（stock 一行不改）、Config.wtf、任何默认 cvar（新增 0 个 cvar）、服务端仓库、r21–r32 已提交改动与门禁。

## 3. 技术方案
### 3.1 路径选择：以 (b) 为主，(a) 否决
- 采用 (b) C++ 同名接管 + 注册时序后置：FrameScript_RegisterFunction（Engine/Source/FrameScript/FrameScript.cpp:326）实现为 lua_pushcfunction + lua_setglobal，后注册者覆盖前者。stock BN* 由 CGGameUI::InitializeFrameXML()（WoW/Source/Ui/GameUI.cpp:1702）里的 LoadScriptFunctions()（:1757）→ BattlenetUI_RegisterScriptFunctions()（WoW/Source/Ui/GameUI_Scripts.cpp:6642）注册，在其后调用 Install() 即确定性接管，不依赖 hook 时序、不改注册表。
- 否决 (a)：把数据填进 BattlenetUI::m_friends 需伪造 BSN presence（BattlenetAPI::GetPresenceValue 读 BSN presence 存储的 FieldVal），耦合 Engine/私有 BSN 面；且 m_friends 由 BSN 下行包维护，下一次 BSN 更新即覆盖，失败模式不可控。
- 组合点（保留）：安装前对每个名字 lua_getglobal + lua_tocfunction 捕获 stock 函数指针；凡本桥不接管的时刻（三态①、越界、内部异常）直接转发 stock，行为与今日一致。

### 3.2 空数据三态（要求 4）
| 态 | 判定（Store） | 行为 | 事件 |
| --- | --- | --- | --- |
| ① 功能未启用 | !FeatureKnown() 或 !Enabled() | 19 个 BN* 全部转发 stock，不伪造计数 | 不触发任何 CoA 事件 |
| ② 已启用未连上 | Enabled() 且 !ListLoaded() | BNFeaturesEnabled=1、BNFeaturesEnabledAndConnected=0、BNConnected=0、BNGetNumFriends=(0,0) | 进②态发 BN_FRIEND_LIST_SIZE_CHANGED（无参） |
| ③ 已连上 | ListLoaded() | BNConnected=1，列表按 Store | 首次进③发 SCRIPT_EVENT_BN_CONNECTED + FRIEND_LIST_SIZE_CHANGED；空列表同样发 |
SetFeature(false) 时 Store 已清空 → 立即回①（转发 stock），不残留旧数据。

### 3.3 数据流与所有权（要求 3）
SMSG → RealIdClient::On* 解码 → RealIdState::Store（唯一权威）→ 入站尾声 Notify(kind) → Bridge 只读 Store 快照 → 组装 BN* 返回值、发 BN_* 事件、注入 whisper。Lua 侧不重建任何状态；插件 CoARealID 降为可选覆盖层（默认不覆盖），删掉渲染层不影响原生路径。

### 3.4 BN* 映射表（19 个接管；元组按 stock 源码核对，顺序不得调整）
| BN* | 入参 | 返回 | 空值/边界 |
| --- | --- | --- | --- |
| BNConnected | () | 1 bool | =Enabled()且ListLoaded() |
| BNFeaturesEnabled | () | 1 bool | =Enabled() |
| BNFeaturesEnabledAndConnected | () | 1 bool | =Enabled()且ListLoaded() |
| BNGetNumFriends | () | 2：numFriends, numOnline | 未加载→0,0 |
| BNGetFriendInfo | (index) | 14：presenceId, givenName, surname, toonName, toonId, program, isOnline, lastOnlineTime, isAFK, isDND, customMessage, note, isRIDFriend, broadcastTime（同 BattlenetUI.cpp:526-615 顺序） | surname=""; 离线时 toonName/toonId/program=nil; lastOnlineTime=0; customMessage=nil; note 无则 ""; isRIDFriend=true; broadcastTime=0; 越界→push 0 |
| BNGetFriendInfoByID | (presenceId) | 14 或 0 | 未命中→0 |
| BNGetNumFriendToons | (presenceId) | 1：在线 toon 数 | 未命中→0；在线→1 |
| BNGetFriendToonInfo | (friendIndex, toonIndex) | 14（同 BattlenetUI.cpp:619-689 顺序） | 朋友不存在或 toonIndex≠1→0 |
| BNGetToonInfo | (presenceId) | 14：isFocused, toonName, program, realmName, faction, race, class, guild, area, level, gameText, broadcast, broadcastTime, isOnline | toonName=charName; program/realmName/race/class/guild/area/gameText/broadcast=""; faction=team(0/1); level=tostring(level); broadcastTime=0；未命中→0 |
| BNGetNumFriendInvites | () | 1：count | 0 |
| BNGetFriendInviteInfo | (index) | 5：inviteId, givenName, surname, message, time | surname=""; message=note 或 ""; time=sentTime; 越界→push 0 |
| BNSendFriendInvite | (name 或 id) | 0 | 失败只记日志，不抛 Lua 错误 |
| BNAcceptFriendInvite | (id) | 0 | → SendInviteRespond(true) |
| BNDeclineFriendInvite | (id) | 0 | → SendInviteRespond(false) |
| BNRemoveFriend | (presenceId) | 0 | → SendRemove |
| BNSetFriendNote | (presenceId, note) | 0 | 码点≤127，超界截断不抛错；清空=清除 |
| BNSendWhisper | (presenceId, text) | 0 | 码点≤255，空文本不发 |
| BNIsFriend | (presenceId) | 1 bool | =FindFriend!=null |
| BNIsSelf | (presenceId) | 1 bool | 恒 false（本协议无自身 presence 语义） |
| BNSetSelectedFriend | (index) | 0 | 写 Bridge 内部 selected 槽，不写 BattlenetUI::s_selectedFriend |
| BNGetSelectedFriend | () | 1：presenceId | 未选→0 |
GetRealIdAccountID 为插件专用全局（stock 表无此名），Bridge 可选新增，返回 OwnAccountId()。

### 3.5 错误与边界（要求 2）
- 参数类型错误（非数字/非字符串）：不 luaL_error，按无操作返回 0/默认值，并写一行 gx.log。
- 越界 index：stock 抛 luaL_error（BattlenetUI_Scripts.cpp:1219/1358 等），本桥改为 push 0——正常路径 FrameXML 先查数量，行为不变；该差异记入 §4。
- 发送类失败（wait 未超时/被拒/限流）：不重发第二个包，只走既有 COA_REALID_RESULT 与 SCRIPT_EVENT_BN_FRIEND_INVITE_SEND_RESULT（参数口径以 FrameXML 消费处为准，见 §7 A6）。

### 3.6 事件与聊天（要求 3）
沿用 stock 常量与参数（WoW/Source/Ui/Types.h:1394-1407）：BN_CONNECTED 无参、BN_FRIEND_LIST_SIZE_CHANGED 无参、BN_FRIEND_INVITE_LIST_INITIALIZED "%d"、BN_FRIEND_INVITE_ADDED "%u"(inviteId)、BN_FRIEND_INVITE_REMOVED "%d%u"(index, inviteId)、BN_FRIEND_INFO_CHANGED "%d"(index+1) 或无参。whisper 用 CGChat::AddChatMessage 按 BattlenetUI.cpp:1186/1226 实参形：dir=1 走 CHAT_MSG_BN_WHISPER_INFORM、dir=0 走 CHAT_MSG_BN_WHISPER，senderName 用 displayName。

## 4. 行为兼容性影响
- 用户可见（仅当服务端 RealId 启用、enabled=1）：好友/Real ID 窗口由「空/不可用」变为真实数据（列表、邀请、备注、whisper、在线/AFK/DND）；功能未启用时转发 stock，与今日一致。
- 显式差异：① 越界调用返回 0 而非 Lua 错误；② 插件 CoARealID 默认不再覆盖 BN*（改由 C++ 桥接管）。
- 无变化：默认 cvar/API/分辨率/画质；Config.wtf 零写入；原生好友/公会/聊天；邀请/whisper/备注协议语义；BattlenetUI stock 文件零 diff。

## 5. 回归与验证计划（全部须 exit 0）
1. `cmd /c 'call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul && cmake --build out/build/x64-Release --target Wow'`
2. 同形命令 `--target CoATests`，再 `out/build/x64-Release/bin/CoATests.exe RealIdBridge`
3. `node --test Tools/__tests__/realid_contract.test.mjs`（既有 14 opcode / 16 COMPAT_GLOBALS / 10 NATIVES / 3 EVENTS 断言不得删）
4. `node --test Tools/__tests__/realid_native_bridge.test.mjs`
5. `node --test "Tools/__tests__/*.test.mjs"`（comment_budget、release_files、delivery_contract、r22/r23/r24/r28/r30/r31/r32 契约）
6. `node docs/teamflow/20261221-r33-realid-native-bridge/scripts/check-r33-bridge.mjs`
7. 既有门禁全重跑：r26/r27/r28/r29/r30/r31/r32 任务夹的 scripts/check-*-contract.mjs
8. `python -m unittest discover -s Tools/coa/tests -t Tools/coa`
9. `git diff --check`
回归底线：以上全绿；既有预期红（DxvkTest.cpp:92、StreamlineTest.cpp:111）不计新增红清单。实机项一律标「待人工实机验证」，不得自判通过。

## 6. 风险与回滚
- R1 元组错位 → 好友窗/Toast 抛 Lua 错误：离线单测钉住每态返回值个数与顺序，契约测试与 stock 源交叉比对；UI 无法离线跑，仍列为实机验证项。
- R2 接管时 stock 未注册（在 InitializeFrameXML 前调用）：Install 对 tocfunction 为空的名字禁用该名并记日志，不回退转发。
- R3 世界重进：UnloadScriptFunctions（GameUI_Scripts.cpp:6647）按名反注册会连带清掉桥 → 下一轮 InitializeFrameXML 重装；桥侧不留持久状态。
- R4 whisper 污染聊天：只按 dir 注入，未知 presenceId 不注入、不建会话。
- 回滚：删除 GameUI.cpp 里 Install() 那一行即完全回到今日行为（新增文件不被调用）；连带回滚 Compat.lua 守卫与新增测试。

## 7. 假设与待澄清
- A1 「与 32 位 Extensions.dll 同名 Lua 接口 + COA_REALID_RESULT」属另一路（AC-30，若采纳 Q2）：本单不实现。若改判：Bridge 内再加同名接口与事件。
- A2 越界返回 0 而非 luaL_error（§3.5）。若要求与 stock 完全一致：改回 luaL_error，代价是 UI 误调用时红字。
- A3 area（区域名）本轮填空串（Store 只有 zoneId，需 AreaTable 映射）。若要做：Policy 内加 zoneId→名称表并补测试。
- A4 每好友至多 1 个 toon（协议只有单 charName）→ BNGetNumFriendToons ∈{0,1}。若服务端扩展多 toon：把元组组装抽成 (friend, toonIndex) 形参并遍历。
- A5 插件覆盖开关用新增 native CoARealID.NativeBridgeActive()，非 cvar。若用户要求走 cvar：等于新增 cvar 并改默认值，须另行批准。
- A6 BN_FRIEND_INVITE_SEND_RESULT 的参数口径以客户端 FrameXML 消费处为准；dev 落码前须核对，不按本单臆断。

## 8. 完成定义（dev/QA 交接口径）
- 19 名 BN* 全部可装可回退；三态可区分；邀请/备注/whisper/删除闭环；原生好友窗零插件可用。
- 构建 exit 0、§5 命令全绿；契约测试含与 stock 源的交叉比对。
- 交付物：改动清单 + §3.4 实测映射表（每个值逐条指向 Store getter）+ 全量命令结果 + exe 路径/mtime/SHA256（不覆盖部署件）。
- 实机项（新 exe 启动、进游戏看好友窗/邀请/whisper/三态切换）一律「待人工实机验证」。