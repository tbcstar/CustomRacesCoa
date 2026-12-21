# r29 地形/建筑不显示修复 — QA 复验报告

- 任务夹：`docs/teamflow/20261221-r29-r28-terrain-missing-fix/`
- 阶段：qa（功能复验 + 轻量架构 / 接口一致性检查）；分支 `CoA64`，基线 HEAD `a2d19c79` + 未提交工作树
- 环境：Windows x64，MSVC 14.52.37025（dumpbin 14.52.37032），Node v22，CMake `out/build/x64-Release`，Python unittest
- 被验产物：`bin/Win/CoA64.exe`，20,504,576 B，mtime 2026-12-21 18:26:41，SHA-256 `EEB096BB1F0F28C3DB845ACB36A5B62861E60FFEC5997C1D3BD21DF2D17CA893`；本轮增量构建 exit 0 且未重链，哈希不变。未部署到客户端。
- **结论：离线复验通过，可提交验收** —— 未发现 P0/P1/P2 开放缺陷；仅 1 项 P3 文档同步观察。**实机尚未回填，不得写成「已修复」**，人工验收见 §6。

## 1. 范围与方法

验收 r29 技术变更单：`CMapArea::ProcessIffChunks` 的 ADT MVER 令牌由字符串 `memcmp(&version->m_token, "MVER", 4)` 改为数值 `version->m_token != 0x4D564552u`，且 r26/r27/r28 护栏保持。除门禁/源码/单测外，本轮新增三项独立取证：① 用 MSVC 编译**从 `MapArea.cpp:338` 实际抽取的条件表达式**，对真实 ADT 字节运行；② 核对回归测试内嵌 148 字节夹具与真实 `Kalimdor_19_12.adt` 前 148 字节逐字节相等；③ 对最终 `CoA64.exe` 反汇编，确认构建物中真实存在 `cmp dword ptr [rcx],4D564552h`。

## 2. 用例与结果（全部实跑）

| 编号 | 检查 | 命令 | 退出码 / 实测摘要 | 判定 |
| --- | --- | --- | --- | --- |
| C1 | 增量构建 | `cmd /c 'call "...vcvars64.bat" >nul && cmake --build out/build/x64-Release --target Wow'` | exit 0，无重链；exe SHA-256 与 mtime 不变 | PASS |
| C2 | r29 真实字节回归 | `node --test Tools/__tests__/r29_terrain_mver_contract.test.mjs` | exit 0，3/3 | PASS |
| C3 | r29 门禁自证 | `node docs/teamflow/20261221-r29-r28-terrain-missing-fix/scripts/check-r29-contract.mjs --self-test` | exit 0，17 项（1 正例 + 16 反例均按设计） | PASS |
| C4 | r29 门禁正式 | `node docs/teamflow/20261221-r29-r28-terrain-missing-fix/scripts/check-r29-contract.mjs` | exit 0，4/4（数值 MVER/顺序、护栏、夹具内容、改动面） | PASS |
| C5 | 真条件编译执行 | `node logs/teamflow/tf-mxx4edeo-pt4hnt/scripts/qa-r29-predicate-probe.mjs` | exit 0，fails=0：真实头 460992 接受、need=84 接受、83 拒绝、ASCII `MVER` 拒绝、零缓冲拒绝、空指针拒绝 | PASS |
| C6 | 夹具与真实 ADT 一致 | `node logs/teamflow/tf-mxx4edeo-pt4hnt/scripts/qa-r29-fixture-check.mjs` | exit 0，fixture=148 B 与真实 460992 B 文件前缀逐字节相等；token=0x4D564552、size=4、version=18、首 4 字节 `REVM` | PASS |
| C7 | 构建物令牌取证 | `node logs/teamflow/tf-mxx4edeo-pt4hnt/scripts/qa-r29-exe-token.mjs` | exit 0，反汇编 3,401,815 行：`?AsyncCallback@CMapArea@@SAXPEAX@Z` 内 `0x1409CAC7B: cmp dword ptr [rcx],4D564552h`（ProcessIffChunks 被内联），邻近无 memcmp 调用 | PASS |
| C8 | r27 门禁 + 自证 | `node docs/teamflow/20261221-r27-mpq-read-nonfatal/scripts/check-r27-contract.mjs [--self-test]` | exit 0，`all checks passed` | PASS |
| C9 | r26 门禁 + 自证 | `node docs/teamflow/20261221-r26-hairtex-nullguard/scripts/check-r26-contract.mjs [--self-test]` | exit 0 | PASS |
| C10 | r28 门禁 + 自证 | `node docs/teamflow/20261221-r28-r27-login-av-regression/scripts/check-r28-contract.mjs [--self-test]` | exit 0，`contract PASSED`；self-test 6 项 | PASS |
| C11 | r25 门禁 | `node docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-contract.mjs` | exit 0，`RESULT: PASS`（header deps 0 unexplained） | PASS |
| C12 | r23 旧门禁 | `node docs/teamflow/20261221-r23-hd-sky-fogfast-rework/scripts/check-r23-contract.mjs` | exit 1，33 passed / 1 failed；唯一失败为既有 r22 白名单预期红（`not ok 26`），whitelist 检查已通过 | 既有红，非新增 |
| C13 | r28 + r24 测试 | `node --test Tools/__tests__/r28_gxlog_noinline.test.mjs Tools/__tests__/r24_body_shape_contract.test.mjs` | exit 0，15/15 | PASS |
| C14 | Python 单测 | `python -m unittest discover -s Tools/coa/tests -t Tools/coa` | exit 0，83/83 | PASS |
| C15 | 全量 node 测试 | `node --test "Tools/__tests__/*.test.mjs"` | exit 1，71/72；唯一失败为回归地板 `r22_sky_contract.test.mjs` 白名单（既有，非新增） | 既有红，非新增 |
| C16 | 注释预算 | `node Tools/comment_budget.mjs` | exit 0，OK 344 grandfathered files | PASS |
| C17 | 空白错误 | `git diff --check` | exit 0（仅 LF/CRLF 提示） | PASS |
| C18 | 提交面卫生 | `git status --porcelain` | 仅 7 个修改文件 + r29 新测试 + r29 任务夹；无构建产物、依赖、缓存、IDE/密钥文件 | PASS |

