# r27 · 资源读取失败不再致命 — 技术变更单

基线：HEAD `58d065ff`（含 r26 CharSections 空槽守卫 `b5f24c78` 链）。技术基线：`docs/teamflow/20261221-r26-hairtex-nullguard/TECH-CHANGE.md`。性质：tech 驱动返工，除 §4 一处「不再弹致命框」外不新增用户可见 AC。

## 1. 背景与目标
一句话：`SFileReadFile` 在 MPQ 读取/解压失败时把整个客户端交给 `SErrDisplayAppFatal`（0x85100086），四份 Error.txt 都止于这一行；本单改成「记一行日志（资源路径 + 来源 MPQ + 错误）+ 返回 0 + 不弹框」，让早已存在的贴图降级路径真正生效，并把必须保留致命的初始化面写成清单。

## 2. 影响面
| 文件 | 改动 |
| --- | --- |
| `Engine/Source/BlizzardCore/SFile2-Core.cpp` | P0：`SFileReadFile` 读取/解压失败去掉两处致命分支，改写一行读失败日志；返回值、`SErrSetLastError(38)` 不变 |
| `Engine/Source/BlizzardCore/SFile2-Core.h` | 新增读失败 hook 声明（与既有 `g_sfileOpenFailedHook` 同形） |
| `Engine/Source/Services/AsyncFile.cpp` | P1：异步读线程重试耗尽后不得把未读 buffer 当「已读」投递（清零 + 保留一行 `DebugLog`） |
| `WoW/Source/WorldClient/MapArea.cpp` | P2：`CMapArea::Load`（:420-458）在 `SFileGetFileSize` 前判空/判最小尺寸，失败置 `m_loadFailed=1`；`ProcessIffChunks`（:330-344）先验 IFF 头；`PrepareChunk`（:217-219）与 `Update`（:253-254）各加空 tile 守卫 |
| `WoW/Source/WorldClient/MapArea.h` | P2：复用既有 `/* 008C */` 槽位改名 `m_loadFailed`（不新增成员，`0x0090` 之后被反编译注释钉死的偏移不动） |
| `WoW/Source/WorldClient/Map.cpp` | P2：`PreUpdateAreas`（:2103）判据改为 `!area->m_fileBuffer && !area->m_loadFailed`，止住缺失 ADT 的每帧重试风暴；`LoadWdt`（:2966+）缺 WDT/读失败清空 version/header/areaInfo 后 return（无致命框，QA-03） |
| `Engine/Source/BLPFile/blp.cpp` | 消费者护栏（QA-02）：`CBLPFile::Open` 判 `SFileReadFile` 返回值，失败 `return 0`，不再对未填充缓冲调 `Source()` |
| `WoW/Source/WorldClient/MapLowDetail.cpp` | 消费者护栏（QA-02 同类）：`CMapLowDetail::Load` 判返回值，失败 `SMemFree`+置空 `m_data`，WDL 指针推导不再读未初始化内存 |
| `CoA/Source/Modules/AttachFixes.h` | 新增 `LogReadFailedOnce(const char* name, const char* archive)` 声明（与 `LogMissingFileOnce` 同处） |
| `CoA/Source/Modules/AttachFixes.cpp` | 读失败 hook 落地：`LogReadFailedOnce`（:45-55）拼「资源名 + `(from '<来源 MPQ>')`」→ `CoA::Logger::WriteOnce(CoA::Logger::MissingFiles, …)`，与打开失败同一 channel |
| `CoA/Source/Modules/AttachFixesClient.cpp` | hook 实现 `ReadFailed`（:94-95）并在 `Init()` 赋值 `g_sfileReadFailedHook`（:415，与 `g_sfileOpenFailedHook` 同块——放错处就是一个静默丢日志的空钩子） |
| `CoA/Source/Runtime/Logger.cpp` | 线程安全：递归 `CRITICAL_SECTION`（`INIT_ONCE` 初始化）串行化 `Write`/`WriteOnce`/`Reopen`/`Shutdown`；读失败这次是从异步读线程打进来 |
| `Tools/coa/tests/test_sfile_read_nonfatal.py` | 新增源扫描断言（见 §5） |
| `docs/teamflow/20261221-r27-mpq-read-nonfatal/scripts/check-r27-contract.mjs` | 新增任务夹门禁（自带负向自检） |
| `docs/teamflow/20261221-r27-mpq-read-nonfatal/TECH-CHANGE.md`、`docs/teamflow/memory.md` | 本单与约定同步 |

