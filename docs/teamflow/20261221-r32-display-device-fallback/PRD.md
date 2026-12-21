<!-- meta: summary="先按「旧 exe 正常、新 exe 报错」排查近期回归（含 r27 读失败路径），再让 DB 查不到 videoID 但有可用显示/Vulkan 设备的玩家不再被致命框拦死，并在失败前把决定性证据落盘 gx.log。" -->
基线依赖：docs/teamflow/20261221-r31-maxfps-defaults-300-60、docs/teamflow/20261221-r30-vsync-default-off（r26–r31 已完成行为同样不得回退）

# r32 显示设备探测兜底与可观测性 PRD

## 1. 背景与目标

个别玩家启动 `CoA64.exe` 时弹出窗口标题为 Descension 的致命框：`Failed to find a suitable display device.  Exiting program.`，随后进程 `exit(0)`，无法进入游戏。**关键补充：报此错的玩家是「换到新 exe 之后才出现」的——同一台机器用旧 exe 能正常进游戏。** 因此本需求不能只按「旧 VideoHardware.dbc 未收录这张卡」的存量解释来写，**必须先按「最近改动引入的回归」做排查与取证**，在此前提下保留兜底目标。

已核实的代码事实（基线 `b1624b4a`）：

- `WoW/Source/ConsoleDevice/ConsoleDetect.cpp:173-187`：`GxAdapterID()` 成功后调用 `SetVideoIdx()`；若 `m_videoID` 仍为 0，则把 `vendorID` 改成 `0xFFFF` 再调 `GxAdapterInfer()`，仍为 0 就 `ShowFatalMessageBox(11, ...)` 并 `exit(0)`。
- `ConsoleDetect.cpp:95-104` 的 `SetVideoIdx()` 只在 `g_videoHardwareDB`（`VideoHardware.dbc`）记录中按 `vendorID + deviceID` 精确匹配；数据库没有这张卡、或数据库内容为空/损坏，就没有 `m_videoID`。`SetVideoIdx` 从索引 1 开始遍历，最终 `videoID` 取决于 `g_videoHardwareDB.GetRecord(hardware.m_videoID)` 能否返回有效记录。
- `Engine/Source/Gx/CGxDevice/Win64/CGxDevice.cpp` 的 `DeviceAdapterID` 先 `EnumDisplayDevicesA` 取主显示器 `DISPLAY_DEVICEA.DeviceID` 原始字符串并从中提取 VID/DID，失败再走 D3D9 `GetAdapterIdentifier`；`DeviceAdapterInfer` 用 D3D9 能力估算 `deviceID` 为 1/2/3。二者只产出 ID，不保证旧 DBC 能命中；`EnumDisplayDevices` 原始字符串目前没有落盘。
- 现有链路失败前只有 `DeviceAdapterID/Infer` 的 `CGxDevice::Log` 行，不记录 `EnumDisplayDevices` 原始 DeviceID、`g_videoHardwareDB.m_numRecords`、`SetVideoIdx` 是否命中、最终 `videoID` 与分支名；致命框弹出即退出，玩家只能截图一句文案。
- **r30（`943e84f9`）**：在本文件仅改 `s_formats[]` 7 条构造的第 6 个 vsync 实参（1→0，+7/-7）；其余改动是 `gxVSync` 默认值及 `ConsoleDevice.cpp` 中桌面/回退格式的 vsync 字段与 cvar 恢复逻辑。**未改 `SetVideoIdx`、`GxAdapterID`、`GxAdapterInfer`、`m_videoID` 判定与致命框。** 初步判定 r30 与本次故障无关。
- **r31（`b1624b4a`）**：仅把 `ConsoleDevice_CVar.cpp` 中 `maxFPS` 默认 200→300、`maxFPSBk` 30→60，不触及显示检测链。
- **r27（`ea9dd772`）是本需求必须重点评估的近期改动**：它把 `Engine/Source/BlizzardCore/SFile2-Core.cpp` 的 `SFileReadFile` MPQ/压缩分支读失败从 `SErrDisplayAppFatal`（0x85100086）改为调用 `g_sfileReadFailedHook`（`AttachFixes::LogReadFailedOnce` → `CoA::Logger::MissingFiles`，落盘 `Logs\MissingFiles.txt`）后 `SErrSetLastError(38)` 并 `return 0`。代码核查发现的关键事实：`WoW/Source/DB/WowClientDB.h:101-171` 的 `WowClientDB_Common::Load` 仍对 `OpenEx` 失败、signature/记录数/列数/行大小/字符串长度读取失败调用 `SErrDisplayAppFatalCustom(0x85100079, ...)`（r27 门禁钉住该文件零 diff）；但 `WowClientDB<T>::LoadRecords`（`:196-226`）**不检查** `VideoHardwareRec::Read` 的 bool 返回值，而 `VideoHardwareRec::Read`（`WoW/Source/DB/Rec/VideoHardwareRec.cpp`）在任一字段读取失败时返回 false。因此存在以下候选回归路径：**r27 之后，若 `DBFilesClient\VideoHardware.dbc` 的头部读取成功、记录体读取中途失败，旧版会在 `SFileReadFile` 内致命（0x85100086），新版只记 `MissingFiles` 并返回 0，`LoadRecords` 仍继续用部分/未初始化记录构造 DB → 按 VID/DID 匹配不到（或记录不可信）→ `m_videoID` 为 0 → `GxAdapterInfer` 推断也失败 → 弹本句致命框**。另有与 r27 不全等价的 DB 异常形态：`VideoHardware.dbc` 合法但 `m_numRecords == 0` 时 `Load` 直接 `return`（`:127-130`，`m_loaded` 仍未置 1）→ DB 视为空 → 无 `videoID` → 同样可能落到本句致命框。以上是须由技术阶段用新旧 exe 与日志证据确认/排除的候选根因，**本 PRD 不预先断言它已发生**。

