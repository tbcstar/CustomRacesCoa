# 验收报告 · 20261219-r5-realid-friends-client

- 任务夹：`docs/teamflow/20261219-r5-realid-friends-client/`（runId `tf-mxtx5fjn-8nezip`，reqId `req-5`，mode=full）
- 分支 `CoA64`，HEAD `61fcecb1`；交付面为 17 项未提交改动（C++ 模块/测试、Lua 插件、静态契约、任务夹文档），`git status --porcelain` 无临时产物外溢
- 验收对象：PRD §2 的 AC-1…AC-30（P0 19 条 / P1 11 条）、§3 结果码文案基线、§5 五条反面目标，以及注入的架构蓝图
- 依据：DEV 交付（`CoA/Source/Modules/RealId/` 三模块 + `client/addons/CoARealID/` 六文件 + 3 套 C++ 单测 + `Tools/__tests__/realid_contract.test.mjs`）、TECHNICAL/DESIGN、QA-REPORT（复验 round 2）

## 1. 验收结论

**通过**。30/30 条 AC 全部有判定：其中 24 条为执行型证据（单测/harness/Lua mock/交付门禁），6 条为 mock 级或静态级证据并列入人工补测（双账号端到端、限流现场、stock 面板取数、页签视觉/布局）——后一类由 QA 环境限制（无游戏登录会话、无第二账号、无图像判读能力）造成，不是交付缺陷。未发现 P0/P1/P2 缺陷；5 条 P3 观察不阻断交付。实现结构与注入蓝图一致，未发现重复实现、适配漂移或破坏既有结构。

## 2. 本次验收实际执行的验证（可复跑）

| # | 命令 / 核对 | 结果 |
| --- | --- | --- |
| 1 | `node logs/teamflow/tf-mxtx5fjn-8nezip/scripts/check-t6-gate.mjs` | exit 0，`GATE VERDICT: PASS`（11 项：protocol/state/client harness + 契约 + node 套件 + python + 注释守卫 + coatests-full + git-status） |
| 2 | 门禁内的 `out/build/x64-Release/bin/CoATests.exe` | 1100 例跑到尾，RealId 42 例全 ok，无崩溃；exit 2 仅 2 条既有环境依赖失败（Dxvk/Streamline） |
| 3 | `git status --porcelain` | 17 条，全部为本需求文件（含本报告），无 `Data/`、`WTF/` 等夹具外溢 |
| 4 | 操作码/注册面静态核对 | 14 个 opcode 常量（6 CMSG + 8 SMSG）、8 个入站 `COA_PACKET`、10 个 `CoARealID.*` native、Compat 覆盖 16 个 stock 全局；`NUM_MSG_TYPES` 仍 `0x51F`，`BattlenetUI_Scripts.cpp` 未被改动 |
| 5 | 隐私字样扫描（`隐身|最后在线|最近在线|invisible|last online`） | 插件与 RealId 模块 **0 命中** |
| 6 | 归属/会话代码核查 | `AttributeResult` 活动票优先、过期兜底取最新并丢弃跨过的同类票；`StartSession→Reset`、`CanSend()=sessionActive&&featureKnown&&enabled`、`SetFeature(false)` 清空 friends/invites/waits/lastResult |
| 7 | 文案核对 | `Core.lua` `RESULTS[0..7]` 与 PRD §3 逐字一致（0/4 两类无变体） |

## 3. AC 逐条判定

