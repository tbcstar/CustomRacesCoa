# QA-REPORT · r38 聊天频道自动入频（YOU_JOINED 建记录 + 默认窗口补订阅）

- 任务夹：`docs/teamflow/20261223-r38-chat-channel-autojoin/`；分支 `CoA64`，HEAD `66fd2eac`；日期 2026-12-23。
- **结论：验收就绪**（自动可验证项全部通过；实机项待人工按 §5 核验）。未发现 P0/P1/P2 缺陷；P3 观察 2 条见 §4。

## 1. 范围与环境

- 被测交付：`WoW/Source/Ui/ChatChannelAutoJoin.h` / `.cpp`（新增 6 纯函数 + 3 常量）；`WoW/Source/Ui/ChatFrame.cpp`（唯一生产改点 `CGChat::JoinedChannel`）；`CoA/Tests/ChatAutoJoinTest.cpp`（8 个 COA_TEST）；`CoA/Tests/CMakeLists.txt`（把策略 cpp 直接编入 CoATests）；`Tools/__tests__/r38_chat_autojoin_contract.test.mjs`（6 组源码契约）；`logs/teamflow/tf-my02rwxr-p07py5/scripts/check-r38-exe.mjs`（exe 指纹）。
- 环境：Windows；MSVC VS18 + Ninja（`out/build/x64-Release`）；Node v22.18.0；无桌面浏览器（宿主沙箱限制；本交付为原生 C++ 客户端，验证不需要浏览器）；未登录真实客户端。
- 仓库卫生：`git status --porcelain` 仅 `M CoA/Tests/CMakeLists.txt`、`M Tools/comment_budget.json`、`M WoW/Source/Ui/ChatFrame.cpp` 及 5 个未跟踪源码/测试/任务夹条目；`git check-ignore -q out/build/x64-Release`、`bin`、`logs/teamflow/tf-my02rwxr-p07py5` 均 exit 0；无依赖目录/构建产物/IDE/密钥入库污染。

## 2. 用例与结果（QA 本轮实际执行）

| 编号 | 验收项 | 检查命令 | 退出码 / 结果 |
|---|---|---|---|
| V1 | AC-10 策略单测 | `out/build/x64-Release/bin/CoATests.exe ChatAutoJoin` | exit 0；8 tests，0 failed |
| V2 | AC-10 源码契约 | `node --test Tools/__tests__/r38_chat_autojoin_contract.test.mjs` | exit 0；6/6 pass |
| V2b | 可证伪性 | `$env:R38_SOURCE_REV='HEAD'; node --test Tools/__tests__/r38_chat_autojoin_contract.test.mjs` | exit 1；3 pass / 3 fail（旧源码下组 1/4/5 红，可证伪） |
| V3 | AC-2..AC-5 / AC-9 实际执行 | `node logs/teamflow/tf-my02rwxr-p07py5/scripts/qa-r38-joinedchannel-probe.mjs` | exit 0；**PROBE PASS，31 条断言 / 10 组场景**（详见下） |
| V4 | AC-11 构建 | `cmd /c 'call "C:\\Program Files\\Microsoft Visual Studio\\18\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul && cmake --build out/build/x64-Release --target Wow'` | exit 0（增量，无编译/链接错误；仅 vcvars 自身 vswhere 提示） |
| V5 | AC-11 exe 指纹 | `node logs/teamflow/tf-my02rwxr-p07py5/scripts/check-r38-exe.mjs` | exit 0；PASS 8/8 |
| V6 | AC-13 注释门禁 | `node Tools/comment_budget.mjs` | exit 0；OK（344 grandfathered files） |
| V7 | 差异卫生 | `git diff --check` | exit 0 |
| V8 | AC-8 / AC-10 全套回归 | `node --test "Tools/__tests__/*.test.mjs"` | exit 1；116/118 pass；2 fail 为 r22/r24 历史白名单断言（见下） |

