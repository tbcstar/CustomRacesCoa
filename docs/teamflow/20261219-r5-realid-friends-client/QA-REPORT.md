# QA-REPORT · r5 RealID 好友客户端（复验 round 2）

- 任务夹：`docs/teamflow/20261219-r5-realid-friends-client/`（runId `tf-mxtx5fjn-8nezip`）
- 分支 `CoA64`，HEAD `61fcecb1`；工作区 17 项交付改动（未提交，`git status --porcelain` 仅本需求文件）
- 被测交付：C++ `CoA/Source/Modules/RealId/`（Protocol / State / Client）+ `CoA.cpp`/`Modules.h` 接线 + `CoA/Tests/*` + Lua `client/addons/CoARealID/`（Core/UI/Dialogs/Chat/Compat + toc）+ 静态契约 `Tools/__tests__/realid_contract.test.mjs`
- 环境：Windows，MSVC x64 Release（`out/build/x64-Release`），Node 22 + fengari（Lua 5.1 VM），Python 3。**无游戏登录会话、无双账号、无浏览器、无图像输入能力** → 第 8/9 节。

## 1. 结论先讲

**可验收**：上一轮 5 条缺陷（QA-01..QA-05）全部关闭，且均以**上轮原命令**复跑确认（不是替身检查）。本轮先补上了上轮完全没跑到的面——CoATests 全量基线（上轮崩在 `BugTracker_Result` 之前，RealId 42 例从未执行）——现全量 1100 例跑到尾、RealId 42 例全 ok、无堆破坏。30 条 AC 中 24 条有执行型证据，其余为双账号/目视项（第 8 节）。

仍开放 5 条 **P3 观察**（不阻断）：提交面夹具的 gitignore 缺口、2 条既有环境依赖单测、协议无请求 id 的理论歧义、既有 `luaL_error` 同源隐患、子页签视觉。无 P0/P1/P2。

## 2. 本轮做了什么

复验轮纪律：① 先复跑 `logs/teamflow/tf-mxtx5fjn-8nezip/scripts/` 里上轮/前轮留下的**全部** checker（本需求的回归契约），未新建替代脚本；② 只补上轮未覆盖的三个面——全量 CoATests 基线、构建新鲜度、提交面（git status/gitignore 覆盖）；③ 重算每条缺陷类命中数并与修复摘要核对。

## 3. 回归契约复跑（逐条命令 + 逐字结果）

| 检查器 | 命令 | 本轮结果 | 判据 |
| --- | --- | --- | --- |
| AC-24 归属探针（QA-01 原件） | `cmd /c logs\teamflow\tf-mxtx5fjn-8nezip\scripts\check-ac24-stale-wait.bat` | **exit 0**，`attributed=1 targetId=202 ... remaining waits=0 PASS` | 归属 202、无残留票据 |
| 协议 harness | `cmd /c logs\teamflow\tf-mxtx5fjn-8nezip\scripts\run-real-id-protocol-tests.bat` | exit 0，13 例 0 failed（gate `harness/protocol-tests: PASS exit=0`） | 全绿 |
| 状态 harness | `...\run-real-id-state-tests.bat` | exit 0，13 例 0 failed（gate `harness/state-tests: PASS`） | 全绿 |
| 接入 harness | `...\run-real-id-client-tests.bat` | exit 0，16 例 0 failed（gate `harness/client-tests: PASS`） | 全绿 |
| Lua 语法/toc | `node logs/teamflow/tf-mxtx5fjn-8nezip/scripts/check-t4-lua-syntax.mjs` | exit 0，**39 passed / 0 failed** | 全绿 |
| Lua 全交互（fengari+mock） | `node ...\check-t4-lua-flow.mjs` | exit 0，**149 passed / 0 failed** | 全绿 |
| AC-30 兼容层 | `node ...\check-compat-ac30.mjs` | exit 0，**86 runtime + 29 static** | 全绿 |
| 静态契约 | `node --test Tools/__tests__/realid_contract.test.mjs` | exit 0，**12/12** | 全绿 |
| Node 全量套件 | `node --test "Tools/__tests__/*.test.mjs"` | exit 0（gate `node-suite: PASS`；上轮唯一失败的 `delivery_contract` 已随交付更新通过） | 全绿 |
| Python 单测 | `python -m unittest discover -s Tools/coa/tests -t Tools/coa` | exit 0，32 tests OK（gate `python-unittest: PASS`） | 全绿 |
| 注释守卫 | `node Tools/comment_budget.mjs` | exit 0，353 基线无新增超限 | 全绿 |
| **C++ 全量基线**（本轮新增面） | `out/build/x64-Release/bin/CoATests.exe` | exit 2，**1100 tests / 2 failed / RealId 42 ok / 无 CRASH、无 0xC0000374** | 42 例 RealId 全 ok；2 例为既有环境依赖（QA-07） |
| 构建 | `cmd /c logs\teamflow\tf-mxtx5fjn-8nezip\scripts\build-wow.bat` | exit 0，产出 `bin/Win/CoA64.exe` | 链接成功 |
| 交付门禁（综合） | `node logs/teamflow/tf-mxtx5fjn-8nezip/scripts/check-t6-gate.mjs` | **exit 0，GATE VERDICT: PASS**（11 项：3 harness + 契约 + node + python + 注释 + coatests-full + git-status） | 全 PASS |