closeout 面（交付自检为容纳 r27 改动所动的历史门禁；只扩面/按精确路径豁免，不删既有判据）：

| 文件 | 改动与理由 |
| --- | --- |
| `Tools/__tests__/r24_body_shape_contract.test.mjs` | `PREFIXES` 追加 r27 任务夹；`ALLOWED_PATHS` 追加 r27 的 10 个源码文件与 `Tools/coa/tests/test_sfile_read_nonfatal.py`（原注释即要求后继需求在此追加）。 |
| `docs/teamflow/20261221-r26-hairtex-nullguard/scripts/check-r26-contract.mjs` | 允许面追加 r27 精确路径与任务夹前缀；头部 3 行注释压到 2 行（注释预算）。 |
| `docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-contract.mjs` | `RENDER_FACE` 仅对 r27 的 `Map.cpp`/`MapArea.cpp`/`MapArea.h` 三个精确路径豁免（地图空 tile 守卫不是渲染改动）；其余渲染路径判据不变。 |
| `Tools/comment_budget.json` | `AttachFixes.h` 的 3 行旧注释压到 2 行后 `--tighten` 删除该文件的超额预算项（348 → 347 项，实际 2 行）。 |

零 diff 且由门禁钉死：`WoW/Source/DB/WowClientDB.h`（DBC 致命面）、`M2Model.cpp/.h`、`BodyShape.h`、`CharacterComponent.cpp`/`ComponentUtils.*`（r26 面）、`SFile::OpenArchive`、所有 cvar 默认值、渲染与 HD 文件。r24 白名单只按上方 closeout 面追加。

