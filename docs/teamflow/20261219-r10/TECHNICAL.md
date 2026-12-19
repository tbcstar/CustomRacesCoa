# 技术设计 · 20261219-r10 · 艾泽拉斯重置版剩余过曝根因修复

- 基线：`docs/teamflow/20261219-r8-exposure-residual-fix`（38534ab1）、`docs/teamflow/20261219-r6-azeroth-exposure-hang`（f38cb64d）；分支 `CoA64`（不新建分支、不改写历史）。
- 输入：同夹 `PRD.md`（AC-1…AC-11、Q1–Q3）。本阶段只写本文件。
- **一句话**：不新增模块、不改数据模型 / 公共接口 / cvar 默认值；把 r8 的「猜一个 pass 就改」翻成「6 步单变量 A/B 判定门 → 只修被指到的那一个 HD pass」。A/B 没有指到某个 pass 之前，dev 不改任何渲染代码。

## 1. 现状：AR 后处理链与数据域

| 序 | 调用点 | 实现入口 | 做什么（数据域） |
|---|---|---|---|
| 1 | 世界画完（含 skybox / HdSky 天穹） | `DayNight::RenderSky` → `DNSky/DNClouds::Render` | 世界目标里是 gamma 0..1 的画面 |
| 2 | `WorldFrame.cpp:1879` `HD::Fog::World()` | `HdFog.cpp:328` → `Fog.comp`（FOG_PASS 0/1/2/3） | `HD::Frame::Open` 把世界拷进 RGBA16F（`HdFrame.cpp:21`）；Composite 先 `pow(sceneRGB,2.2)` 到线性，`scene*T+L`，对 peak>0.7 roll-off 压到 ≤1（`Fog.comp:152-155`），再 `pow(1/2.2)` 回 gamma。天空 `ray.sky`（`Fog.comp:70`）走 `D=c_range.x`（`Fog.comp:97`），`c_range` 固定 5000（`HdFog.cpp:236`）。 |
| 3 | `WorldFrame.cpp:1892` `HD::Bloom::World()` | `HdBloom.cpp:234` → `Bloom.comp`（BLOOM_PASS 1..6） | 全在 gamma 域：Bright 用 0.7 阈值取亮部（`Bloom.comp:29-33`），halo / rays 模糊后 Composite 做 screen 混合 `light+orig*(1-light)`（`Bloom.comp:62-75`）。 |
| 4 | `WorldFrame.cpp:1893` `HD::Grade::World()` | `HdGrade.cpp:275` → `Grade.comp:34-36`（r8 后） | `lin=pow(max(c,0),2.2)` → 双 LUT 线性采样 → `mix(lin,g,strength)` → `pow(…,1/2.2)`；alpha 原样。 |
| 5 | `WorldFrame.cpp:1894` `HD::Frame::Close()` | `HdFrame.cpp:44` | RGBA16F 帧画回世界目标。 |
| 6 | 之后 | `WorldFrame.cpp:1905` `g_renderPipelineHook->endWorld`、1916 `Lumenveil::WorldDone`、1921 `FFX::Finish` | 只有 §2.3 的 X 分支（六步全无效）才查这里。 |

