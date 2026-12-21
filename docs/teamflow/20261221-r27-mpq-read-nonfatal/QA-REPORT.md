# r27 QA 复验报告（第 2 轮）：MPQ/资源读失败不再弹致命框

- 需求任务夹：`docs/teamflow/20261221-r27-mpq-read-nonfatal/`｜被测分支 `CoA64`｜形态：C++ 客户端（Windows x64-Release，MSVC 18 + Ninja）
- 本轮性质：**复验轮**（上一轮 3 条 P2 返修后）。先重跑既有 checker（回归契约），再补上轮未覆盖面（WDL 消费者、`LoadWdt` 守卫形状），最后复核返修引入的改动面。
- 改动面：17 个已修改 + 2 个新增（`Tools/coa/tests/test_sfile_read_nonfatal.py`、本任务夹）；返修新增 `Engine/Source/BLPFile/blp.cpp`、`WoW/Source/WorldClient/MapLowDetail.cpp`，并改造 `Map.cpp::LoadWdt`。
- 环境限制：沙箱无浏览器、本模型无图像输入，且**无法启动游戏客户端**（需登录态/显卡/地图数据）→ 实机判据一律进 §5 人工补测清单，未验不写已修复。

## 1. 用例与结果（逐条实跑，exit code 原样记录）

