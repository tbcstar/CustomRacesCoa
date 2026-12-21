<!-- meta: summary="r32 技术设计：保留原命中语义，新增第三级显示设备兜底（通用/合成 VideoHardware 记录 + videoID=1）；gx.log 单行 DisplayProbe 完整取证并在致命框前 flush；r27 读失败只加只读观测点。" -->
基线依赖：docs/teamflow/20261221-r31-maxfps-defaults-300-60、docs/teamflow/20261221-r30-vsync-default-off（基线提交 `b1624b4a`；r26–r31 行为不得回退）

# r32 显示设备探测兜底与可观测性 · 技术设计（TECHNICAL）

> 项目形态：C++ / CMake / MSVC 的 WoW 3.3.5a 客户端（Vulkan 默认 API）。无 Web 前端、无 HTTP API、无前端状态管理；本文的「接口」指 C++ 模块签名与 `gx.log` 文本契约。

## 1. 结论（架构判断）

- 不新增渲染/设备模块，不改 `SetVideoIdx` 的匹配语义，不改 `GxAdapterID` / `GxAdapterInfer`。在 `ConsoleDetectDetectHardware` 原有两级检测（精确 VID/DID → `0xFFFF` + 推断 DID）之后增加第三级「兜底」：**只有当本机枚举到显示适配器（或适配器 ID/推断成功）且前两级未命中时**，选一条通过字段范围校验的通用 `VideoHardwareRec`；没有可用通用记录时使用编译期内置的合成记录；`m_videoID = 1`、`m_videoHw` 直接指向该记录，继续原有启动流程。
- 把「选哪条路」抽成无 OS 依赖的纯函数模块 `WoW/Source/ConsoleDevice/DisplayFallbackPolicy.{h,cpp}`，离线单测可覆盖全部分支与日志字段；`ConsoleDetect.cpp` 只负责采集证据、调用纯函数、执行分支与落盘。
- 所有兜底/失败/正常命中路径都写一行可 grep 的 `DisplayProbe:` 记录到既有 `Logs\gx.log`；兜底与致命前调用新增 `GxLogFlush()`（内部 `SLogFlushAll()`），保证缓冲落盘。r27 的读失败语义只加只读观测（包装既有钩子后原样转发），不改 DBC 头部致命面。
- **回归定因状态**：静态核查可确认 r30/r31 与检测链无关、r27 的「DBC 记录体读失败被 `LoadRecords` 忽略」路径在代码上成立；但无故障玩家新旧 exe 的 `gx.log`/版本前不能断言它已发生。设计同时交付「修根因所需证据」与「兜底放行」，不把兜底当根因结论。

## 2. 基线核查（AC-1 / AC-3）

### 2.1 r30 / r31：与本次故障无关（静态核对）

| 提交 | 改动面 | 未触及的检测面 |
|---|---|---|
| r30 `943e84f9` | `WoW/Source/ConsoleDevice/ConsoleDetect.cpp:50-58` `s_formats[]` 7 条构造的 vsync 实参 1→0；`ConsoleDevice_CVar.cpp:567` `gxVSync` 默认 `"0"`；`ConsoleDevice.cpp` 桌面/回退格式 vsync 字段 | `SetVideoIdx`（`ConsoleDetect.cpp:95-104`）、`GxAdapterID`（`:173`）、`GxAdapterInfer`（`:180`）、`m_videoID` 判定与 `ShowFatalMessageBox`（`:184-186`）；`git show --stat 943e84f9` 仅上述源码文件 |
| r31 `b1624b4a` | `ConsoleDevice_CVar.cpp:581-582` `maxFPS` 默认 200→300、`maxFPSBk` 30→60 | 检测链零改动（`git show --stat b1624b4a` 仅该源码文件与测试/门禁） |

结论：r30/r31 不能产生 `Failed to find a suitable display device` 这个分支；排除。

### 2.2 r27 `ea9dd772` 候选路径（代码上成立，待现场证据定性）