- **域**：2 的入口是 gamma 0..1；Fog Composite 出来回 gamma；Bloom / Grade 都在 gamma 上做（Grade 自己 pow 2.2 往返）。3→4 的输入是 gamma 0..1。
- **AR-only 守卫**：`HdFog.cpp:329`、`HdBloom.cpp:238`、`HdGrade.cpp:276`、`HdSky.cpp:303` 都要求 `Visuals::Current()==Visuals::AzerothRemastered`。修法留在守卫圈内，Lumenveil / 原本[Vulkan] 结构性不经过这些 pass → AC-6 的逐像素一致有结构依据（不要动守卫、不要改公共 `GxEffects` / `HD::Frame` / 调用顺序）。
- **必须保持的默认值**（AC-5，改任一个即违约）：`hdGrade` 1（`HdGrade.cpp:268`）、`hdGradeStrength` 1（269）、`hdGradeLut` 0（271）、`hdFog` 1（`HdFog.cpp:319`）、`hdFogDensity` 3（320）、`hdFogSun` 1（321）、`hdFogAmbient` 4.75（322）、`hdFogShadow` 1（323）、`hdBloom` 1（`HdBloom.cpp:225`）、`hdBloomStrength` 1（226）、`hdBloomThreshold` 0.7（227）、`hdRays` 1（228）、`hdRaysStrength` 1（229）、`hdSky` 1（`HdSky.cpp:292`）、`hdSkyGlow` 0.35（293）、`hdSkyGlowHorizon` 0.8（294）、`hdSkyGlowSize` 50（295）、`hdSkyCloudSun` 1（296）、`hdSkyDither` 1（297）、`hdTerrainLight` 1（`HdTerrain.cpp:838`）。
- r8 的 Grade 线性化已由 r8 QA 的 GPU 对照证明数学正确（strength=0 恒等、blend/strength 与 CPU 参考一致），**保留不动**。它没改变观感 ⇒ 推到白的量在 Grade 之前（或 Grade 只是最后放大器）。本设计不预押根因，下面用 A/B 分辨。

## 2. M1 · 根因判定门（先 A/B，后改代码）

硬门：A/B 表没有指到某个 pass 之前，**不改任何渲染代码**（PRD AC-4「诊断先行」）。若用户不能配合，只能交付本设计与 §6 的脚本 + 清单，并明确标「未实机验证」，不能称已定位。

### 2.1 给用户的 6 步一轮（AC-10；同一机位、14:00–15:00、AR、幽影谷 (45,74)）

前置：站在 14:56 基线同一机位；每步只输一条聊天栏命令，立即整屏截图（F12 或现有方式），再做该步「还原」；截图文件名记为 `r10-stepN-<cvar><value>.png`。

| # | 聊天栏命令（每步只改这一项） | 该步截图怎么判读 | 还原 |
|---|---|---|---|
| 1 | `/console cvar hdFog 0` | 顶部不再粉白（top35 均值 <200 或 ≥245 占比 <10%）→ **F**：hdFog 是主因；只变暗一点、仍有成片 255 → 部分；与基线一致 → Fog 无关 | `/console cvar hdFog 1` |
| 2 | `/console cvar hdSky 0` | 恢复 → **S**；与基线逐像素一致 → HdSky 没参与（符合 skybox 路径 `DayNight.cpp:1888` 的 `drawObjects=false`） | `/console cvar hdSky 1` |
| 3 | `/console cvar hdGradeDebug 1` | 中线左 = 未分级、右 = 分级：左正常右白 → **G**（Grade 是推手）；左也白 → 上游（F/S/B）；左右一样白 → Grade 无贡献 | `/console cvar hdGradeDebug 0` |
| 4 | `/console cvar hdGrade 0` | 恢复 → **G**（与 #3 合看） | `/console cvar hdGrade 1` |
| 5 | `/console cvar hdBloom 0` | 恢复 → **B**。它只关 halo，`hdRays` 仍开（`HdBloom.cpp:236-237`），所以不变不排除 rays | `/console cvar hdBloom 1` |
| 6 | `/console cvar hdTerrainLight 0` | 对照，不应变好（只影响地形）。变好 → **T**，回 r6 的 ambient 路径另查 | `/console cvar hdTerrainLight 1` |

收尾（必做）：确认回到默认（`hdGrade 1`、`hdGradeDebug 0`、`hdBloom 1`、`hdFog 1`、`hdSky 1`、`hdTerrainLight 1`）后，再截一张 `r10-step7-default.png`，应与基线逐像素一致（动态像素除外）→ 证明 A/B 没留下状态。若 `/console cvar` 不生效，改用 `/run SetCVar("hdFog",0)` 并在表里注明。

