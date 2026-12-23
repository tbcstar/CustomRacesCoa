# r38 技术设计 · 聊天频道自动入频的 C++ 核心修复

基线：`docs/teamflow/20261223-r37-lumenveil-upstream-port/` ｜ 分支：**CoA64**（不新建、不切换）｜ 构建：Ninja `out/build/x64-Release` 目标 `Wow`

## 1. 结论

根因是客户端两条缺陷叠加：`CGChat::JoinedChannel()` 在本地没有频道记录（或 `m_channelNumber==0`）时直接 return，把服务端 `YOU_JOINED` 整个丢弃；即使记录存在，这条服务端推送路径也从不把频道写入默认窗口 `s_chatWindows[0]`（唯一窗口订阅入口是 `InternalJoinChannel`，且它会发 `CMSG_CHAT_JOIN_CHANNEL`）。而顶层 `ZONECHANNELS` 与 `WINDOW n ZONECHANNELS/CHANNELS` 是两层独立缓存，旧缓存只有顶层位、窗口列表空或只有 `4`(id 3)，`GetChatWindowChannels` 给不出 1/2 的 name/id 对，Lua 过滤器就丢弃这些频道的消息。

修复只改 `WoW/Source/Ui/ChatFrame.cpp` 的 `CGChat::JoinedChannel`，并新增零依赖纯策略模块 `WoW/Source/Ui/ChatChannelAutoJoin.{h,cpp}` 供实现与 CoATests 共用：校验通知 → 缺失/失效记录时合法建记录 → 置 zone 位 → 给 `s_chatWindows[0]` 补 `(DB 快捷名, zoneChannelID)` 订阅（幂等）。**不动协议、不发入频包、不改 Lua/MPQ/服务端/缓存读写/默认行为**。

## 2. 根因复核（AC-1）

### 2.1 证据链