构建新鲜度：`bin/Win/CoA64.exe` SHA256 `B2A4193712EF0CD78071E4EC124898FA1DF99832423A873EF46DF1D87445B779`，mtime `2026-12-20 02:21:04` 晚于最后一个修复源 `CoA/Source/Modules/RealId/RealIdState.cpp` 的 `02:16:35`（开工时为 01:02:49，dev 修复轮未重建，本轮已重建）。

## 4. 缺陷复验对比（round-1 级 · 已全部关闭）

| 编号 | round-1 级 | 上轮证据 | 本轮原命令复跑 | 本轮结果 | 状态 |
| --- | --- | --- | --- | --- | --- |
| QA-01 | P2 | `check-ac24-stale-wait.bat` exit 1，`attributed=1 targetId=101 (expected 202)` | 同上命令 | exit 0，`attributed=1 targetId=202`、`remaining waits=0` | **已关闭** |
| QA-02 | P2 | `CoATests.exe` exit -1073740940（`0xC0000374`），停在 `BugTracker_Result` 之后 | 同上命令 | exit 2，1100 例跑到尾，`RealId` 42 ok，无 CRASH | **已关闭**（根因 `luaL_error` longjmp 穿过 `std::string` 帧已消除；退出码非 0 仅因 2 条既有环境失败，见 QA-07） |
| QA-03 | P3 | `check-t4-lua-syntax.mjs` exit 1（仍断言 Compat.lua 缺失） | 同上命令 | exit 0，39/0 | **已关闭** |
| QA-04 | P3 | `check-t6-gate.mjs` exit 1（白名单缺项 + 从不跑 CoATests） | 同上命令 | exit 0，GATE PASS 11 项，含真实 `coatests-full` | **已关闭**（期间曾因 QA-06 的根目录夹具出现 `git-status FAIL`，清理后恢复 PASS） |
| QA-05 | P3 | `UI.lua` 用 `SetID(4)` 硬编码第 4 页签 | 代码 + `check-t4-lua-flow.mjs` | `UI.tabId` 由现存页签推导后挂载，149/0 | **已关闭**（视觉栅格仍列人工目视，见 QA-10） |

命中数核对：QA-01 缺陷类（RESULTS 错配）由 1/1 命中降到 0/1；QA-02 崩溃由 1/1 降到 0/1；两者与 dev 修复摘要一致，无分歧。

## 5. AC 逐条判定（摘要）

- **PASS（执行型证据）**：AC-1（enabled=0 隐藏入口、除 HELLO 外不发 CMSG，`Core.lua` + flow 149）、AC-2（HELLO→FEATURE→LIST，6s 恰重发一次，State 单测）、AC-3（每会话一次、leaveWorld/重登重置）、AC-4（`Dialogs.lua` ownAccountId 只读、target 预填）、AC-5（按 presenceId 原位更新）、AC-6/7（离线仅 displayName+note；全插件 `隐身`/`最后在线` 0 命中）、AC-8（列表池与滚动 clamp）、AC-11（127 码点）、AC-12（`Core.lua` lastSeq 幂等）、AC-13/25（8 码文案表 + 失败行）、AC-14/16/17（code 3 保留邀请）、AC-15（按 inviteId 去重）、AC-18（撤邀请只影响该条）、AC-19（同值不发）、AC-20（默认焦点取消 + 双向移除文案）、AC-21（5s expired / 30s 淘汰）、AC-22（255 码点、空串不发）、AC-23（dir=1 才显示己方）、AC-26（无本地计时器、无自动重发）、AC-27（`[Real ID]` 前缀 + 独立 CMSG）、AC-28（禁用清缓存 + Compat 还原）、AC-29（协议单测 + `Logger::Warning`）、AC-30（86+29 断言）。
- **PASS（本轮关闭）**：**AC-24** —— 过期票据不再抢占活动票据；探针输出 `targetId=202`、`remaining waits=0`；`RealIdStateTest.cpp:551-591` 同时覆盖「迟到结果仍归属（唯一候选）」「live 优先」「全过期取最新」「30s 删除」。
- **需双账号/真机目视（不判失败）**：AC-2/5/6/7 端到端、AC-9 滚动手感、AC-10 鼠标命中与 hover、AC-13 限流现场、AC-17 邀请卡提示位置、AC-30 stock 面板取数 —— 第 8 节。