**目标**：

1. **回归优先排查（新增补充）**：先解释「同一台机器旧 exe 能进、新 exe 报此错」，逐项核查 r26–r31（重点 r27 的 DBC 读失败非致命化）是否能产生本句致命框，并给出每种候选原因的日志/判定区分方法；在拿到玩家 `gx.log` 或本地复现前，不把旧 DB 未收录当作唯一解释。
2. **兜底保留**：对确有可用显示/Vulkan 设备、但 DB 查不到 `videoID` 的机器（无论原因是未收录、DB 为空还是记录读取失败），不得被这句致命框拦死；不删失败分支、不吞 `exit`；默认 `GxApi_Vulkan` 不变。
3. **一次取证**：失败前把决定性证据落盘到 `gx.log`：`vendorID/deviceID/driverVersion`、`EnumDisplayDevices` 拿到的 `DeviceID` 原始字符串、`g_videoHardwareDB.m_numRecords`、`GxAdapterID` 与 `GxAdapterInfer` 的返回值、`SetVideoIdx` 是否命中、最终 `videoID`、走的分支名。玩家跑一次把 `gx.log` 发回即可定因。
4. **真无设备不吞**：真正没有任何可用显示设备时仍保留明确提示并退出。
5. 正常命中玩家零行为变化；r26–r31 等既有成果零回退。

## 2. 用户故事与验收标准（AC 在本任务夹内从 AC-1 独立编号）

### US-0 拿到「旧 exe 正常、新 exe 报错」的现场，先定因

作为维护者，我不能把一次换了新 exe 才出现的故障直接归为旧数据库存量问题；我要能逐项排除或锁定近期改动，并让玩家一次运行就带回足够判定的日志。

- **AC-1（近期改动逐项核查）**：交付文档以文件+行号或 diff 证据写明：① r30 `943e84f9` 只改 `s_formats[]` 的 vsync 实参与 `gxVSync` 默认值，r31 `b1624b4a` 只改 `maxFPS/maxFPSBk` 默认值，二者均未改 `SetVideoIdx`/`GxAdapterID`/`GxAdapterInfer`/致命框；② 对 r27 `ea9dd772` 给出上述 DBC 读取链的逐行评估，明确「打开/头部读取失败仍是 0x85100079 致命」「记录体读取失败在 r27 后不再 0x85100086 致命，`LoadRecords` 忽略 `Read()` 返回 false」这一路径是否成立、成立条件是什么；若核查发现其他 r26–r31 提交与本次相关也必须点名。
- **AC-2（r27 路径可判别，gx.log 一次定因）**：失败/兜底前写入 `gx.log` 的诊断记录必须能区分至少四类原因：A 旧 DB 正常加载但未收录该 VID/DID（`m_numRecords>0`、记录匹配失败、`GxAdapterID`/`GxAdapterInfer` 返回值正常）；B `VideoHardware.dbc` 为空/记录数为 0（`m_numRecords=0`）；C `VideoHardware.dbc` 读取失败或记录体读取失败（有读失败标记；并在 `Logs\MissingFiles.txt` 可对照资源名 `DBFilesClient\VideoHardware.dbc` 与来源 MPQ）；D 真无可用显示/Vulkan 设备（设备枚举为空/无可用设备）。文档写明每类对应的日志字段值/组合与判定步骤，玩家只回传 `gx.log` 即可归入其中一类；必要时可在 r27 读失败钩子或 DBC 读取处增加只读观测点，但不得改变 r27 的非致命语义与 DBC 头部的既有致命面。
- **AC-3（回归排查结论与兜底的关系）**：技术/QA 交付中须有独立一节回答「为什么旧 exe 行、新 exe 不行」：逐项列出候选原因（若成立给出修复动作，若排除给出证据）；无论该回归是否被证实，兜底目标（US-1）仍须实现。若锁定某近期提交为直接根因，必须修复该根因并补针对性回归测试，不能只用兜底掩盖；若不能锁定，须写明还需玩家提供哪些字段/日志。

