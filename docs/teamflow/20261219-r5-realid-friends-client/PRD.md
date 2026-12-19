<!-- meta: summary="为 64 位 CoA64 客户端补齐 Real ID 好友：收发 16 个新操作码、维护好友与邀请状态，并在现有社交界面完成添加、接受/拒绝、备注、删除与私聊。" -->
基线依赖：无

# Real ID 好友 · 64 位 CoA64 客户端 PRD

## 1. 背景与目标

服务端 `azerothcore-wotlk-coa` 已在提交 `ed0d6ce34d80dc3f75c9977e081e069342dbcb51`（feat(CoA/RealId): Real ID friends by email or account ID (server)）实现 Real ID 好友，`Social.RealIdFriends` 已开启；协议以服务端仓库 `docs/coa/realid-friends.md` 为准。32 位客户端（`D:\Game\ascension-live\Extensions.dll`）已通过一批 Battle.net 风格 Lua 接口支撑该功能。64 位 CoA64 客户端仓库没有任何 Real ID 操作码与处理逻辑（`WoW/Source/Net/Types.h` 的 `NUM_MSG_TYPES = 0x51F`），服务端发来的 Real ID 包目前无人处理。

目标：让 64 位客户端端到端跑通 Real ID 好友——上线协商能力、展示好友与待处理邀请及其实时变化、按邮箱或账号 ID 添加并接受/拒绝、改备注、删除、Real ID 私聊，并正确呈现服务器回执；服务器关闭该功能时不露入口、不误导。

产品语义：Real ID 好友是以**账号**为维度、跨角色与阵营的联系人；每个好友由稳定的 `presenceId` 标识；只有当对方在线且对你可见时才显示其当前角色与位置，**离线与不可见在客户端完全同形**。客户端能拿到的账号信息只有 `SMSG_FEATURE.ownAccountId`（自己的）；永远拿不到别人的账号 ID。

涉及的 16 个操作码（服务端协议）：`CMSG_HELLO/INVITE/INVITE_RESPOND/REMOVE/SET_NOTE/WHISPER` = 0x5EA–0x5EF；`SMSG_FEATURE/LIST` = 0x5F0/0x5F1；`SMSG_WHISPER/RESULT` = 0x5CF/0x5D0；`SMSG_FRIEND_UPDATE/REMOVED/INVITE_ADDED/INVITE_REMOVED` = 0x5D6–0x5D9。

## 2. 用户故事与验收标准

### US-1 能力协商与开关

作为玩家，进入世界后客户端自动询问服务端是否支持 Real ID 好友；支持就展示，不支持就安静地不展示。

- **AC-1（P0）** 进入世界后客户端发送 `CMSG_HELLO`(0x5EA，空负载)。收到 `SMSG_FEATURE`(0x5F0) 且 `enabled=1` 后展示 Real ID 入口/分组，并按 `SMSG_LIST`(0x5F1) 渲染列表；收到 `enabled=0` 时不展示任何 Real ID 入口，且本次会话不发送 `CMSG_HELLO` 之外的任何 Real ID CMSG。
- **AC-2（P1）** 发送 `CMSG_HELLO` 后 6 s 内未收到 `SMSG_FEATURE`（服务器可能静默丢弃），客户端恰好重发一次；再等 6 s 仍无响应则本会话不再重发，界面保持无 Real ID 入口、无报错、无刷屏请求。
- **AC-3（P0）** 重登、掉线重连、切换角色或重新进入世界时：清空上一会话的好友、邀请与未决回执队列并重新 `CMSG_HELLO`；界面不得残留上个角色/账号的好友、邀请或进行中的私聊目标。
- **AC-4（P1）** `SMSG_FEATURE.enabled=1` 时，添加好友界面显示自己的账号 ID（`ownAccountId` 的十进制），供玩家告知对方按账号 ID 添加。

### US-2 好友列表与在线状态

作为玩家，我打开好友列表就能看到谁在线、在哪个角色；对方变化无需重开界面即可反映。