1. `Engine/Source/BlizzardCore/SFile2-Core.cpp:855-856`：读失败时调用 `g_sfileReadFailedHook(file->m_name, ...)`（全局指针定义于 `:246-247`），随后 `SErrSetLastError(38)`、`return 0`，不再 `SErrDisplayAppFatal(0x85100086)`。钩子安装见 `CoA/Source/Modules/AttachFixesClient.cpp:415`，实现 `:94-96` → `AttachFixes::LogReadFailedOnce`（`CoA/Source/Modules/AttachFixes.cpp:45`）。
2. `WoW/Source/DB/WowClientDB.h:101-171` 的 `Load`：`OpenEx` 失败、signature / 记录数 / 列数 / 行大小 / 字符串长度读取失败仍走 `SErrDisplayAppFatalCustom(0x85100079, ...)`（`SFileReadFile` 失败后立刻检查，r27 只让调用返回 0，这里的致命判断仍在）→ **头部失败仍是既有致命框，不是本句**。
3. `WowClientDB<T>::LoadRecords`（`:196-226`）的 `this->m_records[i].Read(f, this->m_strings);`（`:201`）**不检查 bool 返回值**；`VideoHardwareRec::Read`（`WoW/Source/DB/Rec/VideoHardwareRec.cpp:26-80`）对 23 个字段任一读取失败返回 false，且失败时部分字段可能未读到。r27 前该失败在 `SFileReadFile` 内致命；r27 后 `Load` 继续 `m_loaded=1`，DB 里是未完整记录。
4. `Load` 在 `m_numRecords == 0` 时 `return 0`（`:127-130`），`m_loaded` 保持 0：这是**合法的空 DB 形态（B 类）**，与 r27 无关但同为本句致命框的候选前置。
5. 检测链：`ConsoleDetect.cpp:167` `g_videoHardwareDB.Load`；`:173-175` `GxAdapterID` 成功→`SetVideoIdx` 按 `m_vendorID + m_deviceID` 精确比较（`:95-104`）；`:177-187` 未命中→`vendorID=0xFFFF`、`GxAdapterInfer` 推断得到 1/2/3（`Win64/CGxDevice.cpp:228-258`）→再 `SetVideoIdx`；仍为 0 才 `ShowFatalMessageBox(11, ...)` → `exit(0)`（`:108-115`）。记录体读失败/空 DB 都会让两条路都查不到 → 落到本句。
6. **成立条件**：`VideoHardware.dbc` 头与字符串表读取成功，但至少一条记录的字段 `SFileReadFile` 失败（例如 MPQ 分块/压缩数据损坏或截断），且该机器没有可用的通用 `0xFFFF` 记录命中。**待证伪点**：若现场 `MissingFiles.txt` 无 `DBFilesClient\VideoHardware.dbc`，或 `gx.log` 的 `dbReadFailed=0`，则排除 C 类，转 A/B 类判断。
7. r26/r28/r29 的改动面经 `git show --stat` 仅涉及模型/日志调用点/地形 fourcc，不进入 `ConsoleDetect.cpp` 与 `VideoHardware.dbc` 读取链；若后续发现其他提交触及这两处，再补核查。

### 2.3 「为什么旧 exe 行、新 exe 不行」的候选与判据

| 候选 | 是否成立 | 修复动作 / 证据 |
|---|---|---|
| r27 记录体读失败被忽略 → DB 记录不完整 | 代码路径成立，待现场 | 若 `gx.log` 有 `dbReadFailed=1` 且 `MissingFiles.txt` 有该 DBC：根因在「损坏资源 + LoadRecords 忽略返回值」。r32 只保证日志可判别并让有显示设备的机器兜底继续；不改变 r27 裁决与 DBC 头部致命面。**修复根因的后续项**：在 `LoadRecords` 检查 `Read` 返回值并整表拒绝/丢弃不完整记录（需另立需求，因为会改 `WowClientDB.h` 共享模板与其它 DBC 行为），本需求不做。 |
| `m_numRecords==0` 空 DB（合法） | 形态存在，待现场 | `dbNumRecords=0, dbLoaded=0, dbReadFailed=0` → B 类；兜底放行，日志可查。 |
| DB 正常但未收录该 VID/DID | 形态存在，待现场 | `dbReadFailed=0, dbNumRecords>0, dbLoaded=1, matchStage=none, adapterIdRet=1` → A 类；兜底放行。 |
| 真无可用显示设备 | 形态存在，待现场 | `displayAdapterCount=0, adapterIdRet=0, inferRet=0` → D 类；仍弹原文案并退出。 |
| r30 vsync / r31 maxFPS | 排除 | 见 2.1。 |
| 其它（驱动/远程桌面/权限/显卡切换） | 未排除但非近期提交 | 由 `DisplayProbe` 行 + 既有 `Error.txt` 定位；本次不改远程桌面限制（非目标）。 |

## 3. 方案比较与选择（AC-5）

| 方案 | 优点 | 否决/采纳理由 |
|---|---|---|
| A 放宽 `SetVideoIdx`（按 vendor、后缀或模糊匹配） | 改动小 | **否决**。`SetVideoIdx` 同时服务正常与推断路径，放宽后坏设备/不匹配的卡可能套用不相关画质配置，违背 AC-6 与风险 5。 |
| B 往 `VideoHardware.dbc` 补通用记录 | 数据驱动 | **否决**。要重打包 MPQ；DB 为空/读失败/缺失时无效，且扩大范围（非目标声明不重做 DB 数据）。 |
| C 只依赖 `GxAdapterInfer` 已有 `0xFFFF` 记录 | 不改数据 | **不足**。AC-12 ⑤ 要求 Infer 失败也兜底；且 DB 为空时无 `0xFFFF` 记录可命中。现有推断路径原样保留作为第二级。 |
| D（采纳）**保留原两级 + 第三级兜底**：有显示设备证据且前两级未命中 → 选安全通用/合成 `VideoHardwareRec`，`videoID=1` | 不改匹配语义与命中路径；DB 空/读失败/未收录统一覆盖；无设备仍 fatal | **采纳**。安全记录源优先级：① DB 中 id ∈ {1,168,169,170} 且 `m_vendorID==0xFFFF` 且通过 `DisplayVideoHwRecordSafe` 的通用记录（沿用 `ConsoleDetectSaveHardware` 的 `genericVideo` 约定，`ConsoleDetect.cpp:141`）；② 否则编译期合成记录。 |

