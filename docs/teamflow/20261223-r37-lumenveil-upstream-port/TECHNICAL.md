<!-- meta: summary="r37 技术设计：六项 Luxvelum v1.5.1/v1.5.2 改进在 CoA64 Lumenveil 均无对应语义载体，判定不适用，生产代码零改动；交付评估矩阵、可复跑证据核查脚本与新 exe 构建指纹" -->
基线依赖：docs/teamflow/20261223-r36-graphics-port-merge/

# r37 · Lumenveil 移植 Luxvelum v1.5.1 / v1.5.2 · 技术设计

## 1. 结论（先读）

- 对 Luxvelum `e452be0..ff07217` 六项改动逐项复核后，**六项在 Lumenveil 均无对应语义载体**：①无对比度参数与对比曲线；②⑤无日月晕屏幕阶段或光晕缓冲（只有逐像素天空深度剔除和作用于地表场景的 `lightShadow`）；③无草地风/草叶绘制系统；④同名 `WaterClarity` 的取值域与着色语义不同，其余键与区域表格式不存在；⑥无 M2 逐物体雾接口。判定全部为 **不适用**。
- 按 AC-2，不新增任何开关、死代码、平行系统或“看起来差不多”的数值。**生产代码零改动**（`Engine/Source/Lumenveil` 及全部源文件 0 diff）。
- 本轮工程交付 = 六项评估矩阵 + 可复跑的适用性证据核查脚本 + 一次 `Wow` 重建产物指纹 + 门禁/范围取证。没有新增数据模型、API 路由、前端组件或状态管理；不制作设置界面（六项均不适用，任何新 UI 都是空壳）。
- 因为源码 0 diff，重建产物预期与 r36 基线同 SHA256（`F66A0904…`）；AC-11 只要求“发生过代码改动时 SHA 必须不同”。**不得为凑 SHA 差异而改动代码**。

## 2. 基线与边界

- 分支 `CoA64`，技术阶段 HEAD `7a31a4b54c0e747253922abe1cd79ade820acf36`（2026-12-23 18:11 +0800）；基线 exe：`bin/Win/CoA64.exe`，20666368 B，SHA256 `F66A0904100A6C6AF050A469D2CCCAE3743DE4E06CC8CDA1ADC8EFEB0606A2B3`（r36 报告记录）。
- 技术阶段扫描 `out/` 未发现现成 `CoA64.exe`（构建树可能已被清理）；dev 以重建后的实际路径、大小、mtime、SHA256 为准。
- 允许写：`docs/teamflow/20261223-r37-lumenveil-upstream-port/`（仅本文档，PRD 不改）、`logs/teamflow/tf-my007a3g-8qfzry/`（脚本/证据/状态）、`out/`（构建产物，已忽略）。生产源码不写。
- 禁止：改 `AGENTS.md`、引入 Luxvelum 源码/资产/子模块/DLL、改 mpq/m2/blp、改 r36 行为与默认参数、覆盖部署目录 exe、切分支。

## 3. 六项评估矩阵（AC-1 / AC-2）