**第二轮（仅当第一轮指到某一支并需要窄化；每轮仍 ≤6 步、每步一项）**
- F：#1 恢复 → `hdFogSun 0`、`hdFogAmbient 0`、`hdFogDebug 3`（雾单独）、`hdFogShadow 0`；分清太阳相位项还是 emissive/ambient 项，直接决定 §3.1 的 F1 / F2。
- S：#2 恢复 → `hdSkyGlow 0`、`hdSkyCloudSun 0`、`hdSky 2`（3.3.5 look，应与 hdSky 0 同）。
- B：#5 恢复 → `hdRays 0`、`hdBloomDebug 3`（halo）、`hdBloomDebug 2`（rays）。
- G：#3/#4 指向 → 不再让用户点 cvar；按 §3.3 做 LUT 数值取证。

### 2.2 判读口径（可计算，不靠感觉）

测量脚本 `logs/teamflow/tf-mxu2gcnb-hv2jjz/scripts/r10_shot_metrics.py`（T1）：
- 输入 `<png>`；输出 JSON：`top35_mean`（全宽顶部 35% 行的 RGB 均值）、`bottom35_mean`、`top35_hi245`（亮度=RGB 算术平均 ≥245 的占比）、`white_blocks`（min(R,G,B)≥250 的连通块面积/bbox）、可选 `--split`（左右半）、`--exclude-hud`（相对 2402×1382 的 HUD 矩形缩放）、`--sun cx,cy,r`、`--compare before.png`。
- 基线（14:56，2402×1382）：top35 (210,175,209)、≥245 26.5%、bottom35 (44,40,39)。**先跑脚本复算这三数**，对不上就是口径错（AC-1）。
- 「恢复」= top35 三通道均值至少一项降 ≥20，或 ≥245 占比 ≤10%，且 bottom35 ≥基线 90%。
- 「已修」= AC-2：top35 三通道均值 **均 <200**；剔除 HUD 与太阳盘/紧邻光晕后的 ≥245 占比 **≤2%**；无成片 ≥250 白块（阈值 0.05% 画幅）；AC-3：bottom35 各通道 ≥ (39,36,35)。
- 「一致」= 逐像素 |diff| ≤1（除 HUD/时钟/帧率/水面等动态像素）。

### 2.3 判定 → 分支（只执行被指到的一支；两支都部分恢复时按管线顺序先修上游，复测后再定第二支，各自独立 commit）

| 观察 | 分支 | 位置 |
|---|---|---|
| `hdFog 0` 恢复（或 `hdFogDebug 3` 显示雾本身就是白图） | F | §3.1 |
| `hdSky 0` 恢复 | S | §3.2 |
| `hdGradeDebug 1` 右半白左半正常，或 `hdGrade 0` 恢复 | G | §3.3 |
| `hdBloom 0` 恢复 | B | §3.4 |
| `hdTerrainLight 0` 恢复 | T | §3.5 |
| 六步全无变化 / 全一致 | X | §3.6（下一轮，不改代码） |

## 3. 各分支修法（每支一个独立 commit，只做被 A/B 指到的那一支）

通用硬约束：
- 只改 AR 守卫内的那个 pass；**不改 §1 的 cvar 默认值、不降 `hdGradeStrength`、不改 LUT 数据、不改公共 `GxEffects` / `HD::Frame` / `WorldFrame.cpp` 调用顺序**。
- 改 `.comp` → 用 glslang 16.6.0 跑 `python WoW/Source/WorldClient/HD/Shaders/Compile.py <glslang.exe>` 重生 `Shaders/Spirv.inc` 一并提交（不手改 inc）；只允许被改 shader 的数组变，其它数组逐字节同。
- `HdSky.cpp` 的 HLSL 不走 `Spirv.inc`（运行时 D3DCompile → 需实机跑 `Tools/HdMaterials/install_hd_shaders.py` 重翻译）。**S 支不碰 HLSL，只改 `HdSky.cpp` 的常量/参数**（见 §3.2）。
- 改完：`cmake --build out/build/x64-Release --target Wow`、`node --test "Tools/__tests__/*.test.mjs"`（历史缺件不得新增失败）、`git diff --check`、`git status --porcelain` 只应有本需求文件。
- 注释：新增行内注释 1–2 行只写 why；同步 `Tools/comment_budget.json`（如需）并跑 comment_budget 测试。
- 构建/部署：`bin/Win/CoA64.exe` 必须晚于最后一笔源码/shader 改动；QA 侧再核对与部署 exe 的 SHA256（AC-9）。

