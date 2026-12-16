# x64 客户端「加载 / 缓存 / IO」逐子系统对照 —— 值得移植清单

生成：2026-12-16 ｜ 作者：cache-perf-port
- 上游参考：`D:\DSH-source\wowdecomp`（branch `Esteria`，HEAD `b4bf2696`，2026-12-13）
- 我方工程：`D:\DSH-source\CoA-Client\src\customracescoa`（`CoA-Client` master，HEAD `5b1ea15`，2026-12-15；产物 `bin\Win\CoA64.exe`）

## 0. 结论摘要

1. 上游在**加载路径**上真正"新增"的修复只有 3 处（源码里带 `// NOT IN BINARY` 标记）：纹理流式预算、mip chain 缓冲、M2 序列 id 探测；再加 1 处 `// Esteria` 的别名链拒绝（我方头文件缺声明）。这 4 处已全部移植并编译通过，另加 1 处 `\\?\` 长路径修复。
2. **上游不是整体更新**，是两个方向混杂的不同血统分支：CASC/零售资源层上游明显更新，MPQ 层我方明显更新（我方有越界防护重写），纹理/模型层上游这 4 处新、我方其余更全（字体/音效/AddOn/内存池我方文件都更大）。所以"全搬"是错的，逐条判断。
3. **两侧都没有纹理 LRU**：`s_mipBitsCache[6][6][2]` 固定分格 + `TextureGxCacheClear` 全清，上游没有新增任何 LRU/淘汰策略 → 不存在"上游的缓存优化"可搬。
4. 异步线程模型两侧同构（线程数、队列、优先级、`s_handlerTimeout` 常量都一致），上游唯一差异是 `SwapProfile` 计时插桩（诊断，不是性能）。
5. 因此本批只做**"修 bug"级**改动；纯性能项缺少我方实测数据支撑（无启动/进图计时打点），一律不做，先给度量方案。

## 1. 逐子系统对照

判定列含义：`上游更快` / `上游更稳` / `上游更新(功能)` / `无差别` / `上游更慢` / `我方更稳/更全`。

### 1.1 MPQ / 归档读取层（Storm + IOMpqUnit）

| 位置 | 上游做法 | 我方做法 | 判断 | 证据 | 估算收益 | 风险 |
|---|---|---|---|---|---|---|
| `Engine/Source/Storm/Source/IOMpqUnit.cpp` | 3.3.5 原样：逐块 `VerifyBlocks/VerifyRun` 校验、读窗口较宽 | 我方重写：`CopySectorIntoWindow` + `ReadRun` 每扇区独立 scratch + `DecompressRun` 解压到输出缓冲之外的 staging；去掉 `VerifyBlocks/VerifyRun`；诊断日志记 PKWARE 块不匹配/读窗口越界 | **我方更稳、上游不更快** | 文件整体重写；我方 4096 字节栈 scratch + `thread_local` 复用容器 | 无（上游此路径反而多一次校验/多一次拷） | 换上游=回退我方越界防护，**不做** |
| `Engine/Source/Storm/Source/SComp.cpp|SLock.cpp|SService.cpp|Types.{h,cpp}` | — | — | **无差别** | 仅签名/空白差异 | — | — |
| `Engine/Source/BlizzardCore/Source/SFile2-Core.cpp` | `EmbeddedFiles.cpp`、`SwapProfile` 插桩、`ExtensionMgr` 钩子、`VirtualAssets`、零售表合并、`FileIsLocal/MakeFileLocal` | 我方有 `AscRealmData` 的 `OpenArchiveDetour`（`g_sfileOpenArchiveHook`）+ `AscAttachFixes` 的 `g_sfileOpenFailedHook`；`SFILE_RETAIL` 的 `SetFilePointer`/`SFileGetFileSize` 行为改动；零售音效路径顺序调整 | **各有独占** | 我方 391 行差异，主体是 CASC 钩子 | 上游那部分是**零售资源机制**不是速度 | 触碰我方 CoA 钩子风险高 |

### 1.2 CASC 归档源

| 位置 | 上游 | 我方 | 判断 | 证据 | 收益 | 风险 |
|---|---|---|---|---|---|---|
| `Engine/Source/Retail/CascSource.*` | 支持 WMO / WDT / ADT / `RetailTerrain` / Places / `PackedArchives` / `List()` / 分级 listfile 兜底 / HotS 路径 | 只认 M2 / SKIN / ANIM / BLP / OGG；`ReadPackedRetailOriginal` 走 SFile；`Dependencies()`；listfile 有 skip 精简 | **上游更新（功能）** | 上游另有 `Retail/PackedArchives.*`(5.0KB)、`RetailTerrain.*`(34.8KB)、`RetailWmo.*`(13.9KB) 三个我方完全没有的模块 | 功能覆盖（零售地图/建筑/地形），非本批速度 | 需改造我方 CascSource + 三个新模块，**P2** |

### 1.3 纹理缓存 / 流式加载（重点）

| 位置 | 上游 | 我方（改动前） | 判断 | 证据 | 收益 | 风险 |
|---|---|---|---|---|---|---|
| `Engine/Source/Services/Texture.cpp` `AsyncTextureHandler` / `CreateBlpAsync` | `AsyncTextureOversizedReady()`：`m_size > 0x400000 && (int32_t)s_asyncLoadBufferUsed < 0x400000` 时放行；两处循环用 `available = available >= size ? available - size : 0` | 只有 `if (available >= m_size)` + `available -= m_size`（`available` 是 `0x400000 - used`，`used` 是 **uint32**） | **上游更快且修 bug**：>4MB（零售 11MB 皮肤）纹理在预算下永远排不上，模型永不绘制；只有 unsigned 回绕才偶然放行 | 上游 L1261-1264/1274/1285/2330；我方改前 L1234-1253/2318 | 恢复本应渲染的模型（正确性）；顺带避免长时间排队导致的进图卡顿 | 低；纯流控判断 |
| `~CTexture`（同文件） | `if (buffer) s_asyncLoadBufferUsed -= size;`（仅已启动的读有 buffer） | 无条件 `-=`（排队中被释放也扣） | **上游更稳**：排队期释放会把预算扣成负数并永久少算 | 上游 L2199 附近；我方改前 L2168 附近 | 避免预算漂移到 0（=所有读都被卡） | 低 |
| mip chain 缓冲 | `EnsureMipBits(w,h)`：`MippedImgCalcSize(...) > s_mipBitsSize` 才重分配；调用点两处；`TextureInitialize` 设 size、`TextureDestroy` 归零 | 固定 1024×1024 分配，`LockChain/LockChain2` 按贴图真实尺寸写入 | **上游更稳（内存安全）**：2048 级 BLP 越过缓冲（堆破坏/崩溃） | 上游 L88-102/752-755/1859/1967/2121；我方改前 L89/1917/2069 | 消除静默堆越界；崩溃率 | 低；仅增长路径 |
| 大纹理解码失败 | `PumpBlpTextureAsync` 失败 → `FillInSolidTexture(s_defaultColor)` 兜底 | **我方本来就有**同构兜底 | **无差别** | 我方 L1903-1909 vs 上游 L1930-1936 | — | — |
| 格式提示 | `m_colorEncoding == 3 → PIXEL_ARGB8888`（注释：Raw BLP2 像素是 BGRA，即使文件保留了 DXT 提示） | `TextureGetTextureFormats(..., m_preferredFormat, m_alphaSize)` | **上游更稳（解码正确性）** | 上游 L1854-1857；我方 L1839 | 零售 BLP 颜色错/发紫 | 低（我方 `Types.h` 已有 `m_colorEncoding`）→ **P1** |
| LRU / 淘汰 | **没有**（`s_mipBitsCache[6][6][2]` 固定分格；`TextureGxCacheClear` 全清） | **没有** | **两侧同构** | 全文件 grep 无 LRU/LRU2/evict | 不存在可搬项 | — |
| `WoW/Common/TextureCache.{h,cpp}` | — | — | **无差别** | diff 仅 3/2 行，`void*`→`HTEXTURECACHE` 改名 | — | — |

### 1.4 纹理解码 / mipmap 生成

| 位置 | 上游 | 我方 | 判断 | 证据 |
|---|---|---|---|---|
| `Engine/Source/BLPFile/blp.cpp` | — | — | **无差别** | 仅 `blp_coord` 变量名、预处理写法、空白 |
| `Engine/Source/Images/MippedImg.*` | — | — | **无差别** | 无有效差异 |

### 1.5 异步线程层

| 位置 | 上游 | 我方 | 判断 | 证据 |
|---|---|---|---|---|
| `Engine/Source/Services/AsyncFile.cpp` | `SwapProfile::Scope(SwapProfile::ASYNC)` + `SFile::GetActualFileName` 计时插桩；优先级用字面量 | 无插桩 | **无性能差别** | 线程创建/队列/`s_handlerTimeout`/`s_threadSleep`/批处理结构逐行同构；`AsyncFileReadInitialize` 调用点两侧都是 `Client_CVar.cpp`（上游 L768 / 我方 L739） |

### 1.6 预取 / 流式

| 位置 | 上游 | 我方 | 判断 | 证据 | 风险 |
|---|---|---|---|---|---|
| 预取 | `SFile2` 侧 CDN range 拉取（commit `Fetch CDN assets by range; add safe cache trim`）+ 零售原生加载 | 我方独有 `WoW/Common/ComponentCore/RetailPrefetch.cpp`：读 `RetailPrefetch.txt`、经 CascSource 预取 m2/anim/blp、`/retailPrefetch` 命令、`Data/Retail/RetailPrefetch.done` 标记 | **各有各的路** | 我方依赖 `WOWDECOMP_RETAIL_ASSETS` 开关 | 上游 CDN 路径在我方架构下不适用，**不做** |

### 1.7 DBC / 客户端表

| 位置 | 上游 | 我方 | 判断 | 收益 | 风险 |
|---|---|---|---|---|---|
| `WoW/Source/DB/ClientTables.cpp` | 21 张补充表 | 7 张（缺表打 `Unsupported supplemental client table`） | **上游更新（功能覆盖）** | 更多零售表可读 → 功能 | 需零售表结构定义，P1/P2，非速度 |

### 1.8 字体 / 音效 / AddOn / 内存池

| 位置 | 上游 | 我方 | 判断 |
|---|---|---|---|
| `Gxu/GxuFont*`、`AddOns.cpp`、`SoundInterface2*` | 较小 | 我方文件更大更全 | **我方更全**，无投资点 |
| `Os/Win64/OsMemory.cpp` | 3007 行 | 7237 行（自有分配器/池） | **我方更全**，上游无池化改动可搬 |

### 1.9 地图 / 地形加载

| 位置 | 上游 | 我方 | 判断 | 收益 | 风险 |
|---|---|---|---|---|---|
| `WoW/World/Map.cpp` | 软换图、`LoadUnion`、`ReadWdtTiles` 原生 WDT 分块、`ProfileMark` 分段计时 | 我方有 `CameraClient`/`CrashContext`/`TakeAdtOverride` 钩子；无原生 WDT 分块、无分段计时 | **上游更新 + 可度量** | 进图时间测量（先度量再谈优化） | 大段改造，**P1（度量）/P2（实现）** |

### 1.10 M2 模型加载

| 位置 | 上游 | 我方（改动前） | 判断 | 证据 | 收益 | 风险 |
|---|---|---|---|---|---|---|
| `M2Model.cpp` 序列 id 探测 | `ProbeSequenceIndex`：`step <= hashCount` 有界 + 跳过越界 index + 线性回退 | 5 处无界 `for (uint32_t step = 1; m_sequences[index].m_id != id; step++)`，只在命中 `0xFFFF` 空槽时 break | **上游更稳（修死循环）**：id 哈希表满且无该 id 时永不终止，`CGUnit_C::PostInit` 里卡死客户端 | 上游 L1155-1184 + 6 处调用；我方改前 L1273/1365/1415/2451/7454 | 生成单位不再卡死/冻结 | 低 |
| `M2Shared.cpp` 别名链 | `LowPrioritySequenceChainValid()` 校验 alias 走通 + variation 环闭合，坏链拒绝加载并记 `Logs/M2Alias.log` | 只有 `guard < count` 跳出（防冻结），但**不拒绝**：截断后把错的 .anim 流进序列 | **上游更稳（修崩溃）**：`FindKey` 里用错 anim | 上游 L2336-2366 + L2255 调用；我方改前 L2180/2227 | 导入模型播放规范动画而不是崩溃/错帧 | 低-中；拒载会让个别坏模型的某条动画缺失（比崩溃好） |

### 1.11 零售解码缓存

| 位置 | 上游 | 我方（改动前） | 判断 | 证据 | 收益 | 风险 |
|---|---|---|---|---|---|---|
| `Retail/DecodedCache.*` | `AssetDiskPath()`：`absolute().lexically_normal().make_preferred()` + `\\?\`（UNC 加 `\\?\UNC\`） | 直接用调用方给的 path | **上游更稳**：命名 CASC 资源常超 MAX_PATH，缓存**永远写不出去**（每次进游戏重新解码） | 上游 `.h` L10-18 / `.cpp` L21、L39；我方改前 `.h` 无该函数、`.cpp` L21/L38 | 长目录下缓存真正命中 → 重复解码开销消失 | 低 |

### 1.12 启动期各阶段耗时来源

**结论：本批不做任何"猜出来的性能优化"。** 上游 `ProfileMark` / `feat(seamless-ocean): per-phase frame profiler` 都是**计时插桩**，说明上游自己也在"先量再改"。我方目前没有启动/登录/建号/进图的分段计时数据，任何声称"能省 X ms"的改动都是无证据的。建议（不在本批）：在 `Client.cpp` 启动链 + `Map.cpp` 进图链各加 6-8 个 `ProfileMark` 式打点（复用 `OsGetAsyncTimeMs`），先拿到基线再排优化顺序。

## 2. 优先级表

### P0（低风险、高收益，本批已全部落地并编译）
1. 纹理流式预算放行超 4MB 读取 —— 修"模型永不绘制"
2. mip chain 缓冲按待解码尺寸增长 —— 修 2048 级 BLP 堆越界
3. M2 序列 id 探测有界化 + 线性回退 —— 修生成单位时死循环
4. DecodedCache 长路径（`\\?\`）—— 修长目录下缓存永久写不出

### P1（中风险 / 需要多文件或数据）
- **P1-a（已做）** M2 别名链校验 + 拒绝 + `Logs/M2Alias.log` —— 修错 .anim 流入 `FindKey` 的崩溃
- P1-b `m_colorEncoding == 3 → PIXEL_ARGB8888`（上游 L1854-1857）—— 零售 BLP 颜色错误；单点、低风险，**建议下一批**
- P1-c `Map.cpp` / `Client.cpp` 分段计时插桩（先度量，不改行为）
- P1-d `ClientTables` 7 张 → 21 张（功能覆盖，需零售表定义）

### P2（高风险或收益不明，本批不做）
- 零售原生地形/建筑：`Retail/RetailTerrain.*`(34.8KB)、`RetailWmo.*`(13.9KB)、`PackedArchives.*`(5.0KB) + CascSource 改造 —— 功能不是速度，且要动我方 CascSource
- `SFile2-Core` 的 `VirtualAssets` / `EmbeddedFiles` / 零售表合并 —— 触碰我方 CoA 钩子区
- `OsMemory` 池化 —— 我方实现本就比上游全
- CDN range 拉取 + safe cache trim —— 我方不走 CDN 路径

### 明确「不在本批做」及理由
| 项 | 理由 |
|---|---|
| 用上游 `IOMpqUnit.cpp` 替换我方 | 会退掉我方越界防护（我方更稳），且上游此路径更慢 |
| 搬 `SwapProfile` 插桩 | 我方已有 CrashContext/计时体系，纯诊断无性能收益 |
| 找"纹理 LRU" | 两侧都没有 LRU，不存在该优化 |
| 搬 `RetailPrefetch` ↔ 上游预取 | 架构不同（我方读本地清单预取，上游走 CDN range） |
| 任何"启动更快"的改动 | 无我方实测基线，属无证据优化 |

## 3. 与既有改动的冲突核对（逐条）

| 我方既有改动 | 本批是否触碰 | 证据 |
|---|---|---|
| Phase2 HWID 上报（`Wow/Source/WowServices/HwidTrailer.*` + `Grunt.cpp` `PackLogon` 尾部） | **否** | 本批只改 `Engine/Source/Services/Texture.cpp`、`Engine/Source/Model2/M2Model.cpp`、`Engine/Source/Model2/M2Shared.{h,cpp}`、`Engine/Source/Retail/DecodedCache.{h,cpp}` |
| ping 完整版（`CoA/Source/Modules/Ping.{h,cpp}` + Lua 注入） | **否（我未改动）** | 但注意：`Ping.cpp` 在 07:14:19 被**另一个 worker** 改过，不是我 |
| 自定义图标（`scripts/make_waystone_icon.py` → `waystone.ico` + `waystone.rc` `OBJECT_DEPENDS`） | **否** | 链接命令里 `waystone.rc.res` 未变；改动都是 .cpp/.h |
| 预览缩放 | **否** | 位于 Frame/UI 侧，本批未触碰 |
| CreatureType.dbc 修正 | **否** | 数据侧 |
| CreateCharacter 默认职业 / Atlas 兜底 | **否** | Lua/XML 侧 |
| `Texture.cpp` 我方钩子 `g_textureCreateHook`（供 `CoA::CrashContextClient`） | **保留未动** | 声明 L22-23 原样；本批改动点在 `AsyncTextureHandler`、`CreateBlpAsync` 预算判断、`~CTexture`、`EnsureMipBits`，均不涉及 hook 调用点 |
| `M2Shared.cpp` 我方 `EsteriaHooks.h` / `CascSource.h` 依赖 | **保留未动** | 只新增成员函数定义与调用 |

## 4. 已落地改动（每项可单独回滚）

源码树无 git（`CoA-Client/.gitignore` 第 12 行 `/src/` 把整棵树忽略、全树无嵌套 `.git`），因此逐项提交放在影子仓库 `D:\DSH-source\.tmp-cacheport\srcgit`，补丁在 `.tmp-cacheport\patches\`：

| 主题 | 文件 | 影子提交 | 补丁 | 回滚 |
|---|---|---|---|---|
| baseline（P0-1 之前） | `Engine/Source/Services/Texture.cpp` | `1156b7e` | — | — |
| P0-1 纹理预算放行 | `Texture.cpp` | `e96cc7a` | `P0-1-texture-budget.patch` | `git -C srcgit diff e96cc7a~1 e96cc7a \| git apply -R -p1`（在客户端根目录） |
| P0-2 mip chain 增长 | `Texture.cpp` | `1877efe` | `P0-2-texture-mipbits.patch` | 同上 |
| P0-3 序列探测有界 | `M2Model.cpp` | `c56254f` | `P0-3-m2-probe.patch` | 同上 |
| P0-4 长路径缓存 | `DecodedCache.{h,cpp}` | `adf42a3` | `P0-4-decodedcache-longpath.patch` | 同上 |
| P1-a 别名链拒绝 | `M2Shared.{h,cpp}` | `c1e62d7` | `P1-a-m2-alias-chain.patch` | 同上 |

构建（沿用该仓既有 `out\build\x64-Release`，未新建）：
```
set PATH=C:\Program Files (x86)\Microsoft Visual Studio\Installer;%PATH%
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
cd /d D:\DSH-source\CoA-Client\src\customracescoa\out\build\x64-Release
ninja CoA64.exe
```
（ninja 目标名是 `CoA64.exe`，不是 `CoA64`；`vcvars64.bat` 需要 Installer 目录在 PATH 里，否则找不到 `vswhere.exe`）

## 5. 验收方式（可观测，不是"编译通过"）

| 改动 | 怎么看出生效 |
|---|---|
| P0-1 预算放行 | 找一个贴图 >4MB 的模型：改动前该模型**永远白/透明**（只有等 unsigned 回绕才偶尔出图）；改动后进视野即正常出图。开发期可在 `CreateBlpAsync` 的排队分支加临时日志打印 `m_filename`+`m_size` |
| P0-2 mip 增长 | 2048 级 BLP（零售皮肤）不再静默踩堆：改动前表现为偶发崩溃/花屏，改动后正常；可用 Application Verifier 或 `gflags` 页堆复核 `s_mipBits` 写入不再越界 |
| P0-3 序列探测 | 生成"导入模型"单位（id 哈希表满且缺该 id 的模型）：改动前客户端在 `CGUnit_C::PostInit` **卡死**，改动后正常生成并站住 |
| P0-4 长路径 | 把缓存根目录设成 >260 字符的长路径（或用 task-local 临时目录）：改动前 `Data\Retail\...` 缓存**永远不出现**（每次重新解码），改动后在目录里能看到 `.wdc` 缓存文件 |
| P1-a 别名链 | 用坏链模型播动画：改动前卡死或 `FindKey` 崩溃，改动后该序列不播但客户端稳定；`Logs\M2Alias.log` 出现 `broken alias chain: <model> sequence index=... ` 行（前 64 条） |