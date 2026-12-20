# r22 · HD 天空碎片修复 + HD 雾步进性能 — TECHNICAL（dev）

- 基线：`e2572e40`（CoA64）；任务夹 `docs/teamflow/20261220-r22-hd-sky-fragment-perf/`；契约 `TECH-CHANGE.md`（本需求）、`PRD.md` 未落盘时以 TECH-CHANGE 的 AC 表为准。
- dev 交付状态：代码、构建、离线机器门已完成；**T1 定因门（实机 A/B）与 V1–V5 画质门、§6.3 性能 CSV 未执行——一律「待人工实机验证」**，本文件不把任何未取证项写成通过。
- 09:56 QA 回修：QA-R22-01（P1 契约闸白名单）已修（§8.1）；QA-R22-02（P2 T1 定因门）事实成立但无实机窗口、属人工前置门，未伪造、仍待用户实机回填（§8.2）。

## 1. 结论

- P0 天空自身着色（`hdSkyFix`，默认 `"1"`）：在 forever 分支（`hdSky 1/3`）里 SkyPS 不再吃逐顶点的 `i.col.rgb`，改用 `normalize(i.dir.xyz)` 逐像素在 DN 天顶/地平线色之间连续求值：`lerp(c_horizon.rgb, c_zenith.rgb, sqrt(saturate(d.z)))`；颜色来自 `DNInfo.m_bands.m_skyColors[0]`（天顶）与 `[5]`（地平线及以下），在 `SkyBeginDraw` 打包进新 PS 常量 c27/c28。保留 `i.col.a` 与原有混合；`hdSkyFix 0` 时 `c_fix.x=0` → 逐字节回 r21 路径；`hdSky 2` 时 `forever=false` → `fix=0`，归零 look 不变。
- 性能（`hdFogFast`，默认 `"1"`）：读 `Parameters.flags.y`（r20 预留的 `flags` 行，**仍 37×16 常量块，无新 row/binding**）。F1：天空像元 `Scatter` 返 `vec4(0,0,0,1)` 且 `Composite` 直返 `sceneRGB`，两处都带 `c_vp.z <= 2.5` 守卫（debug3 的 fog-alone 仍走原路）。F2：非天空射线改绝对二次分层 `t1 = c_range.x * u * u`，钳到 `D = min(ray.dist, c_range.x)`，`t1 >= D` 后 break；原 IGN jitter、seg/tm、SunVisible 不变；`hdFogFast 0` 回到 `D*u*u` 相对 32 步。
- **T1 未实机 → 只落了「顶点色三角插值 → 逐像素重建」这一条主修**；光晕 k 上界/smoothstep、CloudPS 采样/alpha、ray.sky 判据与 HdFog.cpp RawStats 的 0.998046875、World.cpp/DayNight.cpp 深度带均**未改**（无实机证据不得先动）。
- 未动不变量：`BoundSun` 的 `kSun=0.85`、C1 肩部 `kKnee=0.40/kCap=0.50`、`kSkySun=0.35/kLift=0.45`、`hdPostfxFogRef` 默认 `"0"` 与位语义、`hdSky`/`hdFog` 默认 `"1"`、`HdSky.h`/`HdFog.h` 公共接口、`HdStages.*` 相对 BASE 零 diff、r19 阶段顺序 0,4,3,2,5,7,6 与雾 `AfterLiquids/100`、`WorldFrame.cpp`/`DayNightRender.cpp`/`Client_CVar.cpp` 零 diff。

## 2. T1 定因门（整段：待人工实机验证）

> 本环境没有运行游戏/截图能力（无实机窗口、未启动客户端），**未截任何图**；下表每一格都是「待人工实机验证」，不是观察结果，根因一行不得据此宣称已证实。T1 的 cvar 均在原版同机位复测：08:40 / 2402×1382 / `hdPostfxFogRef 2`（A0–A3），debug 变体 A4/A5 同机位。

