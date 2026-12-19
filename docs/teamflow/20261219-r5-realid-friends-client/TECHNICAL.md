# 技术方案 · Real ID 好友（64 位 CoA64 客户端）

> 阶段：tech ｜ 分支：CoA64 ｜ 基线依赖：无 ｜ 输入：PRD.md（AC-1..AC-30）、DESIGN.md（视觉/交互/文案）、服务端只读 `docs/coa/realid-friends.md` 与 `src/server/coa/RealId*.cpp`
> 本文件只写“怎么做”。验证脚本与命令见 §9；任务划分见 §10。

## 0. 一页结论

| 问题 | 结论 |
| --- | --- |
| 形态 | **C++ 协议/状态模块 `CoA::RealId`** + **Lua 插件 `CoARealID`**（仓库 `client/addons/CoARealID/`，部署到 `<游戏>/Interface/AddOns/CoARealID`）。 |
| 为什么两层 | 16 个 opcode 必须且只能在 `CoA::Packets` 自定义名册注册（`NUM_MSG_TYPES` 保持 `0x51F`，stock handler 表不动）；UI 走 WoW 标准插件（仓库无 FrameXML 源码、不改 MPQ、不注入字符串）。 |
| 为什么状态在 C++ | `SMSG_RESULT` 只有 u8 结果码、无请求 id，归属只能由“按发送顺序记录的等待票据”决定；这份表是唯一权威，Lua 只渲染，不另建一套状态。 |
| 为什么兼容层在 Lua | `BNGetNumFriends` 等 stock 全局在进入世界时由 `GameUI_Scripts.cpp` → `BattlenetUI_RegisterScriptFunctions()` 写进 Lua 全局，晚于 `COA_NATIVE` 注册；不能靠 C++ 注册同名函数。改由插件在启用时保存原函数并替换、禁用时还原（**不碰 `BattlenetUI_Scripts.cpp`**）。 |
| 持久化 | 无。全部状态仅内存、随会话/角色清空；服务器是唯一真源（LIST/UPDATE 覆盖）。不写 SavedVariables。 |
| 计时 | 统一由 C++ `Store::Tick(nowMs)` 驱动（`OnAfterIdle`）：5000 ms 可见等待、30000 ms 票据保留、6000 ms HELLO 重发。Lua 不设自己的计时器。 |
| 新文件进入构建 | `CoA/Source/CMakeLists.txt` 与 `CoA/Tests/CMakeLists.txt` 都是 `file(GLOB_RECURSE ... CONFIGURE_DEPENDS "*.cpp")`，新 .cpp 自动入目录；首次构建触发一次 reconfigure 即可。 |

数据流：

```
SMSG(0x5CF..0x5F1) ─► NetClient.cpp:317 CoA::Packets::Dispatch ─► RealIdClient handlers ─► protocol 解码(严格、原子) ─► Store
Store 变更 ─► CoA::Events::Signal ─► Lua 事件（STATE / RESULT / WHISPER）──► GetState() 快照 ─► 插件渲染
插件动作 ─► CoARealID.* natives ─► Client 动作（校验/截断/CanSend）─► Store.AddWait ─► CoA::Packet(op)…Send()
```

## 1. 现状与硬约束（实施前复核）

- `WoW/Source/Net/Types.h`：`NUM_MSG_TYPES = 0x51F`，**不改**；`0x51F–0x55E` 维持“不处理”；本需求 16 个 opcode 均 ≥ 0x51F 且不在已用号段（0x5C0–0x5C8、0x5CA–0x5CC、0x5D3、0x5D5、0x5DB、0x5DD、0x5DF、0x5E1、0x5E3、0x5E5、0x5E7、0x5E9、0x5F2、0x5F4–0x600），占用 0x5CF、0x5D0、0x5D6–0x5D9、0x5EA–0x5F1。T1 开工前先复核 `CoA::Packets::Set` 现有注册（若有新冲突即停下报告，不改号）。
- 注册路径：`CoA/Source/CoA.cpp` 的 Init 数组加 `{ "RealId", CoA::RealId::Init }`；`CoA/Source/Modules/Modules.h` 声明 `namespace RealId { void Init(); }`；包处理用 `COA_PACKET(op, fn)`（= `CoA::Packets::Set`）；handler 签名 `int32_t fn(void* param, uint32_t opcode, uint32_t time, CDataStore* msg)`，返回 0。
- 发送：`CoA::Packet(op).U32(n).Data(ptr, n).Send()`。**协议 str 不能用 `Packet::Str`（那是 NUL 结尾字符串）**；统一走 `WriteStr(packet, s)` = `U32(len)+Data`；读取用 `CoA::Read::U32/U64/U8/Name/Failed`（`Name` 正是 u32 长度前缀）。所有多字节小端。
- 事件：`CoA::Events::Queue(name)` 注册、`COA_EVENT(name)` 声明、`Events::Signal(name, format, ...)` 发送；格式符只支持 `%u`（uint32→number）、`%b`、`%s`、`%d`、`%f`（FrameScript.cpp:1565 的 switch）——**没有 64 位整数格式**：u64 guid 只经 GetState() 表给 Lua。
- 生命周期钩子：`CoA::ClientHooks::afterEnterWorld.Add(fn)`（GameUI.cpp:3730，每次进入世界）、`leaveWorld.Add(fn)`、`afterUiReload.Add(fn)`；tick 用 `CoA::Lifecycle::OnAfterIdle(fn)`。时钟 `GetTickCount()`（DWORD ms；差值按 uint32 比较，抗 49 天回绕）。
- 日志：`CoA::Logger::Write(CoA::Logger::Warning, line)`（始终开启）→ 用于 AC-29 畸形包与无法归属的 RESULT。
- 不能碰：`WoW/Source/Ui/BattlenetUI_Scripts.cpp`（stock 56 个 BN* 函数）、`CoA/Source/Runtime/Packets.h` 的 `FIRST_CUSTOM/STOCK_TABLE_SIZE`、服务端仓库、`D:/Game/CoA-live-64` 原始产物、任何历史任务夹、AGENTS.md、docs/teamflow/memory.md。

## 2. 协议层 · `RealIdProtocol.h/.cpp`（namespace `CoA::RealId`）

### 2.1 Opcode 常量与负载

