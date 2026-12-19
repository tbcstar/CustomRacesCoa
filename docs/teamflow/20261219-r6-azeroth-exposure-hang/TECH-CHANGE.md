# 技术变更单 · 20261219-r6-azeroth-exposure-hang

- 类型：tech-driven 返修（无新功能 AC）；分支 CoA64
- 基线：`3e6b2ee0`；上一任务夹 `docs/teamflow/20261219-r5-realid-friends-client/`；受影响前作 `docs/teamflow/20261218-r1-vulkan-terrain-port/`
- 取代：无（不改任何历史 PRD 的 AC，不重写 r1 任务夹）

## 1. 背景与目标
全局画质为「艾泽拉斯重置版」时大面积过曝，切 Lumenveil 正常，「原本 [Vulkan]」卡死未响应；本次定位并修复两处渲染回归，不改功能与 UI 语义。

## 2. 影响范围

| 面 | 文件（预计） | 说明 |
|---|---|---|
| HD 环境光 | `WoW/Source/WorldClient/HD/HdForever.cpp`、`HD/HdTerrain.cpp`、`HD/HdMapObj.cpp`（消费端） | ambient 带表解析/查找 + terrain/mapobj 半球环境光 |
| 原版 Vulkan 挂起 | `Engine/Source/Gx/CGxDeviceVulkan/CGxDeviceVulkanDraw.cpp`、`Vulkan/Frame.cpp`、`Vulkan/Pipelines.cpp`、`Engine/Source/Gx/GxRecording.h`（按定位收窄） | stock 液面 draw 及其后的帧结束 |
| 候选 r1 面 | 同上及 `WoW/Source/WorldClient/World.cpp`（LiquidOrder 批次） | 仅在定位证据指向时改 |

不涉及：Cache 格式、HD 数据文件、脚本/插件、CMake、网络/Real ID。

## 3. 定位依据（已核实）

### 3.1 HD 过曝：ambient 带表与代码约定不匹配（根因，确定）
- `forever_data/hd_forever_ambient.txt` 头注 `band 18 horizon, 19 ground`；170 条 B 行只有 band 18/19（各 85 setting），无 band 1。运行 cvar `hdForeverInfo` 记 `0 ambient settings` 与之吻合。
- `HdForever.cpp LoadAmbient`：仅 1→slot0(sky)、18→slot1(horizon)、19→slot2(ground)，但 `settings++` 只在 `slot==0` ⇒ 计数恒 0。
- `ForeverAmbientsAt()` 首句要求 `bands[0]` 能在该 time 取色，否则 false ⇒ 永久失效。
- `HdTerrain.cpp LightAmbients` 永远 false ⇒ `memcpy(amb, none)`（none 全 1）⇒ horizon/ground 比例恒 1:1:1，天空环境色铺满墙/地 ⇒ 森林泛白粉、沙漠白雾。
- 旁证：`hdTerrainHemi=0` 的语义正是「horizon=ground=sky」= 现在的错误画面；`hdTerrainLight 0`（Blizzard shader）可作对照。

### 3.2 原版 Vulkan 挂起：stock 液面首帧，尚未定案
- `vulkan.log` 末：`liquid shader vsLiquidWater:3 ready` → `first liquid draw: psLiquidWater:0, recorded; 180 indices, texture mask 0x3, alpha ref 1` → 一条 `new DeviceLocal block 16MiB`，其后无日志；进程 12:33:20 被杀（各 log mtime 一致），`WorldPerf.log` 10s 心跳止于 12:30:55。
- 该次运行 WorldPerf 行：`WMO/terrain/water recorder small 0/N`、`opaque/alpha1 recorder idle`、`world layer 0.0% reused 0.0% captured`、`ground jobs ... 0` ⇒ 已采样的 HD 运行里录制工作线程/世界层/地面并行未激活（stock 下是否激活未取样，见 §7）。
- 三模式确定差异：visuals=1/2 的 Lumenveil/HD 都替换了水面着色，只有 visuals=0 走 stock `psLiquidWater` ⇒ 挂起首选定位 stock 液面/水体批次与紧随其后的帧结束。

## 4. 技术方案

### 4.1 过曝修复（HdForever/HdTerrain）
1. band 0(sky) 设为可选：有 band0 时沿用原语义；无 band0 时 sky 比例取调用端已传入的 client sky 环境色，只用 band18/19 计算 horizon/ground 比例。
2. `LoadAmbient` 按「含 horizon 或 ground 的 setting」计数（不按 band 数）；`hdForeverInfo` 的 ambient 数随之非 0。
3. `ForeverAmbientsAt` 不再以 `bands[0]` 为前置；`BandColorAt` 的时间插值、缺 band 回退全 1 的现有语义保留；`LightAmbients/CurrentHemisphere/RefreshHemisphere` 调用端 fallback 不改（修好后不再走 none）。
4. 不改 Lumenveil，不改 `hdTerrainLight/hdTerrainHemi/hdLightAmbient` 默认值。