| 环节 | 文件:行号 | 结论 |
|---|---|---|
| YOU_JOINED 到达 | `WoW/Source/Ui/ChatFrame.cpp:2511-2538` | notify=2 读 `flags`、`zoneChannelID`、`channelFlags`、`extra`（2512-2520）；按 `zoneChannelID ? GetChannelByChatChannelID : GetChannelByName` 查记录（2523）；`!channel || channel->m_unk9C` 时文本走 `YOU_JOINED`（2525-2526）；2537 调 `JoinedChannel(zoneChannelID, channelName, channelFlags, flags)`。 |
| 缺记录即丢弃 | `WoW/Source/Ui/ChatFrame.cpp:2145-2163` | 2146 再查一次，2148 `if (!channel || !channel->m_channelNumber) return;`。早退后 `m_unk9C=0`、zone 位、`m_unk98/m_flags`、`OnChannelsUpdated()` 全不执行——通知被静默丢弃。 |
| 窗口订阅不在 YOU_JOINED 路径 | `WoW/Source/Ui/ChatFrame.cpp:4311-4369` | 唯一写窗口的 `s_chatWindows[window].AddChannel(...)` 在 4363-4366（`InternalJoinChannel`）；4354-4361 还要发 `CMSG_CHAT_JOIN_CHANNEL`。`JoinedChannel` 从不写窗口、不置 `s_chatSettingsDirty`。 |
| 窗口去重语义 | `WoW/Source/Ui/ChatFrame.cpp:4224-4250` | `AddChannel` 只按名称（`SStrCmpUTF8I`）去重；命中即 return，**不改已有条目的 id**；空闲位复用 null 槽，否则翻倍扩容。窗口条目名称与 id 必须成对由调用方给出。 |
| 记录分配/上限 | `WoW/Source/Ui/ChatFrame.cpp:4254-4307` | `AddChatChannel`：按名/按 id 去重（4255/4259），`number` 缺省取 `s_channels.m_count` 之后的槽（4278-4295）；**满 10 条返回 0**（4286-4291）；写 `m_channelNumber=slot+1`、`m_name`、`m_zoneChannelID`，并置 `m_unk9C=1`、`m_unkA0=0`、`m_unkA4/m_unkA5`（4298-4305）。 |
| 缓存读：顶层位 | `WoW/Source/Ui/ChatFrame.cpp:4580-4585` | 顶层 `ZONECHANNELS` 只写全局位图 `s_joinedZoneChannels = value & allChannels`，**不建记录、不写窗口**。 |
| 缓存读：窗口位/文本 | `WoW/Source/Ui/ChatFrame.cpp:4767-4785` | 窗口 `ZONECHANNELS` 才按 DB 逐位 `info->AddChannel(rec->m_shortcut, rec->m_id)`（4771-4777）；窗口 `CHANNELS` 文本读入时 id 固定 0（4784）。 |
| 缓存写 | `WoW/Source/Ui/ChatFrame.cpp:5284-5295`、`5318-5384` | 顶层 5294 写 `s_joinedZoneChannels`；窗口 5359-5370 由**条目 id** 组 `zoneChannels`，5373 只在条目名等于活跃记录 `m_name` 且 `!m_unkA0` 时写 `CHANNELS` 文本，5382 写 `zoneChannels & s_joinedZoneChannels`。⇒ 顶层位 ≠ 窗口订阅，必须各自成立。 |
| Lua 数据面 | `WoW/Source/Ui/ChatFrame_Scripts.cpp:1331-1356` | `GetChatWindowChannels(index)` 把 `s_chatWindows[index-1]` 的 `m_channels[i]` 与 `m_channelIDs[i]` 成对压给 Lua。窗口没有该对，Lua 的 channelList/zoneChannelList 就没有该频道，过滤器丢弃消息（PRD 转述 FrameXML `ChatFrame.lua:3269-3286`）。 |
| 窗口名称契约 | `WoW/Source/Ui/ChatFrame.cpp:4979-4999`、`4775`、`4364` | zone 频道窗口名用 **DB 快捷名** `rec->m_shortcut`：`GetChannelShortName` 对 zoneChannelID 返回 shortcut；缓存装载与 `InternalJoinChannel` 同样写 shortcut。`m_name` 沿用 2157 的 `SStrCopy(channel->m_name, name, ...)`（通知的 channelName），语义不变。 |
| 新旧账号差异 | `WoW/Source/Ui/ChatFrame.cpp:4857-4871` | **无缓存**时走默认分支：把所有 `flags&1` 的 zone 频道写进 `s_joinedZoneChannels` 并 `s_chatWindows[0].AddChannel(shortcut, id)`。**有旧缓存**时该分支不跑，只剩顶层位与窗口 `ZONECHANNELS 4`（`4 = 1<<(3-1)` → 仅 id 3）。 |

PRD 转述的现场值可对上：`50331663` 含 id `1,2,3,4,25,26`；`33554447` 含 `1,2,3,4,26`；窗口 1 只有 `4` → 缺 id 1、2 的窗口订阅。

**判断**：服务端登录推送本身到达了（2525 走 `YOU_JOINED` 文本分支）；故障是客户端「缺记录早退」+「窗口未订阅」两层叠加，不是服务端没推。

### 2.2 取证边界与不变量

- FrameXML Lua 不在本仓库（`**/ChatFrame.lua` 无命中）；PRD 的 Lua 行号只作转述。仓库内可直接核验的契约是 C++ 侧 `GetChatWindowChannels` 的 name/id 对，因此结论不依赖修改 Lua。
- `s_joinedZoneChannels` 为 32 位，位定义 `1 << (id-1)`（2156、4472-4481），合法 id 1..32；5382 会与 `s_joinedZoneChannels` 相与。
- 既有 10 上限是 `s_channels` 记录上限（4286）；窗口 `m_channels` 由 `AddChannel` 动态增长、不设 10 上限。修复不引入新的窗口上限，只保证不重复、不越界；自动补齐条目与频道记录一一对应（≤10）。

## 3. 修复设计

### 3.1 纯决策模块（可测性）