| 项 | Luxvelum 证据（v1.5.0→v1.5.2 范围） | CoA64 Lumenveil 对应或缺失 | 判定 |
| --- | --- | --- | --- |
| ① 对比度暗部/高光端点 | `ef8185b`：`shaders/vp_grade.hlsl` 新增 `ContrastedAroundThePivot`，`src/world_image.cpp` 新增 `ContrastedWorldChannel`，`src/world_image.h` 声明，`tests/forever_look_checks.h` | 全目录 grep `contrast` 仅命中 `Core/LICENSE:12`；无 `WorldContrast` 键。调色仅 `vf_composite.hlsl:259-270 Graded()` 的饱和度（`cGrade.x/y/z/w`），常量由 `Renderer.cpp:2775` 写入 `fog.saturation/skySaturation/graded/skyHazeGlowGrade`；配置只有 `Saturation/SkySaturation/LightSaturation/HazeSaturation`（`Core/config.cpp:64-67`）与亮度倍率，无对比曲线 | **不适用** |
| ② 日月晕树叶遮挡 | `3896477`：`shaders/vf_integrate.hlsli` + `src/renderer.cpp` 加入屏幕空间遮挡；`cd5529e` 抽成 `shaders/vf_halo_shadow.hlsl` 并接 `ScreenShadowHistory` | 无 `vf_halo_shadow.hlsl`、无 `celestial_occlusion.*`。`vf_composite.hlsl:534-543 WithSunAndMoon()` 只在 `IsSky(depth)` 为真时叠加日/月 sprite（逐像素深度剔除），没有日/月光晕目标或独立 halo 输入；`Renderer.cpp:2786-2787` 的 `sunAndMoonShown` 默认全零。`vf_light_shadow.hlsl`/`Renderer.cpp:2698-2699` 生成并应用的是**地表场景**光照阴影 | **不适用** |
| ③ 草地风杂物不吹动 | `848db6f`、`92faea5`、`feb62fc`：`src/grass_blade_survey.cpp/.h` 识别有实体杂物并保持静止，`tests/grass_wind_checks.h` | 无草叶模型绘制/风动钩子。`Core/config.cpp:102-104` 的 `WindSpeed/StormWind/WindDirection` 只喂 `Core/fog_model.cpp:602-609 WindAt()/DustWindGain()` 与 `667-670` 云风、雾尘；`reliefGrass`（`Core/config.cpp:160`、`Core/config.h:242`）只是地形分类份额，不是草地风系统 | **不适用** |
| ④ 水面/水下与区域值 | `646f100`（`Luxvelum.ini`、`data/zones.ini`、`tests/water_settings_checks.h`）与 `ff07217` 发布值 | `WaterClarity` 同名但语义不同：Lumenveil `Core/config.cpp:145` 限 0..1、`Core/config.h:264` 默认 0.6，`vf_water.hlsl:37-38` 用它做“客户端水面 ↔ Lumenveil 深水/折射”混合权重；Luxvelum 0.25..4（越大越清）。`WaterZoneColors/WaterRipples/UnderwaterLight/LocalLightPhase` 在配置无命中；Lumenveil 有常开水波涟漪（`Core/water_ripples.cpp`、`Renderer.cpp:1867-1876`）但无该强度键；`Underwater` 只是布尔（`Core/config.cpp:197`）。不读取 `data/zones.ini`，区域系统是自有 `CoAVolFog.ini` 槽位键集（`Core/region_settings.cpp:531`），无 `SunHalo/MoonHalo` 键、repos 无默认区域值表 | **不适用**（无可迁移数值） |
| ⑤ 夜雾/光晕遮挡时间平滑 | `cd5529e`：`src/celestial_occlusion.h` `ScreenShadowHistory::ObservationWeight()`，`kOnScreenShadowFadeSeconds=0.4`、`kOffScreenShadowFadeSeconds=3.0`、`kScreenShadowMaxGapSeconds=1.0`；`shaders/vf_halo_shadow.hlsl` `ObservedShadow()` | 无日/月晕屏幕阶段，也无 `ScreenShadowHistory/ObservationWeight`（grep 0 命中）。既有 `screenShadow` 是本帧地表光照阴影（`vf_composite.hlsl:601-603`、`Renderer.cpp:2751-2753`），不驱动任何光晕/雾；不存在“遮挡光晕影响雾”的等价路径。`Core/fog_model.cpp` 的时间项只作用于雾体本身，与天体遮挡无关 | **不适用** |
| ⑥ 大半透明模型中心雾化 | `d987d96`/`ff07217`：`src/transparent_fog.cpp/.h`、`src/engine.cpp/.h`、`src/hooks.cpp`、`tests/transparent_fog_checks.h` | 全目录 grep `transparent_fog|FitObjectFog` 0 命中；`M2` 仅出现在 `Lumenveil.h:22` 的注释与水面片元局部变量 `m2`（`vf_water_slope.hlsl:111-117`），无 M2 batch/逐物体钩子；雾是全屏后处理（`vf_composite.hlsl`、`Core/fog_model.cpp`），无逐物体包围盒输入 | **不适用** |

## 4. 逐项判定依据（补足矩阵）

### ① 对比度端点 — 不适用

