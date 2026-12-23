# r38 验收报告 · 聊天频道自动入频（YOU_JOINED 建记录 + 默认窗口补订阅）

- 任务夹：`docs/teamflow/20261223-r38-chat-channel-autojoin/`；分支 `CoA64`；HEAD `66fd2eac`；日期 2026-12-23。
- 验收对象：`WoW/Source/Ui/ChatChannelAutoJoin.h/.cpp`、`WoW/Source/Ui/ChatFrame.cpp`（`JoinedChannel`）、`CoA/Tests/ChatAutoJoinTest.cpp`、`CoA/Tests/CMakeLists.txt`、`Tools/__tests__/r38_chat_autojoin_contract.test.mjs`，以及 `PRD.md` / `TECHNICAL.md` / `QA-REPORT.md`。
- 验收方式：逐条对照 PRD AC-1..AC-13；复跑策略单测、源码契约、exe 指纹、注释门禁与全量 Node 套件；核读生产 diff、策略实现和根因证据；采信 QA 的构建、抽取生产函数的桩探针与可证伪性结果。无界面可视化改动，无截图需复核。

## 1. 逐条验收

| AC | 判定 | 验收依据 |
|---|---|---|
| AC-1 根因复核 | 通过 | `TECHNICAL.md` §2 以文件:行号列全：YOU_JOINED 通知路径、`JoinedChannel` 缺记录早退、YOU_JOINED 从不写窗口、缓存读写与 Lua 数据面；结论明确区分「服务端未推」与「客户端缺记录早退 + WINDOW 1 未订阅」，未发现第二根因。 |
| AC-2 建记录 | 通过 | 生产 diff：`IsValidNotify` 通过后，无记录走 `AddChatChannel`（内部按 10 上限分配并写名称/id/编号/flags），缺号记录按 `FirstFreeSlot` 补号；合法 id 经 `ZoneBit` 置 `s_joinedZoneChannels`；不覆盖已有记录。QA 桩探针 T1/T6/T7/T10 覆盖。 |
| AC-3 默认窗口补订阅 | 通过 | `JoinedChannel` 取 DB 快捷名，`FindWindowEntry` 查重后仅向 `s_chatWindows[0]` 调 `AddChannel(entryName, id)`；旧缓存 id=0 的同名条目原地补 id；补订阅置 `s_chatSettingsDirty` 后 `OnChannelsUpdated`。契约组 1/5、探针 T1/T2/T4/T5 通过。 |
| AC-4 旧缓存兼容与写回 | 通过 | 缓存读写公式未改（契约组 6）；对空 `WINDOW 1 CHANNELS` / 顶层已有位 / 窗口 id=0 样本，探针验证内存条目、id 与 dirty 正确，其它窗口设置未触碰；不写非法数据。下一次保存沿用既有写回路径。 |
| AC-5 幂等与不重复 | 通过 | 重复通知走已有记录 + `FindWindowEntry` 命中，不重复加记录/条目；探针 T3/T5 证实幂等且不重复置 dirty；频道记录受既有 10 上限约束，窗口条目动态增长、与记录一一对应；`OnChannelsUpdated` 保留。 |
| AC-6 尊重玩家选择 | 通过 | 改动仅在 `JoinedChannel`（处理服务端 YOU_JOINED）路径内；未增加定时/重登补偿，也未改 `LeftChannel`/`InternalJoinChannel`；无通知不订阅。 |
| AC-7 不伪造入频 | 通过 | 未新增/移动 `CMSG_CHAT_JOIN_CHANNEL`（全文件仍 1 处，位于 `InternalJoinChannel`）；`JoinedChannel` 不发送任何包，不调用加入流程；无 YOU_JOINED 不加入（单测 `ChatAutoJoin_NoNotifyNoJoin`）。 |
| AC-8 正常路径零回归 | 通过 | 既有名称/编号/flags/通知更新行为保留；窗口名复用 DB shortcut；未改 Lua/FrameXML/MPQ；探针 T2/T10 验证既有记录路径；Wow 重编成功、r38 单测与契约全绿。 |
| AC-9 畸形输入健壮 | 通过 | 空名/null/超 127 字节、id>32 被 `IsValidNotify` 提前丢弃；满 10 条或分配失败返回并 warn-once；`ZoneBit` 夹 1..32，`FirstFreeSlot` 上限 10；探针 T8/T9 覆盖不崩溃、不越界、不刷屏。 |
| AC-10 离线测试与门禁 | 通过（既有红另记） | CoATests `ChatAutoJoin` 8/8；r38 契约 6/6；`R38_SOURCE_REV=HEAD` 时 3/6 红，可证伪；QA 抽取生产函数原文 + 真实策略 cpp 的桩探针 31 断言/10 场景 PASS；`comment_budget` OK；`git diff --check` clean。全量 Node 116/118，2 项为 r22/r24 历史白名单既有红（r36 基线已同点，见 §3），本轮无新增红。 |
| AC-11 构建与指纹 | 通过 | QA 实跑 Ninja `Wow` 构建 exit 0；验收复跑取证脚本 PASS 8/8：`D:\DSH-source\CustomRacesCoa\bin\Win\CoA64.exe`，mtime `2026-12-23T12:03:54.697Z`，20,668,416 B，SHA256 `E0B598FD1F64F778F46078DE7000A7F3513897E242D0F3BC03459DAAB8F77087`，≠ r37 基线，新于源文件；部署件 `D:/Game/ascension-live - 副本/CoA64.exe` 仍为 `F66A0904…`，未覆盖。 |
| AC-12 实机清单 | 通过（待人工实机） | `QA-REPORT.md` §5 为 6 步：备份旧缓存 → 新 exe 登录受影响角色 → /1 /2 可见可发言 → 检查写回 → 重登幂等 → 公会/小队/密语与空缓存回归；明确标注待人工，离线与实机分列。 |
| AC-13 范围受控 | 通过 | 交付仅聊天策略/`JoinedChannel`、CoATests 接线与单测、契约测试、任务夹文档；无服务端/Lua/MPQ/submodule/r27/cvar 改动；`out/`、`logs/` 已被忽略。附带改动仅 `comment_budget.json` 将 ChatFrame.cpp 基线 3→2（配合注释合并）。 |

