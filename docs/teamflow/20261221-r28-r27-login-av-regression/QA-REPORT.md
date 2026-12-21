# r28 · 登录秒崩回归 — QA 复验报告（第 2 轮）

- 任务夹：`docs/teamflow/20261221-r28-r27-login-av-regression/`
- 阶段：qa（打回修复后的复验；功能 + 轻量架构 / 接口一致性检查）
- 分支 / 基线：`CoA64`，HEAD `ea9dd772` + 未提交工作树（13 修改文件 + r28 源测试 + 任务夹）；未提交属正常。
- 环境：Windows x64，MSVC 14.52.37025（dumpbin 14.52.37032），Node v22.18.0，CMake `out/build/x64-Release`。
- 被测产物：`bin/Win/CoA64.exe`，20,504,576 B，mtime 2026-12-21 18:03:43，SHA-256 `3F40843A3BC0C0893CE868ADD452AC402BC8319A8804380240EA5DF1B84E587B`（本轮增量构建 exit 0，未重链，哈希不变）。未部署到客户端。
- **结论：离线复验通过，可提交验收** —— 上一轮 4 项 P2 按各自 Check command 全部关闭；无 P0/P1/P2 开放缺陷；仅 1 项 P3 注释折行瑕疵。**实机未回填，不得写成「已修复」**；实机验收见 §7。

## 1. 复验范围与方法

以当前磁盘工作树 + 该工作树构建的 `CoA64.exe` 为准。先逐条重跑上一轮留在 `logs/teamflow/tf-mxx36ewr-h7rhzw/scripts/` 的检查器与四个缺陷的 Check command（原命令，未等价替换），再补 1 个上轮未覆盖的新面：**构建产物中全部 `va_list` Log 调用点扫描**（验证 5 处 cast 在 exe 中真的不再绑错重载，而不只源码扫描）。QA 未改任何源码。

本轮修复面：`CGxDevice.h/.cpp`（两个 Log 声明+定义 `__declspec(noinline)`）；`HdSky.cpp:364` 第二参 `static_cast<const char*>(text)`；`CGxDeviceVulkan.cpp:102`、`CGxDeviceD3d9Ex.cpp:3164,3491`、`CGxDeviceD3d.cpp:3192,3544` 同样加 cast（并对 3 个驱动 cpp 的既有长注释做 2 行压缩）；r28 源测试新增全仓裸 `char*` 两参调用扫描；r23 测试/门禁同步新调用行；r25/r26 新增精确 `R28_FACE`；`comment_budget.json` 347→344；`memory.md`/`TECH-CHANGE.md` 已改为真实根因口径。

## 2. 根因与最终 exe 证据

1. MSVC x64 `va_list` 即 `char*`：`Log("hdSkyDiag %s\n", text)` 中 `char[640]` 衰变为 `char*` 后静默选中 `Log(const char*, va_list)`（`?Log@CGxDevice@@SAXPEBDPEAD@Z`），`__stdio_common_vsprintf` 把 `text` 的字节当 va_list 取参 → 首次 AV；LTCG 内联只让故障暴露，`noinline` 本身不改变重载绑定。
2. 修法：调用点 `static_cast<const char*>` 排除 va_list 重载 → 选中变参重载 `?Log@CGxDevice@@SAXPEBDZZ`；两个重载声明+定义 `noinline` 保证转发外联，va_list 由变参函数帧正确构造。
3. 最终 exe（`qa-r28-overload-disasm.mjs` exit 0）：`LogSkyDiag` `0x140953890..0x1409539cf` 于 `0x1409539A7` `call ?Log@CGxDevice@@SAXPEBDZZ`，区间无 `__stdio_common_vsprintf`、无 `SAXPEBDPEAD@Z`；变参 Log `0x1400f05b0` 把 rdx 溢写到 va_list 槽后转发 `SAXPEBDPEAD@Z`；va_list Log `0x1400f0500` 独占 `__stdio_common_vsprintf`。
4. 新增全 exe 调用点扫描（`qa-r28-casts-disasm.mjs` exit 0）：整份 `CoA64.exe` 反汇编中 `call ?Log@CGxDevice@@SAXPEBDZZ` 共 **59** 处；`call ?Log@CGxDevice@@SAXPEBDPEAD@Z` 共 **2** 处，分别在 `?Log@CGxDevice@@SAXPEBDZZ`（变参转发）与 `?GxLog@@YAXPEBDZZ`（Gx.cpp 包装）内部——均为有意保留的显式 va_list 转发。即 5 处原裸 `char*` 调用点（Vulkan 1、D3d9Ex 2、D3d 2）在最终产物中已不再调用 va_list 重载。

## 3. 复验用例与结果