- Luxvelum 的改动是“已有 `WorldContrast` 混合从线性改为端点固定的幂曲线”；Lumenveil 没有 `Contrast/WorldContrast` 设置，也没有等效对比度参数。`Exposure/LandBrightness/SkyBrightness/Saturation/LightBalance` 都不是对比度映射：它们分别做曝光/亮度倍率或饱和度混合，没有中点枢轴与 0/1 端点语义。把端点曲线硬套到亮度倍率会改变默认画面且无控件可关。
- 结论：不移植、不新增 `Contrast` 空壳。没有移植逻辑，因此也不新增“端点单调”单测。

### ② 日月晕树叶遮挡 与 ⑤ 光晕遮挡平滑 — 均不适用

- Luxvelum 新增的是独立屏幕空间 halo 通道：`vf_halo_shadow.hlsl` 用 32 个黄金角深度采样统计中心附近被前景遮挡的比例，`ScreenShadowHistory` 按 0.4 s（在屏）/3.0 s（离屏）指数收敛并在日/月切换、地图切换、超过 1 s 断档时复位。
- Lumenveil 的 `WithSunAndMoon()` 只在天空像素上叠加日/月图（`IsSky(depth)`）；树叶等前景像素本身不是天空，日/月图不会被写上去。这是硬边逐像素深度遮挡，不是“光晕被遮挡后平滑变暗”，也没有 `celestial` 位置/遮挡比例寄存器或 halo 纹理可接。`lightShadow`（`Renderer.cpp:2185-2232`、`vf_light_shadow.hlsl:141-143`）针对的是地表受光，不是天体光晕；把 `ScreenShadowHistory` 接到它上面会改变既有地表阴影语义，违反 AC-4。
- 因此 ②与⑤都不移植；不新增屏幕空间 halo pass、不引入 `celestial_occlusion` 文件、不改 `lightShadow`。

### ③ 草地风杂物 — 不适用

- Luxvelum 的改动在 `grass_blade_survey`：识别草叶实例中的实体杂物（关闭/开口/闭合/纹理）并让它们在风中静止。Lumenveil 不渲染草叶实例，也没有草叶抖动 shader 或模型钩子；`Wind*` 只影响雾/尘/云的解析模型。无对象调查可挂，判定不适用；不改 M2 或草模型渲染。

### ④ 水面/水下与区域值 — 无可迁移数值

Luxvelum `e452be0..ff07217` 数值改动全集：

| 文件/键 | 前 → 后 |
| --- | --- |
| `Luxvelum.ini` `LocalLightPhase` | 0.4 → 0.6 |
| `Luxvelum.ini` `WaterClarity` | 1 → 0.65 |
| `Luxvelum.ini` `WaterZoneColors` | 0.5 → 0.8 |
| `Luxvelum.ini` `WaterRipples` | 1 → 0.5 |
| `Luxvelum.ini` `UnderwaterLight` | 2.85 → 4 |
| `Luxvelum.ini` `WorldContrast` | 仅注释改动；值 0.6 不变 |
| `data/zones.ini [SunHalo]` 17=The Barrens / 618=Winterspring / 40=Westfall | 0.25→0.35 / 1.00→0.35 / 0.15→0.40 |
| `data/zones.ini [Density]` 618 / 40 | 新增 1.00 / 1.00→0.64 |

- `WaterClarity` 仅同名，不是同一参数：Lumenveil 的 0..1 是“效果混合权重”（`vf_water.hlsl:37-38`：`deep = lerp(clientWater, teal, Clarity() * depthShare)`；`lerp(deep, seen, Clarity() * exp(-thickness*kTurbidity))`），0 表示完全保留客户端水面，1 表示完全走 Lumenveil 水体；把 Luxvelum 的 0.65 写进去意味着从默认 0.6 变成 0.65（效果略增），与 Luxvelum “更不清澈”方向相反，且数值域不同。不迁移。
- `WaterZoneColors`、`UnderwaterLight`、`LocalLightPhase` 无同名/语义等价键；`WaterRipples` 对应能力在 Lumenveil 是随 `water.waves` 常开的模拟，无强度配置项，不能照搬 0.5。
- `data/zones.ini` 的三节（SunHalo/MoonHalo/Density）不被 Lumenveil 任何代码读取；Lumenveil 区域值存于运行时 `CoAVolFog.ini` 的 `[Zone <id> <时段> <天气>]` 槽位（`Core/region_settings.cpp:531`），键集由 `Core/config.cpp` 的 LiveSetting 表生成，没有 SunHalo/MoonHalo，也不存在仓库内默认区域值文件。按默认策略（不调参、保持 Lumenveil 默认）不建立新的区域默认数据。