## 6. 缺陷表（仅列仍 OPEN）

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| QA-06 | P3 | 版本控制/提交面（`.gitignore`） | 1) 仓库根直接运行 `out/build/x64-Release/bin/CoATests.exe`（不经 gate 的 `coatests-cwd` 隔离）；2) `git status --porcelain` | 根目录运行测试不污染工作树，或夹具目录被忽略 | `RealmDataTest.cpp:18-34`、`GlobalsJTest.cpp:39-58`、`HotPatchTest` 在 CWD 写出 `Data\area-52*`、`WTF\Custom\*`、`WTF\Escaped.json`、`WTF\HotPatch.txt`；`git status` 由 17 条变 19 条（`?? Data/`、`?? WTF/`），gate `git-status` FAIL。本轮 QA 运行产生的夹具已清理（现 17 条），gate 自身用 `logs/.../coatests-cwd` 隔离 CWD，故为**手动路径**风险而非门禁失败 → P3 | 交付卫生 | `out/build/x64-Release/bin/CoATests.exe; git status --porcelain` | 后一条命令输出不含 `Data/` 与 `WTF/`（补 `.gitignore` 根锚定 `/Data/`、`/WTF/`，或测试改写到 `out/`） |
| QA-07 | P3 | 测试基线（既有，非本交付） | `out/build/x64-Release/bin/CoATests.exe` | 全量 exit 0 | exit 2，仅 2 例失败：`Dxvk_UnusableVulkanSkipsTheLoadAndLeavesHdOff`（`DxvkTest.cpp:92` 断言 `!Hd::Available()`，本机有 Vulkan 设备）、`Streamline_LoadsTheInterposerBesideDxvkAndWaitsForTheDevice`（`StreamlineTest.cpp:111` 读固定路径 `D:\WoW\Coa\x64\sl.interposer.dll`）。gate 已将两条列入 `known_env_fails` | 回归门禁可读性 | 同上 | 全量 exit 0（或两条改为环境可跳过） |
| QA-08 | P3 | 架构/健壮性（既有，同 QA-02 根因模式） | 静态扫描 `luaL_error(L, <std::string>.c_str())` | 抛错点不跨持有 `std::string` 的 C++ 帧（longjmp） | 仍有 2 处同源写法会被 `lua_pcall` 捕获时跳过析构：`CoA/Source/Modules/GlobalsFClient.cpp:61`、`CoA/Source/Modules/LuaDbc.cpp:111`；本交付未触发（全量套件已跑到尾），属既有模块隐患 | 不影响本需求 AC | `grep -n "luaL_error(L, msg.c_str())\|luaL_error(L, message.c_str())" CoA/Source/Modules/GlobalsFClient.cpp CoA/Source/Modules/LuaDbc.cpp` | 0 命中或已改为返回码后统一抛错 |
| QA-09 | P3 | 架构/协议歧义（`RealIdState.cpp:164-199`） | 设计 `TECHNICAL.md:186` 原规则为「过期票据仍按 FIFO 参与归属」；实现改为「最早未过期票优先，全过期取最新并清掉被跨过的同类票」 | 归属规则与设计文档一致 | 规则已反转（为修 AC-24 实测错配）。服务端取证：`RealIdFriends.cpp:605-608` whisper 含 `\|0`/校验失败时**静默 return（无 RESULT 无回显）**，`:413`/`:620-633`/`:636-640` 的 RESULT 均同步发出 → 迟于 5s 的结果只可能来自 >5s 网络停顿，故新规则更贴合真实行为；理论错配（过期票 + 新活动票并存时迟到结果归新票）仍属协议无请求 id 的固有上限 | AC-24 | `-`（无稳定复现手段：服务端立即出结果） | 文档与实现一致（建议 TECHNICAL.md 补记该规则反转及理由） |
| QA-10 | P3 | craft 观察（`client/addons/CoARealID/UI.lua`） | 打开好友窗口 → Real ID 子页签 | 与 stock 页签同高同行、不溢出、hover/选中态可辨 | 页签 id 已由现存页签推导（QA-05 关闭），但 stock 好友窗口页签栅格宽度、Track 模板配色、按钮 hover 观感未实测 | AC-1、AC-10 | `-` | 真机目视（第 8 节） |