- **AC-5（P0）** `SMSG_LIST` 渲染后好友与 `presenceId` 一一对应、无重复行。`online=1` 的 Record 显示 `displayName`、`note`、`charName`、等级、职业/种族（按 `class`/`race` 的 DBC id 显示图标或名称）、区域名（按 `zone` 的 AreaTable id）、AFK/DND 标记（`flags` bit1/bit2）与阵营色（`team` 0/1/2）；`online=0` 只显示 `displayName` 与 `note`，不渲染任何角色/位置/等级/职业字段。
- **AC-6（P0）** `SMSG_FRIEND_UPDATE`(0x5D6) 按 `presenceId` 就地更新：已有则原地替换该行（不新增重复行、不整表乱序跳动），未知则新增；从在线变为离线/隐藏时，旧的角色名、等级、职业、区域、阵营、AFK/DND 立即消失。
- **AC-7（P0）** 隐私一致："被隐藏"与"已离线"在客户端呈现上逐项相同——文字、图标、状态、提示文案与颜色均无差别，不出现"隐身/最后在线/最近在线"等字样；客户端不通过额外请求或其他信号推测对方是否在线。
- **AC-8（P0）** 收到 `SMSG_FRIEND_REMOVED`(0x5D7) 后（无论由哪一方发起），立刻移除该 `presenceId` 的好友行；若存在与其的私聊会话/目标，一并关闭，之后不再向其发送 `CMSG_WHISPER`。
- **AC-9（P1）** 好友数到 100 上限时列表仍完整可滚动、无截断、无越界；每次更新后同一好友只出现一次。

### US-3 按邮箱或账号 ID 添加好友

作为玩家，我可以用对方注册邮箱或账号 ID 加好友，并写一句备注；无论对方是否存在，我得到的回执都不泄密。

- **AC-10（P0）** 添加面板有"邮箱或账号 ID"与"备注（可选）"两个输入；提交发送 `CMSG_INVITE`(0x5EB)：`str target`、`str note`。
- **AC-11（P0）** 本地校验与服务端一致：目标为空、既不含 `@` 又不是 1–10 位纯 ASCII 数字（值 1..4294967295）时本地提示 `INVALID_TARGET` 且不发包；备注按 Unicode 码点截断到 127 再发送（不按字节，不拆开 UTF-8/emoji）；目标本身不截断。
- **AC-12（P0）** 每次提交 `CMSG_INVITE` 恰产生一次结果反馈，文案只取决于 `SMSG_RESULT`(0x5D0) 的码（见第 3 节）。对不存在的账号、自己、已是好友或对方待处理上限已满，服务器同样回 `INVITE_SENT`：客户端必须仍只显示"邀请已发送"，不得出现"账号不存在/已是好友/已添加"等任何差别文案，也不得因等待后续包而延迟提示。
- **AC-13（P1）** 达到频次限制（每账号滚动 1 小时 10 次合法邀请）时显示 `THROTTLED` 文案且不自动重试。
- **AC-14（P1）** 邀请提交后进入等待态，收到结果立即恢复；被令牌桶静默丢弃（无任何回执）时最多 5 s 自动恢复。等待期间不产生同一邀请的重复包。

### US-4 收到的邀请：接受 / 拒绝

作为玩家，我能看到谁邀请了我、附言与时间，并选择接受或拒绝。

- **AC-15（P0）** `SMSG_LIST` 的邀请段与 `SMSG_INVITE_ADDED`(0x5D8) 按 `inviteId` 去重展示：`displayName`、`note`（为空时不显示空引号）、`sentTime` 的本地可读时间；是否过期以服务端为准（客户端不按本地时钟自行判定）。
- **AC-16（P0）** 接受发 `CMSG_INVITE_RESPOND(inviteId, 1)`，拒绝发 `(inviteId, 0)`；收到 `SMSG_INVITE_REMOVED`(0x5D9) 后该邀请从待处理列表消失且不报错。接受成功的：邀请消失后，新好友在随后 `SMSG_FRIEND_UPDATE`（≤1 s 服务器轮询节拍）内出现在好友列表；不出现"邀请没了、好友也没了"直到重登。
- **AC-17（P0）** 接受时自己好友已满 100：服务器回 `SMSG_RESULT(FRIEND_LIMIT)` 且邀请保留；客户端提示"好友已达上限（100）"，邀请仍在待处理列表可稍后处理。
- **AC-18（P1）** 邀请被对方撤回/取消或因成为好友被移除时，仅该 `inviteId` 的邀请消失，不弹错误，不影响其他邀请与好友列表。