**V3 探针说明**：`qa-r38-joinedchannel-probe.mjs` 从生产 `ChatFrame.cpp` **原样抽取** `s_autoJoinWarned`…`JoinedChannel` 函数体，连同真实 `ChatChannelAutoJoin.cpp` 用 `cl /std:c++17` 编译后运行（stub 只提供 ChatChannel/ChatWindowInfo/CGChat/DB 的最小数据结构 + 日志计数，产品判定逻辑零改写）。覆盖：T1 无记录 YOU_JOINED → 建记录（number=1、zoneChannelID、flags、a3、unk9C=0）、置 zone 位、`s_chatWindows[0]` 写入 DB shortcut+id、dirty、OnChannelsUpdated 各一次；T2 已有记录 → 仅补窗口订阅；T3 重复通知 → 幂等且不再置 dirty；T4 旧缓存 `CHANNELS` 条目（"1", id=0）→ 原地补 id=1 + dirty 且不重复添加；T5 旧名同 id → 不重复；T6 zone id 无 DB 记录 → 回退 notifiedName；T7 id=0 自定义频道 → 建记录、不置 zone 位、入窗；T8 id=33 / null 名 / 空名 / 128 字节名 → 丢弃、warn-once（只记一次）；T9 满 10 个 → 第 11 个被拒、无越界；T10 既有记录 number==0 → 用 `FirstFreeSlot` 补槽 3，不新建记录。

**V8 失败说明（非本轮逻辑回归）**：`Tools/__tests__/r22_sky_contract.test.mjs:47` 与 `Tools/__tests__/r24_body_shape_contract.test.mjs:222` 的 whitelist 断言把本仓库改动集合写死为历史任务范围，实际集合含 r36/r37/r38 任务夹与本轮 `Tools/__tests__/r38_chat_autojoin_contract.test.mjs`，因此红。两测试与聊天逻辑无关；r38 自身 6/6 绿。属既有测试需后续更新白名单。

**V5 exe 取证**：路径 `bin/Win/CoA64.exe`（`RUNTIME_OUTPUT_DIRECTORY` 输出，非 TECHNICAL 写的 out/build/... 路径，与 r37 同）；mtime `2026-12-23T12:03:54.697Z`；大小 `20668416` B；SHA256 `E0B598FD1F64F778F46078DE7000A7F3513897E242D0F3BC03459DAAB8F77087`；≠ r37 基线 `B19DC4D9…E456`（20666368 B）；新于 3 个改动源文件；部署件 `D:/Game/ascension-live - 副本/CoA64.exe` 仍为 `F66A0904…`，未被覆盖。

## 3. 架构与接口一致性核对

| 蓝图项 | 实际核对 | 结论 |
|---|---|---|
| `ChatChannelAutoJoin.h/.cpp`：6 纯函数 + 3 常量、零引擎依赖 | 头文件声明并实现 `IsValidNotify(uint32_t,const char*)`、`ZoneBit(uint32_t)`、`FirstFreeSlot(const bool*,int32_t)`、`FindWindowEntry(const char* const*,const int32_t*,int32_t,const char*,int32_t)`、`WindowEntryName(const char*,const char*)`、`WindowZoneBits(const int32_t*,int32_t,uint32_t)`；`kMaxChannels=10`、`kMaxZoneChannelID=32`、`kMaxChannelNameBytes=127`；仅依赖 `<cstring>` | 符合 |
| 唯一生产改点 `CGChat::JoinedChannel`（加 include 与 warn-once helper） | 调用序列 `IsValidNotify → GetChannelBy… → FirstFreeSlot/AddChatChannel → ZoneBit → WindowEntryName → FindWindowEntry → AddChannel/补 id → OnChannelsUpdated`；契约 group1 顺序断言通过；未改 `ChatFrame.h` | 符合 |
| 不新增/移动 CMSG，不伪造入频 | `CMSG_CHAT_JOIN_CHANNEL` 全文件仍 1 处且不在 JoinedChannel 内（契约 group2 通过）；不调用 InternalJoinChannel | 符合 |
| 复用既有规则，不造副本 | 不硬编码频道名；快捷名复用 DB `m_shortcut` + `WindowEntryName`；去重复用既有 `AddChannel`，未新增 `GetChannelShortName` 副本；缓存读写公式未改（契约 group6） | 符合 |
| CoATests 接线 | `CoA/Tests/CMakeLists.txt` 以 `target_sources` 把 `WoW/Source/Ui/ChatChannelAutoJoin.cpp` 编入 CoATests；`ChatAutoJoinTest.cpp` 覆盖 6 函数 + 旧缓存样本 + 无通知不加入 | 符合 |
| 跨模块接口一致性（编译/链接级） | QA 探针把 **抽取的 JoinedChannel 原文 + 真实 ChatChannelAutoJoin.cpp** 一起 cl 编译并链接成功 → ①所有被调符号（IsValidNotify/ZoneBit/FirstFreeSlot/FindWindowEntry/WindowEntryName）真实存在；②实参类型/个数与声明匹配；③运行期行为符合设计（V3） | 通过 |

