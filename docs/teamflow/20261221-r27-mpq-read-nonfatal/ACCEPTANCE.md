# r27 验收报告：MPQ/资源读失败不再弹致命框（镜像/变形外观数据触发闪退）

- 需求任务夹：`docs/teamflow/20261221-r27-mpq-read-nonfatal/`｜产品：CoA64 客户端（`D:\DSH-source\CustomRacesCoa`）｜分支：`CoA64`
- 验收口径：离线可复核（本沙箱无显卡/无地图数据/无登录态，**无法启动客户端**）→ 实机行为项一律进 §5 待人工清单，未验不写「已修复」。
- 契约来源：任务夹**无 PRD.md**（r27 是 tech 驱动返工，`TECH-CHANGE.md:3` 明示「除 §4 一处不再弹框外不新增用户可见 AC」），故 AC 集合 = `TECH-CHANGE.md` §2/§3/§4/§5/§7 与本报告 M1–M7。
- 交付面：`git diff --stat` = 17 M + 2 ??（`Tools/coa/tests/test_sfile_read_nonfatal.py`、任务夹），与 `TECH-CHANGE.md` §2 清单逐项一致，无未登记的第 18 个文件。

## 1. 逐条验收（离线证据均为我本机实跑，exit code 原样）

| 编号 | 判据 | 证据 | 结论 |
| --- | --- | --- | --- |
| A1 | MPQ/压缩分支读失败不再弹致命框 | `SFile2-Core.cpp:832-864` 已无 `SErrDisplayAppFatal`（全文件命中 0，基线 2 处），改调 `g_sfileReadFailedHook` | 通过 |
| A2 | 错误码与返回值契约不变，成功路径不动 | `:860` `SErrSetLastError(38)`、`:863` `return result` 保留；成功路径 `:841-850` 逐行未改；另两处 `SErrDisplayAppFatal`（MD5 `:429`、`SFile::OpenArchive` 由启动层决定）未被触及 | 通过 |
| A3 | 其余文件类型分支零 diff | PLAIN `:810-830`、ZIP `:866-886`、default `:888-890` 在 `git diff` 中无 hunk；`--self-test` 有「正常路径逐行等于 HEAD」断言 | 通过 |
| A4 | 读失败钩子两参、Engine 声明/定义、CoA 赋值且同址 | `SFile2-Core.h:216-217` extern、`.cpp:246-247` 定义；`AttachFixesClient.cpp:414-415` 与 openFailed 同块赋值（`:11` 已 include），Engine 侧无 CoA include | 通过 |
| A5 | 读失败落 `Logs\MissingFiles.txt`：单通道、一行、带来源 MPQ、按名去重 | `AttachFixes.cpp:41-62` `LogReadFailedOnce(name, archive)` 拼 `(from '...')` 后走 `Logger::WriteOnce(MissingFiles)`；archive 先按首个 CR/LF 截断（`check-readfailed-oneline.py` A1–A6 PASS）；openFailed/readFailed 同一 channel 6，无第二条 DebugLog | 通过 |
| A6 | 异步读重试耗尽先清零再投递（不取消投递→等待者不挂起） | `AsyncFile.cpp:455-457` `if (object->m_buffer && object->m_size) memset(...)`；`:461-466` `LinkToTail`/`m_isRead=1` 一行未动 | 通过 |
| A7 | 失败态复用 `0x008C`，仅由 `Load` 置位，构造/析构清零 | `MapArea.h:59` 改名 `m_loadFailed`（`0x0090` 之后偏移零变化）；`MapArea.cpp:435` 唯一置位（`check-worldclient-empty-area.mjs` D1 断 raises=1）、`:403`/`:674` 清零 | 通过 |
| A8 | 空 tile 四层守卫齐备 | `Load`（`MapArea.cpp:420-449` SafeOpen 判空+尺寸下限+Alloc 判空+释放关句柄）、`ProcessIffChunks`（`:330-344` MVER magic+int64 边界）、`PrepareChunk`（`:217-221`）、`Update`（`:250-256`） | 通过 |
| A9 | 每帧 I/O 风暴止住 | `Map.cpp:2103` `if (!area->m_fileBuffer && !area->m_loadFailed)` 为唯一判据；`m_loadFailed` 全仓唯一读取点 | 通过 |
| A10 | 保留致命的清单未被误删 | `WowClientDB.h`（DBC 装载 `0x85100079`）零 diff；`SFile2-Core.cpp:429` 档案 MD5 不变；判定理由见 `TECH-CHANGE.md` §3.5 | 通过 |
| A11 | Logger 线程安全（读失败已从异步线程进来） | `Logger.cpp` INIT_ONCE + 递归 `CRITICAL_SECTION`，覆盖 Init/Shutdown/Reopen/Write/WriteOnce/WriteStamped；`check-logger-lock.mjs` 24 断言 PASS；并发压测 after 通道级精确（`missing/info/trace` 各 16000、bad=0、exit 0），HEAD 无锁版同压测 `0xC0000005` 崩溃 | 通过 |
| A12 | 门禁与既有回归不回退 | `check-r27-contract.mjs` 9/9（exit 0）+ `--self-test` 13/13 变异被拒；`test_sfile_read_nonfatal.py` 11/11；全量 py 83/83；`node --test` 62 例 61 过（唯一红 `not ok 26 - r22 whitelist` 为既有预期红）；`comment_budget` OK 347；r25 `RESULT: PASS`、r26 exit 0；空 tile 检查器 15/15 且 `--head` 负控成立 | 通过 |
| A13 | 可构建且产物新鲜、符号真实链接 | `build Wow` exit 0，`bin\Win\CoA64.exe` mtime `2026/12/21 17:26:08` 晚于最晚源码 `Map.cpp 17:22:13`；链接段含 CoA/WorldClient 库，钩子非死代码 | 通过 |
| A14 | 提交面洁癖 | `git status --porcelain` = 17 M + 2 ??，无 `out/`、`bin/`、`node_modules/`、`__pycache__/`、`.obj` | 通过 |
| A15 | 零回归面（无关文件真零 diff） | `WowClientDB.h`、`M2Model.*`、`BodyShape*`、`CharacterComponent.cpp`、`ComponentUtils.*`、`SFile::OpenArchive` 均不在 diff 中；17 个 M 全在 §2 登记表内 | 通过 |
| A16 | 文档与代码同步 | `TECH-CHANGE.md` 行号/两参钩子/§2 closeout 三文件已登记（`check-r27-doc-sync.mjs` PASS）；`memory.md:25` 已有 r27 资源读取降级约定行；`AGENTS.md` 未改 | 通过 |
| A17 | 不靠禁用功能规避 | 降级均为「读失败→空白/默认色/空 tile」，未删除 fatal 之外的报错、未改返回值、未取消异步投递、未隐藏 UI | 通过 |
| A18 | 无每帧额外分配、常数级开销 | 新增代码只在失败分支（memset 一次、m_loadFailed 置位一次）与既有函数入口的判空（`PrepareChunk`/`Update` 早退反而省算力）；无新堆分配、无新锁竞争（Logger 锁仅写日志路径） | 通过（实机帧率见 M4/M6） |
| M1–M7 | 实机判据（缺 ADT/BLP/变形外观/小队副本不再闪退；`Error.txt` 无新 `0x85100086`；缺贴图实心默认色；空 tile 空白地面无 I/O 风暴；`MissingFiles` 一行含来源 MPQ；正常资源零差异；WDT/WDL 缺失可进图） | **本环境无法启动客户端** | 待人工实机验证（不写已修复） |