### US-5 备注与删除

- **AC-19（P0）** 备注编辑：输入按 Unicode 码点最多 127，超长截断后发 `CMSG_SET_NOTE(presenceId, note)`。提交后本地乐观显示新备注，并以随后 `SMSG_FRIEND_UPDATE` 的 `note` 为最终值；清空并提交表示清除备注，同样以服务器回传为准。备注未变化时服务器不会发 UPDATE，界面不得因此卡在"保存中"或回滚。编辑备注不改变好友的在线状态显示。
- **AC-20（P0）** 删除好友必须先二次确认，确认文案写明会同时从对方列表移除；确认后发 `CMSG_REMOVE(presenceId)`，在 `SMSG_FRIEND_REMOVED` 到达后移除该行；取消则不发送。对方侧同样消失（由服务器双发保证）。
- **AC-21（P1）** 对已不存在的 `presenceId` 做备注/删除/私聊（服务器静默丢弃、无回执），界面不得进入永久等待或错误弹窗；任何等待态 ≤5 s 自动恢复。

### US-6 Real ID 私聊

作为玩家，我能直接和 Real ID 好友私聊，对方在线时收到，离线/不可见时得到同一种"无法接收"提示。

- **AC-22（P0）** 从好友行发起私聊：输入按 Unicode 码点最多 255（255 个汉字或 emoji 合法，按码点计数而非字节），发送 `CMSG_WHISPER(presenceId, text)`；空文本不发送。
- **AC-23（P0）** 自己发的 Real ID 私聊只在收到 `SMSG_WHISPER`(0x5CF) `direction=1` 的回显时显示（内容以服务器回显文本为准，可能已被规范化/改写）；收到 `direction=0` 显示为对方发来的私聊。无论是否先打开过会话，发来的私聊都必须出现在聊天框并标明发送者 `displayName`（由 `presenceId` 映射；未知 presenceId 按未知联系人显示，不得丢弃或崩溃）。
- **AC-24（P0）** `SMSG_RESULT` 无请求 id：客户端按发送顺序归属结果，不得错配。必须通过：① 一条成功私聊（收到 dir=1）后立即发邀请 → `INVITE_SENT` 显示为邀请提示而不是"私聊失败"；② 连发两条私聊、第一条成功、第二条被拒（如对方刚离线）→ 拒绝提示归在第二条（对应其文本/对象）；③ 邀请与私聊交错时每个提示都落在正确的操作上；④ 任何结果码都不会让客户端崩溃或把状态写错到别的请求；⑤ `THROTTLED` 不被用来探测目标。
- **AC-25（P0）** 被拒的私聊按协议给出对应提示（`THROTTLED`/`WHISPER_OFFLINE`/`WHISPER_SENDER_HIDDEN`/`MUTED`/`FILTERED`）；`WHISPER_OFFLINE` 文案对"离线"与"隐藏"必须完全一致，不得暗示对方在线。
- **AC-26（P1）** 超过每账号滚动 10 s 5 条私聊时，第 6 条显示"操作过于频繁"并不自动重发；已回显的私聊保持显示。
- **AC-27（P1）** Real ID 私聊在聊天框中带可辨识标识（如 `[Real ID]` 或好友名样式），与普通密语可区分；不走普通 `/w` 通道。

### US-7 禁用与健壮性