## 3. 根因与最终产物证据

1. 真实数据：`Kalimdor_19_12.adt` 前 20 字节 = `5245564d 04000000 12000000 5244484d 40000000` → 盘上 `REVM`，小端 uint32 = `0x4D564552`，size=4，version=18，`need = 8*2 + 4 + 64 = 84`。旧 `memcmp` 按 ASCII 比较恒不为 0，每块合法瓦片被判空，故 chunks=0。
2. 修复位于 `WoW/Source/WorldClient/MapArea.cpp:338`，仅一行：`if (!version || version->m_token != 0x4D564552u || static_cast<int64_t>(this->m_fileSize) < need) {`；失败分支清空 `m_header/m_chunkInfo/m_doodadDefCount/m_mapObjDefCount` 原样。`!version` → 令牌 → 长度的短路顺序保留，后续 `m_header/m_chunkInfo` 赋值均在其后。
3. C5 编译真实条件后：真实 ADT 字节 + `m_fileSize=460992` 被接受，全零缓冲/空指针/长度 83/ASCII `MVER` 被拒绝。C7 表明最终 exe 留下的是数值比较指令而非 memcmp 调用。
4. 源码全仓（`git grep MVER`）已无 `MapChunk` 之外的字符串 `MVER` 比较；r26/r27/r28 护栏文本由 r29 门禁与各自旧门禁双重确认。

## 4. 架构与接口一致性检查

- **蓝图符合性**：变更严格落在 `CMapArea::ProcessIffChunks` 既有 IFF 解析边界，未抽出通用解析器、未改 `MapArea.h` / `Map.cpp` / `MapChunk.cpp` / `Types.h`，无新增模块或接口；`MapArea.h`、`Map.cpp` 等零 diff。符合架构蓝图。
- **接口一致性**：唯一新增语义是读取既有 `SIffChunk::m_token`（`WoW/Source/WorldClient/Types.h:102` 为 `uint32_t`）与无符号 32 位常量比较，无跨模块新调用、无签名/参数形状变化；门禁与测试所断言的常量与真实字节一致（C6）。
- **无重复实现 / 结构破坏**：数值常量在源码、测试、门禁、旧门禁断言中镜像属有意锁定；唯一事实源是真实 ADT 头字节且已证一致。未发现 P1 架构缺陷。
- 观察：r23 旧门禁白名单追加了 r24–r29 的精确任务夹前缀与精确产品文件（非通配），使既有处于红态的白名单检查恢复通过；其唯一剩余失败为 r22 既有红。该文件位于 r29 门禁 `ALLOW_EXACT` 内，属预授权闭包路径。

## 5. 缺陷表

未发现 P0/P1/P2 开放缺陷。仅 1 项 P3 文档同步观察（不阻断验收）：

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| R29-QA-01 | P3 | 交付文档同步 | 对照 `git status --porcelain` 与 `TECH-CHANGE.md` §3 变更面表、`r29-t4-selfcheck.md` 的 r23 说明 | 变更面表列出实际被改的 `check-r23-contract.mjs` | 表与 T4 自检未列该文件，但工作树已修改其白名单且 r29 门禁已放行 | 文档一致性（非功能） | - | - |

## 6. 人工补测清单（环境限制，非交付缺陷）

QA 沙箱无法启动游戏客户端（需真实 GPU、账号、客户端数据），以下几项均标 **待人工实机验证**，未验前不得写「已修复」：

1. **实机显示**：仅将本轮 `bin/Win/CoA64.exe`（路径/mtime/SHA-256 见文首）复制到 `D:\Game\ascension-live - 副本` 并启动进游戏（不覆盖已验收部署件；先备份）；看力量谷建筑、幽影谷地形/树，截屏对照 r21 基线。工具：客户端 + 截图。
2. **WorldPerf 计数**：查看 `Logs/WorldPerf.log` 的 10s 行，`terrain chunks`、`doodads`、`building groups drawn` 应 >0，`terrain checks` >0。工具：文本查看 / Select-String。
3. **不崩且日志干净**：`Error.txt` 0 B、`gx.log` 无新 `[warn]/[error]`、无新 crash dump；r28 的免崩路径保持。工具：客户端日志目录。
4. **r26/r27/r28 实机回归**：外观切换、已知缺资源路径不弹致命框且 `MissingFiles.txt` 有资源名 + `(from '`、HD 天空/雾无新异常。工具：客户端 + 日志。
5. **覆盖图块抽验**：若使用 `TakeAdtOverride` 等非标准 / 覆盖 ADT，需确认其同样以反序 `MVER` 开头（技术变更单风险 1）。

## 7. 结论

- 离线复验通过：单行根因修复正确并已证明落在最终构建物中；r29 新回归 3/3、门禁正式 4/4 与自证 17 项全部通过；r25/r26/r27/r28 门禁与相关单测全绿；Python 83/83；全量 node 唯一失败与 r23 门禁唯一失败均为既有 r22/r22-whitelist 预期红，无新增失败。
- 无 P0/P1/P2 开放缺陷，仅 1 项 P3 文档观察。**可提交验收**；最终是否「已修复」以用户实机回填结果为准（§6）。