### 3.1 F —— `hdFog 0` 恢复

**证据**：`hdFog 0` 截图 + `hdFogDebug 3`（雾单独）为白/粉图；第二轮 `hdFogSun 0` 与 `hdFogAmbient 0` 分清是哪一项。

**机制候选（只在 A/B 指到后成立）**：`Fog.comp:97` 对天空取 `D=c_range.x`（`HdFog.cpp:236` 固定 5000）→ 32 步穿过全部 3 层 → 天空的 T→0，画面等于 in-scatter `L`。`L` 的太阳项 `sun0/sun1/sun2 = fog.r[10/15/20].rgb * Phase(cosSun, …)`（`Fog.comp:91-93, 134-136`）或 emissive 项（`fog.r[9/14/19].rgb * base`，`Fog.comp:248` 一行的 `base=hdFogAmbient*.034`）把天空推到峰值，再由 `Fog.comp:152-155` 的 roll-off 压到 1.0 → 成片粉白。

- **F1（第二轮 `hdFogSun 0` 恢复）**：天空射线不取太阳相位项。在 `Scatter()`：对 `ray.sky` 令 `sun0=sun1=sun2=0`，并把天空的 `S` 取 1（不拿 `SunVisible` 的采样当阴影，避免天空被随机判成阴影色）；`col = emissive`（`fog.r[9/14/19]`）。几何体（远树/地面）一字不动。预期：天空回到雾的 ambient 色，太阳不再 255；`hdFog 0/1` 的差只剩几何雾。
- **F2（第二轮 `hdFogAmbient 0` 恢复）**：是 3 层 emissive 在 5000 m 上把天空整体换成雾色。天空射线不走整程：`Scatter()` 对天空只保留地平线附近（例如 `D=min(c_range.x, c_cam.w)`，或天空直接 `return vec4(0,0,0,1)` 让天空不参与体积雾），几何照旧。**要用数值 harness/截图证明天空 top35 <200 才定稿**；选最短的一种改法。
- 不许把 `hdFog` 默认改 0（AC-5）；不许改 `hdFogDensity/Sun/Ambient` 的默认值。
- commit 例：`fix(hd-fog): sky rays skip sun in-scatter (A/B: hdFog 0, hdFogSun 0)`。

### 3.2 S —— `hdSky 0` 恢复

**先确认**该地图画的是 HD 天穹（不是 skybox）：`hdSky 0` 与基线必须有可见差，否则归 X（`DayNight.cpp:1888` 的 skybox 条件）。

**机制候选**：`HdSky.cpp:88-102` SkyPS 的 glow：`t=saturate(dot(dir,sun)-c_sun.w)` → `g=saturate((t/(1-c_sun.w))^3)` → `k=g*lerp(c_glow.w, c_parm.x, saturate(dir.w*50))` → `c=Gam(Lin(c)+k*(c_glow.rgb-Lin(c)))`。锥半角 50°（`c_sun.w=cos50°`，`HdSky.cpp:320`），k 最大 0.8（地平线）/ 0.35（上方）。linear 插值本身不越 1，但 0.5→0.73、0.8→0.93，整片天穹被推向太阳色（band 9）→ 泛粉白。`CloudPS:114-128` 的云透光也可疑。

- 第二轮窄化：`hdSkyGlow 0` / `hdSkyCloudSun 0` / `hdSky 2`。
- **只允许改 `HdSky.cpp` 的常量/参数**（`SkyBeginDraw` 318-325 的 `glow`、`glowHorizon`、`glowCos`、`cloudSun` 计算或 `c_glow/c_parm` 的装配），**不碰 HLSL**（改了需实机重翻译 shader）。若 `hdSkyGlow 0` 恢复：把 k 的插值按 gamma 域上限归一（使 `Gam(l+k'*(glow-l))` 不超过实测可接受上限，写出换算依据）；若 `hdSkyCloudSun 0` 恢复：同法处理云透光常量。
- 任何常量调整都要用同机位截图 top35 <200 的数值证明，并写明改的是哪个量。若复核（按 Forever 原式）证明公式没错 → 按 PRD Q2 上报用户选「默认关 hdSky 止血」还是继续查，**不擅自把 hdSky 默认改 0**。