## 2. 架构一致性（强制门）

- **蓝图符合度**：无新建模块，8 个拆解点全部落在既有三层（Engine→Storm 钩子 / CoA→Engine 赋值 / WorldClient→Engine 判空）；返修只扩既有文件，未新增抽象层。
- **依赖方向**：`g_sfileReadFailedHook` Engine 声明+定义、CoA `AttachFixesClient::Init()` 赋值（`:414-415` 与 openFailed 相邻），Engine 无 `CoA/` include（门禁 `engine-hook-contract` 断言）。
- **唯一状态源**：`m_loadFailed` 只由 `CMapArea::Load` 置位、只由 `Map.cpp:2103` 读取、ctor/dtor 清零；区域生命周期 `PrepareArea→AllocArea(placement new)→FreeArea` 保证失败态不跨地图残留。
- **无重复实现**：失败日志单一通道（MissingFiles），无第二份清单；三个钩子同址声明/定义；三处同步消费者（BLP `return 0` / LoadWdt 清版本与 header / WDL 释放并置空 `m_data`）降级语义各不相同，**判定不该抽公共 helper**——强行合并会把三种回滚语义捏在一起（QA §3 同结论）。
- **与 brief 的一处主动偏离（判定正确，留痕完备）**：`ProcessIffChunks` 未按 `version->m_size == sizeof(SMAreaHeader)` 校验（真实 ADT 的 MVER 数据仅 4 字节，照抄会让**所有正常 tile 进失败分支→整图空白**），改用 MVER magic + `2*chunkHeaderSize + mverSize + sizeof(SMAreaHeader)` 的 int64 边界校验；证据见 `Map.cpp:2974-2983`、`MapChunk.cpp:177-186`，已记入 TECH 与 dev 交付说明。
- **结论：符合蓝图，无结构破坏，无需架构返工。**