| 变体 | cvar | 证据（截图 / hdFogDebug raw 图） | 观察 | 判定 |
|---|---|---|---|---|
| A0 对比系 | `hdSky 0` | 待人工实机验证（未截） | 待人工实机验证 | 待人工实机验证 |
| A1 光晕项 | `hdSkyGlow 0` + `hdSkyGlowHorizon 0` | 待人工实机验证（未截） | 待人工实机验证 | 待人工实机验证 |
| A2 云层 | `hdSkyCloudSun 0` | 待人工实机验证（未截） | 待人工实机验证 | 待人工实机验证 |
| A3 全关仍碎？ | 上三项全 0（`hdSkyGlow`/`hdSkyGlowHorizon`/`hdSkyCloudSun` = 0） | 待人工实机验证（未截） | 待人工实机验证 | 若仍碎 → 指向 `i.col` 三角插值或深度带缺口；待人工实机验证 |
| A4 ray 分类 | `hdFogDebug 2` | 待人工实机验证（未截 raw 图） | 待人工实机验证 | 待人工实机验证 |
| A5 raw depth | `hdFogDebug 5` | 待人工实机验证（未截 raw 图） | 待人工实机验证 | 待人工实机验证 |

**根因 = 待人工实机验证（T1 未执行，未命中任何项）。** 以下只是读源码得到的**静态线索（未证实）**，不能当 T1 结论：

- `WoW/Source/WorldClient/DayNight.cpp:2555` `m_sphThetaTess = 24`；`DNSky::SetColors`（`DayNight.cpp:1726-1806`）把 6 条天空带 `m_skyColors[0..5]` 加 `m_faceAngle` 的逐顶点 highlight（`s_skyFaceCurve`、`InterpTable`）写成**逐顶点色**：天顶 1 点 + 4 行×24 + 2 行地平线色；`HdSky.cpp` SkyPS 以 `float3 c = i.col.rgb;` 直接吃三角插值后的顶点色 → 低面数球面上带边界/highlight 会以斜向三角面片形式出现（紫碎块/亮粉斜带的一个候选解释）。
- 次候选：光晕 `saturate(i.dir.w*50.0)` 的硬过渡（HdSky.cpp SkyPS 的 `k`）、CloudPS 采样/alpha、`ray.sky` 深度带判据（`Fog.comp:80` 的 `0.998046875` 与 HdFog.cpp RawStats:129 同值；World.cpp:520/6000 与 DayNight.cpp:199 的写者值）。

## 3. 改动清单

| 文件 | 改动 | 关键位置 |
|---|---|---|
| `WoW/Source/WorldClient/HD/HdSky.cpp` | +19/-… ；新 PS 常量 `c_fix : register(c26)`、`c_zenith : register(c27)`、`c_horizon : register(c28)`；SkyPS 逐像素重建天顶→地平线色（仅 `c_fix.x>0.5`）；`kPsCount 6→9`（`s_savedPs[kPsCount*4]` 自动覆盖新寄存器，SkyEndDraw 恢复）；`CVar* s_fix` 与 `OptionCVars::Register("hdSkyFix", …, "1")`；SkyBeginDraw 里 `fix = forever && OptionCVars::Bool(s_fix,true) ? 1 : 0` + 读 `info.m_bands.m_skyColors[0]/[5]` 并追加 3 行 PS 常量 | c26–c28 声明 :48–50；SkyPS 门 :95–98；`kPsCount=9` :144；`s_fix` :175/:308；`fix` :336；zenith/horizon :344–345；ps 追加 :353–355 |
| `WoW/Source/WorldClient/HD/Shaders/Fog.comp` | 新增 `bool FastBit() { return fog.flags.y > 0.5; }`；F1 两处成对早退（Scatter + Composite，都保 `c_vp.z <= 2.5`）；F2 `float t1 = (FastBit() ? c_range.x : D) * u * u;`、`if (FastBit() && t1 > D) t1 = D;`、循环尾 `if (FastBit() && t1 >= D) break;` | FastBit :43；F1 Scatter :108；F2 :134–135；break :172；F1 Composite :181 |
| `WoW/Source/WorldClient/HD/HdFog.cpp` | `CVar* s_fast`；`BuildLayers` 在 `p.flags.x = float(refMask);` 后写 `p.flags.y = OptionCVars::Bool(s_fast, true) ? 1.0f : 0.0f;`；`OptionCVars::Register("hdFogFast", …, "1")` | :82、:285、:473 |
| `WoW/Source/WorldClient/HD/Shaders/Spirv.inc` | 用 `Compile.py` + glslang 16.6.0 整文件重生（未手改）。数组长度：`kFogSingle` 4885→5093、`kFogMarch` 3787→3950、`kFogComposite` 3319→3390；`kFogBlur`/`kFogProbe` 及其余 28 个数组逐字节同 HEAD | 全文件 |
| `Tools/__tests__/r22_sky_contract.test.mjs`（新） | `node:test` 7 个用例：r22 白名单与冻结文件零 diff、cvar 默认、r18 字面量、r19 阶段、hdSkyFix 常量/门、hdFogFast flags.y/F1/F2、Spirv 仅三数组变 | 7 tests |
| `docs/teamflow/20261220-r22-hd-sky-fragment-perf/scripts/check-r22-contract.mjs`（新） | 独立 verifyScript：29 条 check，含白名单、默认值、r18/r19 字面量、Spirv 五数组非空，并复制 Shaders 到临时目录重跑 `Compile.py` 对比 Spirv.inc（找不到 glslang 时降级为只查非空） | 29 checks |
| `Tools/comment_budget.json` | **未改**（未超基线）：`node Tools/comment_budget.mjs` → `comment_budget: OK, 350 grandfathered files` | — |