### 3.3 G —— `hdGradeDebug 1` 右半白 / `hdGrade 0` 恢复

1. 先排除旧 exe：核对 `bin/Win/CoA64.exe` 内的 `kGradeComp` 与 r8 `Spirv.inc` 一致（r8 QA：853 words、3412 B、sha256 `654fbf35…e53cb`）。不一致 → 重建/部署，不改代码。
2. 用 `forever_data/grading/8248427.blp` 离线算 LUT 灰阶响应：输入 g → `lin=g^2.2` → 三线性 LUT → `out=out_lin^(1/2.2)`，再拿 14:56 天空色算 `hdGrade 0` 与 `1` 的差；与 `hdGradeDebug 1` 的分屏（`Grade.comp:30-32`，中线左=原样、右=分级）对照。
3. 结论只两种：**Grade 是最后放大器**（左半也白 → 源在上游，回去做 F/S/B 的分支，不改 Grade）；或 **Grade 是唯一推手**（左半正常只有右半白 → 重审 r8 的域假设：LUT 的采样域 / strength 语义 / 是否配合 tonemap）。拿到「同像素 hdGrade 0 与 1 实测 + LUT 表值」之前不改；要改只在 `Grade.comp` 的域换算里改，不做降 strength / 改 LUT 数据。

### 3.4 B —— `hdBloom 0` 恢复

**机制候选**：`Bloom.comp:29-33` Bright 在 gamma 帧用 `l>0.7` 取亮部（0.7 gamma ≈ 0.49 linear）；14:56 天空 0.8+ 的大片全进；halo 模糊把它摊满天空；`Bloom.comp:62-75` Composite 在 gamma 域 screen `light=clamp(halo+rays,0,1); color=light+orig*(1-light)` → 0.85 变 1.0。

- 第二轮先 `hdRays 0` 分辨 rays 还是 halo。
- 修（r8 §4.2 的线性化）：Bright 前 `c=pow(c,2.2)`（阈值按线性域语义），`RayMask`（第 4 段读的也是 gamma 帧）与 Composite 同步：`origLin=pow(original.rgb,2.2)`，`light=clamp(haloLin+raysLin,0,1)`，`out=pow(clamp(light+origLin*(1-light),0,1),1/2.2)`；pass 2/3 的模糊不用改。debug 视图（`Bloom.comp:66-69`）仍 clamp [0,1] 不变；push 布局、cvar 默认不动。
- 改完仍超阈值 → 退回，上报数值，不叠加第二支。

### 3.5 T —— `hdTerrainLight 0` 恢复（预期不发生）

它只改地形（画面下半）；若恢复，说明 r6 的 ambient 路径仍有一条错，回看 `HdTerrain.cpp` 的 `LightAmbients` / `HD::ForeverAmbientsAt`。本轮**不改默认、不顺手修**：把截图与数值记入 A/B 表并上报，另排。

### 3.6 X —— 六步全无效

不改代码。下一轮 ≤6 步：`/console cvar hdFogDebug 3`（雾单独）、`hdSky 2`、`hdRays 0`、`hdFogSun 0`、`hdFogAmbient 0`、`hdSkyGlow 0`。仍无 → 查 `WorldFrame.cpp:1905-1921` 的 Close 之后路径（`endWorld` 的 copy/upscale、`Lumenveil::WorldDone` 只在 mode 1、`FFX::Finish`）与 AR 专属其它 pass；把结果写回 A/B 表，**不写死假设**。

## 4. 接口与不变量（实施后必须逐条仍成立）