## 3. 技术方案
### 3.1 现状链（可复算）
1. 崩溃报告的正文与 `Debug Details` 由 `SFile2-Core.cpp:862-863` 产出：`"Failed to read file %s.\n\nDebug Details:\n\n%sStorm Error Msg:%s"` → `SErrDisplayAppFatal`；异常码 0x85100086 = `storm.h:32 STORM_ERROR_FATAL_CONDITION`。
2. 只有 MPQ/压缩分支会致命（`:829-871`）：`Mopaq::SFileReadFile` 失败 → `else`（`:848`）→ `fatal = SFileFatalInfo.m_fatal`（`:849`，构造处 `:455-457` 恒 true，`SFile::SetReadFatal`（`:399`）全仓库零调用者）→ `:852` 条件成立即 `:863` 弹框，随后 `SErrSetLastError(38)`、`return 0`。
3. 同一分支 `:857` 的 `stack->FindCategory(21)` 在 `stack==nullptr` 时会解引用空指针（`:852` 的判空不覆盖这里）；致命分支删除后该隐患一并消失。
4. 其它分支本就不致命：`SFILE_PLAIN`（`:807-827`）失败只 `SErrSetLastError(38)`；`SFILE_ZIP_FILE/MEMORY/RETAIL`（`:873-893`）返回 `read==count`；`default` 返回 0。
5. 上层降级早已存在：`Texture.cpp:2186` 读失败只 `DebugLog`，`:2190-2192` 失败即 `FillInSolidTexture(s_defaultColor)`（`:59` 0xFF00FF00），`:2197` 照常返回贴图；`CMap::LoadTexture`（`Map.cpp:4217-4227`）失败只记日志。**弹出致命框是这条链上唯一的断点。**
### 3.2 P0：`SFileReadFile` 去致命（唯一必要改动）
- 删除 `:852-864` 两段 `SErrDisplayAppFatal`（含网络文案分支），保留 `stack` 取值用于日志文本。
- 失败时记一行：资源路径 `file->m_name` + 来源档案/错误文本 `Blizzard::Debug::ErrorStackAsText(stack)`（其文本含 `Data\lichking.MPQ` 与 Storm Error Msg，与 Error.txt 的 `[2] SFileReadFile - … - Data\lichking.MPQ` 同源；`SArchive` 结构只有 `m_type`+`ARCHIVEREC*`，取不到档案名）。错误码不再单独入日志：`SErrSetLastError(38)` 契约已足以表达失败，且 hook 两参不传错误码。
- 落盘通道：Engine 侧声明/定义 `g_sfileReadFailedHook(const char* name, const char* archive)`（两参，与 `g_sfileOpenFailedHook` 同形；`archive` 由 Engine 侧 `ErrorStackAsText(stack)` 整段取得，Engine 不自行解析 MPQ 名），CoA 在 `AttachFixesClient::Init()` 赋值为 `ReadFailed` → `AttachFixes::LogReadFailedOnce(name, archive)` 拼成 `资源名 (from '<来源 MPQ>')`，再 `Logger::WriteOnce(MissingFiles, …)`——与打开失败（`SFile2-Core.cpp:1137-1140` → 同一 channel）合并成一份「缺失资源清单」，且 `WriteOnce` 按行去重，不会因异步 10 次重试刷屏（去重同时意味着重试次数不可从日志读出，见 §6 风险 5）。注意 hook 在 `file->m_lock->m_mutex` 持有期间调用（`SFile2-Core.cpp:838→861`），日志写入因此落在该档案读锁内——钩子里只做一次 `WriteOnce`，不加重活。
- 不动：返回值（`result` 恒 0）、`SErrSetLastError(38)`、成功路径，以及另外三种文件类型的任何代码。
### 3.3 P1：异步读线程（降级不能换成崩溃）
`AsyncFile.cpp:438-454` 对每个对象重试 10 次，**失败后仍然投递**（`:456-461` 入 post 队列）→ `:146` 调 postload 回调。今天靠致命框挡住了这条路，去掉致命框后解析器会读到未填充 buffer（ADR/BLP/M2 解析垃圾）。改法：重试耗尽时 `memset(object->m_buffer, 0, object->m_size)` 后照旧投递（投递/回收/等待语义一律不变，不引入挂起或释放竞争），缓冲区由「未初始化」变为「确定全零」。
### 3.4 P2：消费者护栏
- `CMapArea::Load`（`MapArea.cpp:420-458`）：`CMap::SafeOpen`（`Map.cpp:2518-2534`，10 次重试后 `return 0` 且 `m_file` 保持 null）失败即 return；否则下一行 `SFileGetFileSize(nullptr)` 在 `SFile2-Core.cpp:930` 读 `file->m_type`＝读 0x0。`SFileGetFileSize` 结果 < `sizeof(SIffChunk)+sizeof(SMAreaHeader)`（含 0，避免 `AllocAsyncLoadBuffer(0)` 返回 null）或缓冲区分配失败同样走失败分支：释放缓冲、置 `m_loadFailed=1` 后 return。**`m_loadFailed` 只由 `Load` 置位**，构造（:403）与析构（:670-674）清零（`Purge` 不清零，它只释放 chunk 的 VBB block），两处状态不重复维护。
- `CMapArea::ProcessIffChunks`（`MapArea.cpp:330-344`）：`m_fileBuffer` 判空 + `SIffChunk::m_token` 比对 `MVER` + 头长度校验，不合法即 return，使全零图块变成空区而不是按 0 偏移乱解析。
  长度边界取 `2*offsetof(SIffChunk, m_data) + version->m_size + sizeof(SMAreaHeader)`（正常 ADT 恰 84 字节），与下文 `header = &version->m_data + version->m_size + 8` 的指针偏移同构；**不**用 `version->m_size == sizeof(SMAreaHeader)`（=64）作判据——仓库自己的解析器就是「8 字节块头 + 4 字节版本数据」：`Map.cpp:2978-2983`（`LoadWdt`）先读 `offsetof(SIffChunk, m_data)` 再读 `sizeof(version)`，`MapChunk.cpp:184-186` 同样按 `offsetof(SIffChunk, m_data)` 递进；按 64 判会把每个正常 tile 都误判成空区（整图空白）。同理不比对 `MHDR` 令牌字符串：`LoadWdt` 从不读该令牌，猜错拼写同样会打空地图。