### US-1 未收录/DB 查不到 videoID 的玩家能进入游戏，且不是靠拆掉失败判定

作为显卡不在旧 VideoHardware DB 里、或本机 DB 读取异常但显示/Vulkan 设备实际可用的玩家，我启动 CoA64 后应当能进入游戏，而不是只看到「没有合适显示设备」。

- **AC-4（DB 无匹配仍可进入）**：在离线夹具中，当 VID/DID 合法、`SetVideoIdx` 首次未命中（覆盖「DB 有记录但无此卡」及「DB 为空/记录读取失败」两种前置状态）、本机存在可用 Vulkan/显示设备时，检测流程不得调用致命框/`exit`，须产出有效 `m_videoID` 与可用的 `m_videoHw`，流程继续；默认图形 API 仍为 `GxApi_Vulkan`。
- **AC-5（证据驱动的兜底，不弱化判定）**：所选兜底方案（放宽 `SetVideoIdx` 匹配 / 通用视频记录 / Vulkan 枚举设备 / 其它）须在技术方案中写明选择依据和被否方案的原因；禁止删除失败分支、禁止硬编码本机或单一 `vendorID/deviceID` 白名单、禁止通过吞掉 `exit` 或空处理器「过关」。
- **AC-6（真无设备仍明确失败）**：当枚举不到任何可用显示/Vulkan 设备，或设备不满足可用条件且无可用兜底时，仍显示明确失败提示并退出（可沿用原文案）；失败判定仍然可达，有离线用例证明。不得把「DB 读不到」与「真无显示设备」混为同一判断——DB 异常须有独立日志字段/分支。
- **AC-7（正常命中路径不变）**：`GxAdapterID` 成功且 `SetVideoIdx` 命中时，`videoID`、`m_videoHw`、后续默认设置、分辨率/画质选择与基线逐项一致；默认 `GxApi_Vulkan`、`gxVSync` 默认 0、`maxFPS=300`、`maxFPSBk=60` 及 `Config.wtf` 显式值优先级均不变。
- **AC-8（兜底不冒充命中、可重复启动）**：日志与内部记录能区分正常 DB 命中、推断命中与兜底分支；连续两次启动结果一致（不因注册表/缓存残留导致第二次失败或反复弹 Hardware changed 提示，除非确属既有语义）。

### US-2 出问题时能拿到决定性证据（gx.log 一次回传）

作为支持人员，我拿到玩家发来的 `gx.log` 就能判断是 r27 读失败/DB 为空、DB 未收录、推断失败还是设备真不可用，而不需要远程操作。

- **AC-9（失败/兜底前 gx.log 字段完整）**：每条兜底或失败路径都向既有落盘启动日志 `gx.log` 写入可 grep 的结构化记录（文档写明确切路径），至少含：原始 `vendorID`、`deviceID`、`driverVersion`（来源于哪条采集路径需注明）、`EnumDisplayDevices` 拿到的 `DeviceID` 原始字符串（未取到时写明原因）、`g_videoHardwareDB.m_numRecords`、DB 加载状态及 `VideoHardware.dbc` 读取失败标记、`GxAdapterID` 返回值、`GxAdapterInfer` 返回值及其改写后的 `deviceID`、`SetVideoIdx` 是否命中及命中记录/`videoID`、最终 `videoID`、兜底/失败分支名。VID/DID 用一致的十六进制格式。该记录必须在弹出致命框/进入兜底前写出，使玩家只回传 `gx.log` 即可定因。
- **AC-10（致命前落盘）**：调用致命框前相关 `gx.log` 行已落盘/flush，玩家未能进入游戏时也能从 `gx.log` 读到上述字段；不因缓冲丢失；成功命中路径同样记录最终 `videoID`，每类事件每次启动只记有限行（无每帧日志、无无限循环输出）。
- **AC-11（安全与健壮）**：日志与探测逻辑不输出与诊断无关的敏感信息（如 Windows 用户名、机器名）；对空/畸形/0 记录/记录读取失败的 `VideoHardware.dbc` 或缺失的 `m_videoHw` 不越界、不崩溃；兜底产生的 `m_videoHw` 必须是有效可用记录，`ConsoleDetectSetDefaults` 访问其各字段安全。