## 2. 架构一致性（M3 质量门）

- 按注入蓝图落位：纯策略 `ChatChannelAutoJoin.h/.cpp` 提供 6 个零引擎依赖函数与 3 个常量；`ChatFrame.cpp` 仅重写 `CGChat::JoinedChannel` 并新增 include；`CoA/Tests/CMakeLists.txt` 直接编入策略 cpp；`ChatAutoJoinTest.cpp` 覆盖 6 函数与缓存样本。接口签名/常量值与蓝图一致。
- 未发现重复实现或适配漂移：快捷名复用 DB `m_shortcut` 选择，去重与既有 `AddChannel` 语义互补（名称优先、ASCII 大小写不敏感）；缓存读写公式与既有窗口位图写回未复制、未改。
- 跨模块一致性：QA 探针直接编译抽取的生产 `JoinedChannel` 原文与真实策略 cpp 并链接运行成功，证明被调符号、实参类型与行为均成立。
- 结论：**符合蓝图，无架构返工项**。

## 3. 缺陷、遗留与取舍

- 未发现 P0/P1/P2 缺陷。
- 既有红（非本轮引入）：全量 Node 套件 116/118；`r22_sky_contract.test.mjs:46` 与 `r24_body_shape_contract.test.mjs:215` 为历史改动集合白名单红，r36 QA 已在同一 HEAD 记录同样的 2 项，r38 未新增失败；与本轮聊天逻辑无关，建议另立维护单更新白名单。
- P3-1（不阻断）：为满足注释预算，`ChatFrame.cpp` 原有两条 VERIFY 注释合并为一行，`comment_budget.json` 基线 3→2（收紧），属门禁允许的最小联动改动。
- P3-2（不阻断）：自定义频道（id=0）以非 ASCII 名称的大小写变体重复 YOU_JOINED 时，ASCII 折叠的 `FindWindowEntry` 未命中，但随后 `AddChannel` 的 Unicode 去重阻止重复条目，仅多置一次 dirty；状态正确。
- 实机项：AC-12 的旧缓存登录、/1 /2 可见可发言、写回、重登与回归测试均待人工按 `QA-REPORT.md` §5 执行；本轮不声称实机通过。
- 交接：无阻断项，建议 lead 接收交付；部署件替换由用户/发布环节人工执行。`docs/teamflow/memory.md` 无新增约定或待办变化，不修改。

验收结论：✅ 通过