- `CMapArea::PrepareChunk`（`MapArea.cpp:217-219`）：`!m_chunkInfo || !m_fileBuffer` 即 `return nullptr`——空 tile 不产 chunk，挡住原 `:245` 对 `m_chunkInfo[index]` 的解引用。
- `CMapArea::Update`（`MapArea.cpp:253-254`）：同样先判空再跳过 `PrepareChunk`/Purge，否则 `Load` 之后每帧的可见性提交仍会走空指针。
- `CMap::PreUpdateAreas`（`Map.cpp:2103`）：`!area->m_fileBuffer && !area->m_loadFailed` 才重投 `LoadArea`；**判断点只落这一处**，与 `Load` 的置位构成唯一一对状态读写。只守 `Load` 等于把崩溃换个函数（`Update`→`PrepareChunk` 每帧无条件调用），故四层缺一不可。
- 同步消费者（去框后新暴露的缺口，QA-02/03）：`CBLPFile::Open`（`blp.cpp:922-947`）与 `CMap::LoadWdt`（`Map.cpp:2966+`）此前丢弃 `SFileReadFile` 返回值就直接解析缓冲——读失败只 `return 0` 时，前者对未填充缓冲调 `Source()`，后者连读 9 次后按空/部分 header 继续建图。现两处每次读都判返回值：BLP 失败 `return 0`（上层走既有 `FillInSolidTexture(s_defaultColor)` 降级），WDT 失败清空 `CMap::version`/`CMap::header`/`CMap::m_areaInfo` 后 `return`（空地图，避免沿用上一张图的 flags/tile 表）。`CMapLowDetail::Load`（WDL）同属一类：未判返回值即对缓冲做指针推导（`:255`），失败时释放并置空 `m_data` 后 return。**返回值契约不变**，仍是「`1` 当且仅当整块读满」，所以只是补判、不改 `SFileReadFile`。
- 日志一行一资源：`ErrorStackAsText()` 返回的扁平栈文本含换行（`ErrorStack.cpp:66` 的格式串），`LogReadFailedOnce` 在拼 `(from '…')` 前按首个 CR/LF 截断，保持「同一资源一行」，去重键才与资源一一对应（QA-01）。
### 3.5 保留致命的清单（逐条判定，②的答案）
| 位置 | 现状 | 判定 |
| --- | --- | --- |
| `WowClientDB.h:110/116/120/124/135/139/145/149/155/166` | `SErrDisplayAppFatalCustom(0x85100079)` + 逐字段 `SErrDisplayAppFatal`（打开/签名/记录数/列数/行大小/字符串表） | **保留致命**。DBC 是 schema 契约：列数或行大小不符时继续跑＝每条记录字段错位（静默错读比崩更坏）；启动期一次，无每帧成本；逐条 `Rec::Read` 已各自校验读取结果，本条判定不依赖 `SFileReadFile` 是否弹框 |
| `SFile2-Core.cpp:429`（`0x85100083` 档案 MD5 不符） | `SErrDisplayError`，不在读取路径 | **不动**（签名完整性，本轮无诉求） |
| `SFile::OpenArchive`（`:248-278`） | 打开失败 `return 0`，本就非致命，由启动层决定 | **不动**；核心 MPQ 索引打不开时是「启动层拿不到档案」而非「单文件读失败」 |
| `SFileReadFile` 读取/解压失败（`0x85100086`） | 弹框终止进程 | **改非致命**（P0），Mopaq 侧 `ReadSectors`/adler/DecompressData 的失败都汇到这里，不再逐个特判 |
| `CMap::LoadWdt`（`Map.cpp:2970-2972`） | `file == nullptr` 仍弹 `SErrDisplayAppFatal` 且框后无 `return`，紧接着读空句柄 | **改非致命**（QA-03）：缺 WDT＝该地图没有地形定义，清空 version/header/areaInfo 后 return，并由 Engine 打开钩子落一行 `MissingFiles` |

## 4. 行为兼容性影响
- 正常读取：零变化——返回值、`bytesRead`、`SErrSetLastError`、buffer 内容与今日逐字节一致（成功分支一行未动）。
- 读/解压失败：由「致命框 + 进程终止」变为「一行 MissingFiles 日志 + 返回 0」，调用方按既有契约走降级（贴图→实心默认色；图块→空区）。
- 唯一用户可见变化（明确记录）：原本必崩的缺资源场景改为「缺一张贴图/一块地形继续玩」，不再弹 `Fatal Condition`。
- 不改任何 cvar 默认值、不加开关、不动渲染管线；不回退 r26（CharSections 守卫）与 r24/r25（蒙皮锚点）。

