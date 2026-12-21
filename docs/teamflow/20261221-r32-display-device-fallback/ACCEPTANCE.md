# r32 显示设备探测兜底 · 验收报告（ACCEPTANCE）

- 任务夹：`docs/teamflow/20261221-r32-display-device-fallback/`；阶段：acceptance（agent-284）
- 基线：`b1624b4a`（分支 CoA64）；日期：2026-12-21；依据：PRD.md（17 条 AC）、TECHNICAL.md、QA-REPORT.md
- 范围：r32 未提交工作树（9 个已跟踪修改 + 4 个新源码/测试文件 + 任务夹）。

## 1. 验收独立复核（本次执行）

| 检查 | 命令 / 方法 | 结果 |
|---|---|---|
| r32 总门禁 | `node docs/teamflow/20261221-r32-display-device-fallback/scripts/check-r32-contract.mjs` | exit 0，12/12：策略纯度/顺序、allow-face、diff --check、r32 node 契约 11 pass、CoATests 9 tests/0 failed、r26/r28/r29/r30/r31 门禁、comment_budget |
| 全量 node 套件 | `node --test "Tools/__tests__/*.test.mjs"` | 92 tests：91 pass / 1 fail；唯一失败 `Tools/__tests__/r22_sky_contract.test.mjs:46` 为既有白名单漂移（r22 文件相对基线未改，白名单不含 r27–r32） |
| 源码走查 | DisplayFallbackPolicy.h/.cpp、ConsoleDetect.cpp:66-205/241-306/310-450、Gx.h/Gx.cpp diff | 与蓝图一致（见 §3） |
| 构建物哈希 | Get-FileHash 重算 | `bin/Win/CoA64.exe`：20,507,648 B，2026-12-21 21:53:26，`B62BC77F9905A52D709867AA0508AD33ED3B5A80ABE473564A412E6950EAB7AB`；`out/build/x64-Release/bin/CoATests.exe`：9,354,240 B，21:52:30，`5CF4FCA596598742E953FC5A42537DA450947236AB1A8F42958187FBEA32C6D2` |
| 部署件未覆盖 | 同上 | `D:/Game/ascension-live - 副本/CoA64.exe`：20,504,576 B，2026-12-21 20:47:00，`67435ACD4BAE3C432506EE22148E9AFEDC0B0AA76F6B9797D2BAB0861C59B9A9`，与基线一致 |
| 工作树卫生 | `git status --porcelain` / `git diff --stat` | 仅 allow-face 内 9 个已跟踪改动（+326/-21）与 4 个新文件 + 任务夹；无构建物/缓存/密钥 |

## 2. AC 逐项对照