| 编号 | 检查项 | 检测命令 | 结果 |
| --- | --- | --- | --- |
| T1 | 任务夹机器门禁（9 组，含返修新增 `sync-read-consumers`） | `node docs/teamflow/20261221-r27-mpq-read-nonfatal/scripts/check-r27-contract.mjs` | 通过（**9/9 ok**，exit 0） |
| T2 | 同一门禁负控（13 类破坏必须被判红） | `node docs/teamflow/20261221-r27-mpq-read-nonfatal/scripts/check-r27-contract.mjs --self-test` | 通过（**13/13 变异被拒**：原 8 + `blp-read-guard-dropped` / `wdt-fatal-restored` / `wdt-read-guard-dropped` / `wdl-read-guard-dropped` / `log-newline-strip-dropped`；9 组正检查同时全绿） |
| T3 | 源扫描单测 | `python -m unittest discover -s Tools/coa/tests -t Tools/coa -p test_sfile_read_nonfatal.py` | 通过（**Ran 11 tests / OK**，上轮 7 + 返修 4） |
| T4 | 全量 Python 回归 | `python -m unittest discover -s Tools/coa/tests -t Tools/coa` | 通过（**Ran 83 tests / OK**，基线 72 + 11） |
| T5 | 全量 node 契约套件 | `node --test "Tools/__tests__/*.test.mjs"` | 62 例 **61 过 1 红**：唯一红 `not ok 26 - r22 whitelist ...`，即 r22 白名单**既有预期红**（基线一致，本单未新增失败） |
| T6 | 注释预算 ratchet | `node Tools/comment_budget.mjs` | 通过（`OK, 347 grandfathered files`） |
| T7 | 历史门禁不回退 | `node docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-contract.mjs`、`.../20261221-r26-hairtex-nullguard/scripts/check-r26-contract.mjs` | r25 `RESULT: PASS`（6 项：r24 contract / anchor shape / cape-wheel zero diff / 两个 q25 py / header deps 2146 objects 62 zero）；r26 exit 0 |
| T8 | ADT 空 tile 四层守卫 + 删除面闭合（本轮扩写：删除面覆盖返修 12 行，新增 F2 防「只删不守」） | `node logs/teamflow/tf-mxx0qwgw-1wp7o6/scripts/check-worldclient-empty-area.mjs` | 通过（**15/15**，`F1-diff-surface removed=20`、`F2-loadwdt-guarded-replacement` PASS） |
| T9 | 同 checker 负控：HEAD 上守卫断言必须全红 | `node logs/teamflow/tf-mxx0qwgw-1wp7o6/scripts/check-worldclient-empty-area.mjs --head` | 通过（`2/14 asserted`、`NEGATIVE CONTROL OK`：A1-B1-B2-B3-B4-C1-C2-C3-D1-E1-F2 在 HEAD 全 FAIL） |
| T10 | 同步消费者判返回值（QA-02/03 的 Check command，本轮扩写 A8–A10 覆盖 WDL） | `python logs/teamflow/tf-mxx0qwgw-1wp7o6/scripts/check-sync-read-consumers.py` | 通过（**A0–A10 全 PASS**：正控 Texture 1/1；BLP `read sites 1, guarded 1`；LoadWdt `read sites 10, guarded 10`、`fatal sites: 0`、`null-handle guard: True`；MapLowDetail `size guard True; read sites 1, guarded 1`、`SMemFree in failure path: True`） |
| T11 | WDL 断言的负控（证不空转） | `python logs/teamflow/tf-mxx0qwgw-1wp7o6/scripts/check-wdl-head-negative.py` | 通过（HEAD `size guard=False, read sites=1, guarded=0` → `NEGATIVE CONTROL OK`） |
| T12 | 读失败日志单行化（QA-01 的 Check command） | `python logs/teamflow/tf-mxx0qwgw-1wp7o6/scripts/check-readfailed-oneline.py` | 通过（**A1–A6 全 PASS**：`newline sanitised before logging: True`） |
| T13 | Logger 加锁形状 | `node logs/teamflow/tf-mxx0qwgw-1wp7o6/scripts/check-logger-lock.mjs` | 通过（**24 asserts PASS**） |
| T14 | Logger 并发运行时证据（读失败现在来自异步线程） | `cmd /c logs\teamflow\tf-mxx0qwgw-1wp7o6\scripts\build-logger-stress.bat` 后跑 `logger_lock_stress_after.exe 2000` / `logger_lock_stress_before.exe 2000` | after：`missing=16000 info=16000 trace=16000 | badMissing=0 badInfo=0 badTrace=0`、`PASS all channels exact under concurrent writers`（exit 0）；before（HEAD 无锁版）：**exit −1073741819 (0xC0000005)** 崩溃 |
| T15 | 文档与代码同步（锚点、钩子两参、门禁登记） | `node logs/teamflow/tf-mxx0qwgw-1wp7o6/scripts/check-r27-doc-sync.mjs` | 通过（`RESULT PASS`，本轮已把脚本内过期的 PEND 白名单清空，两条产物现按存在性断言） |
| T16 | 可构建、产物新鲜 | `cmd /c logs\teamflow\tf-mxx0qwgw-1wp7o6\scripts\build-wow.bat Wow` | 通过（exit 0）。`bin\Win\CoA64.exe` mtime `2026/12/21 17:26:08` **晚于**最新 C++ 源 `Map.cpp 17:22:13`（次新 `MapLowDetail.cpp`/`blp.cpp` 17:22:03），链接产物含返修全部源码 |
| T17 | 提交面洁癖 | `git status --porcelain` | 通过：17 `M` + 2 `??`（py 单测与任务夹），无 `out/`、`node_modules/`、`__pycache__/`、`.obj`、`.env` |
| T18 | 跨模块接口一致性（静态） | grep：`LogReadFailedOnce` / `g_sfileReadFailedHook` / `SFileReadFile` / `SMemFree` | 通过，见 §3 |

## 2. 上一轮缺陷 → 本轮复核（列名为 round-1 级，非本轮缺陷表）

| 编号 | round-1 级 | 功能模块 | round-1 判据 | 本轮复核 |
| --- | --- | --- | --- | --- |
| QA-01 | P2 | 日志与对账 | `check-readfailed-oneline.py` 应 exit 0 且 A1–A6 全 PASS | **关闭**：exit 0，A5 `newline sanitised before logging: True`（`LogReadFailedOnce` 在拼接前按首个 CR/LF 截断 archive，T12） |
| QA-02 | P2 | 消费端护栏 | `check-sync-read-consumers.py` 应 exit 0：BLP 与 LoadWdt 每次读判返回值 | **关闭**：exit 0，`CBLPFile::Open` 失败即 `SFileCloseFile`+`return 0`（guarded 1/1）；`LoadWdt` guarded 10/10（T10） |
| QA-03 | P2 | 消费端护栏 | 同命令 exit 0：`LoadWdt` 无致命框、`if (!file)` 首次读前 return | **关闭**：`fatal sites: 0`、`null-handle guard before first read: True`（T10）；`TECH-CHANGE.md:16` 已登记该改动 |
| QA-04 | P3 | 文档 | `TECH-CHANGE.md` 归属/行号锚点与代码一致 | **关闭**：现 `:53` 写明「构造(:403)/析构(:670-674) 清零，`Purge` 不清零」，`:14`/`:54`/`:57`/`:58` 行号已对齐（T15） |
| QA-05 | P3 | 历史门禁 | 历史门禁放宽处留痕说明 | **关闭**：`memory.md` r27 约定行明记「r25/r26 门禁只为 r27 精确路径追加豁免（`R27_MAP_FACE` 增 MapLowDetail.cpp 等），非放宽到目录前缀」，`TECH-CHANGE.md:27-33` 逐文件登记 |
| QA-06 | P3 | 文档 | `memory.md` 的 `SFileReadFile` 行号与代码一致 | **关闭**：现记 `SFile2-Core.cpp:794`，实测 `SFileReadFile` 定义在第 794 行 |