## 5. 回归与验证计划
门禁（逐条记录真实输出，不得只写「通过」）：
- `cmd /c Tools\coa\check.bat`（先 `call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"`）
- `cmake --build out/build/x64-Release --target Wow`
- `python -m unittest discover -s Tools/coa/tests -t Tools/coa -p "test_sfile_read_nonfatal.py"`；全量 `python -m unittest discover -s Tools/coa/tests -t Tools/coa`
- `node --test "Tools/__tests__/*.test.mjs"`；`node Tools/comment_budget.mjs`（新增注释≤2 行并同步 `Tools/comment_budget.json` 基线）
- `node docs/teamflow/20261221-r27-mpq-read-nonfatal/scripts/check-r27-contract.mjs`（新增，自带负向自检）
- 不回退证明：`node docs/teamflow/20261221-r26-hairtex-nullguard/scripts/check-r26-contract.mjs`、`node docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-contract.mjs`
- `git diff --check`
回归地板：既有红 4 条（`DxvkTest.cpp:92`、`StreamlineTest.cpp:111`、`HotPatchTest.cpp:216`、`RealmDataTest.cpp:27`）+ r22 白名单唯一预期红（`r22_sky_contract.test.mjs`）；本单不得新增失败，既有红不得计为修复。
新增断言（源扫描风格，仿 `test_character_component_null_guards.py`）：
1. `SFileReadFile` 函数体内 `SErrDisplayAppFatal` 零命中；`SErrSetLastError(38)` 与 `return result` 仍在；读失败日志调用出现在 MPQ/压缩分支内且携带 `m_name` 与 `ErrorStackAsText`。
2. 正常路径不变：`SFILE_PLAIN`/`SFILE_ZIP_FILE`/`SFILE_MEMORY`/`SFILE_RETAIL`/`default` 五个分支与基线逐行相等（取 HEAD 版本对照）。
3. `AsyncFile.cpp` 重试耗尽分支必须出现缓冲区清零，且仍入 post 队列（不得改为丢弃投递）。
4. 四层守卫与失败态：`CMapArea::Load` 中判空必须早于 `SFileGetFileSize`，失败分支置 `m_loadFailed=1`，且 `m_loadFailed` 在 `Load` 之外只被清零；`ProcessIffChunks` 必须先验 `MVER` 魔数；`PrepareChunk`/`Update` 必须先判 `m_chunkInfo`/`m_fileBuffer`；`Map.cpp:2103` 判据必须含 `m_loadFailed`。
5. 钩子与日志：`g_sfileReadFailedHook` 声明/定义为两参（`name`+`archive`）、在 `AttachFixesClient::Init()` 赋值（与 `g_sfileOpenFailedHook` 同函数）、实现写 `MissingFiles` channel 且行内含来源档案；`Logger.cpp` 的 `Write`/`WriteOnce` 必须在同一把锁内。
6. 零 diff 面：`WowClientDB.h`、`M2Model.*`、`BodyShape.h`、`CharacterComponent.cpp`、`ComponentUtils.*`、`SFile::OpenArchive` 无改动。
**待人工实机验证**（本环境无法启动客户端，未验不得写已修复）：复现路径（选择小队加入副本 4 机器人）不再崩且 Error.txt 不再新增 0x85100086；缺贴图处显示实心默认色/空图块；`MissingFiles` 清单出现该资源名与来源 MPQ；正常资源贴图、地图、模型零差异；连续进出副本 3 次无新错。