| 常量 | 值 | 方向 | 负载（小端） | 编/解码 |
| --- | --- | --- | --- | --- |
| `CMSG_REALID_HELLO` | 0x5EA | C→S | 空 | `SendHello()` |
| `CMSG_REALID_INVITE` | 0x5EB | C→S | str target, str note | `SendInvite(target, note)` |
| `CMSG_REALID_INVITE_RESPOND` | 0x5EC | C→S | u32 inviteId, u8 accept | `SendInviteRespond(inviteId, accept)` |
| `CMSG_REALID_REMOVE` | 0x5ED | C→S | u32 presenceId | `SendRemove(presenceId)` |
| `CMSG_REALID_SET_NOTE` | 0x5EE | C→S | u32 presenceId, str note | `SendSetNote(presenceId, note)` |
| `CMSG_REALID_WHISPER` | 0x5EF | C→S | u32 presenceId, str text | `SendWhisper(presenceId, text)` |
| `SMSG_REALID_WHISPER` | 0x5CF | S→C | u32 presenceId, u8 direction, str text | `DecodeWhisper` |
| `SMSG_REALID_RESULT` | 0x5D0 | S→C | u8 result | `DecodeResult` |
| `SMSG_REALID_FRIEND_UPDATE` | 0x5D6 | S→C | Record | `DecodeFriendUpdate` |
| `SMSG_REALID_FRIEND_REMOVED` | 0x5D7 | S→C | u32 presenceId | `DecodeFriendRemoved` |
| `SMSG_REALID_INVITE_ADDED` | 0x5D8 | S→C | Invite | `DecodeInviteAdded` |
| `SMSG_REALID_INVITE_REMOVED` | 0x5D9 | S→C | u32 inviteId | `DecodeInviteRemoved` |
| `SMSG_REALID_FEATURE` | 0x5F0 | S→C | u8 enabled, u32 ownAccountId | `DecodeFeature` |
| `SMSG_REALID_LIST` | 0x5F1 | S→C | u32 n, Record×n, u32 m, Invite×m | `DecodeList` |

- `Record` = u32 presenceId, str displayName, str note, u8 online；**仅当 online==1** 再读 u64 guid, str charName, u8 classId, u8 raceId, u8 level, u32 zoneId, u8 flags(bit0 AFK, bit1 DND), u8 team(0/1/2)。online==0 时这些字段**不存在于字节流**，结构体里是默认值（隐藏与离线字节完全相同，AC-7）。
- `Invite` = u32 inviteId, str displayName, str note, u32 sentTime。
- `str` = u32 len + 原始 UTF-8 字节（无终止符）。

```cpp
struct FriendRecord { uint32_t presenceId=0; std::string displayName, note; bool online=false;
  uint64_t guid=0; std::string charName; uint8_t classId=0, raceId=0, level=0; uint32_t zoneId=0;
  uint8_t flags=0, team=0; bool Afk() const { return (flags & 1) != 0; } bool Dnd() const { return (flags & 2) != 0; } };
struct Invite { uint32_t inviteId=0; std::string displayName, note; uint32_t sentTime=0; };
struct FeaturePacket { uint8_t enabled=0; uint32_t ownAccountId=0; };
struct ListPacket { std::vector<FriendRecord> friends; std::vector<Invite> invites; };
struct WhisperPacket { uint32_t presenceId=0; uint8_t direction=0; std::string text; };

bool DecodeFeature(const CDataStore&, FeaturePacket&);
bool DecodeList(const CDataStore&, ListPacket&);
bool DecodeFriendUpdate(const CDataStore&, FriendRecord&);
bool DecodeFriendRemoved(const CDataStore&, uint32_t& presenceId);
bool DecodeInviteAdded(const CDataStore&, Invite&);
bool DecodeInviteRemoved(const CDataStore&, uint32_t& inviteId);
bool DecodeWhisper(const CDataStore&, WhisperPacket&);
bool DecodeResult(const CDataStore&, uint8_t& code);
void SendHello(); void SendInvite(const std::string& target, const std::string& note);
void SendInviteRespond(uint32_t inviteId, bool accept); void SendRemove(uint32_t presenceId);
void SendSetNote(uint32_t presenceId, const std::string& note); void SendWhisper(uint32_t presenceId, const std::string& text);
size_t CountCodePoints(const std::string& utf8);
std::string TruncateCodePoints(const std::string& utf8, size_t maxCodePoints);
bool IsValidTarget(const std::string& target);
```

### 2.2 解码规则（AC-29 的地基）

1. **原子性**：每个 `Decode*` 先把全部字段读进本地临时对象，返回 true 才提交；中途任何校验失败 → 返回 false、临时对象丢弃 → 上层只写一行日志、**不动 Store**、不发事件。LIST 的两段都解析成功后才算成功（不允许半张列表）。
2. **str**：先读 u32 len；`len > 剩余字节` → false（绝不先分配）；字段上限 `kMaxStringBytes = 4096`，超过 → false。读完用 string(ptr, len)。
3. **计数**：LIST 先读 n；`n > kMaxFriends(128)` 或 `n * 9 > 剩余字节`（Record 最小 9 字节）→ false。Invite 同理 `m > kMaxInvites(64)` 或 `m * 12 > 剩余`。循环中任何一条失败整包失败。重复 id：LIST 内重复 presenceId/inviteId 保留首次出现、丢弃后来的（不失败）。
4. **枚举校验**：Record.online ∉ {0,1}、Whisper.direction ∉ {0,1}、team > 2 → false。flags 允许任意位（只解释 bit0/1）。RESULT code > 7 → false（日志、忽略）。
5. **尾随字节忽略**：解码器只读自己需要的字节，不检查 m_read == m_size（PRD 明示合法尾随字节忽略）。
6. **必填截断**：任何长度不足 → `CoA::Read::Failed` → false。
7. 失败日志统一：`Logger::Write(Logger::Warning, "RealId: drop malformed <PacketName>")`（带 opcode/长度，便于 AC-29 查日志）；不打 payload 原文（避免刷屏）。
8. 解码从 `msg->GetData()` 读取时复制一份边界安全的视图（或直接用 CoA::Read 系列，其内部有 m_read/m_size 边界）。**禁止**裸 memcpy 超过 m_size。

### 2.3 文本工具（码点语义，两端一致）