- **C++ API 不变**（头文件不动）：`void HD::Fog::World(); void HD::Fog::RegisterCVars();`、`void HD::Bloom::World(); void HD::Bloom::RegisterCVars();`、`void HD::Grade::World(); void HD::Grade::RegisterCVars();`、`void HD::RegisterSkyCVars(); bool HD::SkyBeginDraw(int32_t pass); void HD::SkyEndDraw();`、`GxEffects::Texture* HD::Frame::Open(uint32_t width, uint32_t height); bool HD::Frame::Close();`。
- **shader 接口不变**：`Fog.comp` local 8×8、set0：0 DepthTex、1–3 Raw0–2、16 Params（36 个 vec4）、17 Frame、18 ScatterA、19 ScatterB；`FOG_PASS` 0..3。`Bloom.comp` local 8×8、0–2 sampler、17 dst、push `{vec4 target,a,b,c}`、`BLOOM_PASS` 1..6。`Grade.comp` local 8×8、0/1 lutA/lutB、17 frame、push `vec4 grade`（x blend、y strength、z debug）；debug 语义：中线白、左=原样、右=分级（`Grade.comp:30-32`）。`HdSky` 的 c20..c25 / c240..c243 不动。
- **数据/存储**：无新增格式、无持久化、无网络；不动 `forever_data`、LUT 文件、Cache。
- **不引入依赖、不加 cvar、不加 UI。**
- **可测的不变量**：`hdGradeStrength 0` 输出 == 输入；alpha 逐位保持（`original.a`）；`hdGradeDebug 1` 中线行为不变；`hdFog 0` / `hdBloom 0` / `hdSky 0` 的「关」语义仍等于对应的 off 分支；Lumenveil/stock 逐像素不变。

## 5. 验证策略

1. **口径复算（T1 交付）**：`r10_shot_metrics.py` 在 14:56 基线图上复算出 (210,175,209) / 26.5% / (44,40,39)。
2. **A/B 表**（用户 6 步 + 第二轮）：每步一张图、命令、还原、判读结论；填进 `TECH-CHANGE.md`。
3. **shader 重生一致性**（T2 若改 .comp）：重新跑 `Compile.py <glslang.exe 16.6.0>` 后 `git diff --stat` 只该有被改符号；再从 `Spirv.inc` 抽 `kGradeComp/kFog*/kBloom*` 与 fresh 编译对比。
4. **构建**：`cmake --build out/build/x64-Release --target Wow` exit 0；`bin/Win/CoA64.exe` mtime 晚于最后一笔改动。
5. **静态门**：`node --test "Tools/__tests__/*.test.mjs"`（历史缺件不得新增失败）、`git diff --check`、`git status --porcelain`、comment budget。
6. **范围检查**：`check-r10-scope.mjs` —— 改动文件 ⊆ 本分支的文件集合 + `docs/teamflow/20261219-r10/`；§1 的 cvar 默认值字符串仍在；四个 AR 守卫仍在；没碰 `Lumenveil` / `GxEffects` / `WorldFrame` 调用序。
7. **实机复测（QA）**：同机位 before/after 截图（AC-2/3 阈值）、三模式同地点（AC-6 逐像素）、夜晚 + 沙漠 + 原地转向（AC-7）、`WorldPerf.log` p50 ≤5% 与日志无新错（AC-8）、部署 exe SHA256 与 mtime（AC-9）。
8. **离线数值（若改 shader）**：可复用 r8 QA 已证明的路径（真实 Vulkan compute，无头）对改后的 SPIR-V 做输入输出对照；或在 CPU 上按公式复算临界像素。

## 6. 任务拆分（文件所有权；无 [PIPELINE-DISPATCHED TASKS]，按下表并行/串行）