## 6. 风险与回滚
- 风险 1：静默吞错导致问题不可见 → 每题一行日志（`WriteOnce` 去重）+ §5 检查清单，验收必须看日志文件。
- 风险 2：异步未读 buffer → 全零化 + IFF 头校验双保险；若仍出现垃圾解析，按 §7 Q1 改「失败不投递」。
- 风险 3：范围蔓延到 DBC/档案层 → §3.5 清单 + 零 diff 门禁。范围本身由 PRD 的 9 文件扩到 14：补 `AttachFixes.h`、`AttachFixesClient.cpp`（钩子实现与赋值）、`Logger.cpp`（异步线程日志）、`MapArea.h`（失败态）、`Map.cpp`（重试判断点）——缺 `AttachFixesClient.cpp` 是空钩子（失败却无日志）、缺 `Logger.cpp` 是并发 UB、缺 `MapArea.h`/`Map.cpp` 是每帧重试风暴，三者都不是可选优化。
- 风险 4（Logger 线程安全，本次新增面）：读失败钩子从**异步读线程**调用 `WriteOnce`，`s_seen[channel]` 原是无锁 `unordered_set`，并发插入是堆破坏级 UB——等于用另一种崩溃换掉致命框。已加递归 `CRITICAL_SECTION`（`INIT_ONCE` 初始化）：递归是必须的（`WriteStamped`→`Write`、`Reopen`→`Write` 重入，`Write` 内镜像 `CoA::Log::Printf`）；同一把锁同时覆盖 `s_file` 与 `s_seen`，避免两套全局状态各自加锁后顺序相反死锁。门禁需钉住「锁存在且覆盖 `Write`/`WriteOnce`」，防止日后回退成无锁。
- 风险 5（重试风暴）：`PreUpdateAreas:2103` 只要 `!area->m_fileBuffer` 就每帧重投 `LoadArea`；`Load` 现在失败即 return 且不再分配 buffer，若无失败态，缺失的 ADT 会变成**每帧 10 次 `SafeOpen`** 的 I/O 风暴，外加每帧一次 `Update`→`PrepareChunk` 空指针。`m_loadFailed` 是唯一止损点，且只由 `Load` 置位。另一面：`SFileReadFile` 内部不重试，但 `CMap::SafeOpen`/`SafeRead` 各 10 次 while、`AsyncFile` 线程又 10 次，同一缺失资源一次访问可放大到上百次打开/读——日志不刷屏只因 `WriteOnce` 按行去重（这也意味着重试次数被日志去重掩盖，验收不能从行数推断重试频率）。
- 风险 6（消费者护栏，本次新增面）：去框把「干净弹框退出」换成「继续解析未填充缓冲」——`blp.cpp`、`CMap::LoadWdt`、`CMapLowDetail.cpp` 三处此前丢弃 `SFileReadFile` 返回值即推导指针。三处现均判返回值并走既有降级（实心默认色贴图 / 空 WDT / 空 WDL），门禁 `sync-read-consumers` 逐处钉住「读站点数 == 受保护站点数」（4 条负控变异必须被判红）；WDT 失败路径必须清 `version`/`header`/`m_areaInfo`，否则会按上一张图的 flags 与 tile 表继续跑。world-/DB 侧另有 3227 处未判返回值的记录解包（`WoW/Source/DB/Rec/*`）与 `WorldMap.cpp:195`、`CGlueMgr.cpp` 的定长字段读：失败只落错误字段、不做指针推导，本轮不扩面，记录为遗留。
- 回滚：P0/P1/P2 各一 commit，可单独 `git revert`；无配置、无数据格式、无资产改动，不需重编 HD 资产。

## 7. 假设与待澄清
- Q1（实现取舍，已择默认）：异步失败后「清零仍投递」vs「取消投递」。选前者因 `AsyncFileReadWait`/`IsPending` 依赖对象生命周期，跳过投递会引出等待者挂起；若用户要后者，P1 改为 `AsyncFile::Cancel` + 逐消费者兜底，面从 1 文件扩到 3-4 个加载器。
- Q2（已由用户裁决，记录备查）：不采用「仅可选资源降级、模型与地图数据仍致命」的白名单方案，故 ADT/M2 读失败同样降级为「跳过该资源」——空白图块/模型不出现，不崩、不弹框。
- Q3（通道取舍）：读失败日志复用 `MissingFiles` 清单（与打开失败同处），而非新增 `gx.log` 通道；若 QA 要求按 `gx.log` 检索，再加一行 `DebugLog` 即可。
- Q4（未做）：本轮只保证「不崩 + 跳过 + 可查日志」，不给缺失模型/图块做占位体或重试流送；需要则另立需求。