| AC | 优先级 | 判定 | 证据 | 说明 |
| --- | --- | --- | --- | --- |
| AC-1 | P0 | ✅ | `Core.lua:290` 以 `enabled&&sessionActive` 闸门；`CanSend()` 未启用前拒绝一切 CMSG；Lua flow 149 断言 | FEATURE=0 隐藏入口、不刷屏 |
| AC-2 | P1 | ✅ | `HelloRetryDue`（6 s、仅一次）+ `MarkHelloRetry`；State 单测 | 再 6 s 不再重发 |
| AC-3 | P0 | ✅ | `StartSession→Reset()`（清 friends/invites/waits/lastResult/seq）、`leaveWorld→Reset`；UI 读 sessionActive | 切角色/重连不残留 |
| AC-4 | P1 | ✅ | `Dialogs.lua` 只读展示 `feature.ownAccountId` 十进制 | 不可编辑 |
| AC-5 | P0 | ✅（mock 级） | `GetState` 发布字段 + UI 行渲染；在线/离线字段差异 149 断言 | 真机目视留人工 |
| AC-6 | P0 | ✅ | `UpsertFriend` 按 presenceId 原位替换；离线归一化清空角色字段 | 不新增重复行 |
| AC-7 | P0 | ✅ | 离线仅 displayName/note；全插件隐私字样 0 命中；无额外推测请求 | 与离线同形 |
| AC-8 | P0 | ✅ | `EraseFriend` + `FRIEND_REMOVED` 处理；UI 关闭该私聊目标 | 任一方发起均移除 |
| AC-9 | P1 | ✅（mock 级） | 行池 + 滚动 clamp；100 好友不截断 | 手感留人工 |
| AC-10 | P0 | ✅ | `RealIDAddFrame` 两个输入 → `SendInvite(target,note)` | 空/非法不发 |
| AC-11 | P0 | ✅ | `IsValidTarget`（@ 或 1–10 位 ASCII 数字、1..4294967295）+ `TruncateCodePoints(127)`；Protocol 单测 | 不按字节 |
| AC-12 | P0 | ✅ | 每次邀请恰一张等待票 → 一个 RESULT；`RESULTS[0]` 唯一文案 | 不泄账号存在性 |
| AC-13 | P1 | ✅（mock 级） | code 2 文案、无自动重试（无本地计时器） | 现场限流留人工 |
| AC-14 | P1 | ✅ | 邀请等待票 + 5 s expired；等待态由 store 派生，不重复发包 | 静默丢弃 5 s 恢复 |
| AC-15 | P0 | ✅ | LIST 邀请段 + `INVITE_ADDED` 按 inviteId 去重；sentTime 本地渲染；不按本地钟判过期 | — |
| AC-16 | P0 | ✅ | Accept/Decline 发 `INVITE_RESPOND(1/0)`；`INVITE_REMOVED` 移除；新好友经 `FRIEND_UPDATE` 出现 | — |
| AC-17 | P0 | ✅ | code 3 仅消费等待票、不清邀请（`EraseInvite` 只在 INVITE_REMOVED）；文案“好友已达上限（100）” | 邀请保留 |
| AC-18 | P1 | ✅ | `INVITE_REMOVED` 只删该 inviteId，不报错 | — |
| AC-19 | P0 | ✅ | SetNote 截 127、同值不发且返回 false、乐观显示后以 `FRIEND_UPDATE.note` 为准 | 不卡“保存中” |
| AC-20 | P0 | ✅ | `RealIDRemovePopup` 默认焦点取消、双向移除文案；确认发 REMOVE，`FRIEND_REMOVED` 后移除 | 取消不发 |
| AC-21 | P1 | ✅ | Tick 5 s expired / 30 s 淘汰；无永久等待 | — |
| AC-22 | P0 | ✅ | Whisper 截 255 码点、空串不发；Protocol 单测含汉字/emoji | 不按字节 |
| AC-23 | P0 | ✅（mock 级） | `Chat.lua` 仅 `dir==1` 显示己方；`dir==0` 按 presenceId 映射，未知→未知联系人 | 真机双账号留人工 |
| AC-24 | P0 | ✅ | 原命令探针 `check-ac24-stale-wait.bat` exit 0、`targetId=202`、`remaining waits=0`；State 单测覆盖迟到/活跃优先/全过期/30 s 删除 | 本轮关闭项 |
| AC-25 | P0 | ✅ | `RESULTS[4..7]` 文案；code 4 对离线与隐藏同一文案 | 不暗示在线 |
| AC-26 | P1 | ✅（mock 级） | 无自动重发；已回显保留；code 2 提示 | 现场留人工 |
| AC-27 | P1 | ✅ | `[Real ID]` 前缀 + 独立 CMSG 通道 | 不走 /w |
| AC-28 | P0 | ✅ | `SetFeature(false)` 清空全部缓存；UI 隐藏；原生好友/公会/聊天未改 | — |
| AC-29 | P1 | ✅ | 原子解码全字段成功才提交；失败仅一条 `Logger::Warning`；尾随忽略；Protocol 单测逐字节截断 | — |
| AC-30 | P1 | ✅（静态 + mock 级） | `Compat.lua` 16 个同名全局 + `COA_REALID_RESULT`；86 runtime + 29 static 断言 | stock 面板取数留人工 |

**反面目标（§5）**：隐藏状态可辨 0 命中；邀请回执唯一文案；长度按码点（13/13 协议断言）；状态收敛（原位更新/删除即移）；回执错位（AC-24 探针 + 候选表规则）——均未被触发。

## 4. 架构一致性核查（M3）

### 4.1 蓝图落地

| 蓝图单元 | 交付物 | 核对 |
| --- | --- | --- |
| RealIdProtocol | `RealIdProtocol.h`(76L)/`.cpp`(315L) | 14 常量、5 结构体、8 Decode、6 Send、3 文本工具；解码原子提交；`u32` 长度前缀 str |
| RealIdState | `RealIdState.h`(80L)/`.cpp`(261L) | Store 全接口、5 s/30 s/6 s 计时、`AttributeResult` 单点归属、FEATURE(0) 清缓存 |
| RealIdClient | `RealIdClient.h`(7L)/`.cpp`(432L) | `Init()` 收敛 8 入站 handler + 3 事件 + 10 native + enterWorld/leaveWorld/afterIdle；薄胶水 |
| 接线 | `CoA.cpp`、`Modules.h` | 各 1 行，沿用既有注册方式 |
| Lua 插件 | `toc`+`Core/UI/Dialogs/Chat/Compat`（339/988/499/41/203L） | toc 顺序 Core→UI→Dialogs→Chat→Compat，无 SavedVariables；UI 只读 GetState；Compat 16 全局 |
| 测试 | 3 套 C++（42 例：13+13+16）+ 静态契约 12 例 + Lua 39/149/86+29 断言 | 全绿 |