新增 `WoW/Source/Ui/ChatChannelAutoJoin.h` 与 `.cpp`：零引擎依赖（仅 `<cstdint>`），把「合法性 / 槽位 / 窗口匹配 / 快捷名 / zone 位图」从全局状态析出。`WoW/Source/Ui/CMakeLists.txt` 用 `file(GLOB_RECURSE PRIVATE_SOURCES CONFIGURE_DEPENDS "*.cpp")` 自动收录新 .cpp；`CoA/Tests/CMakeLists.txt` 仿第 41 行 `DisplayFallbackPolicy.cpp` 追加 `target_sources(CoATests PRIVATE ${CMAKE_SOURCE_DIR}/WoW/Source/Ui/ChatChannelAutoJoin.cpp)`。

```cpp
namespace ChatAutoJoin {
constexpr int32_t kMaxChannels = 10;
constexpr uint32_t kMaxZoneChannelID = 32;
constexpr int32_t kMaxChannelNameBytes = 127;
bool IsValidNotify(uint32_t zoneChannelID, const char* channelName);
uint32_t ZoneBit(uint32_t zoneChannelID);
int32_t FirstFreeSlot(const bool* occupied, int32_t count);
int32_t FindWindowEntry(const char* const* names, const int32_t* ids, int32_t count, const char* entryName, int32_t entryId);
const char* WindowEntryName(const char* shortcut, const char* notifiedName);
uint32_t WindowZoneBits(const int32_t* ids, int32_t count, uint32_t joinedBits);
}
```

语义（下游必须逐字使用这些名字）：

- `IsValidNotify`：`name` 非空、长度 1..127 字节、`zoneChannelID <= 32`；`zoneChannelID==0` 合法（自定义频道）。
- `ZoneBit`：id 1..32 → `1u << (id-1)`，否则返回 0（严格避免移位 UB）。
- `FirstFreeSlot`：在 `[0, count)` 找第一个 `occupied[i]==false`；找不到返回 -1；`count` 夹到 `kMaxChannels`。
- `FindWindowEntry`：只遍历非空 `names`；先按名称大小写不敏感（ASCII，与 `AddChannel` 的 `SStrCmpUTF8I` 对数字/ASCII 频道名等语义）；`entryId != 0` 时再按 id 匹配；无命中 -1。
- `WindowEntryName`：`shortcut && *shortcut` → shortcut，否则 `notifiedName`。
- `WindowZoneBits`：对 1..32 的 id 取 `1u<<(id-1)` 求 OR，最后 `& joinedBits`（等价 5366-5370 + 5382）。

### 3.2 `CGChat::JoinedChannel` 新流程（唯一生产改动点）

不改签名、不改 `ChatFrame.h`；在 `ChatFrame.cpp` 加 `#include "WoW/Source/Ui/ChatChannelAutoJoin.h"`，函数体按下列顺序实现：

1. `if (!ChatAutoJoin::IsValidNotify(id, name)) { 首次记一行日志; return; }`
2. `ChatChannel* channel = id ? CGChat::GetChannelByChatChannelID(id) : GetChannelByName(name);`
3. 记录存在但 `!channel->m_channelNumber`：快照 `occupied[i] = s_channels.m_data[i].m_channelNumber != 0`（`i < 10`），`slot = ChatAutoJoin::FirstFreeSlot(occupied, ChatAutoJoin::kMaxChannels)`；-1 → 日志 + return；否则 `channel->m_channelNumber = slot + 1`（不新建第二份、不复用已占号）。
4. 记录不存在：`CGChat::AddChatChannel(name, id, true, false, true, 0)`；返回 0 → 日志 + return（满 10、重名/重 id）；成功后按 id 或 name 重查，null → return。参数含义：`silent=true` 不弹 `ERR_TOO_MANY_CHAT_CHANNELS`；`a4=false, a5=true` 对齐正常 /join 的默认 `a8=0,a9=1`（4421/4427），使非 zone 自定义频道也能在顶层 CHANNELS 写回（5287 需要 `m_unkA5`）。
5. 原有逻辑不变：`zoneChannelID = channel->m_zoneChannelID; channel->m_unk9C = 0;` 若 `zoneChannelID`：`uint32_t bit = ChatAutoJoin::ZoneBit(zoneChannelID); if (bit) s_joinedZoneChannels |= bit; SStrCopy(channel->m_name, name, sizeof(channel->m_name));`；`channel->m_unk98 = a3; channel->m_flags = flags;`
6. **默认窗口订阅（新增，只写 `s_chatWindows[0]`）**：
   - `ChatChannelsRec* rec = zoneChannelID ? g_chatChannelsDB.GetRecord(zoneChannelID) : nullptr;`
   - `const char* entryName = ChatAutoJoin::WindowEntryName(rec ? rec->m_shortcut : nullptr, name);`
   - `ChatWindowInfo& win = s_chatWindows[0];`
   - `int32_t existing = ChatAutoJoin::FindWindowEntry((const char* const*)win.m_channels.m_data, win.m_channelIDs.m_data, (int32_t)win.m_channels.m_count, entryName, (int32_t)zoneChannelID);`
   - `existing < 0` → `win.AddChannel(entryName, (int32_t)zoneChannelID); s_chatSettingsDirty = 1;`
   - `existing >= 0 && zoneChannelID && win.m_channelIDs.m_data[existing] == 0` → 只补 `win.m_channelIDs.m_data[existing] = zoneChannelID; s_chatSettingsDirty = 1;`（旧缓存 CHANNELS 文本读入的条目 id 固定为 0，见 4784）
   - 其它情况不改（已有订阅 → 幂等）。