| 用例 | 检查命令 | 退出码 / 实测输出 | 判定 |
| --- | --- | --- | --- |
| T1 | `cmd /c logs\teamflow\tf-mxx36ewr-h7rhzw\scripts\qa-r28-build-wow.bat` | exit 0，增量无重编；exe 哈希 `3F40843A…E587B` 不变 | PASS |
| T2 | `node docs/teamflow/20261221-r28-r27-login-av-regression/scripts/check-r28-contract.mjs --self-test` | exit 0，6/6（含 va_list 符号/地址负例） | PASS |
| T3 | `node docs/teamflow/20261221-r28-r27-login-av-regression/scripts/check-r28-contract.mjs` | exit 0，5/5；LogSkyDiag 区间唯一外联 call 为 `SAXPEBDZZ` | PASS |
| T4 | `node logs/teamflow/tf-mxx36ewr-h7rhzw/scripts/qa-r28-overload-disasm.mjs` | exit 0，见 §2.3 | PASS |
| T5 | `node logs/teamflow/tf-mxx36ewr-h7rhzw/scripts/qa-r28-casts-disasm.mjs`（本轮新增面） | exit 0，varargs 59 / va_list 2，均在两个有意包装内 | PASS |
| T6 | `node --test Tools/__tests__/r28_gxlog_noinline.test.mjs Tools/__tests__/r23_sky_fogfast_contract.test.mjs Tools/__tests__/r24_body_shape_contract.test.mjs` | exit 0，22/22 | PASS |
| T7 | `node --test "Tools/__tests__/*.test.mjs"` | exit 1，68/69；唯一红 `r22_sky_contract` 白名单为既有预期红，无新增红 | PASS（既有红） |
| T8 | `node docs/teamflow/20261221-r26-hairtex-nullguard/scripts/check-r26-contract.mjs` | exit 0，`RESULT: PASS`；self-test 11 PASS（含 stray Gx file still banned / r28 face accepted） | PASS |
| T9 | `node docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-contract.mjs` | exit 0，`RESULT: PASS` | PASS |
| T10 | `node docs/teamflow/20261221-r27-mpq-read-nonfatal/scripts/check-r27-contract.mjs` | exit 0，all checks passed | PASS |
| T11 | `node docs/teamflow/20261221-r23-hd-sky-fogfast-rework/scripts/check-r23-contract.mjs` | exit 1，32 passed / 2 failed：whitelist（BASE `9b4abd9a` 差异本就含 r24–r27 路径）+ r22 预期红；与上一轮同，非 r28 新增 | 既有红 |
| T12 | `node --test Tools/__tests__/comment_budget_diff.test.mjs Tools/__tests__/comment_budget.test.mjs` + `node Tools/comment_budget.mjs` | exit 0，4/4；OK，344 grandfathered files | PASS |
| T13 | `git diff --check` | exit 0 | PASS |
| T14 | `git status --porcelain` 卫生 | 仅 13 个源码/测试/门禁/memory 修改 + r28 源测试与任务夹；无构建产物、缓存、依赖目录、IDE/密钥文件 | PASS |
| T15 | `node logs/teamflow/tf-mxx36ewr-h7rhzw/scripts/qa-r28-overload-gate-probe.mjs` | exit 0，`PASS: gate accepts varargs overload and rejects va_list overload` | PASS |
| T16 | `node logs/teamflow/tf-mxx36ewr-h7rhzw/scripts/qa-r28-overload-sites.mjs` | exit 0，`PASS: no non-cast two-argument CGxDevice::Log call site`（5 → 0） | PASS |
| T17 | `node logs/teamflow/tf-mxx36ewr-h7rhzw/scripts/qa-r28-doc-sync.mjs` | exit 0，PASS | PASS |

## 4. 上一轮缺陷逐项复验（比较表，非开放缺陷）

| 上轮编号 | round-2 级（上轮） | 功能模块 | 复验结论 | 证据（原 Check command 复跑） |
| --- | --- | --- | --- | --- |
| R28-QA-01 | P2 | 构建物门禁 | **已关闭** | T15 exit 0（上轮 exit 1）；T2 self-test 6/6 增 va_list 符号/地址负例；T3 正式 5/5 只认 `SAXPEBDZZ` |
| R28-QA-02 | P2 | r26 旧门禁 | **已关闭** | T8 exit 0 `RESULT: PASS`（上轮 exit 1，2 FAIL）；self-test 证明 stray Gx 文件仍被禁令拒绝、仅 r28 精确面放行 |
| R28-QA-03 | P2 | 文档一致性 | **已关闭** | T17 exit 0（上轮 exit 1）；`TECH-CHANGE.md`/`memory.md` 写明重载决议根因、static_cast 修法、5 处同类清理与实际改动面；memory 同主题行已替换并追加 r28 人工实机待办 |
| R28-QA-04 | P2 | Gx 日志入口（同类风险） | **已关闭** | T16 exit 0，5 处均加 `static_cast<const char*>`（5→0）；r28 源测试 T6 扫描门禁通过；新增 T5 在 exe 层证实 5 处不再调用 va_list 重载 |