### US-3 离线可回归、门禁可执行

作为维护者，我不依赖真实故障显卡也能验证所有分支并防止回归。

- **AC-12（分支覆盖矩阵）**：新增离线回归测试至少覆盖：① DB 正常命中；② `GxAdapterID` 成功但 `SetVideoIdx` 未命中（DB 有记录但无此卡）；③ `GxAdapterID` 返回 0；④ `GxAdapterInfer` 成功 + 兜底选择；⑤ `GxAdapterInfer` 失败 + 兜底选择；⑥ 真正无可用设备→致命提示；⑦ `VideoHardware.dbc` 记录数为 0 / 记录读取失败（r27 路径）→ 日志可区分且按定义走兜底或 DB 异常分支，不误报为「无设备」。每个用例断言所选分支、`videoID`、是否调用致命提示/退出、以及 `gx.log` 关键字段（含 `m_numRecords`、原始 DeviceID 字符串等）；测试离线可跑，不依赖真实 GPU（决策逻辑抽成可注入/纯函数）。
- **AC-13（测试可证伪并纳入套件）**：修复前逻辑在相同用例上至少「DB 无此卡」「DB 读取失败/为空」「无可用设备」相关断言应红，修复后全绿；新测试接入现有 node（`node --test "Tools/__tests__/*.test.mjs"`）或 Python 测试套件，并报告全量结果（既有红项单独列明，不得把新增失败混过去）。
- **AC-14（构建 + 门禁 + 报告）**：Release 构建 exit 0 并实际产出 `CoA64.exe`；运行与本次相关的既有门禁（至少 r26、r28、r29、r30、r31 契约测试/门禁，`Tools/comment_budget.mjs`、`git diff --check`、新增的 r32 契约检查）；交付报告列出改动文件清单、新增/修改测试、每条命令与结果，无法执行的项写原因而非默认通过。

### US-4 不把既有功能改坏，不虚报实机通过

- **AC-15（范围与零回退）**：除显示探测所必需改动、日志、r27 观测点（若需要）、测试与任务夹文档外无越界改动；不改 r27 的非致命语义与 DBC 致命面、不改默认 cvar、图形 API 默认、分辨率/画质默认值；r26–r31 门禁与行为保持通过。
- **AC-16（实机项待人工验证 + ≤6 步指引）**：真实未收录显卡/换新 exe 复现的玩家能进入游戏、真无设备时仍弹明确提示、实际 `gx.log` 出现 AC-9 字段并能按 AC-2 归类——这些实机项一律标注「待人工实机验证」，不得自判通过；交付文档给出 ≤6 步、非开发者可执行的人工取证指引：用新 exe 启动一次即可，说明看哪个 `gx.log` 路径与关键字段、四类原因各自预期、需要时附上 `Logs\MissingFiles.txt`/`Error.txt`、单项如何恢复。
- **AC-17（构建物与部署件）**：记录新构建 `CoA64.exe` 的路径、mtime、SHA256；不得覆盖既有部署件（记录其基线 SHA256 并在验收时确认未变）；如部署验收副本，记录副本路径/mtime/SHA256；离线验证与待人工实机验证分列。

## 3. 范围与非目标

**范围内**：`ConsoleDetectDetectHardware` 判定链、`SetVideoIdx` 及必要的适配器/设备枚举或通用记录兜底；`gx.log` 诊断字段（含 `EnumDisplayDevices` 原始 DeviceID 与 DB 状态）；为区分 r27 路径所需的只读观测点（不改语义）；离线回归与门禁；任务夹文档。