| 任务 | 文件（写） | 读 | 前置 |
|---|---|---|---|
| T1 截图度量与基线复算 | `logs/teamflow/tf-mxu2gcnb-hv2jjz/scripts/r10_shot_metrics.py` | `docs/teamflow/20261219-r10/PRD.md`、本文件、基线截图 | 无（独立） |
| T2 判定 + 单支修复 | 仅所选分支的文件（下表） | `TECHNICAL.md`、`PRD.md`、`WorldFrame.cpp` 1850–1925、`HdFrame.*`、`HdFog.cpp`/`HdSky.cpp`/`HdBloom.cpp`/`HdGrade.cpp`、`Compile.py` | **用户 A/B 表**（无表不改渲染代码） |
| T3 交付自检 + TECH-CHANGE | `docs/teamflow/20261219-r10/TECH-CHANGE.md` | T2 的 diff、A/B 表、§5 的脚本输出 | T2 之后（读 T2 文件） |

T2 的分支文件集合（**只做被 A/B 指到的一支**）：
- F：`WoW/Source/WorldClient/HD/Shaders/Fog.comp`、`…/Shaders/Spirv.inc`（若需常量才动 `HdFog.cpp`）
- S：`WoW/Source/WorldClient/HD/HdSky.cpp`（只改常量/参数，不改 HLSL）
- B：`…/Shaders/Bloom.comp`、`…/Shaders/Spirv.inc`、`HdBloom.cpp`（若需）
- G：`…/Shaders/Grade.comp`、`…/Shaders/Spirv.inc`、`HdGrade.cpp`（若需）

**git（PRD 工程约束，不得丢）**：分支 `CoA64`，不新建分支/不改写历史；保留 `?? docs/teamflow/20261219-r10/` 不动；不改 r6/r7/r8/r9 任务夹；**每个被 A/B 指到的 pass 一个独立 commit**（source + 重生 inc + TECH-CHANGE 一起），可 `git revert`；提交前 `.gitignore` 审计（logs/、bin/、out/、*.log 已覆盖，新增的勿重复）；新增截图/脚本放 `logs/teamflow/tf-mxu2gcnb-hv2jjz/` 不进版本控制；不写 `docs/teamflow/memory.md`（PRD 明确本轮不加约定）；任务文档只写 `docs/teamflow/20261219-r10/`；不写 QA-REPORT/ACCEPTANCE（那是 QA/验收阶段）。

## 7. 风险与回滚

- **A/B 判读主观**：只看 §2.2 数值（top35 均值/≥245 占比）+ 截图；每步同机位同时间段。
- **无 A/B 就开发**：禁止；dev 只能交 T1 与清单，并标「未实机验证」。
- **两支都贡献**：按管线顺序先修上游那一支，复测后再定第二支；各自独立 commit + 各自截图证据（AC-4）。
- **改到公共路径**：只动 AR 守卫内的 pass；scope 脚本检查。
- **改了 shader 忘重生 inc / 忘重编 exe**：§5 #3/#4；exe 内符号比对。
- **用户测到旧 exe**：AC-9 的 SHA256 与 mtime 核对。
- **修完仍不达标**：回滚该 commit（`git revert <sha>`），不改默认值不叠加盲试，把数值上报。
- **HdSky HLSL 改不得**：需实机跑 `install_hd_shaders.py` 重新翻译（hd-pending → manifest），本环境做不到 → S 支只改 C++ 常量。

## 8. 假设与待澄清

- PRD Q1（taste）根因修复改变 AR 观感：按 Q1 假设「不过曝优先」，若同机位前后对比变化明显（大范围色调/明暗风格变化），先给对比图请用户定，不直接交付。
- PRD Q2（taste）临时止血：不接受把止血当修复；只有证据证明默认值本身错并按用户点头才可考虑。
- PRD Q3（fact）用户能否配合 A/B：不能 → 本轮只有离线证据，AC-2/6/7 不判过，回复明确「未实机验证」。
- 假设 `/console cvar hdX <v>` 对 `OptionCVars::Register` 注册的 cvar 生效（r8 §4.1 同假设）；不生效用 `/run SetCVar("hdX",v)`。
- 假设 14:56 截图为 AR、全默认、无 hd* 覆盖（PRD §1.1 已核）。若用户改过 cvar，先让其恢复默认再取证。
- 不假设哪个 pass 是根因：§2 的 A/B 表是唯一入口。