**可用设备判据（写入纯函数）**：`displayAdapterPresent`（`EnumDisplayDevicesA` 枚举到任意适配器）∨ `adapterIdOk`（`GxAdapterID` 返回 1，VID/DID 非零）∨ `adapterInferOk`（`GxAdapterInfer` 返回 1 且推断 DID≠0）。三者皆假 → `DisplayPolicy_Fatal`。探测不预测 Vulkan 初始化结果（那仍由既有 Gx 设备初始化错误路径负责）；本方案只保证「不因 DB 异常把有显示设备的机器判死」。

**不降画质/不写死（anti-goal 2）**：`ConsoleDetectSaveHardware` 在本次启动使用了兜底时（模块静态 `s_usedDisplayFallback`）跳过 `Hardware changed` 询问并将 `changed=false`，仍照原逻辑把 `HWVideoID=1` 等写入注册表（`:154-157`）。这样已有 `Config.wtf` 的 `gxResolution`/画质 cvar 不被默认值覆盖，第二次启动因 `genericVideo`（`videoID==1`）不再弹提示；首次启动（`s_hwDetect=1`）仍按合成记录给中等默认（1024×768、doodad 密度 16、粒子 0.5、可视距离 50），不是最低档。正常命中路径不改此函数行为。

## 4. 数据模型与存储

- **不新增持久化结构**。仍用 `g_videoHardwareDB`（`WowClientDB<VideoHardwareRec>`，行 92 字节、23 列，`VideoHardwareRec.h`）与注册表 `World of Warcraft\\Client\\HWVideoID`。
- 新增静态合成记录（只读，进程内一份，非 DB 成员）：
  - `m_id=1, m_vendorID=0xFFFF, m_deviceID=0`；`m_farclipIdx=2, m_terrainLoddistIdx=0, m_terrainShadowLod=1, m_detailDoodadDensityIdx=2, m_detailDoodadAlpha=255, m_animatingDoodadIdx=0, m_trilinear=1, m_numLights=2, m_specularity=1, m_waterLodidx=0, m_particleDensityIdx=1, m_unitDrawDistIdx=1, m_smallCullDistIdx=1, m_resolutionIdx=4, m_baseMipLevel=0, m_oglOverrides="", m_d3DOverrides="", m_fixLag=0, m_multisample=0, m_atlasdisable=0`。
  - 取值依据：`ConsoleDetectSetDefaults`（`ConsoleDetect.cpp:62-85`）对 `s_farClip[2*video+cpu]`（len 10）、`s_detailDoodadDensity[4]`、`s_animatingDoodads[2]`、`s_waterLOD[2]`、`s_particleDensity[8]`（2*video+cpu）、`s_unitDrawDist[8]`、`s_smallCull[8]`、`s_formats[7]` 的下标必须落在范围内；上值全部经 `DisplayVideoHwRecordSafe` 校验。
- **日志即诊断记录**：`Logs\gx.log`，格式见 §6；不写任何用户名/机器名/显示器名，只写适配器 `DeviceID`（PCI 路径串）与十六进制 ID。

## 5. 模块与接口（API）

### 5.1 新增 `WoW/Source/ConsoleDevice/DisplayFallbackPolicy.h` / `.cpp`（纯函数，无 Windows/Vulkan/Gx 依赖）

```cpp
enum EDisplayPolicyDecision : int32_t {
    DisplayPolicy_DbHit = 0,
    DisplayPolicy_InferHit = 1,
    DisplayPolicy_Fallback = 2,
    DisplayPolicy_Fatal = 3,
};

struct DisplayPolicyInput {
    bool adapterIdOk;            // GxAdapterID() != 0
    bool adapterInferOk;         // GxAdapterInfer() != 0 && inferDeviceId != 0
    bool displayAdapterPresent;  // EnumDisplayDevices 枚举到 >=1 个适配器
    bool exactHit;               // 一级 SetVideoIdx 命中且 GetRecord(m_videoID) != nullptr
    bool inferHit;               // 二级 SetVideoIdx 命中且 GetRecord(m_videoID) != nullptr
};

struct DisplayPolicyDecision { EDisplayPolicyDecision decision; const char* branch; };
struct DisplayProbeLog { /* 见 §6 字段：branch, adapterIdRet, vendorId, deviceId, driverVersionHi/Lo, driverSource, displayAdapterCount, displayPrimary, rawDeviceId, rawDeviceIdStatus, inferRet, inferVendorId, inferDeviceId, dbLoaded, dbNumRecords, dbReadFailed, setVideoIdxHit, matchStage, matchedVideoId, finalVideoId, videoHwSource */ };

DisplayPolicyDecision DisplayFallbackDecide(const DisplayPolicyInput& input);
bool DisplayVideoHwRecordSafe(const VideoHardwareRec& rec);
void DisplayBuildSyntheticVideoHw(VideoHardwareRec& out);
uint32_t DisplayFallbackVideoId();                 // 固定 1（同 genericVideo 约定）
void DisplayFormatProbeLog(const DisplayProbeLog& probe, char* out, uint32_t size);
```