未改（只读对照）：`HdSky.h`、`HdFog.h`、`HdStages.h/.cpp`、`WorldFrame.cpp`、`DayNightRender.cpp`、`DayNight.cpp`、`World.cpp`、`Client_CVar.cpp`、`HdGrade/HdBloom/HdAO`。`docs/teamflow/memory.md` 的改动属于 tech 阶段，dev 未碰。

## 4. 构建产物

| 项 | 值 |
|---|---|
| 构建命令 | `cmd /c logs\teamflow\tf-mxv6b3mf-h2bhyc\scripts\build-wow.bat`（call vcvars64 + `cmake --build out/build/x64-Release --target Wow`，构建前已删 `out/build/x64-Release/WoW/Source/CMakeFiles/Wow.dir/WorldClient/HD/HdFog.cpp.obj`，重建时把 Spirv.inc 重编进 exe） |
| exe 路径 | `D:\DSH-source\CustomRacesCoa\bin\Win\CoA64.exe`（仓库根 `bin/Win`，gitignore） |
| exe 大小 / mtime | 20,494,848 bytes / 2026-12-20 09:44:35 (+08:00) |
| exe SHA256 | `B95EA8C2E317DDE75C6F4C16D4FD6992BFFF32C89DBCF423284AF04A3E3D096F` |
| HdSky-* 模块 SHA256 | **待人工实机验证**：本机两份候选客户端（`D:\Game\ascension-live - 副本`、`D:\Game\CoA-live-64`）均无 `VulkanShaders*\hd-pending`，未运行客户端故未生成 `hd-pending\*.bin`，`install_hd_shaders.py --client` 无法执行。人工步骤：用新 exe 启动客户端一次（HdShaderSwap 写出 pending）→ `python Tools/HdMaterials/install_hd_shaders.py --client "<验收客户端>"` → 记录 4 个 HdSky-* 模块及 manifest 的 SHA256，并先看 §6.2 V5；未重译 = HD::ShaderUsable 失败会回退 Blizzard 天空，修复不生效。 |

## 5. 机器门结果（本轮实测）

