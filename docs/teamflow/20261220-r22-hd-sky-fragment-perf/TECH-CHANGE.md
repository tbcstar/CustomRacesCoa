# 技术变更单 · r22 HD 天空碎块 P0（天空路径）+ 帧数优化

- 需求 req-22 · runId tf-mxv6b3mf-h2bhyc · 分支 CoA64 · 基线 `e2572e40`（r21）。
- 基线依赖：`docs/teamflow/20261220-r20-hd-fog-sky-ab`（R18-QA-01 证据、`hdPostfxFogRef` 默认 "0"）；回归地板源 r18 / r19 / r20。
- 取代：无。不改写 r18–r21 任何 PRD/AC；r18 BoundSun（Fog.comp:97）与 C1 肩部、r19 `HD::Stages` 顺序（0,4,3,2,5,7,6）、r20 `hdPostfxFogRef` 默认 "0" 均保持。

## 1. 背景与目标（一句话）
HD（AzerothRemastered）08:40 幽影谷天空的深紫碎块 + 亮粉斜带（R18-QA-01）要在天空路径（天穹/云层/天空射线分类）消除，而不是靠雾/Composite 压暗掩盖，同时把同机位帧率提上去（至少不降）。

## 2. 已定位事实（r20 用户回填：9 张 2402×1382、RX 9070 XT；不重复取证）
- `hdPostfxFogRef 0` 基线不过曝（top35 RGB 128.0/103.0/127.2，≥245 占 0.00%）：天空被 Composite 压暗 + 雾罩住，碎块不外露。
- `hdPostfxFogRef 2`（天空保留本色）后树冠上方/右侧现黑紫碎片 + 亮粉斜带（图 B/D/E；A/C 不见）；4 号位（水面切天）基本不变；6/7 同 2。
- `hdFog 0` 整帧去雾（图 F）天空同样有暗斑；`hdFogDebug` 深度图（图 I）把这些区域标成异常深度/天空位。
- 结论：碎块是天空自身着色，不是雾判据能修的；r20 三条上游判据已裁决不采用，`hdPostfxFogRef` 默认保持 0。r19 `HD::Stages`、r18 修复不得回退。
- 现行：`hdSky` 默认 1（Forever 天穹+云，inline HLSL；0=Blizzard，2=本仓观感）；Fog.comp:80 天空判据 `ray.raw >= 0.998046875`（World.cpp:520 `s_horizonMinZ` 深度带）；Fog.comp:128 所有像素固定 32 步，sky 射线（D=range）也全步进。

## 3. 影响范围（白名单，超出即拒）
| 文件 | 允许改动 |
|---|---|
| `WoW/Source/WorldClient/HD/HdSky.cpp/.h` | SkyPS/CloudPS 天空着色、光晕/云层项、SkyBeginDraw 常量 |
| `WoW/Source/WorldClient/HD/HdFog.cpp/.h` | 天空分类/步进削减、新 cvar 注册、与 Sky pass 的标记衔接 |
| `WoW/Source/WorldClient/HD/Shaders/Fog.comp` + `Spirv.inc` | 同步重编（只变被改 shader 的数组） |
| `WoW/Source/WorldClient/DayNightRender.cpp` | 仅 T1 指向天空/云 pass 的混合或深度带时 |
| `WoW/Source/WorldClient/DayNight.cpp/.h`、`World.cpp` | 仅 T1 证实天空深度带写者有缺口时（World.cpp:520/6000） |
| `WoW/Source/Client_CVar.cpp`、`Tools/__tests__/r22_*.test.mjs`、`Tools/comment_budget.json` | 注册 `hdSkyFix`/`hdFogFast`；新契约测试；注释棘轮 |
| `docs/teamflow/20261220-r22-hd-sky-fragment-perf/**`、`docs/teamflow/memory.md` | 本需求产物与记忆 |
禁区：`HdStages.cpp/.h`（r19 编排）、HdGrade/HdBloom/HdAO 参数、r18 BoundSun/C1 数值、r20 位语义与默认值、第三方/MPQ/M2/BLP、部署件 `D:\Game\ascension-live - 副本\CoA64.exe`（A69803D2…51C）。

## 4. 技术方案
### 4.1 T1 定因门（先做；只加诊断，不改默认观感）
同机位 08:40、`hdPostfxFogRef 2` 逐项 A/B，填表后才写 T2：
| 变体 | 碎块/斜带消失 ⇒ 根因 |
|---|---|
| `hdSky 0`（原版天穹） | 对比系；无碎块则根因在 HdSky 的 Forever 着色 |
| `hdSkyGlow 0` + `hdSkyGlowHorizon 0` | SkyPS 光晕项 `k*(c_glow-l)` |
| `hdSkyCloudSun 0`（或云层不画） | CloudPS 云层贴图/alpha |
| 以上全关仍碎 | 天穹顶点色三角形插值 `i.col` / 深度带缺口 |
| `hdFogDebug 2/5` sky 图与碎块重叠 | ray 分类：`raw>=0.998046875` 未覆盖全部天空像元 |
每张变体截图与 `hdFogDebug 5` raw 图落任务夹；T1 结论一行“根因=…”写进 TECHNICAL（dev 产物），未定位不先改默认行为。