- `DisplayFallbackDecide` 判定顺序：`exactHit → DbHit`；`inferHit → InferHit`；`adapterIdOk || adapterInferOk || displayAdapterPresent → Fallback`；否则 `Fatal`。`branch` 常量：`"db_hit" | "infer_hit" | "fallback" | "fatal_no_device"`。
- `DisplayVideoHwRecordSafe`：`m_farclipIdx∈[0,4]`、`m_detailDoodadDensityIdx∈[0,3]`、`m_animatingDoodadIdx∈[0,1]`、`m_waterLodidx∈[0,1]`、`m_particleDensityIdx∈[0,3]`、`m_unitDrawDistIdx∈[0,3]`、`m_smallCullDistIdx∈[0,3]`、`m_resolutionIdx∈[0,6]`、`m_oglOverrides!=nullptr && m_d3DOverrides!=nullptr`；其余字段不索引数组。仅用于**兜底候选**筛选，不校验正常命中记录（保持 AC-7）。
- `DisplayBuildSyntheticVideoHw`：按 §4 常量填满全部 23 个字段（含两个字符串指针），保证 `ConsoleDetectSetDefaults` 与 `ConsoleDevice.cpp:485-490` 的 override 读取安全。

### 5.2 `Engine/Source/Gx/Gx.h` / `Gx.cpp`

```cpp
void GxLogFlush();   // Gx.cpp 实现：SLogFlushAll();（storm.h 已声明，Gx.cpp 已包含）
```

`CGxDevice::Log`（`CGxDevice.cpp:1526-1551`）不受影响（r28 门禁钉住其 out-of-line 符号）。

### 5.3 `WoW/Source/ConsoleDevice/ConsoleDetect.cpp`（判定链与日志接入）

对外签名不变：`void ConsoleDetectDetectHardware(Hardware&, bool&)`、`void ConsoleDetectSaveHardware(const Hardware&, bool&)`。文件内新增 static 辅助（不导出）：

- `static void VideoDbReadFailedHook(const char* name, const char* archive)`：若 `name` 含 `VideoHardware.dbc`（大小写不敏感）且尚未记录，置 `s_videoDbReadFailed=true` 并写一行 `DisplayProbe: dbReadFailed file=VideoHardware.dbc archive=<archive>` 后 `GxLogFlush()`；**无论是否匹配都调用 `s_prevReadFailedHook(name, archive)`（原样转发）**。
- `static bool ProbeDisplayAdapters(int32_t* count, bool* hasPrimary, char* rawDeviceId, uint32_t rawSize, const char** status)`：`EnumDisplayDevicesA(nullptr, i, &dd, 0)` 循环计数、取 `DISPLAY_DEVICE_PRIMARY_DEVICE` 的 `dd.DeviceID` 原串（不做截断外的改写）。`status`：`ok` / `no_primary` / `empty`（空串）/ `failed_at_<i>`。
- `static void LogDisplayProbe(const DisplayProbeLog& probe)`：`char line[2048]; DisplayFormatProbeLog(probe, line, sizeof(line)); GxLog("%s", line);`。**每次启动最多 1 行 `DisplayProbe:`（读失败钩子最多再加 1 行 `dbReadFailed`），绝不逐帧。**
- `static const VideoHardwareRec* PickFallbackRecord(uint32_t* outId, const char** outSource)`：按 {1,168,169,170} 取 `GetRecord`，要求 `m_vendorID==0xFFFF` 且 `DisplayVideoHwRecordSafe`；全不满足时用函数内静态合成记录并返回 `source="synthetic"`。

## 6. `gx.log` 取证契约（AC-9 / AC-10 / AC-2）

落盘路径：客户端运行目录 `Logs\gx.log`（`CGxDevice::LogOpen` → `SLogCreate("Logs\\gx.log", 0, ...)`，`CGxDevice.cpp:1464-1472`；`ConsoleDevice.cpp:312` 在检测前打开）。

### 6.1 行格式（一行，字段名固定，供 `findstr`/grep）

```
DisplayProbe: branch=<db_hit|infer_hit|fallback_db_generic|fallback_synthetic|fatal_no_device> adapterIdRet=<0|1> vid=0x%04X did=0x%04X dverHi=0x%08X dverLo=0x%08X driverSource=<enumdisplay|d3d9|none> displayAdapterCount=<n> displayPrimary=<0|1> rawDeviceId="<DeviceID 或空>" rawDeviceIdStatus=<ok|no_primary|empty|failed_at_n> inferRet=<0|1> inferVendor=0x%04X inferDid=0x%04X dbLoaded=<0|1> dbNumRecords=<n> dbReadFailed=<0|1> setVideoIdxHit=<0|1> matchStage=<none|exact|generic> matchedVideoId=<n> finalVideoId=<n> videoHwSource=<db|synthetic>
```