7. `CGChat::OnChannelsUpdated();`（保持既有行为）。

关键点：

- 只补 `s_chatWindows[0]`（`WINDOW 1`），不遍历其它窗口；不硬编码 1/2/中文名；适用于所有服务端推送的 `YOU_JOINED`。
- 不改 `InternalJoinChannel`、`AddChatChannel`、`AddChannel` 与缓存读写；`CMSG_CHAT_JOIN_CHANNEL` 全文件保持唯一一处（4353）。
- 全部逻辑只在 notify=2 → `JoinedChannel` 调用链内，无定时、无重试、无懒补；`LeftChannel`/`InternalLeaveChannel`（4931-4933 移除窗口项、4948-4950 清位、4946 置 `m_unkA0`）不动。
- 不给窗口补「长频道名」条目：Lua 过滤契约是快捷名 + id，`AddChannel` 按名去重，一个频道只能有一条。
- 不改 `m_unkA0` 语义；记录已存在时 `m_name` 沿用 2157 的既有覆盖。

### 3.3 数据模型（不改结构）

| 存储 | 字段（`WoW/Source/Ui/ChatFrame.h`） | 本次写入 | 备注 |
|---|---|---|---|
| `ChatChannel`（165-179） | `m_channelNumber`、`m_name[128]`、`m_flags`、`m_zoneChannelID`、`m_unk98`、`m_unk9C`（0=在频道）、`m_unk9C/m_unkA0` | 新建记录经 `AddChatChannel`；已有 number=0 记录补 number；`m_unk9C=0`；zone 位；`m_unk98/m_flags`；`m_name`(zone 时) | 不改结构、不改其它字段 |
| `ChatWindowInfo`（232-255） | `m_channels`（`char*` 名称，可能含 null 洞）、`m_channelIDs`（同下标） | `s_chatWindows[0].AddChannel(entryName, zoneChannelID)` 或补 id | 与 `GetChatWindowChannels` 同源 |
| `s_joinedZoneChannels`（372） | 32 位位图 | `|= ZoneBit(zoneChannelID)` | 只在 1..32 置位 |
| `chat-cache.txt` | 顶层 `ZONECHANNELS`（5294）、`WINDOW n CHANNELS`（5358-5379）、`WINDOW n ZONECHANNELS`（5382） | 不新增写点；只让既有写入的数据源变正确 | 见 3.4 |

不变量：

- 一个 `s_channels` 项一个唯一 `m_channelNumber` ∈ 1..10；`AddChatChannel` 仍是唯一新建分配者与上限执行者；本次仅在「记录已存在但 number=0」时补 number，所用槽位由 `FirstFreeSlot` 证明未被占用。
- 窗口 1 每个频道至多一条：名称或 id 已存在则不再 `AddChannel`。
- 写回两层都成立：顶层位来自 `s_joinedZoneChannels`；窗口位 = 窗口 ids 的位 ∩ `s_joinedZoneChannels`——我们同时置位并加 id。