未发现 P0/P1/P2 阻断缺陷。

## 7. 架构核查（M3 · 静态 + 执行）

- **蓝图落地**：`RealIdProtocol`（纯函数，5 结构体/8 Decode/6 Send，opcode 唯一事实源）、`RealIdState`（唯一权威 Store，`AttributeResult` 单点归属、5s/30s/6s 计时）、`RealIdClient`（薄胶水，`Init()` 收敛 8 入站 + 3 事件 + 10 native + 3 生命周期钩子）、`CoARealID`（只渲染 `GetState()`，无 SavedVariables、无第二套状态）。`CoA.cpp` 与 `Modules.h` 各 1 行接线，未重建既有结构。
- **无重复实现**：文案只在 `Core.lua`，码点算法只在 `RealIdProtocol.cpp`（Lua 经 native 复用），归属只在 `Store::AttributeResult`；Compat 为 16 个 stock 全局的薄转发，无状态。
- **接口一致性（静态）**：Lua `COMPAT_GLOBALS` 与 `UI/Dialogs/Chat` 调用的 10 个 `CoARealID.*` native 名与 `RealIdClient.cpp` 的 `COA_NATIVE("CoARealID",…)` 逐字一致；三事件名 `COA_REALID_STATE/RESULT/WHISPER` 两端一致；`GetState` 发布字段 ⊇ Lua 读取字段（契约测试覆盖），未发现死链调用。
- **偏差（已记录，非缺陷）**：① opcode 实为 **14** 个（6 CMSG + 8 SMSG），蓝图/技术文档「16 个」是误计，契约测试按 14 断言 → 建议 ACCEPTANCE 表述写明 14；② QA-09 的归属规则反转，建议 TECHNICAL.md 回写。
- **共享模块改动核查**：`CANatives.cpp`（QA-02 根因）改动两遍质量解析路径，改为「返回码 + 无局部对象处抛错」，错误文案与返回语义未变，属等价修复；`TestMain.cpp` 增加 `SetUnhandledExceptionFilter` 指名崩溃用例，不影响用例语义。

## 8. 人工补测清单（环境限制，非交付缺陷）

| 验收项 | 方法 | 工具 |
| --- | --- | --- |
| AC-2/5/6/7 双账号端到端 | 本地服务端 + A/B 两账号：A 发邀请、B 接受，观察列表/邀请/私聊与 `SOAP`/日志 | 游戏客户端 + 服务端日志 |
| AC-13 限流现场 | B 连发 6 条私聊，确认第 6 条显示限流文案且不自动重发 | 客户端 |
| AC-7 隐藏与离线同形 | 一个隐藏、一个离线并列，确认两行除名字外无差异 | 客户端截图（人工判读） |
| AC-9/10/11/20 交互观感 | 100 好友滚动、按钮 hover、Tab 顺序、Escape 关闭、备注 127 计数即时刷新、页签栅格/配色（QA-10） | 客户端 |
| AC-30 stock 好友面板 | 启用后打开原生好友窗口核对 BN* 取数；禁用后恢复 | 客户端 |
| 布局遮挡 | 1024×768 与宽屏下 `RealIDPanel`(302×307) 与第 4 页签位置 | 客户端截图（人工判读） |

## 9. 环境限制（非交付缺陷）

1. 浏览器不可启动（沙箱令牌缺 `PROCESS_SET_INFORMATION`/`PROCESS_SUSPEND_RESUME`，Chromium crashpad 必挂）→ 改用 fengari Lua VM + WoW API mock 驱动真实插件代码（149+86+29 断言）。
2. 当前模型无图像输入 → 不截图判读，布局/遮挡/配色一律进人工补测清单。
3. 无游戏登录会话与第二账号 → C++ 侧走单测 + 独立探针，端到端交互留人工。

## 10. 证据文件

- 探针：`logs/teamflow/tf-mxtx5fjn-8nezip/scripts/realid_ac24_stale_wait.cpp` + `check-ac24-stale-wait.bat`；综合门禁 `check-t6-gate.mjs`
- 交付自带 checker：`check-t4-lua-flow.mjs`、`check-t4-lua-syntax.mjs`、`check-compat-ac30.mjs`、三套 C++ harness BAT
- 服务端取证：`D:/DSH-source/azerothcore-wotlk-coa/src/server/coa/RealIdFriends.cpp:413/605-608/620-640`
- 本报告即本阶段唯一交付物；未在项目根新增任何脚本，`logs/teamflow/` 由宿主归档。