- `CountCodePoints`：合法 UTF-8 首字节定长（0xxxxxxx=1, 110xxxxx=2, 1110xxxx=3, 11110xxx=4）；非法/截断字节按 **1 个码点** 计入（与 Lua 端逐字节计数一致，不崩）。
- `TruncateCodePoints(s, N)`：只按码点边界截，绝不切在 UTF-8 续字节中间；等价服务端 TruncateUtf8 的“不拆字符”。N=127 备注、N=255 私聊。
- `IsValidTarget(s)`：empty → false；含 '@' → true；否则必须是 1–10 位纯 ASCII 数字且值在 1..4294967295（防溢出逐位累积，用 uint64 比较）。**不 trim、不改写、不截断 target**（AC-11）。
- Lua 侧同算法由 `CoARealID.LimitText(text, max)` 提供（见 §5），不在 Lua 重写第二套规则。

## 3. 状态与归属 · `RealIdState.h/.cpp`（namespace `CoA::RealId`，类 `Store`）

### 3.1 数据模型（仅内存，无持久化）

```
Store {
  Session: sessionActive, featureKnown, enabled, listLoaded, ownAccountId
  Hello:   helloRetrySent
  friends: std::vector<FriendRecord>      // LIST 顺序；UPDATE 原位替换，不重排
  invites: std::vector<Invite>            // LIST / INVITE_ADDED 顺序，按 inviteId 唯一
  waits:   std::vector<Wait>              // 按 seq 升序，seq 会话内严格递增
  lastResult: ResultNotice
}
Wait { uint32_t seq; uint8_t kind; uint32_t targetId; std::string text; uint64_t sentAt; bool expired; }
ResultNotice { uint64_t seq=0; uint8_t kind=0; uint8_t code=0; uint32_t targetId=0; std::string text; }
```

- `kind` 常量：`kWaitInvite=1`（添加邀请）、`kWaitRespond=2`（接受/拒绝）、`kWaitWhisper=3`、`kWaitRemove=4`。前三种参与结果归属；`kWaitRemove` 只为 UI 等待态存在（删除无回执）。
- 不变量：friends 按 presenceId 唯一；invites 按 inviteId 唯一；online==false 的 FriendRecord 只有 presenceId/displayName/note；`waits` 严格 seq 有序；`lastResult.seq` 每产生一条结果 +1（本地无效 target 的 code 1 也算一条）。
- **同一 presenceId 的 UPDATE 必须替换整条记录**（包括把 online=1 变 online=0 → online 字段清零），不得保留旧 charName/zone。
- 新 presenceId 的 UPDATE（接受邀请后的好友）**追加到 friends 末尾**；已有 → 原位（AC-6/AC-16）。LIST 整体替换（列表、邀请都换）。

### 3.2 Store 公共接口（Client 与 CoaTests 都只用这些）

```cpp
class Store {
public:
  void Reset();                                        // 全清，sessionActive=false
  void StartSession(uint64_t nowMs);                   // Reset 后 sessionActive=true
  void SetFeature(bool enabled, uint32_t ownAccountId); // featureKnown=true；enabled==0 → 清缓存(见 3.4)
  void SetList(std::vector<FriendRecord> friends, std::vector<Invite> invites); // listLoaded=true
  void UpsertFriend(FriendRecord rec);                 // 按 presenceId：原位替换或末尾追加
  void EraseFriend(uint32_t presenceId);               // 同时删该 presenceId 的 kWaitRemove
  void UpsertInvite(const Invite& inv);                // 按 inviteId：已存在则原位替换，否则追加
  void EraseInvite(uint32_t inviteId);                 // 同时移除该 inviteId 的 kWaitRespond（视为已处理完）
  void OnWhisper(uint32_t presenceId, uint8_t direction, const std::string& text); // dir=1 移除最早匹配的 kWaitWhisper
  bool AttributeResult(uint8_t code);                  // SMSG_RESULT：挑 wait→移除→填 lastResult→true；无候选→false
  void AddWait(uint8_t kind, uint32_t targetId, const std::string& text, uint64_t nowMs);
  bool Tick(uint64_t nowMs);                           // 到期/清理 waits；有变化返回 true（触发 STATE）
  bool CanSend() const;                                // sessionActive && featureKnown && enabled
  bool HelloRetryDue(uint64_t nowMs) const;            // !featureKnown && !helloRetrySent && 距 StartSession ≥ 6000
  void MarkHelloRetry();                               // helloRetrySent = true
  // 只读访问供 GetState 快照/测试：
  bool Enabled() const; bool SessionActive() const; bool FeatureKnown() const; bool ListLoaded() const;
  uint32_t OwnAccountId() const; const std::vector<FriendRecord>& Friends() const;
  const std::vector<Invite>& Invites() const; const std::vector<Wait>& Waits() const;
  const ResultNotice& LastResult() const;
  FriendRecord* FindFriend(uint32_t presenceId);       // 不存在→nullptr
};
Store& GetStore();                                     // 进程单例（Client 用；测试可直接 new Store 局部实例）
```

> 上面 `Store` 的方法都可用局部实例在 CoaTests 里直接测（不依赖 Lua/网络）；`GetStore()` 是唯一全局入口。`FriendRecord* FindFriend` 非 const 版用于 SetNote 乐观改 note。

### 3.3 入站处理表（Client handlers 调 Store）

| 入站 | Store 行为 | 之后 |
| --- | --- | --- |
| FEATURE(1,ownId) | enabled=true, featureKnown=true, ownAccountId=ownId | STATE |
| FEATURE(0) | featureKnown=true, enabled=false → 清 friends/invites/waits/lastResult/listLoaded=false；ownAccountId 保留 0 | STATE（UI 隐藏并清 UI 缓存） |
| LIST | SetList（整体替换；listLoaded=true） | STATE |
| FRIEND_UPDATE | UpsertFriend | STATE |
| FRIEND_REMOVED | EraseFriend(presenceId) | STATE |
| INVITE_ADDED | UpsertInvite（按 inviteId 去重，AC-15） | STATE |
| INVITE_REMOVED | EraseInvite(inviteId)（只影响该条） | STATE |
| WHISPER dir=1 | 尝试移除最早一个 `kind==kWaitWhisper && presenceId && text 相同` 的 wait（即该条成功回显） | WHISPER 事件 + STATE（有变化时） |
| WHISPER dir=0 | 不改 Store | WHISPER 事件 |
| RESULT | AttributeResult(code) → 成功填 lastResult；无候选只写 Warning 日志 | RESULT 事件 + STATE（成功时） |

- 顺序保证：同一 TCP 流内 server 的发送顺序 = 客户端收到顺序。成功私聊的 `dir=1` 回显先于下一条请求的结果到达，故 echo 会先“结算”它自己的 wait（AC-24①②）。
- 未知 presenceId 的 `dir=0` 必须照常发 WHISPER 事件（UI 显示“未知联系人”，AC-23）。
- 未收到 FEATURE（或任意时刻 `enabled==false`）：除 HELLO 外 **一切 CMSG 都不发**（Client 动作先查 `CanSend()`）——AC-1/AC-28。