### 3.4 旧缓存样本推演（AC-4）

合成样本（**非现场真实文件**，取自 PRD 转述数值）：

```
VERSION 5
ZONECHANNELS 50331663
...
WINDOW 1
...
CHANNELS
END

ZONECHANNELS 4
```

1. 装载：`s_joinedZoneChannels = 50331663 & allChannels`（4583）；窗口 1 的 `ZONECHANNELS 4` → id 3 → `AddChannel(rec3.shortcut, 3)`（4775）。
2. 服务端推 id=1 的 `YOU_JOINED`：`IsValidNotify(1, name)` 真；无记录 → `AddChatChannel` 建记录并置位 bit0；`entryName = DB shortcut("1")`；`FindWindowEntry` 返回 -1 → `AddChannel("1", 1)`。
3. 写回：5294 顶层位含 bit0/bit1；5382 窗口位 = 窗口 ids 位 ∩ `s_joinedZoneChannels` 含 bit0/bit1。5373 的 `CHANNELS` 文本行是否出现 "1" 取决于 `m_name` 与 shortcut 是否相等——**即使省略，窗口 `ZONECHANNELS` 位仍承载订阅**，下次装载按 4775 的位重建 `(shortcut, id)`，round-trip 成立。
4. 其它窗口、其它频道条目与设置不动；非法数据不写。

### 3.5 边界与健壮性（AC-9）

- 空/`null` name、≥128 字节、`zoneChannelID>32` → `IsValidNotify=false`，return，不改任何状态。
- `zoneChannelID==0` + 合法 name：合法，按 name 查/建，窗口条目 `id=0`。
- 10 条记录已满：`AddChatChannel` 返 0 → return，窗口不动。
- 重复 `YOU_JOINED`：记录已存在且 number 非 0 → 原逻辑；窗口 `FindWindowEntry>=0` → 不 `AddChannel`。
- 记录已存在但 number=0：复用该记录与原槽位，不新建第二份。
- 记录已存在但窗口无：补订阅；窗口有名字但 `id==0`：只补 id。
- id 合法但 DB 无记录：`WindowEntryName` 退回 notifiedName（id 照写）。
- 日志：文件级 `static bool s_autoJoinWarned = false;` 仅首例写一行 `SLogWrite(s_chatLog[0], "ChatAutoJoin: dropped YOU_JOINED (id=%u, nameLen=%u)\n", id, nameLen)`，不打印未受信频道名，后续静默（不刷屏）。
- 无新线程、无分配循环、无轮询（与消息处理线程现状一致）。

### 3.6 明确不做（AC-7/8/13）

不碰 Lua/FrameXML/MPQ、服务端、其它窗口、默认 cvar、缓存解析与写回公式；不新增 `CMSG_CHAT_JOIN_CHANNEL`；不改 `ChatFrame.h`；不改 `AGENTS.md`、`docs/teamflow/memory.md`。

## 4. 测试策略（AC-10）

### 4.1 可证伪离线单测 `CoA/Tests/ChatAutoJoinTest.cpp`（CoATests，`#include "WoW/Source/Ui/ChatChannelAutoJoin.h"`）