### 4.2 P0 修复（`hdSkyFix` 默认 1）
- 原则：天空像元只允许一条结果路径，身份由天空 pass 自证；禁止用再压暗 Composite / 调 ambient / 改 `hdPostfxFogRef` 默认值来遮。
- 按 T1 命中项只落一处主修：顶点色→SkyPS 不再吃三角插值，以 `normalize(o.dir)` 逐像素在 DN 天顶/地平线色间连续求值（保留 `i.col.a` 与混合）；光晕→给 `k` 上界并把 `saturate(i.dir.w*50)` 硬过渡改 smoothstep 消斜带；云层→对齐 CloudPS 采样/alpha；分类→`ray.sky` 统一为天空 pass 写的深度带/显式标记并补 World.cpp 深度带缺口。
- 默认视图（`hdPostfxFogRef 0`）下天空同样走修好的路径；`hdPostfxFogRef` 位语义与默认 "0" 不动；`hdSkyFix 0` 回 r21 天空行为（A/B 与回滚）。

### 4.3 性能（`hdFogFast` 默认 1；不降画质观感）
- F1 天空射线停步进：天空像元 `Scatter` 直接返回 `(0,0,0,1)`（零 in-scatter、零透射损失），Composite 直通 scene 原色；省掉天空像元 × 32 步 × 阴影采样。
- F2 步数随射线长度：March 循环上限按 `min(ray.dist, c_range.x)` 取有效步，保留原抖动与分层相位（不引入条带）；水面切天/近景短射线受益。
- F3 不新增 RT/binding/全屏 pass，不引外部 DLL；FSR/DLSS/动态分辨率不采用（见 §8）。每项可关：`hdFogFast 0`=原 32 步全量（仅对照），收益只认 §6.3 的量化。

## 5. 行为兼容性（用户可见变化显式写）
- 默认（HD AR、`hdFog 1`、`hdSky 1`、`hdPostfxFogRef 0`）下天空改走修好的路径：08:40 幽影谷碎块/斜带消失，天空亮度与色相相对 r21 会变（原先被 Composite 压暗+雾罩）；须同时守住 §6.2 V2 的 r18 曝光阈值。
- 非 HD 模式、`hdSky 0` 与 `hdFog 0` 的引擎原生路径不改；`hdPostfxFogRef` 位语义与默认 "0"、`hdSky`/`hdFog` 默认值不变。
- 新增两个控制台 cvar（`hdSkyFix`、`hdFogFast`，默认 1）；无新 UI、无存档/协议变化；性能默认开，观感以 V2/V4 为准。

## 6. 回归与验证计划
### 6.1 机器门（离线；既有红不新增）
| 命令 | 通过线 |
|---|---|
| 套 vcvars64 后 `cmake --build out/build/x64-Release --target Wow` | exit 0；产 `bin/Win/CoA64.exe`，记录路径/mtime/SHA256 |
| `node --test "Tools/__tests__/*.test.mjs"` | 无新增失败（r20 既有 `HdStages` 头注释红与基线一致） |
| `node Tools/comment_budget.mjs` | exit 0（新注释写 why；超限同步 `comment_budget.json`） |
| `Tools\coa\check.bat` | exit 0（既有红 `DxvkTest.cpp:92`、`StreamlineTest.cpp:111` 不新增） |
| 改 Fog.comp：`python WoW/Source/WorldClient/HD/Shaders/Compile.py C:\Users\yuan\AppData\Local\Temp\glslang-16.6.0\bin\glslang.exe`；删 `out/.../HD/HdFog.cpp.obj` 再 build | exit 0；Spirv.inc 仅被改 shader 数组变；禁止只改 inc 不重建 |
| 改 HdSky HLSL：`python Tools/HdMaterials/install_hd_shaders.py --client "<验收客户端>"` | 模块重译写入 VulkanShaders* manifest，记模块 SHA256；失败即 hd-pending→旧模块=修复无效 |
| `node docs/teamflow/20261220-r22-hd-sky-fragment-perf/scripts/check-r22-contract.mjs`（dev 新建） | exit 0：whitelist；`hdPostfxFogRef` "0"、`hdSky`/`hdFog` 默认不变；r18 BoundSun/C1 字面量在；r19 阶段顺序在；新 cvar 默认；Spirv.inc 与 Fog.comp 一致 |
| `git diff --check` | 干净 |