- `vid/did` 是 `GxAdapterID` 返回值（原始、未改写）；`inferVendor/inferDid` 是 `GxAdapterInfer` 之后 `m_videoDevice` 的值（`0xFFFF` / 推断 1/2/3 或 0）；两者都保留。`driverSource=enumdisplay` 表示 VID/DID 来自 `EnumDisplayDevices` 主适配器串（此时 dver 为 0，因 `DeviceAdapterID` 的 D3D9 分支才填 DriverVersion，见 `Win64/CGxDevice.cpp:186-220`）；`d3d9` 表示由 `GetAdapterIdentifier` 取得；`none` 表示未取到。
- `rawDeviceId` 仅当 `displayPrimary=1` 且原串非空时写入；否则 `""` 且 `rawDeviceIdStatus` 说明原因（`no_primary`/`empty`/`failed_at_i`）。
- 读失败钩子行：`DisplayProbe: dbReadFailed file=VideoHardware.dbc archive="<来源 MPQ 文本>"`（读失败首次且仅一次；`archive` 由 `SFile2-Core` 传入，可能含换行→输出前把 CR/LF 替换成空格）。

### 6.2 落盘时机

- 判定出 `Fatal`：先 `LogDisplayProbe`（此时字段完整）→ `GxLogFlush()` → `ShowFatalMessageBox(11, "Failed to find a suitable display device.  Exiting program.")`（函数内 `exit(0)` 不变，`ConsoleDetect.cpp:108-115`）。
- `Fallback`：选记录、赋值 `m_videoID=1` / `m_videoHw` → `LogDisplayProbe` → `GxLogFlush()` → 继续（不调用致命框、不 exit）。
- `DbHit` / `InferHit`：赋值后（沿用 `GetRecord(m_videoID)`）→ `LogDisplayProbe`（不强制额外 flush，沿用原缓冲策略；`gx.log` 单行有界）。
- 兜底前记录 `s_usedDisplayFallback=true`（每次 Detect 开头重置）；`ConsoleDetectSaveHardware` 见该标志时不算 changed、不弹询问，仍保存注册表 ID。`ConsoleDetectSaveHardware` 的 normal 分支及末尾原有 `ConsoleDetectDetectHardware():` 日志块保持。
- 为什么必须 flush：`SLogVWrite` 仅在缓冲 ≥ `0xC000` 时 `FlushLog`（`Engine/Source/Storm/Source/Win64/SLog.cpp:459-461`）；`ShowFatalMessageBox` 直接 `exit(0)`，不 flush 会丢诊断。

### 6.3 四类原因判别表（仅凭 `gx.log`）

| 类 | 特征组合 | 结论 / 动作 |
|---|---|---|
| A 旧 DB 未收录 | `dbReadFailed=0 && dbLoaded=1 && dbNumRecords>0 && matchStage=none && (adapterIdRet=1 \|\| inferRet=1)`，`branch=fallback_*` 或 `fatal_no_device`（后者仅当无设备） | 数据库未收录；兜底放行。 |
| B DB 为空 | `dbNumRecords=0 && dbLoaded=0 && dbReadFailed=0 && branch=fallback_*` | 合法空 DB；兜底放行。 |
| C 读失败（r27） | `dbReadFailed=1`（有 `DisplayProbe: dbReadFailed ...` 行；`Logs\MissingFiles.txt` 有 `VideoHardware.dbc` 与来源 MPQ）；若记录体失败通常 `dbLoaded=1 && dbNumRecords>0` | r27 记录体读失败路径；兜底放行，另记根因后续项（§2.3）。若头部失败，进程在 `Load` 内先走既有 0x85100079 致命（`Error.txt`），但钩子行已在 `gx.log`。 |
| D 真无设备 | `adapterIdRet=0 && inferRet=0 && displayAdapterCount=0 && branch=fatal_no_device` | 仍弹原文案并退出；与 A/B/C 不混判。 |

## 7. 判定链实现要点（伪代码）