| 测试 | 输入 | 期望 |
|---|---|---|
| `ChatAutoJoin_ValidNotify` | id 0/32/33；name 空、null、127、128 字节 | 0 与 32 合法；33 非法；空/null/128 非法；127 合法 |
| `ChatAutoJoin_ZoneBit` | 0,1,32,33 | 0、1u、`0x80000000u`、0 |
| `ChatAutoJoin_FirstFreeSlot` | 全空；`{1,1,0}`；10 满；count=0 | 0；2；-1；-1 |
| `ChatAutoJoin_WindowEntry` | 空窗；同名不同大小写；同 id；建 `("1",1)` 后重查 | -1；命中；命中；命中自下标 → 不重复 |
| `ChatAutoJoin_WindowEntryName` | shortcut "1" vs notified "World"；shortcut null/空 | 返回 "1"；返回 notifiedName |
| `ChatAutoJoin_WindowZoneBits` | ids `{1,2}`，joinedBits 含 1,2,5；id 0/33；位不交集 | 仅 1,2 的位；忽略 0/33；交集为空 |
| `ChatAutoJoin_CacheSample` | 窗口 ids `{3}`（ZONECHANNELS 4）+ joinedBits `50331663|33554447`，通知 id=1 与 id=2 | 两次 `FindWindowEntry` 均 -1 → 追加 `("1",1)`、`("2",2)`；`WindowZoneBits` 含 bit0/bit1；再推一次不重复 |
| `ChatAutoJoin_NoNotifyNoJoin` | 不调用 `JoinedChannel`（仅用策略函数） | 纯函数不会自行置位/加窗口（“无 YOU_JOINED 不自动加入”由接线契约保证） |

「修复前失败」：策略单测针对新模块（旧代码不存在，编译即红）；真正的回归红线由 4.2 契约测试承担——它断言 `ChatFrame.cpp` 删除了 2148 早退、包含对策略函数的调用与 `s_chatWindows[0]` 订阅，实现前必红、实现后必绿。

为何不进 Ui 做行为级单测：`ChatFrame.cpp` 依赖大量客户端/引擎符号，CoATests 不链接 `Ui`（`CoA/Tests/CMakeLists.txt:27-31` 注释）；因此把决策抽到纯模块、由 CoATests 直接编译 `.cpp`，状态副作用用源码契约 + 编译 + 实机验证。

### 4.2 源码契约测试 `Tools/__tests__/r38_chat_autojoin_contract.test.mjs`（`node:test`）

读取 `WoW/Source/Ui/ChatFrame.cpp`、`WoW/Source/Ui/ChatChannelAutoJoin.{h,cpp}`、`CoA/Tests/CMakeLists.txt`：

1. `JoinedChannel` 函数体内不再出现 `if (!channel || !channel->m_channelNumber)` 早退；且依次出现 `ChatAutoJoin::IsValidNotify`、`AddChatChannel`、`ChatAutoJoin::FindWindowEntry`、`s_chatWindows[0].AddChannel`、`OnChannelsUpdated`。
2. `JoinedChannel` 函数体内不出现 `CMSG_CHAT_JOIN_CHANNEL`；全文件该 token 仅 1 处（旧位置 4353）。
3. 规则不硬编码：`JoinedChannel` 函数体内不出现 `"YOU_JOINED"` 之外的新增中文/`1`/`2` 频道列表字符串常量（仅检查不含 `"World"` / `"Newcomers"`）。
4. 策略模块头文件含 6 个公开函数与 3 个常量；`CoA/Tests/CMakeLists.txt` 把 `ChatChannelAutoJoin.cpp` 编进 CoATests；`CoA/Tests/ChatAutoJoinTest.cpp` 存在并引用全部 6 个函数。
5. 不加通道上限：`ChatFrame.cpp` 中 `s_chatWindows[0].AddChannel` 的新增调用位于 `JoinedChannel` 内且只此一处。
6. 不改缓存契约：`zoneChannels & s_joinedZoneChannels`、`s_joinedZoneChannels` 的 5294 写点仍存在。

### 4.3 门禁与构建命令

```
cmake --build out/build/x64-Release --target CoATests
out/build/x64-Release/bin/CoATests.exe ChatAutoJoin   # 过滤参数不被支持时跑整个 CoATests.exe
node --test Tools/__tests__/r38_chat_autojoin_contract.test.mjs
node --test "Tools/__tests__/*.test.mjs"
node Tools/comment_budget.mjs
cmake --build out/build/x64-Release --target Wow
git diff --check
node logs/teamflow/tf-my02rwxr-p07py5/scripts/check-r38-exe.mjs
```