| 门 | 命令 | exit | 结果 |
|---|---|---|---|
| 构建 | `cmd /c logs\teamflow\tf-mxv6b3mf-h2bhyc\scripts\build-wow.bat` | 0 | `Linking CXX executable bin/Win/CoA64.exe`（stderr 有 vcvars 的 vswhere 噪声，不影响）；见 §4 |
| r22 单测 | `node --test Tools/__tests__/r22_sky_contract.test.mjs` | 0 | 7 tests / 7 pass / 0 fail |
| 全部 node 测试 | `node --test "Tools/__tests__/*.test.mjs"` | 0 | **09:56 QA 回修后复跑：47 tests / 47 pass**。dev 首轮时 46/47（当时红的是 r21 白名单：r21 所有者 09:49 把 range 冻结到 `304a19b2..e2572e40` 后转绿）；QA 09:53 时唯一红是 r22 白名单（QA-R22-01，已修，见 §8.1）。 |
| 注释棘轮 | `node Tools/comment_budget.mjs` | 0 | `comment_budget: OK, 350 grandfathered files`，未改 comment_budget.json |
| 客户端检查 | `$env:VCVARS=<vcvars64>; cmd /c Tools\coa\check.bat` | 1 | `BUILD OK`；`1125 tests, 2 failed checks` = 既有环境红 `CoA/Tests/DxvkTest.cpp:92`（`!CoA::Hd::Available()`）与 `CoA/Tests/StreamlineTest.cpp:111`（`sl.interposer.dll` 固定路径）；无新增。**注意**：CoATests 在本机非幂等 —— 首跑后仓库根 `Data/`、`WTF/` 残留；再跑会多出 `HotPatchTest.cpp:216`、`RealmDataTest.cpp:27`（4 failed）。已清掉这两处测试残留；用隔离 cwd `logs/teamflow/tf-mxv6b3mf-h2bhyc/coatests-cwd` 复跑：`1125 tests, 2 failed checks`（exit 2，仅上述两条）。r19 QA-REPORT 已记同类现象。 |
| Spirv 重生 | `python WoW/Source/WorldClient/HD/Shaders/Compile.py C:\Users\yuan\AppData\Local\Temp\glslang-16.6.0\bin\glslang.exe` | 0 | 生成新 Spirv.inc；删除 HdFog.cpp.obj 后重建成功（§4）；check-r22-contract 又复制重跑对比一致 |
| shader 模块安装 | `python Tools/HdMaterials/install_hd_shaders.py --client "<验收客户端>"` | 未运行 | **待人工实机验证**（无 hd-pending，见 §4） |
| r22 契约闸 | `node docs/teamflow/20261220-r22-hd-sky-fragment-perf/scripts/check-r22-contract.mjs` | 0 | `r22 contract: 29 passed, 0 failed` |
| 空白检查 | `git diff --check` | 0 | 干净（仅 LF→CRLF 的 git 提示） |

## 6. 待人工实机验证清单

### 6.1 画质门（TECH-CHANGE §6.2，全部待人工回填）

| 项 | 口径 | 通过线 | 状态 |
|---|---|---|---|
| V1 碎块消失 | 同机位 08:40、`hdPostfxFogRef 2`、同 ROI（r18-rois.json） | 暗块命中 ≤ r18 基线 N0 11201 的 10%（≤1120），newDarkBlocks=0；无亮粉斜带 | 待人工实机验证 |
| V2 默认视图 | `hdPostfxFogRef 0` 同机位 | 无碎块/斜带；r18 AC-2：top35 三通道 <200、≥245 ≤2%、无成片 255、bottom35 ≥基线 90%（30.4/32.4/36.7） | 待人工实机验证 |
| V3 去雾视图 | `hdFog 0` 同机位 | 天空暗斑消失（与 V1 同源） | 待人工实机验证 |
| V4 无回归 | `hdSky 0`、`hdSky 2`、非 HD 各一张 | 与 r21 对应视图无可归因差异；r19 阶段仍按原顺序 | 待人工实机验证 |
| V5 诊断有效 | `hdSkyFix 0` | 碎块/斜带复现（证因果；需先完成 §4 的 HdSky-* 模块重译安装） | 待人工实机验证 |

### 6.2 性能门（§6.3 CSV，待人工实机验证）

口径：A=基线 `e2572e40` 的 exe；B=本构建（新 cvar 默认）；同存档、08:40、2402×1382、同设置、`hdPostfxFogRef 0`、无 HUD；A/B 交替各 3×60 s，取 3 轮中位数；另加同 exe `hdFogFast 0` 对照隔 F1/F2 收益；PresentMon 或 CapFrameX 帧时间 CSV。

| 指标 | 硬地板 | 目标 | 状态 |
|---|---|---|---|
| p50 帧时间 | ≤ A 的 1.01× | ≤ A 的 0.95×（FPS ≥ +5%） | 待人工实机验证 |
| p99 帧时间 | ≤ A 的 1.05× | 同向改善 | 待人工实机验证 |
| GPU 时间中位 | ≤ A 的 1.01× | ≤ A 的 0.95× | 待人工实机验证 |

