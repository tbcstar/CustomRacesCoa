# r29 · r28 之后地形/建筑不显示 — 验收报告

- 阶段：acceptance（产品经理 / 验收负责人）
- 分支 / 基线：`CoA64`，HEAD `a2d19c79` + 未提交工作树（7 个修改文件 + r29 新测试 + 本任务夹）
- 输入：注入的 PRD 摘要（本任务夹无独立 PRD.md）、`TECH-CHANGE.md`、`QA-REPORT.md`、`docs/teamflow/memory.md`、磁盘源码与 `bin/Win/CoA64.exe`
- 性质：tech 驱动的缺陷返修，无新增用户 AC；本报告按 `TECH-CHANGE.md` §1/§6/§9 与用户原始目标（地形/建筑恢复显示，不回归 r26/r27/r28）逐项验收。

## 1. 结论摘要

离线可验收部分全部通过：唯一根因（r27 在 `WoW/Source/WorldClient/MapArea.cpp:338` 用 `memcmp` 按字符序比较反序落盘的 `MVER` 令牌）已按架构蓝图在既有 IFF 解析边界内改为数值比较 `version->m_token != 0x4D564552u`；新回归/门禁具备正反例，r24–r28 白名单与旧门禁同步，最终 exe 中经反汇编确认存在数值比较指令。无 P0/P1/P2 缺陷，无架构返工项。
**唯一未闭合条件 = 人工实机回填**：本阶段不能启动真实客户端，不得把离线证据写成「已修复」。因此按前序 r28 同口径给出「⚠️ 有条件通过」。

## 2. 验收方独立复跑（本轮实跑，非转述 QA）

| # | 命令 / 检查 | 实测结果 | 判定 |
| --- | --- | --- | --- |
| V1 | `Get-Item` / `Get-FileHash bin/Win/CoA64.exe` | 20,504,576 B；2026-12-21 18:26:41；`EEB096BB1F0F28C3DB845ACB36A5B62861E60FFEC5997C1D3BD21DF2D17CA893`，与 QA-REPORT 一致 | 通过 |
| V2 | `node docs/teamflow/20261221-r29-r28-terrain-missing-fix/scripts/check-r29-contract.mjs` | exit 0；4/4（数值 MVER/顺序、r26/r27/r28 护栏、真实字节回归内容、改动白名单） | PASS |
| V3 | 同上 `--self-test` | exit 0；17 项（1 正例接受 + 16 反例按设计拒绝） | PASS |
| V4 | `node --test Tools/__tests__/r29_terrain_mver_contract.test.mjs` | exit 0；3/3 | PASS |
| V5 | `check-r27` / `check-r26` / `check-r28` / `check-r25` 正式门禁 | 依次 exit 0：r27 all checks passed、r26 `RESULT: PASS`、r28 `contract PASSED`、r25 `RESULT: PASS` | PASS |
| V6 | `node docs/teamflow/20261221-r23-hd-sky-fogfast-rework/scripts/check-r23-contract.mjs` | exit 1；33 passed / 1 failed，唯一失败为既有 r22 白名单预期红；r29 白名单不再报 stray | 既有红，非新增 |
| V7 | `node --test Tools/__tests__/r28_gxlog_noinline.test.mjs Tools/__tests__/r24_body_shape_contract.test.mjs` | exit 0；15/15 | PASS |
| V8 | `python -m unittest discover -s Tools/coa/tests -t Tools/coa` | exit 0；含 r27 旧断言同步为数值比较后的 Python 单测（QA 记录 83/83） | PASS |
| V9 | `node Tools/comment_budget.mjs`；`git diff --check` | exit 0，OK 344 grandfathered；exit 0 无空白错误 | PASS |
| V10 | `git diff -- WoW/Source/WorldClient/MapArea.cpp` 与旧门禁 diff | MapArea.cpp 仅第 338 行 1 行替换；r27 门禁仅 magic 断言一处替换；r23 门禁为精确白名单追加 | 通过 |

## 3. 逐项验收（对齐 TECH-CHANGE §6 验证计划与 §4 约束）