## 3. 意见（不阻断）

1. **P3｜日志镜像未显式串行化**：`Logger::Write` 在锁内镜像 `CoA::Log::Printf`（`Logger.cpp:85`），而 `Log.cpp` 的 `s_file` 仍是无锁全局；主线程直接调用 `Log::Printf` 的站点很多，与异步线程经 Logger 的镜像调用可交错。MSVC CRT 对流对象内部加锁，只会行交错、不会破坏堆，故不影响 `MissingFiles` 对账（该文件走 `Logger::WriteOnce`，已完全串行）。建议后续把 `Log::Printf` 也纳入同一把锁（注意加锁顺序，避免死锁），或让镜像改走 Logger 自身通道。
2. **§7 Q1/Q3 的默认裁决已被门禁与压测反向验证**：「清零仍投递」避免了等待者挂起；「复用 MissingFiles」保证一份缺失清单可对账。若单人验收要求读失败也进 `gx.log`，再加一行 `DebugLog` 即可（当前刻意不加，避免两套清单）。
3. **重试放大仍存在（设计如此）**：`SFileReadFile` 不重试，但 `CMap::SafeOpen/SafeRead` 各 10 次、`AsyncFile` 又 10 次；`WriteOnce` 按名去重使日志不刷屏，代价是日志不再暴露重试次数。M4 的 Process Monitor 观察即为此项取证。
4. **历史门禁的豁免面收窄**：r25 仅对 4 条精确路径豁免 `RENDER_FACE`，r26 仅 `ALLOW_EXACT/ALLOW_PREFIX` 追加 r27 条目，均未放宽到目录前缀；豁免处均有注释与 `TECH-CHANGE.md` §2 登记。

## 4. 遗留与交付条件

| # | 事项 | 归属 |
| --- | --- | --- |
| M1–M7 | 实机 7 项（见 QA-REPORT §5）：缺 ADT/BLP/变形外观/小队副本不再闪退；`Error.txt` 无新 `0x85100086`；缺贴图实心默认色；空 tile 空白地面且无 I/O 风暴；`MissingFiles` 出现 `资源名 (from 'Data\xxx.MPQ')` 且一资源一行；正常资源零差异；缺 `.wdt`/`.wdl` 可进图 | 人工实机（回填 QA §5 后才可写「已修复」） |
| P3 | `Log.cpp` 镜像串行化（§3.1） | 后续迭代，非本单阻断 |
| — | 分支 `CoA64` 上 17 M + 2 ?? 尚未提交；提交时按逻辑项拆分（Engine / AsyncFile / WorldClient / CoA / 门禁与测试） | 交付方 |

**结论**：离线判据全绿、逐条 AC 有实跑证据、架构符合蓝图且无重复实现；唯一未闭合面是被测环境无法覆盖的实机行为（M1–M7）。故按「未验不写已修复」判定为**有条件通过**：条件 = 人工实机回填 M1–M7（非代码返工），P3 为观察项不计入条件。

验收结论：⚠️ 有条件通过