### 3.4 超时与等待

| 量 | 值 | 语义 |
| --- | --- | --- |
| `kWaitTimeoutMs` | 5000 | `Tick` 里 `now - sentAt >= 5000` 且 `!expired` → expired=true（UI 的等待态消失：按钮恢复、结果行清空等；**不重发**）。 |
| `kWaitRetainMs` | 30000 | `now - sentAt >= 30000` → 从 waits 删除（防无限增长）。 |
| `kHelloRetryMs` | 6000 | StartSession 后无 FEATURE → 恰好重发 HELLO 一次（`MarkHelloRetry`）；再 6000 不再发。 |
| 文案 | — | 全部在 Lua（DESIGN 表），C++ 不存文案。 |

- 过期票据**仍参与归属**（30000 ms 内）：迟到的 RESULT 仍能归到原 wait（`expired` 只影响 UI 等待态，不影响 AttributeResult 候选）。这避免“5s 后 UI 恢复 → 用户再发一次 → 迟到结果错配到新请求”。
- `Tick` 只改 waits 的 expired 标记 + 删除超龄项；由 Client 在 `OnAfterIdle` 调，返回 true 时发 `COA_REALID_STATE`。
- 过期后到达的结果：仍发 `COA_REALID_RESULT` 与 lastResult；UI 仅在对应落点仍打开时展示，否则丢弃（不弹错）。

### 3.5 RESULT 归属算法（AC-24，代码里的唯一实现）

候选表（来自服务端实际行为，`RealIdFriends.cpp` / `RealIdFriendsScripts.cpp`）：

| code | 名称 | 可能来源 kind |
| --- | --- | --- |
| 0 | INVITE_SENT | 仅 Invite |
| 1 | INVALID_TARGET | 仅 Invite |
| 2 | THROTTLED | Invite 或 Whisper |
| 3 | FRIEND_LIMIT | Invite 或 Respond(accept) |
| 4,5,6,7 | WHISPER_OFFLINE / SENDER_HIDDEN / MUTED / FILTERED | 仅 Whisper |

```
AttributeResult(code):
  allowed = 上表[code]（code>7 直接 false）
  if code == 3 and Friends().size() < 100: allowed = {}   // 服务端 invite/respond 都只在 friends>=100 时给 3
  cand = waits 中 kind ∈ allowed 且未结算的最早一个（seq 最小）
  if !cand: return false                                  // 调用方写 Warning 日志，不发事件、不错写别处
  lastResult = { seq: ++resultSeq, kind: cand.kind, code, targetId: cand.targetId, text: cand.text }
  waits.erase(cand); return true
```

- **不做**：按时间窗口猜、重发、探测、把“无主”结果塞给最近一次操作。无主 = 日志 + 丢（AC-24④）。
- **不出 RESULT 的成功路径**：成功私聊只有 `dir=1` 回显（靠 echo 结算 wait）；成功接受/拒绝邀请只有 `INVITE_REMOVED`（EraseInvite 同时结算 kWaitRespond）；REMOVE/SET_NOTE 永无结果。
- **code 2 只显示文案**：不得因 THROTTLED 自动重试或探测目标（AC-13/AC-24⑤/AC-26）。
- 已知上限：协议无请求 id，**并发**的“被静默丢弃的 whisper（例如内容含 |0）”+ 后一条 THROTTLED 无法区分——这种情况结果归最早的 whisper wait。缓解：UI 在添加框/邀请卡上单飞（同一时刻一条 invite、同一 invite 一张卡一次 respond），并在 §3.3 的 echo 结算之后剩余 wait 已最少。

## 4. 接入层 · `RealIdClient.h/.cpp`

### 4.1 Init 与生命周期

```cpp
namespace CoA::RealId { void Init(); }
```

- `Init()`（由 `CoA.cpp` 数组调用一次）：
  1. `COA_PACKET` 注册 8 个入站 handler：`SMSG_REALID_FEATURE/LIST/WHISPER/RESULT/FRIEND_UPDATE/FRIEND_REMOVED/INVITE_ADDED/INVITE_REMOVED`；用 `Packets::Has` 断言 16 个 opcode 全部就位（6 个 CMSG 为发送常量，也要复核没被占用）。
  2. `Events::Queue` + `COA_EVENT`：`COA_REALID_STATE`、`COA_REALID_RESULT`、`COA_REALID_WHISPER`。
  3. `COA_NATIVE("CoARealID", ...)` 绑定 §5 的全部 native。
  4. `afterEnterWorld.Add(RealId::OnEnterWorld)`、`leaveWorld.Add(RealId::OnLeaveWorld)`、`Lifecycle::OnAfterIdle(RealId::Tick)`。**`afterUiReload` 不重置**：/reload 后 Lua 重新 `GetState()` 即可（C++ 状态不丢，AC-3 的“重连”由 leaveWorld/enterWorld 边沿覆盖）。
- `OnEnterWorld()`：`GetStore().StartSession(NowMs())`；`SendHello()`（这是本会话唯一无条件发送的包）；`Signal STATE`。
- `OnLeaveWorld()`：`GetStore().Reset()`；`Signal STATE`（缓存清空，AC-3）。
- `Tick()`（OnAfterIdle）：`now=NowMs()`；若 `HelloRetryDue(now)` → `SendHello()`、`MarkHelloRetry()`；若 `Store.Tick(now)` 为真 → `Signal STATE`。
- `SendHello` 的 6s 重发只用 StartSession 的时钟（`helloStartedAt` 由 Store 记录；`Tick` 里比较）。

### 4.2 包处理器（返回 int32_t 0）

每个 handler：`Decode*(*msg)` 失败 → 一行 Warning 日志 + return 0（**不**改 store）；成功 → 按 §3.3 调 Store → `Signal`（STATE / WHISPER / RESULT）。WHISPER 事件发 `%u%u%s`（presenceId, direction, text.c_str()）。RESULT 事件发 `%u%u%u`（kind, code, targetId）。STATE 无参数。

### 4.3 动作函数（Client 层；native 只做薄转发）