| 编号 | 验收项 | 证据 | 判定 |
| --- | --- | --- | --- |
| A-01 | 根因证据可复算：真实 ADT 盘上 fourcc 反序 `REVM`=0x4D564552，旧 memcmp 恒真→合法瓦片清空 | TECH-CHANGE §2；QA C6 夹具前 148 字节与真实 `Kalimdor_19_12.adt` 逐字节一致；QA C5 编译真实条件表达式实跑 | 通过 |
| A-02 | 修复严格落在既有 `CMapArea::ProcessIffChunks` 边界（单行数值比较），失败清空体与 `!version`→token→length 短路顺序保持 | MapArea.cpp:338 diff 仅一行；r29 门禁顺序断言通过；QA 反汇编 C7 确认最终 exe `cmp dword ptr [rcx],4D564552h` 且邻近无 memcmp 调用 | 通过 |
| A-03 | 不误伤合法缓冲：真实头、need=84 边界接受；全零/截断/ASCII MVER/空指针拒绝 | 新回归 3/3（V4）；QA C5 fails=0 | 通过 |
| A-04 | r26/r27/r28 修复与护栏零回归 | r29 门禁「guards」PASS；r26/r27/r28 各自门禁与自证 exit 0（V5）；r28+r24 测试 15/15（V7）；Python 单测 exit 0（V8） | 通过 |
| A-05 | 白名单闭包精确追加，未放宽为通配 | r29 门禁白名单 PASS；`git diff` 显示 r26/r24/r23 为精确路径/前缀追加；r25 反读 r24 通过；r23 仅剩既有 r22 红 | 通过 |
| A-06 | 交付自检：构建成功并记录新构建路径/mtime/SHA256；不覆盖部署件 | QA C1 增量构建 exit 0 且未重链，V1 复核哈希一致；未对 `D:\Game\ascension-live - 副本` 做任何写入 | 通过 |
| A-07 | 注释预算与空白卫生 | V9 通过 | 通过 |
| A-08 | 全量 node 回归无新增红 | QA C15：71/72，唯一失败为既有 `r22_sky_contract` 预期红；离线全量未在本轮重跑，采信 QA 记录并与 V5–V7 交叉一致 | 通过（既有红） |
| A-09 | 架构蓝图符合性（M3） | 未新增模块/接口；`MapArea.h`、`Map.cpp`、`MapChunk.cpp`、`Types.h`、cvar、数据零 diff；未抽出通用 IFF 解析器 | 通过 |
| A-10 | 无重复实现 / 适配漂移 / 既有结构破坏 | 唯一新增语义为 `m_token` 数值常量比较，r29 门禁与旧门禁文本断言同步更新，无第二套解析实现 | 通过 |
| A-11 | 实机：力量谷建筑、幽影谷地形/树恢复显示，截屏对照 r21 | 本阶段无法启动真实客户端，未执行 | 待人工实机验证 |
| A-12 | 实机：WorldPerf `terrain chunks` / `doodads` / `building groups drawn` / `terrain checks` 均 >0 | 未执行 | 待人工实机验证 |
| A-13 | 实机：`Error.txt` 0 B、`gx.log` 无新 warn/error、无新 crash；r26/r27/r28 回归路径正常 | 未执行 | 待人工实机验证 |

## 4. 人工补测指引（≤5 步，未回填前不得写「已修复」）

1. 备份 `D:\Game\ascension-live - 副本\CoA64.exe`，仅替换成本轮 `bin/Win/CoA64.exe`（mtime/SHA-256 见 V1），不覆盖已验收部署件。
2. 启动进游戏到力量谷与幽影谷，确认建筑/地形/树可见并截屏。
3. 查看 `Logs/WorldPerf.log` 的 10s 行：chunks/doodads/building groups/terrain checks 均 >0。
4. 查 `Error.txt`=0 B、`gx.log` 无新 `[warn]/[error]`、无新 crash dump。
5. 回归外观切换（r26）、已知缺资源不弹致命框且 `MissingFiles.txt` 有记录（r27）、进游戏不弹 Fatal（r28）。

## 5. 缺陷、观察与遗留

- **开放缺陷**：无 P0/P1/P2。QA 的 P3 R29-QA-01 仍属实：`TECH-CHANGE.md` §3 变更面表与 T4 自检记录未列出实际被改的 `check-r23-contract.mjs` 与 `Tools/coa/tests/test_sfile_read_nonfatal.py`；r29 门禁白名单已收录二者，属交付文档同步瑕疵，不阻断验收。
- **观察（非阻断）**：本任务夹没有落盘 `PRD.md`，本次验收依据注入的 PRD 摘要与 `TECH-CHANGE.md`（其中明示「无新增用户 AC」）；建议后续 tech 驱动返修至少保留最小 PRD 以防审计断链。
- **既有红（非 r29 引入）**：`r22_sky_contract.test.mjs` 白名单预期红导致全量 node 仅 1 红；`check-r23-contract.mjs` 唯一失败同为 r22 既有红。
- **实机待办**：见 §4；未回填前交付状态保持「离线验收通过、实机效果待人工确认」。

## 6. 结论

离线验收全部通过：根因单行修复已证明落在最终构建物中，新增真实字节回归 3/3、r29 门禁 4/4 与自证 17 项全绿，r24–r28 门禁/测试同步且无新增红，架构与蓝图一致、无返工项。唯一条件是用户完成 §4 实机回填；若实机仍无地形/建筑，立即打回返修。

验收结论：⚠️ 有条件通过

## 7. 用户实机回填（2026-12-21 20:02）

- 用户原话：「进游戏发现建筑、地形、树回来了」，并回填了 `D:\Game\ascension-live - 副本\Logs\WorldPerf.log`。
- 20:02:26 行（map 1 at 10417 914 1319, farclip 397）：`a frame: 162 terrain chunks, 113 doodads, 4 building groups drawn, 12 tiles in range`（修复前为 0 / 0 / 0，12 tiles in range 不变）；47.5–48.0 fps，terrain 0.38 ms。
- `terrain checks 0` 仍为 0：该计数只在 TerrainVisibility collecting（farClip >= 3500）时累加，本机 farclip 397 走非 collecting 路径，属预期，不作为失败判据。
- 判定：A-11 通过（用户观察）；A-12 部分通过（terrain chunks / doodads / building groups 均 >0，terrain checks 不适用）。A-13 与 r26/r27/r28 回归路径仍待人工确认。