**非目标**：
- 不新增或重写 Vulkan 渲染设备初始化/特性选择逻辑；不改变渲染质量、抗锯齿、后处理等既有默认值。
- 不重新制作或全量更新 `VideoHardware.dbc` 数据（若技术方案证明必须新增一条通用记录，仅限最小必要变更并说明）。
- 不撤销 r27「资源读取失败不弹 0x85100086 致命框」的既有裁决；若本需求需要改变 DBC 记录体读取失败的降级方式，须在技术方案中写明并确保不把既有 r27 用户可见行为改回致命框。
- 不改动 r26/r28/r29/r30/r31 已完成逻辑，不改默认 cvar。
- 不承诺支持真正无图形硬件/无 Vulkan 驱动的机器；不新增 Remote Desktop 等其他启动限制的放宽。

## 4. anti-goals / 反面目标

1. **把新增回归当旧数据库存问题糊过去**：交付里只写兜底，不解释为什么同一台机器旧 exe 行、新 exe 不行，也没有日志能区分 r27 读失败/DB 为空与未收录——玩家被兜底放进去但根因仍在，下个版本又复发。
2. **未收录卡被悄悄降成最低画质并写死**：玩家换了新显卡首次启动后，分辨率从 1920×1080 掉到 800×600、画质全低且被保存，之后每次启动都回不到原设置——即使窗口能开也算失败。
3. **拆掉失败判定换「不弹框」**：真正没有可用显示设备/驱动的机器不再弹明确提示，而是黑屏、卡住或后续崩溃，用户得不到任何可理解的失败原因。
4. **失败现场没有证据**：只在成功路径写日志，或致命框前 `gx.log` 还在缓冲/未落盘，玩家发来的文件里找不到 VID/DID、原始 DeviceID 字符串、`m_numRecords`、`GxAdapterInfer` 返回值与最终 `videoID`，支持仍只能靠猜。
5. **只修好一张卡或只修一种原因**：用某个特定 `vendorID/deviceID` 的白名单绕过，或只处理「DB 未收录」而 DB 为空/读失败仍弹同一条致命框，换一种情形就复发。
6. **兜底对象半初始化**：兜底后 `m_videoHw` 为空或字段随机，游戏能进登录界面，但一打开视频设置/应用默认画质就读空记录崩溃或显示乱值。

## 5. 交互流程摘要

1. 启动 `CoA64.exe` → `ConsoleDetectDetectHardware` 加载 `VideoHardware.dbc`（加载/读失败状态可观测）。
2. 获取显示适配器 VID/DID/driverVersion（`GxAdapterID`）与 `EnumDisplayDevices` 原始 DeviceID 字符串 → 查 DB（`SetVideoIdx`）。
3. 命中：按既有路径设置 `m_videoID/m_videoHw`、默认设置与日志，行为与现在一致。
4. 未命中：记录 `m_numRecords`、DB 状态、首次匹配结果 → 进入兜底判定（`GxAdapterInfer` 与/或可用 Vulkan/显示设备枚举）→ 若可用则选定兜底分支与有效视频记录，写 `gx.log` 并继续启动；默认 API 仍 Vulkan。
5. 无任何可用设备：写完整失败 `gx.log` 并 flush → 弹出明确失败提示 → 退出（不进入游戏）。
6. 启动后 `gx.log` 可按统一前缀检索各字段与分支名；玩家回传该文件即可按 AC-2 归类原因。

## 6. 优先级

- **P0**：AC-1、AC-2、AC-4、AC-5、AC-6、AC-7、AC-9、AC-10、AC-12、AC-14、AC-16。
- **P1**：AC-3、AC-8、AC-11、AC-13、AC-15、AC-17。

## 7. 依赖与风险

- 依赖：基线 `b1624b4a`（含 r26–r31）；`VideoHardware.dbc` 的记录结构与 `g_videoHardwareDB`；`WowClientDB` 加载/记录读取路径；r27 `g_sfileReadFailedHook` → `Logs\MissingFiles.txt`；现有启动日志 `gx.log` 通道与测试/门禁脚本。
- 风险 1：没有故障玩家新旧 exe 的版本信息与现场 `gx.log`，回归定因与兜底只能先按候选路径实现；实机验证前不得写「已修复」。
- 风险 2：兜底选用的「通用记录」若字段（分辨率档位、画质索引）越界，可能在 `ConsoleDetectSetDefaults` 里数组越界；必须用离线用例覆盖。
- 风险 3：Vulkan 设备枚举依赖加载器/驱动，探测本身可能失败或返回软件设备；须明确「可用设备」判据并把失败原因写进日志。
- 风险 4：把判定抽成可测试函数时可能改变正常命中路径的副作用顺序（日志、注册表保存），须用正常命中用例做等价断言。
- 风险 5：`SetVideoIdx` 同时被正常路径和推断路径复用，兜底若改动其匹配语义可能放行原本应拒绝的坏设备；需 AC-6 反例用例。
- 风险 6：r27 路径若成立，单加兜底只能让玩家进入而无法修复 DB 读取失败本身（后续加载其它 DBC/资源也可能受损）；技术阶段须区分「修根因」与「兜底放行」，并评估 r27 非致命读失败对 `LoadRecords` 忽略返回值这类调用方的系统性问题范围（本需求只解决显示探测面，其它面列风险不改）。