| 动作 | 前置 | 发送 | Store | 返回 |
| --- | --- | --- | --- | --- |
| `Invite(target, note)` | `CanSend()` 否则 2；`IsValidTarget(target)` 否则 **不发送**，记本地结果 `lastResult{kind=1,code=1,targetId=0}` 并发 RESULT+STATE，返回 1 | `SendInvite(target, TruncateCodePoints(note,127))` | `AddWait(kWaitInvite,0,"",now)` | 0 已发 / 1 无效 / 2 不可用 |
| `AcceptInvite(inviteId)` | `CanSend()` 且该 invite 存在，否则 false | `SendInviteRespond(inviteId,true)` | `AddWait(kWaitRespond,inviteId,"",now)` | true |
| `DeclineInvite(inviteId)` | 同上 | `SendInviteRespond(inviteId,false)` | `AddWait(kWaitRespond,inviteId,"",now)` | true |
| `RemoveFriend(presenceId)` | `CanSend()` 且好友存在，否则 false（AC-21：未知 id 立即 false，无等待） | `SendRemove(presenceId)` | `AddWait(kWaitRemove,presenceId,"",now)` | true |
| `SetNote(presenceId, note)` | `CanSend()` 且好友存在，否则 false | 仅当 `TruncateCodePoints(note,127) != friend.note` 才 `SendSetNote` | 不同：好友 note 立即改为截断值（乐观）；相同：不改不发 | true（不同）/ false（同值或不可用；同值视为“已一致，关闭对话框”） |
| `Whisper(presenceId, text)` | `CanSend()` 且好友存在且 `TruncateCodePoints(text,255)` 非空，否则 false | `SendWhisper(presenceId, t)` | `AddWait(kWaitWhisper,presenceId,t,now)` | true |

- 本地校验失败记的 `lastResult` 使 UI 走同一条 RESULT 路径（邀请落添加框，码 1 文案）。
- 每个成功发送的动作后都 `Signal STATE`（pending 变了）。
- **不变量**：`SetNote` 乐观值可能被随后 `FRIEND_UPDATE.note` 覆盖（最终值）；UPDATE 未到时乐观值保留；相同备注不产生等待（AC-19）。

## 5. C++ → Lua 契约（`COA_NATIVE("CoARealID", …)`）

所有函数第一参数是 `lua_State*`，返回值个数见下；字符串按字节传入（不假设合法 UTF-8 也不崩）。`CoA::Script::ReadString` 读参；缺参/错类型 → 返回 nil/false，不抛 Lua 错。

| native | 参数 | 返回 | 说明 |
| --- | --- | --- | --- |
| `CoARealID.GetState` | — | table | §5.1 快照。**唯一数据源**；只在 STATE/RESULT/WHISPER 事件或初始化时取。 |
| `CoARealID.Invite` | target:string, note:string | number | 0=已发；1=本地无效（已记 code1 结果）；2=不可用（未启用/未协商/不在世界） |
| `CoARealID.AcceptInvite` | inviteId:number | boolean | 见 §4.3 |
| `CoARealID.DeclineInvite` | inviteId:number | boolean | 见 §4.3 |
| `CoARealID.RemoveFriend` | presenceId:number | boolean | 未知 id → false（立即，不等待） |
| `CoARealID.SetNote` | presenceId:number, note:string | boolean | 同值 false 且不发包（调用方直接关窗）；不同 true 且乐观更新 |
| `CoARealID.Whisper` | presenceId:number, text:string | boolean | 空串/未知好友/不可用 → false 不发包 |
| `CoARealID.CountCodePoints` | text:string | number | 码点计数（与 C++ 截断同一算法） |
| `CoARealID.LimitText` | text:string, max:number | string, number | 返回 `截断后的串, 截断后码点数`（用于 0/127、N/255 计数与硬截） |
| `CoARealID.ValidateTarget` | target:string | boolean | 与 `IsValidTarget` 相同（UI 即时反馈） |

### 5.1 `GetState()` 快照结构（字段名逐字为准）

```lua
state = {
  sessionActive=false, featureKnown=false, enabled=false, listLoaded=false,
  ownAccountId=0,
  friends = { friend, ... },      -- LIST/UPDATE 顺序；presenceId 唯一
  invites = { invite, ... },      -- inviteId 唯一
  pending = {                      -- 未到 5s、仍在等待的 UI 等待态
    invite = false,                -- 是否有未决的“发送邀请”
    respond = { [inviteId]=true, ... },
    remove  = { [presenceId]=true, ... },
  },
  result = { seq=0, kind=0, code=0, targetId=0, text="" },  -- 最近一条结果；seq 单调增
}
friend = { presenceId, displayName, note, online,           -- 总是有
           guid, charName, classId, raceId, level, zoneId,   -- 仅 online==true
           afk, dnd, team }                                   -- 仅 online==true；online==false 时这些键为 nil
invite = { inviteId, displayName, note, sentTime }
-- result.kind: 1=invite(添加), 2=respond(邀请卡), 3=whisper(聊天失败行), 0=无
-- result.targetId: kind2→inviteId；kind3→presenceId；kind1→0
-- result.text: 仅 kind3 有（失败私聊的原文，用于 20 码点 snippet）
```

- 实现：用 `lua_newtable/lua_setfield` 逐字段建表；online==false 时 **不要** set 任何 online 专属键（避免 Lua 读到旧值）；`pending.respond/remove` 只对未过期 wait 置 true。数值用 `lua_pushnumber`（presenceId/inviteId/guid 都是 u32/u64；u64 在本协议取值范围 < 2^53）。
- 事件表（`Events::Signal` 之后 Lua 侧 `OnEvent` 收到）：
  - `COA_REALID_STATE`（无参）：任何快照变化（feature/list/friend/invite/wait 到期/reset/乐观 note）。
  - `COA_REALID_RESULT`（kind, code, targetId 三个 number）：每产生一条归属成功的 RESULT 或本地 code1。
  - `COA_REALID_WHISPER`（presenceId:number, direction:number, text:string）：所有 SMSG_WHISPER。
- UI 取结果：收到 RESULT 后读 `GetState().result`，若 `seq > 自己已处理的 lastSeq` 才落位（事件与快照双保险；落位规则：kind 决定唯一去处，见 DESIGN §3.1）。

## 6. Lua 插件 `client/addons/CoARealID/`（纯 Lua，无 XML 文件）