- **AC-28（P0）** 收到 `SMSG_FEATURE(enabled=0)`：隐藏 Real ID 入口，并清空任何已缓存的 Real ID 列表/邀请（含上一会话带回的状态）；原生好友、公会与聊天不受影响，不弹错误。
- **AC-29（P1）** 收到畸形 Real ID 包（截断、`str` 长度超过剩余字节、`online` 非 0/1、数量字段夸大等）：不崩溃、不越界、不产生半条记录，保持此前合法状态并记日志；协议允许的额外尾随字节被忽略。
- **AC-30（P1，取决于 Q2）** 若采纳"与 32 位 Lua 接口兼容"的默认方案：暴露 32 位 `Extensions.dll` 中的同名接口（`BNGetNumFriends`、`BNGetFriendInfo`、`BNGetFriendInfoByID`、`BNGetFriendInviteInfo`、`BNSendFriendInvite`、`BNAcceptFriendInvite`、`BNDeclineFriendInvite`、`BNRemoveFriend`、`BNSetFriendNote`、`BNSendWhisper`、`BNIsFriend`、`BNIsSelf`、`BNSetSelectedFriend`、`BNGetNumFriendToons`、`BNGetToonInfo`、`GetRealIdAccountID`）与事件 `COA_REALID_RESULT`，使 32 位现成的界面脚本可无改动取数；精确参数/返回值形态见 Q3。

## 3. 结果码与玩家可见文案（验收基线）

`SMSG_RESULT` 为单字节 `u8`。文案为中文验收基线，可按客户端语言本地化，但同一码必须语义一致，且 0/4 两类不得变体。

| 码 | 名称 | 含义 | 玩家提示 |
|---|---|---|---|
| 0 | INVITE_SENT | 合法目标的邀请已受理（无论是否存在、是自己、已是好友） | 邀请已发送 |
| 1 | INVALID_TARGET | 目标为空 / 无 @ 且含非数字 / 全数字但不在 1..4294967295 或超过 10 位 | 邮箱或账号 ID 无效 |
| 2 | THROTTLED | 邀请超过滚动 1 小时 10 次；或私聊超过滚动 10 s 5 次 | 操作过于频繁，请稍后再试 |
| 3 | FRIEND_LIMIT | 自己的好友列表已满 100（邀请，或接受邀请） | 好友已达上限（100） |
| 4 | WHISPER_OFFLINE | 对方离线或对你不可见（二者不可区分） | 对方当前无法接收私聊 |
| 5 | WHISPER_SENDER_HIDDEN | 你对对方不可见，不能发起私聊 | 你当前对对方不可见，无法发送私聊 |
| 6 | MUTED | 自己被禁言（含 GM 禁言光环 / 新号限制） | 你当前处于禁言状态，无法发送私聊 |
| 7 | FILTERED | 私聊被 `ChatFilter.Whisper` 拦截；不投递，也没有自己的回显 | 消息未通过内容过滤 |

归属规则（协议硬约束）：`CMSG_INVITE` 必得一个结果；`CMSG_WHISPER` 仅被拒时才得一个结果，成功只会收到自己的 `direction=1` 回显，空文本/含 `|0`/超长/被 `OnPlayerCanUseChat` 否决的私聊没有任何回执；接受邀请仅在自己好友满 100 时得 `FRIEND_LIMIT`。被令牌桶、全局队列、HELLO 冷却丢弃的请求没有任何结果。

## 4. 范围与非目标

**范围**：16 个操作码的注册与编解码（`str = u32 长度 + 原始 UTF-8 字节`；Record 在线时带 64 位 GUID 等可变字段；小端）；客户端好友/邀请状态机；入口与好友列表 UI；添加面板；接受/拒绝；备注；删除；Real ID 私聊的发送/接收/回显；`SMSG_RESULT` 提示与归属；开关禁用态；畸形包健壮性；视 Q2 的 Lua 接口；对应单测与端到端验证。

**非目标**：不改服务端；不改 32 位客户端；不新增/改动协议字段、不提高或绕过服务端上限；不做离线消息、聊天历史、未读数；不做好友分组、搜索、屏蔽/黑名单；不改现有普通好友、公会与 Battle.net 登录逻辑；不重做 64 位界面美术风格（沿用现有）；不做跨服/跨区邀请或邮件/短信邀请。