**缺陷类命中数对比**：上一轮「丢弃 `SFileReadFile` 返回值的同步读站点」= BLP 1 + LoadWdt 10 = 11 处未守卫；本轮实测 **0 处未守卫**（BLP 1/1、LoadWdt 10/10、WDL 1/1，另有 Texture.cpp 1/1 正控）。该数字与返修摘要一致，无分歧。

**本轮新增覆盖面（上轮未覆盖）**：`CMapLowDetail::Load`（WDL 地图低模，返修新增守卫）与 `CMap::LoadWdt` 的**守卫形状**（而非仅「致命框消失」）。上轮扫描只到 SFile2-Core / BLP / LoadWdt 的返回值，未覆盖 WDL 与 WDT/WDL 的 size 判空；本轮以 A8–A10 + `check-wdl-head-negative.py` 补上，并用 F2 断言防止「只删不守」的空改动。

## 3. 架构核对与接口一致性

- **蓝图符合度**：未新建模块，8 个拆解点全部落在既有三层（Engine→Storm 钩子 / CoA→Engine 赋值 / WorldClient→Engine 判空）。返修只扩既有文件，未新增抽象层。
- **依赖方向**：`g_sfileReadFailedHook` 由 Engine 声明（`SFile2-Core.h:217`）并定义，CoA 在 `AttachFixesClient::Init()`（`:415`）赋值，与 `g_sfileOpenFailedHook`（`:414`）相邻；Engine 侧无 `CoA/` include（T1 `engine-hook-contract` 断言）。
- **无重复实现**：失败日志单一通道（`MissingFiles`，channel 6），无第二条 `DebugLog`；三个钩子同址声明/定义；`m_loadFailed` 唯一置位点仍是 `CMapArea::Load`，`Map.cpp:2103` 唯一读取判据。三处同步消费者各自 1–2 行守卫但**降级语义不同**（BLP `return 0`／LoadWdt 清 `version`/`header`/`m_areaInfo`／WDL 释放并置空 `m_data`），不构成可复用的重复抽象——强行抽公共 helper 会把三种回滚语义捏在一起，判定「不该抽取」。
- **接口一致性（静态 grep，逐条实证）**：

| 跨模块调用 | 被调方定义 | 调用方 | 结论 |
| --- | --- | --- | --- |
| `AttachFixes::LogReadFailedOnce(name, archive)` | `AttachFixes.h:14` 声明（两参）、`AttachFixes.cpp:45` 定义 | `AttachFixesClient.cpp:95` 同两参转发（`:94` `ReadFailed(const char* name, const char* archive)`） | 一致 |
| `g_sfileReadFailedHook(name, archive)` | `SFile2-Core.h:217` extern、Engine 侧定义 | `AttachFixesClient.cpp:415` 赋值；`SFile2-Core.cpp` 读失败分支调用 | 一致（`AttachFixesClient.cpp:11` 已 include `SFile2-Core.h`） |
| `SFileReadFile(file, buffer, count, bytesRead, overlapped, unused)` | `SFile2-Core.h:202`（6 参） | BLP/LoadWdt/WDL 全部按 6 参调用且判返回值 | 一致 |
| `SFileGetFileSize(file, nullptr)` | `SFile2-Core.h` 公开面 | `MapLowDetail.cpp:250` 结果先判 0 再读 | 一致 |
| `SMemFree(ptr, name, line, flags)` | `Engine/Source/Storm/H/stpl.h`（4 参） | `MapLowDetail.cpp:261`（与同文件 `:590` 既有用法同形） | 一致 |