| 文件 | 职责 |
| --- | --- |
| `CoARealID.toc` | `## Interface: 30300`、Title、Notes、Files 顺序：Core.lua → UI.lua → Dialogs.lua → Chat.lua → Compat.lua。无 SavedVariables。 |
| `Core.lua` | 命名空间 `CoARealIDUI`；全量文案常量表（PRD/DESIGN 码表；**唯一一份**）；`COA_REALID_STATE/RESULT/WHISPER` 事件帧；`Refresh()` 读 `CoARealID.GetState()` 缓存进 `S`；`ApplyResult(result)`；`InstallCompat()/RestoreCompat()` 的触发；颜色表。 |
| `UI.lua` | Real ID 子页签（`FriendsFrame` 内，`enabled` 才显示）、面板（头部/计数/添加、邀请卡区、好友滚动行池、底部动作）+ 私聊输入条；选中态（Lua 侧）；行 44px、原位更新、不重排。 |
| `Dialogs.lua` | `RealIDAddFrame`（ownAccountId、target、note+127 计数、结果行、发送邀请/取消）、`RealIDNoteFrame`（预填、硬截 127、保存乐观关窗）、`RealIDRemovePopup`（二次确认，默认焦点“取消”）。 |
| `Chat.lua` | `COA_REALID_WHISPER` → `DEFAULT_CHAT_FRAME:AddMessage` 的 `[Real ID]` 行（`dir=0` 对方、`dir=1` 自己）；失败行；`|`→`||` 转义、换行折空格；未知 presenceId → “未知联系人”；`dir=1` 未到时绝不本地插入。 |
| `Compat.lua` | AC-30：启用时保存并替换 16 个 BN*/GetRealIdAccountID 全局，禁用时还原（见 §7）。 |
| `README.md` | 安装：复制目录到 `<游戏>/Interface/AddOns/CoARealID`；卸载即删除；不写 SavedVariables。 |

- 入口：不新开窗口。在 `FriendsFrame` 已有页签头之后追加 `RealIDTab`（复用 `TabButtonTemplate`），点击时显示 `RealIDPanel` 并隐藏 stock 好友页内容；离开子页签清选中与私聊输入。**FrameXML 实例的页签名按运行期真实结构取**（DESIGN 的 `FriendsTabHeader` 是设计名，实现时以游戏内 `FriendsFrame` 子框为准确认，必要时用 `GetChildren` 找页签头；找不到就自建页签按钮挂在 `FriendsFrame` 上，不改任何 FrameXML/MPQ）。
- 事件帧：`ADDON_LOADED`（name == "CoARealID" → 初始化，`Refresh()`）、`PLAYER_LOGIN`（`Refresh()`；此时 enabled 未知就隐藏）。无需注册 PLAYER_ENTERING_WORLD（C++ 负责会话）。
- **Refresh 是纯渲染**：`local st = CoARealID.GetState()` → 隐藏/显示入口（`st.enabled`）；维护好友行（按 presenceId 复用行对象、数量变则显示/隐藏）、邀请卡（inviteId）、计数 `#friends / 100`；pending 来自 st.pending（按钮禁用/“发送中…”、“处理中…”、行 alpha 0.5 + “正在删除…”）；空态/加载行按 DESIGN。
- 等待态：按钮禁用只依据 `pending`；`pending.invite` 时发送按钮/输入/取消/关闭全禁（5s 后 C++ 自动清 → STATE → Refresh 恢复）；`respond` 的某 inviteId 在 `pending.respond` 中 → 该卡两按钮禁；`remove` 的 presenceId 在 `pending.remove` → 该行灰显。UI 不自己算时间。
- 结果落位（收到 `COA_REALID_RESULT` 后读 `st.result`，seq 去重）：
  - `kind==1` → 添加对话框结果行；`code==0` 绿字“邀请已发送”并清空 target/note 输入（并解除等待）；`code 1/2/3` 红字 RESULTS[code]。对话框没开则忽略。
  - `kind==2` → 该 `targetId`（inviteId）的邀请卡回执行，红字 RESULTS[code]（只有 3 会到此处；其余码不会来自 respond）。
  - `kind==3` → 聊天框失败行：`[Real ID] 给 {displayName} 的消息未发送：“{snippet}” — RESULTS[code]`；`snippet` = `result.text` 前 20 码点 + “…”。
- 文案常量（RESULTS 0..7、CHAT_TAG/CHAT_OUT/CHAT_IN/CHAT_FAIL、面板/对话框/空态等全部）逐字抄 DESIGN §5 的表，放 `Core.lua` 一张表；Lua 里拼字符串前先对 **服务器来源字符串**（displayName/note/charName/zone 名/whisper text）做 `Escape`（`|`→`||`、换行→空格），玩家输入同理。
- 数据获取：只在事件回调/初始化/Refresh 时调 `GetState()`，不挂 OnUpdate 轮询；不缓存跨会话状态（enabled=false 时清掉 Lua 的 `S`、选中、输入框、弹窗、滚动位置回顶，AC-28）。
- 行池：好友行 `CreateFrame("Button", nil, RealIDScroll)` 复用（hide/unused）；100 行时只建一次、不每刷新重建；`RealIDScroll` 的 ScrollChild 高度 = 行数×44。

## 7. AC-30 兼容层（`Compat.lua`）

- 时机：插件加载后，首次 `st.enabled==true` 时 `Install`：把当前全局的 16 个名字（若存在）存进 `saved[name]`，再赋值为我们的函数；`st.enabled==false`（FEATURE 0 或会话重置）时 `Restore`：有原函数则还原，否则置 nil。**不使用 COA_NATIVE 注册这些全局名**（会被 stock 注册覆盖），也不修改 `BattlenetUI_Scripts.cpp`。
- 覆盖函数全部是对 §5 native 的薄转发（状态一律 `CoARealID.GetState()`，不复制任何逻辑）：

| 全局名 | 返回（Q-3 决定；Lua 表字段与 §5.1 一致） |
| --- | --- |
| `GetRealIdAccountID()` | `ownAccountId`（未启用 → 0） |
| `BNGetNumFriends()` | count, onlineCount |
| `BNGetFriendInfo(index)` | friend 表或 nil（1 = 第一行，越界 nil） |
| `BNGetFriendInfoByID(presenceId)` | friend 表或 nil |
| `BNGetFriendInviteInfo(index)` | invite 表或 nil |
| `BNSendFriendInvite(text, noteText)` | `CoARealID.Invite(text, noteText or "") == 0` |
| `BNAcceptFriendInvite(inviteId)` | boolean |
| `BNDeclineFriendInvite(inviteId)` | boolean |
| `BNRemoveFriend(presenceId)` | boolean |
| `BNSetFriendNote(presenceId, noteText)` | boolean（同值 → true 视为已达成，不要求发包） |
| `BNSendWhisper(presenceId, text)` | boolean |
| `BNIsFriend(presenceId)` | boolean（friends 中存在） |
| `BNIsSelf(presenceId)` | false（服务端从不发自己的 presenceId；不猜） |
| `BNSetSelectedFriend(index)` | 选中第 index 行，返回 presenceId 或 nil（同时设 UI 的选中态） |
| `BNGetNumFriendToons(friendIndex)` | 在线 1，离线 0（线协议只带一个角色 charName/level/class/race/zone） |
| `BNGetToonInfo(friendIndex, toonIndex)` | 支持 `(index,1)` 与 `(presenceId)` 两种调用：在线返回 `{guid, name=charName, level, classId, raceId, zoneId, team}`，离线/不存在 nil |