## 5. anti-goals / 反面目标

以下结果即使测试全绿也算本需求失败：

1. **隐藏状态可辨**：同一好友登录并隐身 vs 已登出，在列表上的文字、图标、颜色或提示存在任何差异（如出现"隐身""最后在线"），或对其私聊的提示不同——玩家据此能判断对方其实在线。
2. **邀请回执泄露账号存在性**：对不存在的邮箱/账号、自己、已是好友分别发起邀请后，界面出现与"邀请已发送"不同的任何文案（如"该账号不存在""你们已是好友"）；或对这些目标的提示种类/时机可被观察出差别。
3. **长度按字节算**：255 个汉字的私聊被拒或被截断、127 个汉字的备注被截短，或含 emoji 的文本出现半个字符/乱码——说明客户端按 UTF-8 字节数而不是 Unicode 码点计数或截断。
4. **状态不收敛**：一次 `SMSG_FRIEND_UPDATE` 后列表多出重复行；删除好友后旧行仍在甚至还能发出私聊；接受邀请后好友直到重登都不出现；对方隐身/下线后旧的角色名、等级、区域还留在行里。
5. **回执错位**：先成功私聊一条再点邀请，弹出的却是"私聊失败/操作过于频繁"；或第二条被拒私聊的提示挂在第一条已成功消息上——`SMSG_RESULT` 没有请求 id，按序归属一旦错位，玩家看到的提示就与自己的操作不对应。

## 6. 交互流程摘要

1. **上线**：进入世界 → 发 `CMSG_HELLO` → 6 s 无 `SMSG_FEATURE` 重发一次 → `enabled=1` 显示入口并接收 `SMSG_LIST` 渲染好友与待处理邀请；`enabled=0` 隐藏且静默；切角色/重连清空重来。
2. **添加**：输入邮箱或账号 ID + 可选备注 → 本地校验/截断 → `CMSG_INVITE` → 按钮等待态 → `SMSG_RESULT` 文案（0 仅"邀请已发送"）。对方在线时其界面经 `SMSG_INVITE_ADDED` 出现邀请；我发出的邀请不出现在自己的待处理列表（服务器只推给接收方）。
3. **处理邀请**：待处理列表选接受/拒绝 → `CMSG_INVITE_RESPOND` → `SMSG_INVITE_REMOVED` 移除该邀请 → 接受成功的新好友经 `SMSG_FRIEND_UPDATE`（≤1 s 节拍）进好友列表；自己满 100 则 `FRIEND_LIMIT` 且邀请保留。
4. **在线变化**：服务器每 1 s 轮询，Record 有变才发 `SMSG_FRIEND_UPDATE` → 按 `presenceId` 原地刷新；隐身与离线同形。发现被删（任一方）→ `SMSG_FRIEND_REMOVED` 移除行并关闭该私聊目标。
5. **备注**：编辑（≤127 码点）→ `CMSG_SET_NOTE` → 乐观显示 → 以随后 `SMSG_FRIEND_UPDATE.note` 为准；无变化时无推送，不等待。
6. **私聊**：好友行发起（≤255 码点）→ `CMSG_WHISPER` → 成功时收到 `dir=1` 回显才显示为"我发出"；失败时 `SMSG_RESULT` 提示；对方收到 `dir=0` 显示为对方发来的 Real ID 私聊（含未打开过会话）。
7. **删除**：二次确认（写明双向移除）→ `CMSG_REMOVE` → `SMSG_FRIEND_REMOVED` 后移除；取消不发包。

## 7. 优先级

- **P0（必须，缺一不可用或破坏信任）**：AC-1、AC-3、AC-5、AC-6、AC-7、AC-8、AC-10、AC-11、AC-12、AC-15、AC-16、AC-17、AC-19、AC-20、AC-22、AC-23、AC-24、AC-25、AC-28。
- **P1（本轮应有，可单独回滚不影响主链路）**：AC-2、AC-4、AC-9、AC-13、AC-14、AC-18、AC-21、AC-26、AC-27、AC-29、AC-30。
- **P2**：无；本需求不纳入 P2 项目，避免范围蔓延。