- 构建成功（exit 0）后由 `check-r38-exe.mjs` 记录 `out/build/x64-Release/.../CoA64.exe` 的**绝对路径 / mtime / 大小 / SHA256**，并断言 SHA256 与 r37 基线不同、路径不等于部署目录（不覆盖部署件）。现有 `out/build/x64-Release` Ninja 构建需 `vcvars64.bat`（沿用既有 `cmd /c call ... && cmake --build ... --target Wow` 形式）。
- 若 `comment_budget` 因新增内联注释触发棘轮，按 `CLAUDE.md` 只用 1-2 行「为什么」并更新该脚本要求的最小面；不新增冗长注释。
- 既有门禁：`Tools/__tests__` node 套件（含 `comment_budget*.test.mjs`、`delivery_contract.test.mjs` 等）；不新增任何构建产物到 git（`out/`、`*.log` 已被忽略）。

## 5. 任务拆分（与 blueprint 一致；全部在 CoA64，禁止新建/切换分支）

| # | 任务 | 写（ownership） | reads（排序依赖） | 验收 |
|---|---|---|---|---|
| T1 | 策略模块 + 单测 | `WoW/Source/Ui/ChatChannelAutoJoin.h`、`WoW/Source/Ui/ChatChannelAutoJoin.cpp`、`CoA/Tests/ChatAutoJoinTest.cpp`、`CoA/Tests/CMakeLists.txt` | `WoW/Source/Ui/ChatFrame.h`、`WoW/Source/Ui/ChatFrame.cpp` | 6 个 API 与 4.1 全部用例；CoATests 目标编译通过、`ChatAutoJoin` 过滤通过 |
| T2 | JoinedChannel 接线 | `WoW/Source/Ui/ChatFrame.cpp` | T1 的 4 个文件（依赖顺序：T2 在 T1 之后） | 3.2 步骤 1-7；早退删除；只写 `s_chatWindows[0]`；`CMSG_CHAT_JOIN_CHANNEL` 仍 1 处；`OnChannelsUpdated()` 仍被调 |
| T3 | 源码契约测试 | `Tools/__tests__/r38_chat_autojoin_contract.test.mjs` | `WoW/Source/Ui/ChatFrame.cpp`、T1 的策略/测试文件（依赖 T2） | 4.2 六组断言；`node --test` 通过；对未修源码可证伪 |
| T4 | 构建、指纹与交付自检 | `logs/teamflow/tf-my02rwxr-p07py5/scripts/check-r38-exe.mjs`（运行期证据仅落 `logs/teamflow/tf-my02rwxr-p07py5/`） | T1-T3 全部文件 | Ninja 目标 `Wow` exit 0；exe 路径/mtime/大小/SHA256；SHA256 ≠ r37；不覆盖部署件；门禁全绿；记录结论（**不写 QA-REPORT/ACCEPTANCE**） |

说明：T2/T3/T4 的 `reads` 即依赖信号（读取上游产出文件）；T1 与 T4 的脚本无写冲突。T4 只做「交付自检」，不预跑 QA 全矩阵。

## 6. 风险与未决

- `ChatFrame.cpp` 无法直接链进 CoATests → 行为级端到端（真登录、Lua 过滤、可发言）留待 QA/人工实机（PRD AC-12 清单由 QA 阶段产出）；本设计不写 QA 报告。
- 服务端 notify 的 `channelName` 实际取值未在仓库证实：窗口条目一律用 DB shortcut（与 4775/4364 一致）；若 `m_name` 与 shortcut 不等，缓存 `CHANNELS` 文本行可能被 5373 省略，但窗口 `ZONECHANNELS` 位保证 round-trip；若实机证明需让文本行也出现，另案讨论。
- `m_unkA0` 语义不变：显式退出后若服务端再次推送 `YOU_JOINED`，仍按本次规则视为重新加入并补窗口（与「仅 YOU_JOINED 路径」一致）。
- PRD openQuestions 1-5 均按推荐默认执行：所有 `YOU_JOINED` 推送频道、不加开关、每次 `YOU_JOINED` 补齐、只补 `WINDOW 1`、用转述数值构造合成样本并实机待人工。