- 事件 `COA_REALID_RESULT` 已由 C++ 以 `(kind, code, targetId)` 发出（kind: 1 invite / 2 respond / 3 whisper），无需 Compat 再发。
- 禁用语义（AC-28）：`enabled==false` 的前提下所有覆盖函数退回原函数；原生好友、公会、聊天不读不写；插件只新增自己的全局（`CoARealID` 表、`CoARealIDUI`、`RealID*` 帧名）不与 stock 冲突。

## 8. 关键边界（逐条与 AC 对齐）

| 情况 | 处理 | AC |
| --- | --- | --- |
| HELLO 6s 无 FEATURE | Tick 恰发一次重发；再等到 12s 不再发 | 2 |
| HELLO 期间 FEATURE 到 | MarkHelloRetry 不再触发重发 | 2 |
| 重登 / 重连 / 换角色 | leaveWorld → Reset + STATE；afterEnterWorld → StartSession + HELLO | 3 |
| /reload（afterUiReload） | 不重置：Lua 重新加载后 GetState() 恢复渲染，Compat 重新 Install | — |
| FEATURE(0) | Store 清 friends/invites/waits/result；CanSend=false（此后除 HELLO 外零 CMSG）；Lua 隐藏入口并清 UI | 1,28 |
| 隐藏 / 离线 | 线上字节相同 → 解码后 online==false → 快照只有三键 → UI 单分支灰化、无状态词 | 7 |
| 数量夸张/截断/online=2/code=9/team=3 | 整包拒绝 + Warning，不动 Store | 29 |
| 尾随字节 | 忽略 | 29 |
| 邀请结果 0 | 仅“邀请已发送”，不透露目标是否存在 | 12 |
| 接受成功但好友尚未到 | 只在 INVITE_REMOVED 删卡；等 UPDATE 追加行（≤1s 轮询） | 16 |
| 满 100 接受 | 服务端 RESULT 3 → wait(kRespond) 结算、invite 保留、卡内回执红字 | 17 |
| INVITE_REMOVED 别的卡 | 只按 inviteId 删该条；其 respond wait 同时结算 | 18 |
| 删除 | 无回执：等 FRIEND_REMOVED；5s 未到回滚灰显 | 20,21 |
| 备注同值 | SetNote 返回 false 不发包、无等待，直接关窗 | 19 |
| 私聊成功 | 等 dir=1；显示文本用回显 text（非本地原文）；先结算该 wait 再处理后续 RESULT | 23,24 |
| 私聊空串 | Whisper false，不发包 | 22 |
| 私聊第 6 条 | 服务端 RESULT 2 → 归该 whisper wait → 聊天失败行；已回显保留；不重发 | 26 |
| 未知 presenceId 入站私聊 | 照常发 WHISPER 事件；Lua 查不到 displayName → “未知联系人” | 23 |
| RESULT 无候选 | Warning 日志；不弹错、不错写 | 24 |
| 畸形包 | 不崩、不越界、无半条；Warning 日志 | 29 |

## 9. 测试策略与验证命令

**层 1 — C++ 单测（CoA/Tests，CoATests，无网络/无真机）**

- `RealIdProtocolTest.cpp`：每个 Decode 正常样例；**对每个入站包按前缀逐字节截断（0..len-1）全部 false**；str len 超剩余 / >4096 false；LIST n 超上限、n*9>剩余 false；online=2、direction=2、team=3、code=8 false；online=0 快照无 online 字段；尾随字节忽略；Send* 用 `Packet::SetSender` 捕获字节，断言 opcode 与 u32 长度前缀（不是 NUL 串）；CountCodePoints/TruncateCodePoints 对 2/3/4 字节字符、边界 N、汉字、emoji（4 字节）、非法字节；IsValidTarget 边界（""、"a@b"、"0"、"4294967295"、"4294967296"、"12345678901"、" 12"、全角数字）。
- `RealIdStateTest.cpp`（局部 `Store` 实例 + 注入 nowMs）：LIST 整体替换；UPDATE 原位/追加/离线清字段；邀请去重；INVITE_REMOVED 结算 respond wait；whisper echo 匹配结算；**AC-24 五场景**（① echo→invite 成功 ② W1 成功 echo 后 W2 被拒 ③ 交错 ④ 任意码无候选只 log ⑤ THROTTLED 不可探测）；code 3 且 friends<100 不归 invite；过期 5000 只置 expired、30000 才删；过期票据仍能归迟到的 RESULT；FEATURE(0) 清空 + CanSend 变 false；StartSession/Reset 边沿。
- `RealIdClientTest.cpp`：`Packets::Clear(); Init();` 后 16 个 opcode `Packets::Has` 为真且互不相同；`NUM_MSG_TYPES==0x51F` 的编译期 static_assert；Dispatch 畸形包不改 store 不发 WHISPER；Dispatch 合法包 → `CoATest::RecordSignals()` 捕获 `COA_REALID_RESULT` 参数；`CoATest::NewState(false)` 后 `luaL_dostring("local s = CoARealID.GetState(); ...")` 断言表字段与 offline 键为 nil；native 的 Invite/SetNote/Whisper 返回值与“不发包”约束（在 CanSend=false 时）。
- 构建：`cmake --build out/build/x64-Release --target CoATests` 后跑 `out/build/x64-Release/bin/CoATests.exe`；再 `--target Wow` 确认整个客户端链编过。

**层 2 — 静态契约（`Tools/__tests__/realid_contract.test.mjs`，node --test）**：`NUM_MSG_TYPES` 仍 0x51F 且 `Packets.h` 的 custom 起点未改；16 个 opcode 常量值正确且不落在已用号段；`CoA.cpp` 注册了 `CoA::RealId::Init`；`RealIdClient.cpp` 有 16 个 `COA_PACKET`；未触碰 `BattlenetUI_Scripts.cpp`；toc 中列出的 Lua 文件都存在；`Compat.lua` 含 16 个兼容全局名；C++ 结果 kind 常量与 Lua `Core.lua` 的常量一致。