| AC | 结论 | 依据（文件 / 行 / 证据） |
|---|---|---|
| AC-1 近期改动核查 | PASS | TECHNICAL §2.1–2.2：r30/r31 仅 vsync、gxVSync、maxFPS/maxFPSBk 默认值，未触及检测链；r27 候选路径逐行成立：`WowClientDB.h:196-226` 中 `m_records[i].Read(...)`(:201) 忽略返回值，头部失败仍 `0x85100079` 致命；`SFile2-Core.cpp:855-856` 读失败改走钩子。 |
| AC-2 gx.log 一次定因 | PASS（离线） | `DisplayFormatProbeLog`（DisplayFallbackPolicy.cpp:80-106）输出 branch/adapterIdRet/vid/did/dver/driverSource/displayAdapterCount/rawDeviceId(...)/infer*/dbLoaded/dbNumRecords/dbReadFailed/setVideoIdxHit/matchStage/matchedVideoId/finalVideoId/videoHwSource；`ConsoleDetect.cpp:94-114` 读失败钩子行；TECHNICAL §6.3 给出 A/B/C/D 判别表；真实 gx.log 待人工。 |
| AC-3 回归结论 | PASS（分析） | TECHNICAL §2.3 独立成节：r30/r31 排除；r27 记录体读失败为代码成立的候选，未锁定直接根因，依赖玩家 gx.log 的 `dbReadFailed`/`dbNumRecords`/`matchStage` 定因；兜底目标同时实现，未用兜底冒充定因。 |
| AC-4 无匹配仍可进入 | PASS（离线） | `DisplayFallbackDecide`（DisplayFallbackPolicy.cpp:15-29）+ `ConsoleDetect.cpp:405-424`：Fallback 分支赋 `m_videoID=1` 与经 `DisplayVideoHwRecordSafe` 校验的 `m_videoHw`，不调致命框、不 exit；纯函数/Gxx 默认不变。 |
| AC-5 证据驱动兜底 | PASS | TECHNICAL §3 方案比较；`PickFallbackRecord`（ConsoleDetect.cpp:170-199）优先 DB 通用 0xFFFF 记录（1/168/169/170，Safe 校验）否则内置合成记录；不删失败分支、不按单卡白名单、无吞 exit。 |
| AC-6 真无设备仍失败 | PASS | `DisplayFallbackDecide` 仅在 adapterIdOk/adapterInferOk/displayAdapterPresent 皆假才 Fatal；`DisplayFallback_NoDeviceIsFatal` 覆盖；Fatal 分支先写日志并 `GxLogFlush` 再弹原文案。 |
| AC-7 正常命中不变 | PASS | `SetVideoIdx`（:241-250）未改；命中链顺序不变；r32 契约测试钉住 `gxVSync=0`、`maxFPS=300`、`maxFPSBk=60`；Gx 仅新增 flush API。 |
| AC-8 不冒充、可重复 | PASS | branch=`db_hit`/`infer_hit`/`fallback_db_generic`/`fallback_synthetic`；`s_usedDisplayFallback` 使 `ConsoleDetectSaveHardware`（:289-291）changed=false 不弹 Hardware changed；ID 固定 1、结果确定。 |
| AC-9 字段完整 | PASS（离线） | 23 个字段 token 见 `DisplayFallbackPolicy.cpp:81-84`；源路径见 TECHNICAL §6.1；VID/DID 统一 `0x%04X`；落盘日志路径 `Logs\gx.log`。 |
| AC-10 致命前落盘 | PASS | `ConsoleDetect.cpp:409-411`（Fatal）、`:423-424`（Fallback）在提示/继续前 `GxLogFlush`；Gx.cpp 新增转发 `SLogFlushAll()`；成功命中一次 `DisplayProbe:`，钩子行每次启动至多 1 行。 |
| AC-11 安全与健壮 | PASS（含 P3） | `DisplayVideoHwRecordSafe` 校验 8 个索引 + 2 个 override 指针；合成记录字段有序；日志只含适配器/DB/分支字段，无用户名/机器名；QA 探针 141/141（越界、空指针、size 1..64 截断）。 |
| AC-12 分支矩阵 | PASS（P3-01） | 9 个 COA_TEST 覆盖命中/无此卡/ID=0/Infer 成功失败/无设备/合成安全/拒绝不安全/日志字段；QA 32 组真值表 141 断言；⑦ 由 `ProbeLogFields` 的 dbNumRecords=0/dbReadFailed=1 字段组合 + 契约测试保证，无独立决策用例（见 P3-01）。 |
| AC-13 可证伪/套件 | PASS | `R32_SOURCE_REV=b1624b4a` 时 r32 契约 11/11 必红；修复后 11/11 绿；全量 node 91/92（既有 r22 红项单列，非 r32 引入）。 |
| AC-14 构建+门禁 | PASS | QA E1/E2 构建 exit 0（Wow 链接成功、CoATests no work to do）；本次复跑 r32 门禁 12/12（含 r26/r28/r29/r30/r31、comment_budget、diff --check、r32 契约、CoATests）。 |
| AC-15 范围与零回退 | PASS | allow-face 仅加 r32 面：9 个已跟踪文件 + 4 个新文件；r27 钩子只读包装并原样转发旧钩子（:111-113）；`WowClientDB.h`/SFile2-Core 未改；DBC 致命面、默认 cvar/API/分辨率/画质未改；历史门禁全绿。 |
| AC-16 实机待人工+指引 | 待人工（环境限制） | TECHNICAL §12 给出 5 步（≤6）非开发者取证指引（启动一次→回传 `Logs\gx.log`→按 §6.3 归类→必要时附 `Logs\MissingFiles.txt`/`Error.txt`→恢复方式）；PRD/QA 均标注待人工实机验证，未自判通过。 |
| AC-17 构建物/部署件 | PASS（离线） | 见 §1：新构建路径/mtime/SHA256 记录在案；部署件基线哈希一致、未覆盖；离线与待实机分列（QA-REPORT §2/§5）。 |

## 3. 架构一致性核查（M3 强制）

- 蓝图五个模块全部按计划落地：`DisplayFallbackPolicy.h/.cpp` 为无 Windows/Vulkan/Gx 依赖的纯函数模块（枚举、Input/Decision/ProbeLog 与 5 接口签名与蓝图一致）；`ConsoleDetect.cpp` 仅作接线（EnumDisplayDevices 采集、r27 钩子包装转发、第三级兜底、DisplayProbe 单行、flush、changed 抑制）；`Gx.h/.cpp` 仅新增 `GxLogFlush`→`SLogFlushAll`；`CoATests` 显式编入策略 cpp；node 契约 + r32 门禁齐备。判定顺序 exact→infer→fallback→fatal 与日志字段格式各只有一份定义。
- 未发现偏离蓝图、明显重复实现、适配漂移或结构破坏：`SetVideoIdx` 与两级命中语义保留；`s_usedDisplayFallback` 仅在 SaveHardware 消费，无第二套判定。结论：无需架构返工。
- 采纳 QA 的 4 项 P3 观察（不阻断验收，建议后续清理）：P3-01 AC-12⑦ 无独立决策单测；P3-02 畸形 DB 下 `setVideoIdxHit=1` 但可转 fallback 的日志歧义；P3-03 通用 ID 列表 `{1,168,169,170}` 在 `PickFallbackRecord` 与既有 SaveHardware（:287）各存一份；P3-04 历史门禁/r24 为 r32 所做 allow-face 放宽仅追加放行面、未改断言。

## 4. 遗留与未闭环

- 实机/人工项（不属离线缺陷）：M1 未收录/空 DB/读失败机器能进入游戏；M2 真无设备仍弹原文案；M3 真实 gx.log 四类归因；M4 Config.wtf 不被覆盖且连续启动不弹 Hardware changed；M5 部署件哈希人工确认。详见 QA-REPORT §5 与 TECHNICAL §12。
- 既有红项：全量 node 唯一失败为 r22 白名单漂移（`Tools/__tests__/r22_sky_contract.test.mjs:46`），基线 `b1624b4a` 上即不含 r27–r31 已提交路径，r32 未改该文件；不在本需求范围，单列不作混过。
- 后续根因项：若现场证实 r27 记录体读失败，需另立需求在 `LoadRecords` 检查 `Read` 返回值并拒绝/丢弃不完整记录（本次按 AC-15 不改 `WowClientDB.h` 共享模板）。

验收结论：✅ 通过