```cpp
// ConsoleDetectDetectHardware 内（保留开头远程桌面判断）
s_videoDbReadFailed = false; s_usedDisplayFallback = false;
s_prevReadFailedHook = g_sfileReadFailedHook;
g_sfileReadFailedHook = VideoDbReadFailedHook;
g_videoHardwareDB.Load(__FILE__, __LINE__);        // 仅此窗口接管钩子
g_sfileReadFailedHook = s_prevReadFailedHook;
bool dbUsable = g_videoHardwareDB.m_numRecords > 0 && g_videoHardwareDB.m_records != nullptr;
// cpu/mem 计算照旧
hardware.m_videoID = 0;
DisplayPolicyInput in{}; in.displayAdapterPresent = ProbeDisplayAdapters(...);
in.adapterIdOk = GxAdapterID(hardware.m_videoDevice.m_vendorID, ..., ...) != 0;
capture vid/did/dver here (before infer overwrites deviceID);
VideoHardwareRec* hit = nullptr;
if (in.adapterIdOk && dbUsable) { SetVideoIdx(hardware); hit = hardware.m_videoID ? g_videoHardwareDB.GetRecord((int32_t)hardware.m_videoID) : nullptr; in.exactHit = hit != nullptr; if (!in.exactHit) hardware.m_videoID = 0; }
if (!in.exactHit) {
    hardware.m_videoDevice.m_vendorID = 0xFFFF;
    in.adapterInferOk = GxAdapterInfer(hardware.m_videoDevice.m_deviceID) != 0 && hardware.m_videoDevice.m_deviceID != 0;
    if (in.adapterInferOk && dbUsable) { SetVideoIdx(hardware); hit = hardware.m_videoID ? g_videoHardwareDB.GetRecord(...) : nullptr; in.inferHit = hit != nullptr; if (!in.inferHit) hardware.m_videoID = 0; }
}
DisplayPolicyDecision d = DisplayFallbackDecide(in);
if (d.decision == DisplayPolicy_Fatal) { LogDisplayProbe(...); GxLogFlush(); ShowFatalMessageBox(11, "Failed to find a suitable display device.  Exiting program."); }
if (d.decision == DisplayPolicy_Fallback) {
    const char* source = "db"; const VideoHardwareRec* rec = PickFallbackRecord(&id, &source);
    hardware.m_videoID = id; hardware.m_videoHw = const_cast<VideoHardwareRec*>(rec);
    s_usedDisplayFallback = true; LogDisplayProbe(...); GxLogFlush();
} else {
    hardware.m_videoID = (uint32_t)hit->m_id; hardware.m_videoHw = hit; LogDisplayProbe(...);
}
// 其后 m_soundIdx / m_cpuHw / m_soundHw / SaveHardware / 原日志块照旧
```

- `SetVideoIdx` 本体（`:95-104`）不改；DB 访问加了 `m_records != nullptr` 守卫（防畸形 DB 空指针）。
- 不改变正常命中路径的顺序与结果：`GxAdapterID` 成功且 `SetVideoIdx` 命中 → `GetRecord` 非空视为 exactHit → 跳过 infer；`m_videoID`、`m_videoHw`、默认值计算与基线一致（AC-7）。
- 若 `SetVideoIdx` 设了 `m_videoID` 但 `GetRecord(m_videoID)==nullptr`（畸形 DB 的 `m_id` 越界），视为未命中并进入兜底/致命，不再空指针解引用（AC-11）。

## 8. 边界与风险

1. **无设备**：`EnumDisplayDevicesA` 枚举 0、`GxAdapterID` 返回 0、`GxAdapterInfer` 返回 0/推断 DID=0 → `Fatal`，原文案与 exit 保持。隐藏的「有显示适配器但无 Vulkan」机器会走兜底进入既有 Vulkan 初始化失败路径，不会黑屏静默；这是有意的判据边界（本需求不新增 Vulkan 能力探测）。
2. **畸形 DB**：`m_numRecords<0`、`m_records==nullptr`、`m_id` 越界、空字符串指针：`dbUsable` 守卫 + `GetRecord` 范围检查 + `DisplayVideoHwRecordSafe` 候选校验 + 合成记录兜底；不越界、不崩溃。`m_numRecords` 很大但读失败无法逐条验证——只依赖 `m_records` 非空与 `GetRecord` 自身范围检查，不新增大循环。
3. **重复启动**：合成/通用记录 id 恒为 1（在 `genericVideo` 集合内），注册表 `HWVideoID` 写入后第二次一致；兜底分支不再触发 `Hardware changed` 询问，也不覆盖已有 `Config.wtf` 画质/分辨率。
4. **首次启动**：`hwDetect=1` 会按合成记录（1024×768 中等档）应用默认值并保存；这是首次无配置的既有语义，不是「未收录卡被降成最低档」。后续启动不改用户设置。
5. **钩子窗口**：接管仅限 `g_videoHardwareDB.Load` 一次调用，返回即恢复；转发保证 r27 的 `LogReadFailedOnce` 与 `MissingFiles.txt` 行为不变。若 `Load` 头部失败在内部致命，进程退出且指针无需恢复。
6. **r27 语义**：`SFile2-Core.cpp`、`AttachFixes*`、`WowClientDB.h` 均不改；`WowClientDB.h` 的 `LoadRecords` 忽略返回值是**本需求记录的系统性风险**（其它 DBC 同样存在），不在本需求修复范围。
7. **门禁白名单**：r26/r28/r29/r30/r31 的 checker 里有「相对基线允许改动的文件」集合（如 r30 的 `ALLOW_EXACT` 含 `ConsoleDetect.cpp` 等）。r32 改了 `ConsoleDetect.cpp`、`Gx.h`、`Gx.cpp` 并新增文件，需在这些 checker 的 allow-face 中最小追加 r32 文件（**不改其行为断言**）；`r24_body_shape_contract.test.mjs` 若枚举源码集合同样最小追加；`Tools/comment_budget.json` 如触发 ratchet 按既有流程更新（注释保持 1–2 行）。