## 8. 依赖与风险

**依赖**
- 服务端：`azerothcore-wotlk-coa` 提交 `ed0d6ce34d80dc3f75c9977e081e069342dbcb51` 及其 `docs/coa/realid-friends.md`（唯一协议依据，含操作码号、线上布局与全部边界）；`Social.RealIdFriends=1`。只读依赖，不修改。
- 64 位仓库现状：`WoW/Source/Net/Types.h` 的 `NUM_MSG_TYPES = 0x51F`，`NetClient.cpp` 的 `ProcessMessage` 先交给 `CoA::Packets::Dispatch`，未被 CoA 认领且 ≥0x51F 的包不处理；CoA 自定义 opcode 通过 `CoA/Source/Modules/PacketApi.h` / 自定义包名册注册。本需求 16 个 opcode 当前均未被注册，0x5C0–0x600 的已用号段不与目标冲突（实施前复核）。
- 现有 stock Battle.net Lua API（`BattlenetUI_Scripts.cpp` 等）只在 Battle.net 登录类型下可用，在 CoA 私服上天然不可用；64 位需自带 Real ID 数据源与 UI 入口。32 位 `Extensions.dll` 里可读到的 Lua 名称见附录。

**风险与对策**
- **R1 结果归属（最高）**：`SMSG_RESULT` 无请求 id，而成功后私聊没有结果、只有回显，静默丢弃又完全没有回执——任何"等结果"的简单做法都会错位或卡死。对策：维护有序的未决回执队列，结合回显到达与短超时清理；验收用 AC-24 的三个交错场景。
- **R2 码点 vs 字节**：127/255 的上限以 Unicode 码点计，UTF-8 下最多 4 字节/码点，按字节截会拆坏 emoji。对策：编解码统一按码点计数与截断，并与服务端 `TruncateUtf8` 行为一致。
- **R3 隐私**：`online=0` 同时代表离线与不可见，任何"更友好"的补全（最后在线时间、隐身标签）都违背协议；`WHISPER_OFFLINE` 与 `INVITE_SENT` 文案同样不能"说破"。
- **R4 HELLO 被静默丢弃**：每账号 5 s 冷却、每会话最多一个待处理 HELLO、全局队列上限；按 6 s 重发一次即可，不能循环重发或立刻重试。
- **R5 乱序/未知 presenceId**：推送可能先于 LIST 被处理，或来自已失效的 presenceId；更新必须 upsert 且不得依赖列表已存在。
- **R6 32 位 UI 不可得**：`Extensions.dll` 只有函数名与用法字符串，没有界面布局、文案或 Lua 返回值表；按 Q2/Q3 的默认方案不追求逐像素复刻。
- **R7 轮询时延**：在线/备注等变化最多滞后约 1 s（服务器每 1 s 轮询才推）；验收超时取 ≥2 s，不得把"1 s 内必达"写成验收条件。
- **R8 与既有功能的边界**：不要改动 stock 好友/密语逻辑；Real ID 私聊与普通 whisper、Real ID 列表与原生好友列表并存不串台。

## 9. 里程碑建议

- **M1 协议层**：注册 16 个操作码；`Record`/`Invite`/`str` 编解码器；HELLO→FEATURE→LIST 跑通；用录制的服务端包做回放测试（含 AC-29 畸形包）。
- **M2 状态层**：好友（100）/邀请按 `presenceId`/`inviteId` 的表与 upsert/remove；未决回执队列；码点计数与截断工具；单元测试覆盖 AC-5–AC-8、AC-11–AC-18、AC-23–AC-25。
- **M3 UI 层**：入口与开关态、好友列表与在线字段、添加面板、邀请接受/拒绝、备注、删除确认、私聊收发与聊天框呈现、结果文案；对照 AC-1–AC-4、AC-10、AC-12、AC-19–AC-22、AC-26–AC-28、AC-30 走查。
- **M4 端到端与收尾**：双账号实测（大小写混合邮箱邀请、接受、隐身 vs 在线、删好友双向、127/255 码点、关闭开关、重连）；回归普通好友与聊天；`.gitignore` 审计；`Tools` 守卫测试通过。