### 4.2 单源与无重复

- 文案唯一：`Core.lua` `RESULTS[0..7]`，C++ 不存文案；码点算法唯一：`RealIdProtocol.cpp`（Lua 经 native 复用）；归属唯一：`Store::AttributeResult`（Lua 只按 kind 落位）；状态唯一：C++ Store（无 SavedVariables、Lua 不镜像）；Compat 为 16 个 stock 全局的薄转发，无第二套状态。

### 4.3 偏差（已记录，不构成返工）

1. **操作码数量**：蓝图/PRD 写“16 个”，但枚举名单实为 14 个（6 CMSG + 8 SMSG）。实现严格按名单（8 个入站 handler + 6 个只发），契约按 14 断言——属文档计数笔误，建议后续把“16”回写为“14（6 发 / 8 收）”；契约测试标题仍写 16 属文案瑕疵。
2. **常量类型**：`uint16_t`（蓝图写 `uint8_t`）——`0x5EA` 放不进 `uint8_t`，属必要纠正（首轮测试已实证）。
3. **RESULT 归属规则反转**：相对 `TECHNICAL.md` 原“过期票仍按 FIFO 参与”改为“活动票优先、全过期取最新并丢弃被跨过的同类票”。为修 AC-24 实测错配；服务端取证（`RealIdFriends.cpp:605-608` 静默 return 无 RESULT，`:413/620-640` 结果同步发出）支持新规则。任务夹建后不升版，**本报告即为该规则的回写记录**。
4. **共享文件改动**（超出蓝图清单，已逐项复核，语义等价/必要）：`CANatives.cpp`（消除 `luaL_error` 跨 `std::string` 帧 longjmp 的崩溃，错误文案与返回语义不变）、`TestMain.cpp`（崩溃指名 + 每例 flush，纯诊断）、`CoA/Tests/CMakeLists.txt`（2 行注释）、`Tools/__tests__/delivery_contract.test.mjs`（把“全量任务夹需 PRD+ACCEPTANCE”收窄为 `mode==='full'`——仓库内 8 个 tech 模式任务夹本就不产 PRD，属既有守卫缺陷修正；full 模式约束未放松）。

### 4.4 结构判定

模块按蓝图抽取、装配点收敛为单行、无跨层状态复制、无应抽未抽的重复实现 → 架构一致性**通过**。

## 5. 缺陷与遗留（全部 P3，不阻断）

| 编号 | 级 | 项 | 内容 | 后续动作 |
| --- | --- | --- | --- | --- |
| QA-06 | P3 | 提交面 | 从仓库根直接跑 `CoATests.exe` 会在根目录生成 `Data/`、`WTF/` 夹具（gate 已用独立 CWD 隔离） | 建议 `.gitignore` 补根锚定 `/Data/`、`/WTF/`，或测试改写 `out/` |
| QA-07 | P3 | 测试基线（既有） | 2 例环境依赖失败（Dxvk 断言无 Vulkan、Streamline 读固定 `D:\WoW\...`） | 非本交付；门禁已列 `known_env_fails` |
| QA-08 | P3 | 架构（既有） | `GlobalsFClient.cpp:61`、`LuaDbc.cpp:111` 仍存 `luaL_error(L, std::string.c_str())` 同源写法 | 与 QA-02 同模式，本交付未触发 |
| QA-09 | P3 | 文档漂移 | 归属规则与 `TECHNICAL.md` 不一致 | 已在本报告 §4.3 记录理由（等价于回写） |
| QA-10 | P3 | craft 观察 | stock 页签栅格宽度、Track 配色、按钮 hover 未实测 | 人工目视 |

## 6. 人工补测清单（环境限制，非交付缺陷）

| 项 | 方法 |
| --- | --- |
| AC-5/6/7 双账号端到端 | 本地服务端 + A/B 两账号：邀请/接受/列表/私聊 + 服务端日志 |
| AC-13 限流现场 | B 连发 6 条私聊，确认第 6 条限流文案且不自动重发 |
| AC-7 隐藏与离线同形 | 一隐藏、一离线并列，确认两行除名字外无差异（截图人工判读） |
| AC-9/10 交互观感 | 100 好友滚动、hover/选中、Tab 顺序、Escape、备注 127 计数 |
| AC-30 stock 面板 | 启用后打开原生好友窗口核对 BN* 取数；禁用后恢复 |
| 布局遮挡 | 1024×768 与宽屏下 `RealIDPanel`(302×307) 与 Real ID 子页签位置 |

## 7. 交付边界

- 17 条未提交改动即本需求全部交付面；是否提交、何时提交由用户决定，且提交前 `git status --short` 应只含本需求文件（当前符合）。
- 未改 `NUM_MSG_TYPES`（仍 `0x51F`）、未改 `BattlenetUI_Scripts.cpp`、未改服务端与 32 位客户端。
- 本需求不引入团队新约定，未写 `docs/teamflow/memory.md`；任务夹建后不归档、不升版。

验收结论：✅ 通过