## 9. 测试策略（AC-12 / AC-13）

### 9.1 离线单元测试（新增 `CoA/Tests/DisplayFallbackPolicyTest.cpp`，`COA_TEST` 宏）

`CoA/Tests/CMakeLists.txt` 增加 `target_sources(CoATests PRIVATE ${CMAKE_SOURCE_DIR}/WoW/Source/ConsoleDevice/DisplayFallbackPolicy.cpp)`（`GLOB *.cpp` 自动收测试文件）。用例：

1. `DisplayFallback_ExactHit`：`exactHit=true` → `DbHit`，branch `db_hit`。
2. `DisplayFallback_InferHit`：`inferHit=true` → `InferHit`。
3. `DisplayFallback_UnknownVideoCardStillStarts`（AC-12 ②）：`adapterIdOk=1, displayAdapterPresent=1, exactHit=0, inferHit=0` → `Fallback`（不 Fatal）。
4. `DisplayFallback_AdapterIdZeroButDisplayPresent`（③）：`adapterIdOk=0, displayAdapterPresent=1` → `Fallback`。
5. `DisplayFallback_InferOkNoHit`（④）：`adapterInferOk=1` 无命中 → `Fallback`。
6. `DisplayFallback_NoDeviceIsFatal`（⑥）：五项全 false → `Fatal`、branch `fatal_no_device`。
7. `DisplayFallback_SyntheticRecordIsSafe`：`DisplayBuildSyntheticVideoHw` 后 `DisplayVideoHwRecordSafe==true`、`DisplayFallbackVideoId()==1`、各索引落在数组范围（含 `m_resolutionIdx==4`、非最低档断言）。
8. `DisplayFallback_RejectsUnsafeRecord`：把 `m_resolutionIdx` 置 7 / `m_detailDoodadDensityIdx` 置 4 / `m_oglOverrides=nullptr` 各使 `Safe==false`。
9. `DisplayFallback_ProbeLogFields`：`DisplayFormatProbeLog` 输出含全部字段名、`vid=0x10DE` 十六进制格式、`rawDeviceId` 原串、`dbNumRecords=0`、`dbReadFailed=1` 两种组合；`branch` 五种取值均能格式化；输出长度 <2048。

AC-12 的「是否调用致命提示/退出」由纯函数的 `Fatal` 唯一出口 + 契约测试断言 `ConsoleDetect.cpp` 中 `ShowFatalMessageBox(11, ...)` 仍只在 `DisplayPolicy_Fatal` 分支且 `GxLogFlush()` 在其前、`exit(0)` 未被移除来保证。

### 9.2 Node 契约测试（新增 `Tools/__tests__/r32_display_fallback_contract.test.mjs`）

- 读源码（支持 `R32_SOURCE_REV=<rev>` 读 `git show`，用于证伪）断言：新增模块存在；`ConsoleDetect.cpp` 仍保留 `SetVideoIdx` 原比较、两级调用顺序、`ShowFatalMessageBox(11, ...)` 原文案、`GxLogFlush()` 在致命框前；`s_usedDisplayFallback` 在 `ConsoleDetectSaveHardware` 中抑制 changed；`DisplayProbe:` 字段全集出现在 `DisplayFallbackPolicy.cpp`；正常命中不调用兜底/不弹框；没有逐帧日志循环；`gxVSync` 默认 0、`maxFPS`=300、`maxFPSBk`=60 未变（r30/r31 复核）。
- 证伪：`R32_SOURCE_REV=b1624b4a node --test Tools/__tests__/r32_display_fallback_contract.test.mjs` 必红（基线无新模块/无 `DisplayProbe:`/无 GxLogFlush）。
- 接入套件：`node --test "Tools/__tests__/*.test.mjs"` 自动收录该文件。

### 9.3 r32 门禁（新增 `docs/teamflow/20261221-r32-display-device-fallback/scripts/check-r32-contract.mjs`）

- 范围门禁：`git diff --name-only <base>` 只允许 r32 的任务夹 + r32 新增/修改文件（含 §8.7 的白名单最小更新）；`git diff --check` 干净；`.gitignore` 已覆盖 `out/`、`logs/teamflow/`、`*.log`（PRD 工程约束，若缺失则补）。
- 行为断言：上述 Node 契约测试必过；`CoATests.exe DisplayFallback` 必过；r26/r28/r29/r30/r31 门禁与 `Tools/comment_budget.mjs` 必过；`DisplayFallbackPolicy.cpp` 不包含 `windows.h` / `vulkan` / `Gx` 头（保持纯函数）。
- 交付前必须把新增/修改测试、每条命令与结果写入交付报告（由实现/QA 阶段生成，设计不预写）。

### 9.4 构建与验证命令（实现阶段执行，预期全绿）