## 10. 工程约束

**原始工程指令（逐字保留）**

> 要做，服务端已经开启了这个功能，客户端对应的其他也已经就绪 就差64位客户端来支持了，因为32位的也已经可以支持了（对应服务端仓库 D:\DSH-source\azerothcore-wotlk-coa 的提交 ed0d6ce34d80dc3f75c9977e081e069342dbcb51「feat(CoA/RealId): Real ID friends by email or account ID (server)」；协议文档 docs/coa/realid-friends.md；64 位客户端仓库 D:\DSH-source\CustomRacesCoa，CoA64 分支）

> 需要为 64 位 CoA64 客户端实现 Real ID 好友功能的客户端支持：按 docs/coa/realid-friends.md 实现新操作码（CMSG_HELLO/INVITE/INVITE_RESPOND/REMOVE/SET_NOTE/WHISPER 0x5EA-0x5EF；SMSG_FEATURE/LIST 0x5F0/0x5F1；SMSG_WHISPER/RESULT 0x5CF/0x5D0；SMSG_FRIEND_UPDATE/REMOVED/INVITE_ADDED/INVITE_REMOVED 0x5D6-0x5D9）及对应 UI/网络处理。用户说明 32 位客户端已支持（可参考 32 位客户端/Extensions.dll 的既有实现或行为），当前 64 位客户端仓库尚未包含这些操作码与处理逻辑（Types.h 的 NUM_MSG_TYPES=0x51F）。服务端开关 Social.RealIdFriends 已开启。

**落实约束**
- 仓库与分支：在 `D:\DSH-source\CustomRacesCoa` 的 `CoA64` 分支直接实现，无需新建或切换分支。当前工作区唯一未提交改动是 `?? docs/teamflow/20261219-r5-realid-friends-client/`（本任务夹）；开发期间保留不动，不得混入代码改动。
- 协议唯一依据：服务端仓库的 `docs/coa/realid-friends.md` 与 `src/server/coa/RealId*`；只读参考，不改服务端、不改 32 位客户端（`D:\Game\ascension-live`）、不改 64 位安装目录下的已编译产物（`D:\Game\CoA-live-64` 仅作验收用）。
- 操作码：只在 CoA 自定义包名册注册本需求的 16 个 opcode；0x51F–0x55E 维持原有"不处理"语义，不通过扩大 `NUM_MSG_TYPES` 把它们塞进 stock handler 表；不得覆盖 CoA 已占用的 opcode（0x5C0–0x600 中已用：0x5C0–0x5C8、0x5CA–0x5CC、0x5D3、0x5D5、0x5DB、0x5DD、0x5DF、0x5E1、0x5E3、0x5E5、0x5E7、0x5E9、0x5F2、0x5F4–0x600）。实施前复核一次名册。
- `.gitignore` 审计与补齐（开发阶段动作）：本仓库是 C++/MSVC（Visual Studio）工程，现有 `.gitignore` 已含 `[Oo]ut/`、`x64/`、`*.obj`、`*.pdb`、`*.log`、`[Ll]ogs/`、`.vs/`、`logs/teamflow/` 等；实施中新增的任何构建目录、测试产物/二进制、生成文件、IDE 文件、本地配置或密钥路径，须同批就地补进 `.gitignore`（不堆重复规则）。收尾提交前 `git status --short` 应只含本需求的源码、测试与任务夹。
- 代码约定（根 `CLAUDE.md`）：内联注释保持 1–2 行、只写"为什么"；长说明与测量记录进 `docs/`；`Tools/comment_budget.mjs`（基线 `Tools/comment_budget.json`）与 `node --test "Tools/__tests__/*.test.mjs"` 须通过。
- 文档边界：本需求全部文档只写 `docs/teamflow/20261219-r5-realid-friends-client/`；不改 `AGENTS.md`，不改历史任务夹。本需求不引入团队新约定，不写 `docs/teamflow/memory.md`。