真实链接（T16 `Linking CXX executable bin\Win\CoA64.exe` 成功）是「符号不是死代码」的执行级证据；沙箱内无客户端主循环，运行时仍归 §5。

## 4. 缺陷表（仅列本轮仍 OPEN 的缺陷）

**未发现缺陷。** 上一轮 6 条（P2×3、P3×3）全部复核关闭，见 §2；本轮扩写的三个 QA 侧 checker 文案瑕疵（PASS 时仍打印缺陷态描述、`check-r27-doc-sync.mjs` 的 PEND 白名单过期）已由 QA 就地修正并重跑，属 QA 自有临时脚本、不计交付缺陷。

## 5. 人工补测清单（环境限制，非交付缺陷）

| # | 验收判据 | 方法 | 工具 |
| --- | --- | --- | --- |
| M1 | 原崩溃路径（缺 ADT / 缺 BLP / 变形外观数据 / 小队副本 4 机器人）不再闪退，客户端继续跑 | 用验收客户端进入曾触发崩溃的地图/排本场景，重复 r26 崩溃时操作 | `bin\Win\CoA64.exe` + `Logs\Error.txt` |
| M2 | `Logs\Error.txt` 无新增 `Fatal Condition`（0x85100086），进程不退出 | 复现后检查 Error.txt 首段 | 文本编辑器 / `grep` |
| M3 | 缺 BLP 贴图显示实心默认色（`FillInSolidTexture(s_defaultColor)`），模型不消失、不崩 | 移除/改名一张被引用的 BLP 后进游戏观察 | 客户端 + 截图 |
| M4 | 缺 ADT 的 tile 显示为空白地面，帧率不塌、无每帧 I/O 风暴（`PreUpdateAreas` 判据生效） | 移除一张 ADT，飞行/跑图 ≥5 分钟，观察帧时间与磁盘读 | 客户端 + 任务管理器 / Process Monitor |
| M5 | `Logs\MissingFiles.txt` 出现 `资源名 (from 'Data\xxx.MPQ')` 且同一资源只有一行 | 复现缺资源后核对 MissingFiles.txt | 文本编辑器 |
| M6 | 正常资源零差异：正常地图/角色外观/加载时间与基线一致 | 同条件对照基线客户端（同地图、同角色、同设置） | 客户端 + 帧时间对比 |
| M7 | 缺 `World\<map>\<map>.wdt` / `.wdl` 的地图：能进入、不弹框、地图为空而非崩（本轮新增 WDT/WDL 守卫的实机面） | 改名自定义地图的 `.wdt`/`.wdl` 后进图，跑图 2 分钟 | 客户端 + `Logs\MissingFiles.txt` + `Error.txt` |

> M1–M7 一律**未验不写已修复**；M7 是本轮返修（`LoadWdt` 去框、`CMapLowDetail::Load` 守卫）专属的实机面，离线只能证明代码形状。

## 6. 结论

- **离线判据全绿**：任务夹门禁 9/9 + self-test 13/13 变异全被拒；py 源扫描 11/11；全量 py 83/83；node 61/62（唯一红为 r22 既有预期红）；comment_budget OK 347；r25 `RESULT: PASS` / r26 exit 0；空 tile 检查器 15/15 且 HEAD 负控成立；同步消费者 A0–A10 且 WDL 负控成立；日志单行化 A1–A6；Logger 24 断言 + 并发压测通道级精确（无锁版对照崩溃）；`build Wow` exit 0 且 exe 新鲜；`git status` 无污染。
- **架构/接口**：蓝图 8 点全部落地、依赖方向未破、无重复实现、5 条跨模块调用逐条 grep 形状一致；三处同步消费者守卫按各自降级语义保留为就地守卫（判定不该抽公共 helper）。
- **返修有效**：上一轮 3 条 P2 全部按原 Check command 复跑关闭，且**未以新缺陷换旧缺陷**——返修新增的 BLP/WDT/WDL 守卫各自有正控（Texture）与 HEAD 负控。
- **判定：可交付验收（离线口径）**；实机 7 项（M1–M7）待人工回填，本环境无法启动客户端，故不写任何「已修复/已验证」的实机结论。