### 6.2 画质门（实机，待人工回填；未回填一律写「待人工实机验证」）
| 项 | 口径 | 通过线 |
|---|---|---|
| V1 碎块消失 | 同机位 08:40、`hdPostfxFogRef 2` 同 ROI（r18-rois.json） | 暗块命中 ≤ r18 基线 N0 11201 的 10%（≤1120），newDarkBlocks=0；无亮粉斜带 |
| V2 默认视图 | `hdPostfxFogRef 0` 同机位 | 无碎块/斜带；r18 AC-2：top35 三通道 <200、≥245 ≤2%、无成片 255、bottom35 ≥基线 90%（30.4/32.4/36.7） |
| V3 去雾视图 | `hdFog 0` 同机位 | 天空暗斑消失（与 V1 同源） |
| V4 无回归 | `hdSky 0`、`hdSky 2`、非 HD 各一张 | 与 r21 对应视图无可归因差异；r19 阶段仍按原顺序 |
| V5 诊断有效 | `hdSkyFix 0` | 碎块/斜带复现（证因果） |

### 6.3 性能门（PresentMon 或 CapFrameX 帧时间 CSV；同机位/同设置）
口径：基线 A=现构建 `e2572e40` 的 CoA64.exe；候选 B=新构建（默认新 cvar）。同存档、08:40、2402×1382、同设置、`hdPostfxFogRef 0`、无 HUD；交替 A/B/A/B/A/B 各 60 s；取各 3 轮中位数：帧时间 p50、p99（1% low）、GPU 时间中位；HUD FPS 截图旁证。加做同 exe `hdFogFast 0` 对照以隔离 F1/F2 收益。
| 指标 | 硬地板 | 目标 |
|---|---|---|
| p50 帧时间 | ≤ A 的 1.01×（≥持平，噪声内） | ≤ A 的 0.95×（FPS ≥ +5%） |
| p99 帧时间 | ≤ A 的 1.05× | 同向改善 |
| GPU 时间中位 | ≤ A 的 1.01× | ≤ A 的 0.95× |
稳定性：无新卡顿；Error.txt / gx.log / vulkan.log 无新错；记录全部 CSV 与截图路径及 SHA256。

### 6.4 ≤6 步人工实机取证（用户本机；聊天栏 `/console`，不手改 Config.wtf）
1. `bin/Win/CoA64.exe` 复制到验收副本目录（不复盖 `D:\Game\ascension-live - 副本\CoA64.exe`），记 SHA256/mtime。
2. 进 AR 幽影谷 08:40 同机位、2402×1382；`/console hdPostfxFogRef 0`、`hdSky 1`、`hdFog 1`（新 cvar 默认 1），截默认图。
3. `/console hdPostfxFogRef 2` → 截图（对照 r20 图 B/D/E：碎块/斜带应消失）。
4. `/console hdSkyFix 0` → 截图（应复现）；再 `/console hdSkyFix 1`；随后 `/console hdPostfxFogRef 0`。
5. 跑 §6.3：A/B 交替各 3×60 s，导出 CSV；截 HUD FPS。
6. 恢复 `hdSkyFix 1`、`hdFogFast 1`、`hdPostfxFogRef 0`；退游戏；打包截图/CSV 与三份日志哈希。← 至此回填 QA-REPORT/ACCEPTANCE；未回填全部记「待人工实机验证」。

## 7. 风险与回滚
- 亮度过冲（修后天空变亮）：V2 的 r18 阈值兜底；只对天空自身做有界，不回退 BoundSun/C1。
- 分类不一致（雾又罩天空）：V1/V3 + `hdFogDebug 5` 图核对 sky 覆盖 100%。
- 步数削减产生条带/噪点：保留原抖动相位；A/B 一张非天空几何图（树/水）；失败项 `hdFogFast 0`。
- 改 HdSky HLSL 未重译安装：V5 不生效先查 hd-pending；交付记录 shader 模块 SHA256。
- 回滚：运行期 `/console hdSkyFix 0` + `/console hdFogFast 0` 即回 r21 行为；代码按步单 commit，`git revert <commit>` 回 `e2572e40`。部署件 A69803D2…51C 全程不碰，验收副本另记 SHA256。

## 8. 假设与待澄清
- A1 新 cvar 默认开（`hdSkyFix 1`、`hdFogFast 1`），否则默认用户看不到修复；若用户要默认关，则 P0 只在显式开启后消失，验收线与默认行为另定。
- A2 性能硬线取“p50 不劣于基线 + 目标 +5% FPS”；若用户接受小幅下降换画质，可放宽为 r18 AC-11 的 p50 劣化 ≤5%（本次原话“不降反升”，故取严线）。
- A3 性能只做雾步进/步数削减；不引 FSR/DLSS/动态分辨率/降分辨率（改观感且依赖外部），要做另立需求。
- A4 “天空正确观感”以 `hdSky 0`（3.3.5 原版）无碎块为参照；用户若要指定观感请给参考截图。
- A5 GPU 时间用外部 PresentMon/CapFrameX 列；引擎无 PerfFrame/GPU 时间戳 API（r19 待办②），本次不新增内建 profiler。
- A6 上游 `Shotboom12/aetheria-client` 的 `hd/` 无 sky 文件（37 项：fog/grade/bloom/ao/shadows/lumen 等），仅作架构参考，不复制 GPL 源码，不取 models/MPQ/BLP；指定上游提交再核。