## 11. 假设与待澄清

- **Q1（taste）Real ID 入口放哪。** 假设：在现有好友/社交窗口里增加 Real ID 分组（32 位客户端也是复用 Battle.net 好友界面），不另开独立窗口。理由：玩家找"好友"的既有落点，可复用现有好友界面控件。若改独立窗口：只改入口与布局，其余 AC 的行为不变，但需要另做入口按钮与窗口层级。
- **Q2（taste）是否保持 32 位 Lua 接口兼容。** 假设：采用 32 位 `Extensions.dll` 暴露的同名接口（`BNGetNumFriends`、`BNGetFriendInfo`、`BNGetFriendInfoByID`、`BNGetFriendInviteInfo`、`BNSendFriendInvite`、`BNAcceptFriendInvite`、`BNDeclineFriendInvite`、`BNRemoveFriend`、`BNSetFriendNote`、`BNSendWhisper`、`BNIsFriend`、`BNIsSelf`、`BNSetSelectedFriend`、`BNGetNumFriendToons`、`BNGetToonInfo`、`GetRealIdAccountID`、事件 `COA_REALID_RESULT`），让 32 位现成的界面脚本不改即可在 64 位运行。理由：32 位客户端正是用这套名字驱动的，迁移风险最低。若改成只做 64 位内部接口：AC-30 取消，64 位 UI 自定接口，但 32 位界面脚本需重写。
- **Q3（fact）32 位界面的视觉/文案与 Lua 返回结构是否必须逐项一致。** 未决：`Extensions.dll` 只能证明函数名与用法字符串（如 `BNSendFriendInvite(text, noteText)`、`BNGetFriendInfoByID(ID)`、`BNGetToonInfo(ID)`），拿不到 32 位界面布局、文案和 Lua 返回表结构，仓库里也没有 FriendsFrame 源码。假设：不要求像素级复刻，视觉沿用 64 位现有界面，行为与文案以本 PRD 为准；Lua 返回结构由技术阶段按 32 位实测或 64 位 UI 需要定义。若要求逐像素/逐字段一致：需先拿到 32 位界面与 Lua 实测证据，AC-30 的断言要随之细化。
- **Q4（taste）Real ID 私聊在哪个聊天框显示。** 假设：进现有聊天框、与普通密语同区但带 Real ID 标识（如 `[Real ID]` 或好友名着色）。理由：玩家不必学第二个聊天窗口。若改独立聊天页签：AC-23 与 AC-27 的呈现位置和标识要改，协议行为不变。
- **Q5（fact）是否提供双账号端到端验证环境。** 未决：仓库看不到可用的测试服与两个开启 Real ID 的测试账号。假设：技术/QA 阶段可用本地服务端（同上提交）+ 两个测试账号实测；若拿不到，则先以协议回放/单机测试交付，并把双账号实测列为待人工复测。若必须本轮真机实测：需提供可登录的测试服与账号，否则该部分验收顺延。

## 附录：32 位 `Extensions.dll` 中可读到的 Real ID Lua 名称（仅供对照）

`BNGetFriendInfo(index)`、`BNGetFriendInfoByID(ID)`、`BNGetNumFriendToons(index)`、`BNGetToonInfo(friendIndex, toonIndex)` / `BNGetToonInfo(ID)`、`BNGetFriendInviteInfo(index)`、`BNSendFriendInvite(text, noteText)`、`BNAcceptFriendInvite(ID)`、`BNDeclineFriendInvite(ID)`、`BNRemoveFriend(ID)`、`BNSetFriendNote(ID, noteText)`、`BNSendWhisper(id, text)`、`BNIsFriend(presenceID)`、`BNIsSelf(presenceID)`、`BNSetSelectedFriend(index)`、`GetRealIdAccountID`、事件 `COA_REALID_RESULT`。参数顺序取自 DLL 内用法字符串；返回表结构未知（见 Q3）。