### ⑥ 大半透明模型中心雾化 — 不适用

- Luxvelum 需要 M2 绘制钩子读模型包围盒并在透明 pass 里按中心距离加密雾；Lumenveil 是 GxEffects 全屏后处理（`Lumenveil.h:22` 的 `M2PASS_0` 只是阶段说明注释），没有 `transparent_fog`/`FitObjectFog` 接口，`Core/hooks.h` 也无 M2 对象钩子。新增 M2 二进制钩子超出范围且违反 AC-8。

## 5. 技术方案：只增加“证据与交付”层

### 5.1 数据模型 / API / 前端 / 状态管理

- 运行时：**零改动**。不新增结构体/配置项/寄存器/纹理/渲染 pass，不新增路由或 Lua/控制台接口，不新增页面或状态。六项判定均为不适用，条件分支（AC-3..AC-8 的“若适用”）不触发。
- 工程层新增三个仅本地运行的 node 脚本（位于 runId 日志暂存区，不进入产品构建）：

| 文件 | 职责 | 公开接口 |
| --- | --- | --- |
| `logs/teamflow/tf-my007a3g-8qfzry/scripts/check-r37-applicability.mjs` | 六项不适用结论的证据契约：静态检查 Lumenveil 缺失的载体与已存在的差异证据；若载体出现则失败提示重新评估 | CLI：`node <script> [--json <out>] [--self-test]`；退出 0=六项结论仍成立，1=有载体/证据变化；默认写出 `logs/teamflow/tf-my007a3g-8qfzry/r37-evaluation-evidence.json` |
| `logs/teamflow/tf-my007a3g-8qfzry/scripts/check-r37-delivery.mjs` | 构建产物与范围取证：exe 路径/大小/mtime/SHA256、与 r36 基线比较、源码 0 diff 断言 | CLI：`node <script> [--json <out>]`；退出 0=取证完整，1=缺产物或范围越界 |
| `logs/teamflow/tf-my007a3g-8qfzry/scripts/check-r37-selfcheck.mjs` | 交付自检：串起前两者并跑门禁命令、核对工作区改动范围；只记录结论，不写 QA-REPORT/ACCEPTANCE | CLI：`node <script>`；退出 0=全部通过，1=有门禁失败或范围越界 |

- 三个脚本只读产品源码/产物，写入仅限 `logs/teamflow/tf-my007a3g-8qfzry/`，不参与编译，不修改 `.gitignore`（`logs/`、`out/` 已覆盖）。

### 5.2 `check-r37-applicability.mjs` 检查契约

每条断言都是“当前不适用判定”的可证伪守卫；源码一旦新增对应载体，脚本退出 1，提示技术判定需重做：

1. **①** `Engine/Source/Lumenveil` 内（排除 `Core/LICENSE`）无 `contrast|WorldContrast` 配置键；`Core/config.cpp` 无 `Contrast` 浮点项；`vf_composite.hlsl` 的 `Graded()` 不含 `kContrastPivot`。
2. **②** 目录不存在 `vf_halo_shadow.hlsl`、`celestial_occlusion.*`；`WithSunAndMoon` 仍由 `IsSky(depth)` 门控；不存在 `ScreenShadowHistory|ObservationWeight|kScreenShadowMaxGapSeconds`。
3. **③** 无 `grass_blade_survey`/草叶实例绘制相关标识；`WindSpeed` 仅作为 `Config` 键存在且 `fog_model.cpp` 引用 `WindAt`；`reliefGrass` 仅配置/地形分类。
4. **④** `WaterClarity` 上下界为 `0.0f,1.0f`、默认 `0.6f`；配置无 `WaterZoneColors|WaterRipples|UnderwaterLight|LocalLightPhase`；源码不引用 `zones.ini`。
5. **⑤** 同 ② 的无 `ScreenShadowHistory` 断言；`lightShadow` 应用于场景而非光晕（`vf_composite.hlsl` `screenShadow` 仅进 `SceneWithLampLight`/`SurfaceUnderLateDraws`）；无 `SunHalo|MoonHalo` 设置键。
6. **⑥** 全目录无 `transparent_fog|FitObjectFog`；无 M2 对象钩子引用（`M2` 仅注释/局部变量）。