### 4.2 挂起修复（先证后改）
1. 复现取证：visuals=0 进上次卡死地点/同机位，保留 `vulkan.log`、`WorldPerf.log`。
2. 二分开关（不改语义）：GxRecording 录制、世界层复用、`M2RigidInstancing` 全关仍挂则排除该三项；visuals 0/1/2 互切；`hdTerrainLight 0` 互比。在 `frame::FinishFrame` 的 `WaitForFences`/acquire 等阻塞点加 5s watchdog 并落 log，区分「主线程循环」与「GPU/fence 不返回」。
3. 单点修：若卡在 stock 液面 draw 之后 → 回退该 draw 走到的 r1 共享改动（常量分段/PaletteVersions/描述符复用/管线录制）到 r1 前实现或加保护；若主线程循环 → 修该循环并加边界日志。禁止无证据盲改。
4. 一个定位轮（单次构建验证）仍不能定案 → 把原版路径的默认开关恢复 r1 前实现止血并在本文件记录，再续查；不得把恢复当根因修复结案。

## 5. 行为兼容性影响
- 无功能 AC 变更：Real ID 等 30 条 AC、界面文本/操作全部不变。
- 用户可见差异仅为修复本身：HD 模式下墙/地不再泛白粉/白雾，恢复地平线/地面色偏。
- Lumenveil、原版 Vulkan、其他画质/分辨率不变；HD 数据与 Cache 格式不变。

## 6. 回归与验证
- 构建/静态门：
  - `cmake --build out/build/x64-Release --target Wow`
  - `Tools\coa\check.bat`
  - `node --test "Tools/__tests__/*.test.mjs"`
- 实机 A（曝光，艾泽拉斯重置版）：森林/建筑场景 + 沙漠（用户两张截图场景）同机位对照，不再整体泛白粉/白雾；`hdForeverInfo` ambient 数 > 0；`hdTerrainHemi 1` 与 0 有可见差异（0=旧错，1=修复后）；`hdTerrainLight 0` 不变坏。
- 实机 B（挂起，原本 [Vulkan]）：同一地点进入 + 下潜/上岸 + 视角横扫 + 30 min 挂机；`vulkan.log` 在 first liquid draw 之后持续有后续日志；Windows 标题不出现「未响应」且 UI 可操作。
- 回归底线：三模式各 30 min 无挂起/无 device lost；帧时 p50 不劣于改前 +5%（WorldPerf）；`WorldPerf.log` 无 recorder/world-layer 新错误；无新增崩溃 dump。

## 7. 风险与回滚
- 有 band0 的旧 HD 数据走原分支，不受影响；若制作方补数据导出 band1，也自然走有 band0 分支。
- 曝光修正可能让画面比现在暗：以实机同机位对照为准；差异过大先调回 `hdTerrainHemi`/`hdLightAmbient` 观测值，不回退解析修复。
- 挂起改动只在 Vulkan stock 路径 + watchdog；曝光与挂起分两个 commit，各自 `git revert` 即回滚（无数据/格式/持久化改动）。
- stock 下 `s_chunksRendered ≥ 1024` 可能让世界层复用（`GxRecording.h:108 reuseWorld=true`）生效（采样来自 HD）；若 stock 挂起由 GxRecording/世界层/刚性触发，先关其默认开关止血再按 §4.2 修。

## 8. 假设与待澄清
- 假设「原本 [Vulkan]」= visuals=0（HD、Lumenveil 均关闭的原本渲染）。若指图形 API 下拉的 Vulkan 选项，则 §3.2/§4.2 定位范围改为 API 切换与 `Vulkan/Context` 交换链层。
- 假设 18/19-only 的 ambient 数据是正式格式（文件头注释支持）；若本应有 band1 属数据缺失，则改为导出数据，代码回退分支可删。
- 用户未给卡死地点/时间；按日志与提示地点复现；若无法复现，以带 watchdog 的构建取证为准。
- 未确认 stock 下是否激活世界层复用（`Frame.cpp:642 WorldLayer` 的 Pass/EndPass+barrier 序列）；若激活优先查它。

## 9. 默认止血记录（dev 返修 · §4.2.4 · 2026-12-19）

- 状态：一轮实机取证因 CUA 授权不可用（`APP_APPROVAL_UNAVAILABLE`）未取得 `vulkan: stall:` 证据，根因未定案；按 §4.2.4 落地默认止血。此为临时措施，不是根因修复。
- `Engine/Source/Gx/GxRecording.h` 仅改 inline 默认值（`Run`/`Pass`/`WorldLayer` 语义未改）：
  - `enabled = false`、`reuseWorld = false`（§4.2.4 指定）。
  - `mode = 0`、`sceneMode = 0`：`Pass::Run` 在 `policy == 2` 时会以 `threaded` 覆写 `enabled`（`GxRecording.h:73-75`），只改 `enabled` 默认值不能真正停掉录制；policy=0 时 `Pass::Run` 直接调用 `draw()`，回到主线程 Emit，才符合「恢复 r1 前实现」的止血语义。
- 复验：`node logs/teamflow/tf-mxtxhuhx-psecz9/scripts/check-r6-hang-mitigation.mjs` → exit 0；`cmd /c logs/teamflow/tf-mxtxhuhx-psecz9/scripts/build-wow.bat` → exit 0，重编 5 个 include 了 GxRecording.h 的 TU（Frame.cpp、Uploads.cpp、Pipelines.cpp、World.cpp、CWorldSceneRender.cpp）并重新链接 `bin/Win/CoA64.exe`（13:41:02）。注意：该增量构建对这些 obj 的 header 依赖为 0（`ninja -t deps` 显示 #deps 0），仅改头不会触发重编，须删掉对应 obj 或全量重建。
- 后续：根因定案并单点修复后，再按证据恢复这些默认值；不得把止血当成修复结案。