```
cmake --build out/build/x64-Release --target Wow
cmake --build out/build/x64-Release --target CoATests
out/build/x64-Release/bin/CoATests.exe DisplayFallback
node --test Tools/__tests__/r32_display_fallback_contract.test.mjs
node --test "Tools/__tests__/*.test.mjs"
node docs/teamflow/20261221-r32-display-device-fallback/scripts/check-r32-contract.mjs
node docs/teamflow/20261221-r26-hairtex-nullguard/scripts/check-r26-contract.mjs
node docs/teamflow/20261221-r28-r27-login-av-regression/scripts/check-r28-contract.mjs
node docs/teamflow/20261221-r29-r28-terrain-missing-fix/scripts/check-r29-contract.mjs
node docs/teamflow/20261221-r30-vsync-default-off/scripts/check-r30-contract.mjs
node docs/teamflow/20261221-r31-maxfps-defaults-300-60/scripts/check-r31-contract.mjs
node Tools/comment_budget.mjs
git diff --check
```

构建不出 exe 或门禁失败须如实写入交付报告（列命令、退出码、原始错误首行），不得默认通过。

## 10. 任务拆分（无预派发任务，按文件边界可并行）

| 任务 | 写文件（ownership） | 只读依赖 | 验收 |
|---|---|---|---|
| T1 纯函数策略模块 + 单测 | `WoW/Source/ConsoleDevice/DisplayFallbackPolicy.h/.cpp`、`CoA/Tests/DisplayFallbackPolicyTest.cpp`、`CoA/Tests/CMakeLists.txt` | — | §5.1 全部 API；9.1 的 1–9 全绿；文件不引 Windows/Gx 头。 |
| T2 检测链接入 + 日志 + flush | `WoW/Source/ConsoleDevice/ConsoleDetect.cpp`、`Engine/Source/Gx/Gx.h`、`Engine/Source/Gx/Gx.cpp` | `DisplayFallbackPolicy.h/.cpp` | §6/§7 行格式与时机；四类判别字段齐；`SetVideoIdx` 未改；`ShowFatalMessageBox(11,...)` 仅 Fatal；兜底抑制 changed。 |
| T3 契约测试、r32 门禁与既有白名单最小更新 | `Tools/__tests__/r32_display_fallback_contract.test.mjs`、`docs/teamflow/20261221-r32-display-device-fallback/scripts/check-r32-contract.mjs`、r26/r28/r29/r30/r31 的 `check-r*-contract.mjs`（仅 allow-face）、`Tools/__tests__/r24_body_shape_contract.test.mjs`（仅若枚举源码集合）、`Tools/comment_budget.json`（仅 ratchet） | T1、T2 产物 | 门禁自测+schema 断言；旧版证伪红；既有门禁恢复绿。 |
| T4 构建与交付自检 | 无源码改动（问题就地修在所属任务文件） | 全部 | 构建 Wow/CoATests 成功、跑 §9.4 全套、记录命令/结果/产物路径/SHA256；**只做交付自检，不写 QA-REPORT/ACCEPTANCE**。 |

依赖纪律：T2/T3 的 `reads` 已列上游产物，执行顺序 T1 → T2 → T3 → T4；T1 独立可先行。每条任务不得改他人 ownership 文件。

## 11. 工程约束与提交（来自 PRD §9，随任务携带）

- 分支保持 `CoA64`；任务夹 `docs/teamflow/20261221-r32-display-device-fallback/` 已存在且未提交，随本需求提交，不得删除/移动。
- 检查 `.gitignore`：`out/`、`logs/teamflow/`、`*.log`、`node_modules/`、`__pycache__/` 已忽略则不动；缺失才补。构建产物、测试临时日志、IDE 文件、本机配置不得提交。
- 不写 `docs/<role>/`；不散落日志到项目根；TeamFlow 产物仅限任务夹；AGENTS.md 除 managed zone 外不得改。
- 编辑前读文件；注释 1–2 行只写 why（`Tools/comment_budget.mjs`）；提交说明与文件清单写入交付报告。

## 12. 待人工实机验证（不判通过）

1. 未收录显卡/换新 exe 的玩家用新构建 `CoA64.exe` 启动一次，能进入游戏；回传 `CoA64.exe` 同目录下 `Logs\gx.log`。
2. 真无设备（或禁用显示适配器）仍看到原文案并退出。
3. `gx.log` 出现 `DisplayProbe:` 并按 §6.3 归入 A/B/C/D；C 类附 `Logs\MissingFiles.txt`（含 `VideoHardware.dbc`）与 `Error.txt`。
4. 首次兜底后检查 `Config.wtf` 原 `gxResolution`/画质未被覆盖；连续两次启动无反复 `Hardware changed`；如需恢复，删除 `HKCU\Software\World of Warcraft\Client` 的 `HWV*` 或删 `Config.wtf` 重来（与现有硬件重检语义一致）。
5. 新构建物记录路径/mtime/SHA256；不覆盖既有部署件（记录基线 SHA256，验收确认未变）。