- `--self-test` 用小型内存夹具验证每条规则“能命中正例、不误报当前树”，不依赖外部仓库；默认运行若 `D:/DSH-source/Luxvelum` 存在，可附带校验 `ff07217`/关键提交存在与 diffstat 主题，缺失时输出 warning 不失败（避免环境路径成为门禁硬依赖）。

### 5.3 构建与交付（AC-11 / AC-14）

1. 先确认 `git status --porcelain` 只有任务夹（`?? docs/teamflow/20261223-r37-lumenveil-upstream-port/`）与忽略区；确认 `git diff --name-only -- Engine/Source/Lumenveil` 为空。
2. 构建：在 `CoA64` 分支执行（需先加载 VS 环境）：

```bat
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cmake --build out/build/x64-Release --target Wow
```

3. 产物应位于 `bin/Win/CoA64.exe`（`WoW/Source/CMakeLists.txt:19` 的 `RUNTIME_OUTPUT_DIRECTORY=${CMAKE_SOURCE_DIR}/bin/Win`）；记录绝对路径、大小、mtime（ISO）、SHA256。与 r36 基线 `F66A0904100A6C6AF050A469D2CCCAE3743DE4E06CC8CDA1ADC8EFEB0606A2B3` 对照：若源码 0 diff 且构建确定性成立则相同；若不同但源码 0 diff，如实记录并附构建日志，不得伪称已移植。若将来有源码改动，则 SHA 必须不同。
4. 不触碰 `D:/Game/ascension-live-64/CoA64.exe` 等部署目录；不复制部署件。

### 5.4 门禁与自检（AC-12 / AC-14）

- 既有门禁（dev/QA 实际运行并报告，不预先假定全绿）：
  - `node Tools/comment_budget.mjs`（本轮无源码注释改动，预算应无变化）
  - `node --test "Tools/__tests__/*.test.mjs"`
  - `python -m unittest discover -s Tools/coa/tests -t Tools/coa`
  - `python -m unittest discover -s Tools/coa/tests -t Tools/coa -p test_x64_casts.py`
  - `git diff --check`
  - `cmd /c Tools\coa\check.bat`（需 VCVARS；历史上曾有两处既有红项 `DxvkTest.cpp:92` / `StreamlineTest.cpp:111`，报告须原样区分“既有”与“本轮新增”；若本轮新增红项须修复或明确上报，不得掩盖）
- 范围断言：`git status --porcelain` 不得出现 `Engine/Source/Lumenveil`、其他源码、`.gitignore` 或 `AGENTS.md` 的改动；仅允许任务夹（已存在 PRD/本文档）与 `logs/teamflow/tf-my007a3g-8qfzry/`（忽略）。
- 交付自检仅记录结论（建议写到 `logs/teamflow/tf-my007a3g-8qfzry/r37-delivery-selfcheck.json` 的 stdout/捕获，不制造大量日志）；**不写 `QA-REPORT.md`/`ACCEPTANCE.md`**，这两份属于 QA/验收阶段。

## 6. 测试策略

- 由于没有生产代码改动，没有“未移植时会失败”的新运行时逻辑可测；不编造无效单测。新增的可证伪测试是 §5.2 的适用性证据契约（含 `--self-test` 正/负例）：它会在 Lumenveil 真的出现 Contrast 配置、halo 阶段、草地风、等价水参数或 M2 雾钩子时失败，逼迫重新评估。
- 门禁套件按 §5.4 实际执行并记录总数/通过/失败；`comment_budget` 期望 0 超限。
- 实机：无适用/可适配项 → AC-13 不编造逐项实机步骤；本轮不产生必须人工实机验证的视觉改动。若 QA 仍重建并启动新 exe，只能作为通用冒烟并标注“待人工”，不得冒充移植项验证。