**层 3 — 仓库现有守卫**：`node --test "Tools/__tests__/*.test.mjs"`；`node Tools/comment_budget.mjs`（若新增注释超基线，按该工具的方式补 `Tools/comment_budget.json` 对应文件条目，**不得**为过线而删必要 why 注释）；`python -m unittest discover -s Tools/coa/tests -t Tools/coa`。

**层 4 — 交付自检（T6，仅自检、不写 QA-REPORT/ACCEPTANCE）**：上述全跑；`git status --short` 只含本需求源码/测试与任务夹；`.gitignore` 复核（本设计不新增大产物：无 SavedVariables、无构建输出入库；若测试产生临时文件就地规则补齐不堆重复）；双账号真机属 QA（Q-5 未决，拿不到则按 PRD 列为待人工复测）。

**部署（QA 用）**：把 `client/addons/CoARealID/` 整个复制到 `<验收客户端>/Interface/AddOns/CoARealID/`；启动游戏进 AR 幽影谷 → 打开好友窗口 → 出现 “Real ID” 子页签；删除该目录即卸载。不需要改任何 MPQ 或 Config.wtf。

## 10. 任务拆分（按文件边界；并行/串行顺序由 reads 标明）

> 共同约束（每条任务都适用）：在 **CoA64 分支**直接改，不切分支；**只提交本任务列出的文件**（`git add <files>` 后 commit，**绝不** `git add -A`——任务夹与 `logs/teamflow/` 保持未跟踪/不混入代码提交）；文档只写本任务夹；不改服务端/32 位客户端/安装目录；遵守 CLAUDE.md 注释 1–2 行只写“为什么”；完成即跑与自身相关的 test。

| # | 任务（文件所有权 = 将修改的文件） | 读（只读依赖 → 排序） | 交付/验收 |
| --- | --- | --- | --- |
| T1 | **协议层**：新 `CoA/Source/Modules/RealId/RealIdProtocol.h`、`RealIdProtocol.cpp`；新 `CoA/Tests/RealIdProtocolTest.cpp` | `CoA/Source/Runtime/Read.h`、`Packet.h`、`CoA/Tests/CallboardTest.cpp`、PRD §3–§4、本文件 §2 | 16 常量、全部 Decode/Send、文本工具；自测全绿；不注册任何 opcode |
| T2 | **状态与归属**：新 `RealIdState.h`、`RealIdState.cpp`；新 `CoA/Tests/RealIdStateTest.cpp` | T1 的 `RealIdProtocol.h`；本文件 §3；PRD AC-15..AC-24 | Store 全接口与 §3.5 归属；AC-24 五场景单测绿 |
| T3 | **接入层**：新 `RealIdClient.h`、`RealIdClient.cpp`；改 `CoA/Source/CoA.cpp`（Init 数组一行）、`CoA/Source/Modules/Modules.h`；新 `CoA/Tests/RealIdClientTest.cpp` | T1 `RealIdProtocol.h`、T2 `RealIdState.h`；`Runtime/Events.h`、`ClientHooks.h`、`Lifecycle.h`、`Logger.h`、`Script.h`、`LuaReg.h`、`CoA/Tests/CallboardTest.cpp`；本文件 §4–§5 | 8 个入站 `COA_PACKET` 注册、3 个事件、全部 `CoARealID.*` natives、afterEnterWorld/leaveWorld/OnAfterIdle；单测绿；不碰 `BattlenetUI_Scripts.cpp` / `NUM_MSG_TYPES` |
| T4 | **Lua 插件 UI**：新 `client/addons/CoARealID/`（`CoARealID.toc`、`Core.lua`、`UI.lua`、`Dialogs.lua`、`Chat.lua`、`README.md`）；改 `client/README.md` 登记 | T3 `RealIdClient.cpp`、`RealIdState.h`（§5 快照/事件名）；DESIGN.md 全文；本文件 §5–§6 | 页签+面板+三对话框+聊天行按 DESIGN；`enabled` 才显示、禁用清缓存；所有等待态读 `pending`；无本地计时器；toc 里预列 Compat.lua |
| T5 | **AC-30 兼容层**：新 `client/addons/CoARealID/Compat.lua` | T4 `Core.lua`、`CoARealID.toc`；本文件 §7 | 16 个同名全局在 enabled 时覆盖、禁用还原；事件走 C++ `COA_REALID_RESULT`；无状态复制 |
| T6 | **交付自检**：新 `Tools/__tests__/realid_contract.test.mjs`；按需改 `Tools/comment_budget.json`、`.gitignore` | T1–T5 全部文件；本文件 §9 | 构建 CoATests + Wow；CoATests、node tests、comment budget、coa unittest 全绿；opcode 名册复核；`git status` 干净（仅任务夹未跟踪）；发现问题在对应文件就地修；**不写** QA-REPORT/ACCEPTANCE |

顺序：T1 → T2 → T3 → T4 → T5 → T6。T4 与 T5 可并行（文件不相交），但 T5 的 toc 条目由 T4 写入，故默认串到 T4 之后。提交建议按 T1..T6 各自 commit（message 用 `feat(realid): …`），只包含上表文件。

## 11. 风险、未决与不做

- **Q-5 双账号环境未决**：本方案不假设有测试服。C++ 单测 + Lua 静态契约 + 真机单账号可验“入口/禁用/无崩溃/与原生共存”；双账号交互列 QA 的待人工复测项（PRD 原文允许）。
- **RESULT 协议歧义上限**：见 §3.5 末尾；已用 echo 结算、FRIEND_LIMIT 的 100 门槛、FIFO、5s 过期保留 30s 票据把可判定场景全覆盖；不对无主结果做任何猜测。
- **stock FrameXML 名称以运行期为准**：DESIGN 的 `FriendsTabHeader` 等是设计层命名；实现用游戏内实际 Frame 名/层级，若结构不允许插页签则自建页签按钮（对齐 DESIGN 的 302×307 面板），不改 FrameXML/MPQ。
- **不做**：不写服务端、不写 32 位客户端、不做离线消息/历史、不做 SavedVariables 缓存、不加新 cvar/设置项、不改任何既有 cvar 默认值、不改 stock 好友/公会/聊天代码、不加 Lua 计时器或第二套状态。