待补：三份 CSV（A、B、hdFogFast 0 对照）与 HUD FPS 截图的路径 + SHA256；稳定性（无新卡顿，Error.txt / gx.log / vulkan.log 无新错）。

### 6.3 六步人工实机取证（§6.4）

1. `bin\Win\CoA64.exe`（SHA256 见 §4）复制到验收副本目录（**不复盖** `D:\Game\ascension-live - 副本\CoA64.exe`），记其 SHA256/mtime；
2. 进 AR 幽影谷 08:40 同机位 2402×1382；`/console hdPostfxFogRef 0`、`hdSky 1`、`hdFog 1`，截默认图（V2）；
3. `/console hdPostfxFogRef 2` → 截图（V1，对照 r20 图 B/D/E）；
4. `/console hdSkyFix 0` → 截图（V5，应复现）；再 `hdSkyFix 1`；随后 `hdPostfxFogRef 0`；
5. 跑 §6.3 的 A/B 交替各 3×60 s，导出 CSV，截 HUD FPS；
6. 恢复 `hdSkyFix 1`、`hdFogFast 1`、`hdPostfxFogRef 0`；退游戏；打包截图/CSV 与三份日志哈希。

另需人工执行并回填 §4 的 HdSky-* 模块重译 + SHA256；若 V5 不复现先查 `hd-pending`（未重译会回退 Blizzard 天空）。

## 7. 已知既有红（非本轮引入）

- node 全量已全绿（09:56 复跑 47/47）。曾红的两段已解除：r21 白名单（r21 所有者 09:49 冻结 range，15/15 过）与 r22 白名单（QA-R22-01，09:56 修，见 §8.1）。
- `Tools\coa\check.bat` exit 1：`DxvkTest.cpp:92`、`StreamlineTest.cpp:111` 两条既有环境红（r5/r19/r21 已记录）。
- CoATests 非幂等（r19 QA-REPORT R19-QA-05）：`CoA/Tests/Support.cpp:99-112` 的 `TempCwd` 在本环境把测试写进仓库根 `Data/`+`WTF/`（`.gitignore` 忽略），首跑后残留导致重跑多 2 红；本轮已清理这两处残留；隔离 cwd 复跑为 2 红。

## 8. QA 回修轮（2026-12-20 09:56）

### 8.1 QA-R22-01（P1，契约闸白名单）— 确认成立，已修

- 复现（09:54，未改前）：`node --test Tools/__tests__/r22_sky_contract.test.mjs` → exit 1，7 tests / 6 pass / 1 fail（`outside = ['Tools/__tests__/cape_r21_contract.test.mjs']`）；`node docs/teamflow/20261220-r22-hd-sky-fragment-perf/scripts/check-r22-contract.mjs` → exit 1，28 passed / 1 failed（outside 另含 `docs/teamflow/20261220-r21-spring-cloak-physics/ACCEPTANCE.md`）；全量 node 46/47。
- 定性：这两条是 r21 所有者/用户的 r21 后置改动（09:49 r21 测试冻结 range；09:51 r21 ACCEPTANCE §9 用户实机回填），不是 r22 dev 改动，但 r22 白名单用 `git diff --name-only e2572e40` 看不到它们的来历 → 误挂。
- 修法：两闸各加 `R21_CARRYOVER`（path → SHA-256）并让白名单过滤多一个 `r21Pinned(p)`：`Tools/__tests__/cape_r21_contract.test.mjs` = `fbc5f1327f29534ad45d6b7952a60c065d3f0db69be0f232f4a4771a5f7be563`；`docs/teamflow/20261220-r21-spring-cloak-physics/ACCEPTANCE.md` = `409247852b1a2f53f5885911dde913f5ea432160ec52cd67f5b0ab183786c747`。仅当这两条逐字节不变时放行；改 1 字节或出现任何其它越界路径仍为 outside（红）。
- 改动：`Tools/__tests__/r22_sky_contract.test.mjs`（`createHash` import、`R21_CARRYOVER`、`r21Pinned`、whitelist 过滤一行）、`docs/teamflow/20261220-r22-hd-sky-fragment-perf/scripts/check-r22-contract.mjs`（同）。测试/检查条数不变（7 / 29）。源码、exe 未动。
- 修后复核：r22 单测 exit 0（7/7）；check-r22-contract exit 0（29 passed, 0 failed）；全量 node exit 0（47/47）；`node Tools/comment_budget.mjs` exit 0；`git diff --check` 干净。
- class sweep：`grep 'e2572e40|BASE.*e2572'`（*.mjs/cjs/js/py/ps1）→ 3 个文件（r22 test、r22 checker、r21 test）。r21 test 现在按冻结 range `304a19b2..e2572e40` 判且 15/15 过（不再扫工作树）；r22 两闸红 2 → 0。