## 7. 任务拆分（无 pipeline 预派任务；按文件边界并行/串行）

| 任务 | 文件（ownership） | reads（依赖） | 规格 |
| --- | --- | --- | --- |
| T1 评估证据核查脚本 | `logs/teamflow/tf-my007a3g-8qfzry/scripts/check-r37-applicability.mjs`、`logs/teamflow/tf-my007a3g-8qfzry/r37-evaluation-evidence.json` | 无（只读源码） | 实现 §5.2 六组断言与 `--self-test`；运行退出 0；输出六项 verdict/证据行号/检查项计数。发现任一载体则退出 1 并在消息中写明需重新评估。 |
| T2 构建与交付取证 | `logs/teamflow/tf-my007a3g-8qfzry/scripts/check-r37-delivery.mjs` | T1 的 `check-r37-applicability.mjs` 及其证据 JSON | 先跑 T1；在 `CoA64` 分支用 Ninja 构建 `Wow`（exit 0）；读取 exe 绝对路径/大小/mtime/SHA256，与 r36 基线比较并按“有无源码 diff”判定预期；断言生产源码 0 diff、部署目录未触碰；输出 `r37-delivery-evidence.json`。 |
| T3 交付自检 | `logs/teamflow/tf-my007a3g-8qfzry/scripts/check-r37-selfcheck.mjs`、`logs/teamflow/tf-my007a3g-8qfzry/r37-delivery-selfcheck.json` | T1、T2 的脚本与证据 JSON | 串跑 T1/T2 与 §5.4 门禁，核对 git 改动范围；只记录结论；失败就修并重跑；不写 QA-REPORT/ACCEPTANCE，不做 QA 全矩阵。 |

- 生产源码任务：无。若开发中发现某条“无载体”断言被证伪，停止并回报技术阶段重做判定，不在本轮擅自扩范围。

## 8. 验收对照

| AC | 落点 |
| --- | --- |
| AC-1 六项矩阵 | 本文档 §3（六项齐全，两侧证据+行号/提交） |
| AC-2 移植准入 | 六项不适用、生产源码 0 diff；`check-r37-applicability.mjs` 守卫 |
| AC-3 ① / AC-4 ② / AC-5 ③ / AC-7 ⑤ / AC-8 ⑥ | 本文档 §3/§4 的不适用证据；未新增任何开关/系统/钩子 |
| AC-6 ④ | §4 数值改动全集表 + 逐键为何不能迁移；无迁移值 |
| AC-9 出处署名 | 无的代码，无需新增来源注释；矩阵保留提交号与文件；`comment_budget` 无变化 |
| AC-10 默认回退 | 生产源码与配置零改动；不触碰默认参数 |
| AC-11 新 exe | T2 重建 `Wow` 记录路径/mtime/大小/SHA256，不覆盖部署件；SHA 与基线比较规则见 §5.3 |
| AC-12 门禁与测试 | §5.4 命令实际运行记录 + §6 可证伪评估守卫 `--self-test` |
| AC-13 实机清单 | 无适用项，不编造步骤；无必须人工实机项 |
| AC-14 范围 | 仅任务夹与 runId 忽略区；`.gitignore` 已覆盖 `out/`、`logs/`、`*.obj` 等，无新增产物类型 |

## 9. 风险与默认决策

- 若产品方希望“即使不适用也仿制”：属于新需求（新增 Contrast 系统、halo pass、草地风或 M2 雾接口），不在本轮；本轮按 openQuestions 默认“只评估不仿制”。
- 默认值、区域观感、exe 交付位置均采用 PRD 推荐默认：保持 Lumenveil 默认、无等价区域参数不调参、新 exe 留在 `out/build/x64-Release` 并记录绝对路径与 SHA256。
- 若重建 SHA 与 r36 基线不同而源码确为 0 diff：不把它当作移植证据，记录工具链/产物路径并交由 QA 判断；若相同，则如实记录“无源码改动，产物一致”。
- 本地 Luxvelum 路径仅用于可选提交/差异核验；核查脚本的硬门禁以本仓库源码证据为准，避免环境依赖阻断验收。
