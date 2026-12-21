# r28 · 进入游戏秒崩回归 — 验收报告

- 阶段：acceptance（产品经理 / 验收负责人）
- 分支 / 基线：`CoA64`，HEAD `ea9dd772` + 未提交工作树（13 修改文件 + `Tools/__tests__/r28_gxlog_noinline.test.mjs` + 本任务夹）
- 输入：`TECH-CHANGE.md`（技术变更单，69 行）、`QA-REPORT.md`（第 2 轮复验）、`docs/teamflow/memory.md`、实际磁盘源码与 `bin/Win/CoA64.exe`
- 性质：tech 驱动的缺陷返修，无新增功能 PRD / 功能 AC；本报告按 TECH-CHANGE §1/§6/§9 与用户原始目标（修掉进入游戏即崩，不回归 r25/r26/r27）逐项验收。

## 1. 验收结论摘要

离线可验证部分全部通过：根因已从「r27 读取降级」更正为「MSVC x64 `va_list`=`char*` 导致 `CGxDevice::Log` 重载误选」，修法（调用点 `static_cast<const char*>` 消歧 + 两个 `Log` 重载声明/定义 `__declspec(noinline)`）在源码与最终 exe 反汇编双层成立；同类 5 处已清扫；源测试与构建物门禁转绿且具备负例；r24/r25/r26/r27 旧门禁未回归。
唯一未闭合项是环境无法覆盖的**人工实机回填**：本验收不把离线证据写成「实机已修复」。因技改蓝图曾基于错误前提写下「HdSky 零 diff」，实际交付做了必要且已登记的结构性修正，不构成返工项。

## 2. 验收方独立复跑（本轮实跑，非转述 QA）

| # | 命令 / 检查 | 实测结果 | 判定 |
| --- | --- | --- | --- |
| V1 | 读取 `bin/Win/CoA64.exe` 长度 / mtime / SHA-256 | 20,504,576 B；2026-12-21 18:03:43；`3F40843A3BC0C0893CE868ADD452AC402BC8319A8804380240EA5DF1B84E587B` | 与 QA-REPORT 一致 |
| V2 | `node docs/teamflow/20261221-r28-r27-login-av-regression/scripts/check-r28-contract.mjs --self-test` | exit 0；6/6：内联 vsprintf、va_list 符号、va_list 地址、无关调用均被拒；外部 Log 符号/地址被接受 | PASS |
| V3 | `node docs/teamflow/20261221-r28-r27-login-av-regression/scripts/check-r28-contract.mjs` | exit 0；`LogSkyDiag` `0x140953890..0x1409539cf` 于 `0x1409539A7` `call ?Log@CGxDevice@@SAXPEBDZZ`（变参重载），区间无 `__stdio_common_vsprintf` | PASS |
| V4 | `node --test Tools/__tests__/r28_gxlog_noinline.test.mjs Tools/__tests__/r23_sky_fogfast_contract.test.mjs Tools/__tests__/r24_body_shape_contract.test.mjs` | exit 0；22/22 pass | PASS |
| V5 | `node --test "Tools/__tests__/*.test.mjs"` | exit 1；68/69；唯一红 `r22_sky_contract` 白名单，既有预期红 | PASS（无新增红） |
| V6 | `node Tools/comment_budget.mjs` | exit 0；OK，344 grandfathered files | PASS |
| V7 | `git diff --check` | exit 0 | PASS |
| V8 | `check-r26-contract.mjs` / `check-r25-contract.mjs` / `check-r27-contract.mjs` | 均 exit 0；r26 `RESULT: PASS`、r25 `RESULT: PASS`、r27 all checks passed | PASS |
| V9 | QA 探针 `qa-r28-overload-disasm.mjs` / `qa-r28-casts-disasm.mjs` / `qa-r28-overload-gate-probe.mjs` / `qa-r28-overload-sites.mjs` / `qa-r28-doc-sync.mjs` | 全部 exit 0；变参 Log 地址 `0x1400f05b0`、va_list Log `0x1400f0500`；全 exe 变参调用 59 处、va_list 调用仅 2 处且都在有意包装内 | PASS |
| V10 | 检视 `git diff` 源码改动面 | 两 `Log` 声明+定义 `noinline`；`HdSky.cpp:364` 第二参 `static_cast<const char*>(text)`；Vulkan/D3d9Ex/D3d 共 5 处 `static_cast<const char*>`；驱动文件其余为既有长注释压成 2 行（comment budget 连带）、无逻辑改动 | PASS |

## 3. 逐项验收（对齐 TECH-CHANGE 目标 / 交付项）