## 5. 缺陷表（仅仍开放项）

无 P0/P1/P2 开放缺陷。仅 1 项 P3 观察：

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| R28-QA-05 | P3 | Gx 驱动注释（整洁度观察） | 查看 `Engine/Source/Gx/CGxDeviceD3d/CGxDeviceD3d.cpp:1021-1022`、`Engine/Source/Gx/CGxDeviceD3d9Ex/CGxDeviceD3d9Ex.cpp:1007-1008` | 注释压缩为 2 行时单词完整 | 单词被从中间折行：行尾 `stretched ove` / 下一行 `r the rect…` | TECH-CHANGE §4 注释预算；不影响编译/运行 | - | 建议下轮顺手把 `ove`/`r` 合并回单词；不阻断验收 |

## 6. 轻量架构与接口一致性检查

- **蓝图偏差（已说明，不判缺陷）**：蓝图原写「HdSky.cpp 只读零 diff、只改 CGxDevice 两文件」。dev 在实现时发现原根因前提（内联变参转发）不成立，实际改为 HdSky 调用点 `static_cast` + 两重载 noinline，并清理 5 处同类调用点。该偏差已在 `TECH-CHANGE.md`、`memory.md` 与 r23 测试/门禁中同步，属于修正蓝图错误前提的必要改动。
- **未重建/未抽取新模块**：共享日志入口仍唯一（`CGxDevice` 的变参 Log → va_list Log 两级转发，是有意分层，不是重复实现）；没有新增并行日志 API，HdFog 共用 `SkyDiagText` 与同一 Log 入口；r24/r25/r26 以精确 `R28_FACE` 负向豁免放行，其余 Gx/HD 禁令保留（T8 self-test 的 stray Gx file 负例通过）。
- **接口一致性**：`CGxDevice.h` 两声明 `static __declspec(noinline) void Log(const char* format, ...)` 与 `static __declspec(noinline) void Log(const char* format, va_list args)`，定义侧同样带 `__declspec(noinline)`；调用点实参 `const char*` 与变参重载签名匹配；`SkyDiagText(char*, size_t)` 契约未变。T1 构建 exit 0 + T4/T5 反汇编证实调用落在变参重载而非 va_list 重载。
- 未发现 P1 架构缺陷（模块归属、抽象边界、重复实现、既有结构均正常）。

## 7. 人工补测清单（环境限制，非交付缺陷）

QA 沙箱无法启动游戏客户端（需真实 GPU / 客户端数据 / 账号），以下均标「待人工实机验证」，**不得据离线反汇编与门禁写成实机已修复**：

1. 用本轮 `CoA64.exe`（路径/mtime/SHA-256 见文首，不覆盖已验收部署件）启动并点「进入游戏」，等角色出现 >30s：无 `Fatal Exception`（0xC0000005），`Errors/` 无新转储，`Error.txt` 0 B。工具：客户端 + 截图。
2. 退出后查 `Logs/gx.log`：出现 `hdSkyDiag hdSky=1 state=compiling ps=none info=`，随后 `state=ready ps=<非 none 16 位 hash>`，`hdFogDiag … sky=hdSky=1 state=ready…`；不再在格式化阶段崩。工具：文本编辑器 / Select-String。
3. `hdSky` 1→2→0→1 切换并重登一次：日志状态变化仍落盘、无崩溃、退出确认 flush。工具：聊天栏 cvar + gx.log。
4. r27 回归路径（若本机可复现）：四机器人排本 / 已知缺失资源 → 不弹致命框，`MissingFiles.txt` 有 `资源名 (from '...')`。工具：客户端 + MissingFiles.txt。
5. 渲染回归目视：HD 天空/雾（fog/ref 切换）无新异常、无新卡顿。

## 8. 结论

- 上一轮 4 项 P2（门禁盲区、r26 门禁红、文档口径、5 处同类残留）均已按原 Check command 复验关闭；无 P0/P1/P2 开放缺陷，仅 1 项 P3 注释折行观察。
- 离线证据链完整：源码契约 + r28 构建物反汇编 + 全 exe 调用点扫描 + 22/22 相关单测；全量 node 唯一失败与 r23 门禁 2 项均为既有红，无新增。
- **可提交验收**；验收结论须写明「离线验证通过、实机验证待人工回填」，未验不得写已修复。