- 重复实现：未发现第二份策略实现；zone 位图写回仍沿用既有内联公式（`WindowZoneBits` 仅单测用）。缺陷性架构问题：无。

## 4. 缺陷表

未发现 P0/P1/P2 缺陷。以下 2 条 P3 观察项不阻断验收：

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
|---|---|---|---|---|---|---|---|---|
| P3-1 | P3 | 工具/门禁 | 审阅 `git diff -- Tools/comment_budget.json` 与 `git diff -U0 -- WoW/Source/Ui/ChatFrame.cpp` | 非本任务范围的代码不调整 | 为满足“改动文件 RHS 注释 ≤2 行”，把 `ChatFrame.cpp:5627` 的 2 条 VERIFY 注释合并为 1 行，并把 `Tools/comment_budget.json` 中 ChatFrame.cpp 基线 3→2（收紧） | AC-13 | `git diff -- Tools/comment_budget.json \| Select-String ChatFrame` | - |
| P3-2 | P3 | 聊天/自动入频 | 自定义频道（id=0）以非 ASCII 名称的大小写变体重复 YOU_JOINED | 幂等且无多余写盘 | `FindWindowEntry` 只做 ASCII 折叠、`AddChannel` 用 `SStrCmpUTF8I`（Unicode 折叠）：Find 返回 -1，AddChannel 命中同名静默去重仍置 `s_chatSettingsDirty=1`；窗口不重复、状态正确，仅多一次无意义 dirty（zone 频道靠 id 匹配不受影响） | AC-5 | - | - |

## 5. 人工实机补测清单（≤6 步；环境限制，非交付缺陷）

| 步骤 | 操作 | 期望 | 工具/证据 |
|---|---|---|---|
| 1 | 复制备份受影响角色的 `WTF/.../chat-cache.txt` 到旁处（不删除旧缓存），记录原文件 SHA256 | 旧缓存完整保留可回滚 | PowerShell/资源管理器 |
| 2 | 用新 exe `bin/Win/CoA64.exe`（SHA256 `E0B5…7087`）启动并登录受影响角色 | 不改缓存也能自动进入 /1 /2；`gx.log` 无异常 | 客户端 + `gx.log` |
| 3 | 打开 /1 世界、/2 新手：确认可见、可发言、能收到消息 | 频道可见可发言且消息正常显示 | 客户端截图/肉眼 |
| 4 | 退出后检查 `chat-cache.txt`：顶层 `ZONECHANNELS` 与 `WINDOW 1 ZONECHANNELS` 的 1/2 位，`WINDOW 1 CHANNELS` 出现 "1"、"2" 条目 | 写回含新订阅，其它频道/窗口设置未被清空 | 文本编辑器 diff |
| 5 | 重登一次并复查缓存 | 不产生重复频道/重复窗口条目（幂等） | 客户端 + diff |
| 6 | 回归：公会/小队/密语收发；新建角色及空缓存场景 | 原生聊天零回归，自动入频仍成立 | 客户端 + `gx.log` |

说明：本轮未执行真实客户端登录、账号/旧缓存现场数据与写回核验（需人工实机），因此 AC-12 维持“待人工”；不计为交付缺陷。

## 6. 结论

- 自动可验证项（策略单测、源码契约、抽取生产函数的可执行探针、Wow 构建、exe 指纹、注释门禁、git 卫生）全部通过 ⇒ **验收就绪**，实机项待人工按 §5 执行。
- 遗留关注：V8 两项历史白名单红（r22/r24，需另修）；P3-1/P3-2 不阻断。