| 编号 | 验收项 | 证据 | 判定 |
| --- | --- | --- | --- |
| A-01 | 根因归属有可复算证据，排除 r27 | 首次 AV `RAX=R9=0x20313D796B536468` 即 `text` 前 8 字节 `hdSky=1 `；原始栈 `__stdio_common_vsprintf → LogSkyDiag(HdSky.cpp:364) → SkyBeginDraw`；`MissingFiles.txt` 无 `(from '` 行、读失败钩子零触发；`TECH-CHANGE.md` §2 与 `memory.md` 口径一致 | 通过 |
| A-02 | 修复真实消除重载误选，而非仅外联化 | 源码 `static_cast<const char*>(text)` 排除 `va_list`（`char*`）重载；exe 中 `LogSkyDiag` 直接调用变参重载 `?Log@CGxDevice@@SAXPEBDZZ`，不再调用 `SAXPEBDPEAD@Z`、不再内联 vsprintf（V3/V9） | 通过（离线） |
| A-03 | 共享日志入口锁死正确变参 ABI | `CGxDevice.h` 两声明与 `CGxDevice.cpp` 两定义均带 `__declspec(noinline)`；变参入口在独立帧 `mov [rsp+10h],rdx → lea rdx,[rsp+38h] → call va_list Log` 后转发；格式串、2 MiB 上限与写盘语义未变 | 通过（离线） |
| A-04 | 同类调用点清扫彻底 | 全源码裸 `char*` 两参调用 5→0；新增 exe 层扫描证实 5 处原调用点不再调用 va_list 重载；保留的 2 处 va_list 调用仅为 `CGxDevice::Log(…, va_list)` 内部转发与 `Gx.cpp` 包装，属有意分层非重复实现 | 通过 |
| A-05 | 回归门禁可防再犯 | r28 源测试锁定声明/定义注解、HdSky/HdFog 调用、r25/r26/r27 关键守卫与裸 `char*` 两参扫描；构建物门禁 `--self-test` 6/6 含 va_list 负例、正式只认变参重载符号/地址；r24/r25/r26 以精确白名单放行、其余 Gx/HD 仍禁止（r26 gate PASS） | 通过 |
| A-06 | 不回归既有目标 | r23/r24 相关单测 22/22；r26/r25/r27 门禁全部 PASS；全量 node 唯一红为 r22 既有预期红，无新增红；`git diff --check`/comment budget 通过 | 通过 |
| A-07 | 文档与记忆同步真实口径 | `TECH-CHANGE.md`、`memory.md` 已写重载决议根因、cast 修法与 5 处同类清理；`qa-r28-doc-sync.mjs` exit 0；人工待办已标注 | 通过 |
| A-08 | 改动面卫生 | 仅源码/测试/门禁/memory/comment_budget 修改 + r28 源测试与任务夹；无构建产物、缓存、IDE、密钥；未覆盖部署件（仅构建 `bin/Win/CoA64.exe`） | 通过 |
| A-09 | 实机：进入游戏无 `Fatal Exception`、`Errors/` 无新转储、`Error.txt` 0 B | 沙箱无 GPU / 账号 / 客户端数据，未执行 | 待人工实机验证 |
| A-10 | 实机：`Logs/gx.log` 出现 `hdSkyDiag state=compiling` 后 `state=ready ps=<hash>` 且 `hdFogDiag … sky=hdSky=1 state=ready` | 同上，未执行 | 待人工实机验证 |
| A-11 | 实机：`hdSky` 1→2→0→1 + 重登无崩溃且日志落盘；r27 回归路径与 HD 渲染目视无新异常 | 同上，未执行 | 待人工实机验证 |

## 4. 架构一致性（M3 质量门）

- **蓝图偏差及裁决**：注入的架构蓝图称「HdSky.cpp 只读零 diff、只改 CGxDevice 两文件」，其前提是「LTCG 内联变参转发导致 ABI 错乱」。dev 反汇编证明真正根因是重载决议（`char[640]` 被当 `va_list`），仅加 `noinline` 无法修复；因此增加 HdSky 一行 `static_cast` 并清扫 5 处同类调用点。该前提修正已登记于 TECH-CHANGE §2/§3/§8、memory 与 r23 测试/门禁同步，属于**蓝图前提被证据推翻后的必要修正**，不是架构漂移，不列返工项。
- **未重建 / 未抽取新模块**：修复仍停在唯一共享日志入口 `CGxDevice::Log`；两级重载（变参 → va_list）为既有有意分层，不是可删重复实现；未另造并行日志 API；HdFog 与 HdSky 仍共用 `SkyDiagText` 与同一 Log 入口；`SkyDiagText(char*, size_t)` 契约未变。
- **无 P1 架构缺陷**：旧门禁以精确负向豁免放行 r28 相关路径，未整体删除对 Gx/HD 的禁令（r26 gate 自测的 stray Gx 负例通过）。

## 5. 缺陷与遗留

- **开放缺陷**：无 P0/P1/P2。仅 1 项 P3 观察（非阻断）：`CGxDeviceD3d.cpp` / `CGxDeviceD3d9Ex.cpp` 注释压缩时两处单词从中折断行，建议下轮顺手合并，不影响编译/运行。
- **既有红（非 r28 引入）**：`r22_sky_contract.test.mjs` 白名单历史预期红；r23 门禁的 BASE `9b4abd9a` 差异本含 r24–r27 路径 + r22 预期红。
- **人工实机补测（条件，非代码返工）**：按 QA-REPORT §7 的 5 步执行；必填：① 用本轮 `CoA64.exe`（SHA-256 `3F40843A…E587B`，不覆盖已验收部署件）点「进入游戏」等 >30s，无 `Fatal Exception`、`Errors/` 无新转储、`Error.txt` 0 B；② `Logs/gx.log` 出现 `hdSkyDiag hdSky=1 state=compiling ps=none info=` 随后 `state=ready ps=<非 none hash>` 与 `hdFogDiag … sky=hdSky=1 state=ready`；③ `hdSky` 1→2→0→1 + 重登无崩溃、日志落盘；④ 可复现时抽查 r27 缺资源路径不弹致命框且 `MissingFiles.txt` 有 `资源名 (from '...')`；⑤ HD 天空/雾目视无新异常。回填前不得写成「实机已修复」。
- **交付流程**：工作树尚未提交，按 TECH-CHANGE §9 以逻辑项拆 commit 由 host 收口；本阶段不代改提交。

## 6. 结论

离线验收全部通过，证据链（含最终 exe 反汇编与全量调用点扫描）自洽且可复跑；无代码返工项。按「未验不写已修复」及前序 r26/r27 同口径，本单为**有条件通过**：条件 = 用户按 QA §7 完成人工实机回填（无新 AV、`gx.log` 出现 `hdSkyDiag state=ready`）。若实机仍崩则立即打回返修。

验收结论：⚠️ 有条件通过