### 8.2 QA-R22-02（P2，T1 定因门未执行）— 事实成立，但本环境不能执行（非可离线修复）

- 事实（与 QA 一致）：§2 的 A0–A5 六行证据/观察/判定与根因行均为「待人工实机验证（未截）」；`node logs/teamflow/tf-mxv6b3mf-h2bhyc/scripts/qa-r22-t1-gate.mjs` exit 1；`hdSkyFix`/`hdFogFast` 默认已为 "1"。
- 为什么不能在本轮修：T1 的 6 个变体是**游戏内 `/console` cvar A/B 截图**（同机位 08:40、`hdPostfxFogRef 2`，含 `hdFogDebug 2/5` raw 图）。本环境没有运行中的客户端/实机窗口（QA-REPORT §5 也已写明「环境限制，非交付缺陷」并把 T1 列入人工补测清单）。不伪造截图、不把「待人工实机验证」改写成已证实。
- 合同依据：TECH-CHANGE §6.2「未回填一律写『待人工实机验证』」；`hdSkyFix`/`hdFogFast` 默认 "1" 是 §4.2/§4.3/§5/A1 的明文要求（新 cvar 默认 1），并非由 T1 结论推出。§1/§2 已如实写明「T1 未实机 → 只落了顶点色三角插值这一条候选主修」。
- 未决（须用户本机回填，回填前不判通过）：T1 A0–A5 + `hdFogDebug 2/5`；若 T1 命中光晕/云层/ray 分类而不是顶点色插值 → 按 §4.2 换主修重做；V5 `hdSkyFix 0` 须复现碎块（证因果，需先做 §4 的 HdSky-* 重译安装）。`qa-r22-t1-gate.mjs` 在填表前保持 exit 1 是预期，不是代码回归。
- QA-R22-03/04/05 为 P3 观察（未列入缺陷修复范围）：不改代码；其待实机验证项已列 §6。
## 9. 第 2 轮 QA 复验后 dev 复核（2026-12-20 10:00）

- 开放缺陷仍只有 QA-R22-02（P2）：复跑 `qa-r22-t1-gate.mjs` → exit 1（T1 rows 6/6，pending 7），与 QA-REPORT 第 2 轮一致。TECH-CHANGE §4.1「未定位不先改默认行为」与 §4.2/§4.3「`hdSkyFix`/`hdFogFast` 默认 1」并存；dev 执行的是 §4.2/§4.3/§5/A1 的明文默认 `"1"`，未把 T1 写成已证实。
- 本轮零源码、零默认值改动：把默认改回 0 会让默认用户仍见 P0 且契约闸转红；T1 填表需要游戏内 `/console` A/B 截图（A0–A5 + `hdFogDebug 2/5`），本机当前没有运行中的客户端。§2 六行与根因行保持「待人工实机验证」，不伪造。
- 复核：`node --test Tools/__tests__/r22_sky_contract.test.mjs` → exit 0，7/7；`node docs/teamflow/20261220-r22-hd-sky-fragment-perf/scripts/check-r22-contract.mjs` → exit 0，29 passed / 0 failed；`bin/Win/CoA64.exe` SHA256 仍 `B95EA8C2E317DDE75C6F4C16D4FD6992BFFF32C89DBCF423284AF04A3E3D096F`、20,494,848 B、mtime 09:44:35；`git status --porcelain` 与 09:57 相同。
- 解除路径未变：用户按 §6.3 实机取证 → dev 用观察填 §2 六行与根因行 → `qa-r22-t1-gate.mjs` exit 0；若命中项非顶点色插值，按 §4.2 换主修并重编。