## 8. 里程碑建议

1. **M1 回归取证与设计**：核实 r30/r31 无关性；逐项评估 r26–r31 与 r27 DBC 读失败路径；给出 `gx.log` 字段/落盘位置、四类原因判别表、候选兜底方案比较与选择，以及 ≤6 步玩家取证指引。
2. **M2 实现与离线回归**：判定链改动 + `gx.log` 诊断 + r27 读失败/空 DB 观测点（如需要）+ 纯函数化测试矩阵；构建与门禁。
3. **M3 独立复验**：QA 跑测试/门禁、复核 AC-1..AC-15，产出 QA-REPORT。
4. **M4 人工实机回填**：玩家用新 exe 启动一次回传 `gx.log`（必要时附 `Logs\MissingFiles.txt`/`Error.txt`），按判别表定因，并在未收录显卡/换新 exe 场景与真无设备场景取证，回填后再关闭 AC-16。

## 9. 工程约束

- 保留原始工程要求（逐字）：编译通过并跑门禁，报告改动清单与结果，实机项标为「待人工实机验证」不得自判通过。
- 分支：当前在 `CoA64`。任务夹 `docs/teamflow/20261221-r32-display-device-fallback/` 已由 host 创建且未提交（`?? docs/teamflow/20261221-r32-display-device-fallback/`）；该目录随本需求提交，不得删除或移动。除此之外无其他未提交改动；开发阶段沿用当前分支并把构建、日志、缓存等产物排除在提交之外。
- `.gitignore` 卫生：本项目为 C++/CMake（`out/`、`BuildCoA64.bat`/`b2.bat` 产出）+ Node 测试（`node_modules/`）+ Python 工具（`__pycache__/`）+ TeamFlow 日志（`logs/teamflow/`）。现状已忽略 `*.log`、`node_modules/`、`__pycache__/`、`logs/teamflow/`；开发前检查 `out/` 构建目录及本需求新产生的日志目录是否已被忽略，缺失则补入，不得把构建产物、测试临时日志、IDE 文件或本机配置提交进仓库。
- 构建物不得覆盖既有部署件；交付物只放在 `docs/teamflow/<task-folder>/`，不写项目根日志或宿主 `docs/<role>/`。
- 行内注释遵守 `Tools/comment_budget.mjs`（1-2 行只写 why），新增注释同步基线；测试/门禁文件放在任务夹或 `Tools/__tests__/` 的既有约定位置。

## 10. 假设与待澄清

- **事实（fact）**：报错玩家「换到新 exe 之后才出现、旧 exe 同机正常」已由用户确认；但尚未提供旧/新 exe 各自对应的构建或 commit、以及现场 `gx.log`/`Logs\MissingFiles.txt`/`Error.txt`。当前优先假设这是近期改动引入的回归（重点候选 r27 DBC 读失败非致命化），同时保留「旧 DB 未收录该卡」这一存量可能；拿到现场日志后按 AC-2 判别表归类，再决定修根因与兜底的先后。
- **事实（fact）**：需求写「本机有可用显示/Vulkan 设备」；对选择 D3D9 的玩家是否也走新兜底未说明，暂按仅放行有可用 Vulkan/显示设备的机器、D3D9 沿用原判定处理。若用户要求 D3D9 也兜底，需要扩展设备判据与测试矩阵。
- **待定（taste）**：兜底玩家首次进入采用哪档画质/分辨率——最低兼容档（更稳）还是沿用既有通用视频记录（更接近正常画质）。推荐默认：优先复用 DB 既有通用视频记录的默认，确需新建则用最低安全档，且仅影响走兜底分支的机器，绝不改写正常命中玩家的既有设置。若用户更看重画面，可调为通用中档。
- **待定（taste）**：真无可用设备时的提示是否保留原文 `Failed to find a suitable display device.  Exiting program.` 并只靠日志补充细节，还是改成更具体/中文文案。推荐默认沿用原文与标题，降低对既有玩家认知与本地化的影响。若用户希望提示直接给出下一步操作，改为可操作的新文案。
