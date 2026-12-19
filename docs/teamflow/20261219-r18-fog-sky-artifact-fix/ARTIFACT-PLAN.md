# r18 · ARTIFACT-PLAN — AR 幽影谷 21:40 深紫碎块（同源-超允许面）独立修复方案

> 状态：**本轮未修**；`Fog.comp` 路线 A diff 不包含本方案任何改动。触发条款：TECHNICAL §4.4“同源-超允许面（HD::Fog 其它段）：不夹带改；TECH-CHANGE 记裁决与证据，按 AC-7 同规格出 ARTIFACT-PLAN.md 并请 lead 定范围/开新任务”。

## 1. 触发事实（可复算）

- T1 裁决：**同源**（`logs/teamflow/tf-mxugv5xl-kectub/r18-evidence.json`，`scripts/r18_evidence.py` exit 0）。
- 修前 `ab-default.png` → 修后 `t2b-world.png`（21:40、[45,71]、hdTime 21.667、ROI xShift 0.112）：`r18_roi.py` → beforeHits 11201、afterHits **11895**、ratio **1.0620**、newDarkBlocks **1**（area 42, y341/x1552）→ **FAIL**。
- 残差拆分（T4 复算）：N0 命中中 **sky 子集 8609/8802 = 97.8%**，**几何子集 2310/2399 = 96.3%**；N0 外另有 976 个暗像素落在 ROI 内。→ 只修 sky 分支最多把 ratio 降到 ~20.6%（仍 > AC-6 的 10% 线）；两个子集都要处理。
- 为什么 r18 不能修：AC-4 允许面只到 `Fog.comp:92-152` 的**非 sky** Scatter 太阳项与 `:154-163` Composite；`ray.sky ? vec3(0.0)` 的 sky 零太阳是 r12/r14 的不变量且被 `check-r18-contract.mjs` 断言为未动。

## 2. 根因 file:line 与机制（改后行号；括号内为 HEAD 改前行号）

| 子集 | 占比 N0 | 机制 | file:line |
|---|---|---|---|
| **S：sky band** | 78.58%（8802 px，raw≥0.998046875） | `ray.sky` 为真 → `sun0/1/2` 强制 0、`useShadow=0` → `S=1` → `col_i` 只取 emissive ambient；D=整段 5000m 雾程 → 32 步累积深紫 ambient | `Fog.comp:76`；`Fog.comp:104-106`（98-100）；`Fog.comp:107`（101）；`Fog.comp:144`（138）；`Fog.comp:147-149`（141-143）；`Fog.comp:110`（104）；ambient 亮度 `HdFog.cpp:308`（`emissive^2.2 * hdFogAmbient*0.034`）；`c_range` `HdFog.cpp:296` |
| **G：阴影侧几何雾** | 21.42%（2399 px，raw<0.998） | 同表 `col_i = mix(shadow ambient, emissive ambient, S_i) + sun_i*S_i`；`hdFogDebug 4` 显示该子集 90.3% 的 `SunVisible<0.51` → `lit≈0` → `S≈0` → 只剩 shadow ambient（`shadow^2.2 * base`，也是暗紫）→ `hdFogDebug 3`（scene=0）下 90.8% 仍暗 | `Fog.comp:147-149`；`Fog.comp:144`；`HdFog.cpp:309,313` |
| 亮侧对照 | —— | 太阳照到的远景几何拿 `BoundSun(diffuse^2.2*intensity*lit*Phase)`（T2a 后 ≤0.85 线性），Composite cap 0.86 → 显示峰值 ≤238，但仍是亮青；与 S/G 的 ambient 深紫在树冠开口边缘直接相接 → 锯齿硬边“碎块/剪影” | `Fog.comp:92-96`；`Fog.comp:164-168` |

一句话：碎块 = **同一帧里 S≈0 的雾（天空带 + 阴影侧）只拿 ambient 深紫，而 S>0 的太阳散射雾亮青**，两群像素硬接；不是 M2 树叶、alpha 或排序（`hdFogDebug 3` scene=0 仍有同形暗块，`hdGrade 0` 仍 0.9877）。

## 3. 最小改动点（候选，按推荐顺序；全在 `Fog.comp` Scatter 内）

### 选项 A（推荐先做）— sky band 拿有界太阳 in-scatter
- 点：`Fog.comp:104-106` 的三元 `ray.sky ? vec3(0.0) : BoundSun(...)`。改为 sky 也拿同一有界太阳叶，可按常数折扣：
  `vec3 sun0 = BoundSun(fog.r[10].rgb * Phase(cosSun, fog.r[10].w)) * (ray.sky ? kSky : 1.0);`（sun1/sun2 同法；kSky 建议首试 0.5，范围 0.25–1.0，或直接去掉三元）。
- 预期：天空开口从 ambient 深紫变为与周边远景雾同色相的青蓝（S=1、D=c_range.x=5000 沿整段积分），BoundSun≤0.85 线性 + Composite cap 0.86 → 显示峰值 ≤238.1，不产生 ≥245；r12 “天空被 5000m sun in-scatter 洗白”由有界化兜住。
- 覆盖面：S 子集（78.6% N0，8609 px）。**只做 A 预计 ratio ≈0.20，仍过不了 ≤10% 线**（几何子集还剩）。

### 选项 B（若 AC-6 ≤10% 为硬门，与 A 同任务做）— 阴影侧 ambient 不再掉成深紫
- 点：`Fog.comp:147-149` 的 shadow 端（S→0）。给 shadow ambient 一个与 emissive ambient 的有界混合/下限，例如 `mix(max(shadowAmbient, kHaze * emissiveAmbient), emissiveAmbient, S_i)`，首试 kHaze≈0.5；或给阴影侧一个小的、与太阳无关的 bounded haze 抬升。
- 覆盖面：G 子集（21.4% N0，2310 px）。A+B 后需实拍确认 ratio ≤0.10 且无新增暗块/黑边/光晕。
- 风险：会改 AR 所有阴影侧雾的观感（夜/黄昏/白天），须逐时段 A/B 并守 AC-3 暗部不降。

### 选项 C（不推荐）— 调 Composite 或降 ambient/sun 参数
- 改 `hdFogAmbient/hdFogSun` 默认值或 LUT/strength 是 AC-8 明令禁止；继续压 Composite cap 会把整屏压暗破 AC-3（cap .74 已证 FAIL）。

**不改**：`Fog.comp:76` 的 0.998046875、`HdFog.cpp:126` RawStats sky 判据、debug 1–5 编码（`Fog.comp:173-189`）、blur/probe kernel、`HdFog.h`、`WorldFrame.cpp` 装配顺序、`hdGrade` 默认/LUT 8248427/strength 1.00、所有 cvar 默认值。

## 4. 是否需重生 shader / 涉默认值

- **需重生 shader**（只动 `Fog.comp`）：`python WoW/Source/WorldClient/HD/Shaders/Compile.py <glslang 16.6.0.exe>` → `Spirv.inc`；**删** `out/build/x64-Release/WoW/Source/WorldClient/CMakeFiles/WorldClient.dir/HD/HdFog.cpp.obj` 后 `cmd /c logs\teamflow\tf-mxugv5xl-kectub\scripts\build-wow.bat` → 拷 `bin/Win/CoA64.exe` 到 `D:/Game/ascension-live - 副本/CoA64.exe`（r16 教训：不删 obj 不会重编内嵌 SPIR-V）。
- **不需改 C++ / 不需新 cvar / 不改默认值**：kSky / kHaze 用 shader 常量即可；若产品要求可调，复用既有 `hdFogSun`（默认 1 不变）。
- 新任务必须另写静态契约 checker（现 `check-r18-contract.mjs` 断言 sky 零太阳未动，不能直接用于新允许面）。

## 5. 验收口径（沿用 r18 PRD，同机位前后对比 + 量化）

1. **同机位/同时段**：AR 幽影谷 [44,72]、21:40、默认 cvar 修前/修后各一张（本轮等价条件：[45,71] + hdTime 21.667 + `r18-rois.json` 的 xShift 0.112）。
2. **AC-6 量化**：`r18_roi.py --before ab-default.png --after <new> --rois r18-rois.json` → exit 0：afterHits ≤1120（N0 11201 的 10%），newDarkBlocks 0；目视两 ROI 开口为连续青蓝雾面、无深紫/近黑剪影/锯齿硬边/新黑边/光晕。
3. **AC-2/AC-3（21:40 同条件）**：`r18_metrics.py <new> --baseline-json r18-baseline-2140.json` → exit 0：top35 三通道 <200；ge245_luma ≤2%（HUD/太阳盘按 PRD 剔除）；无成片 255；bottom35 ≥ [28.85,32.66,27.41]。
4. **白天 AC-2**：AR 幽影谷 (45,74)、14:00–15:00 同机位整屏：top35 <200、ge245 ≤2%、无成片 255、bottom35 ≥ 白天线 (30.4,32.4,36.7)。
5. **回归**：AC-9 三模式（Lumenveil / 原本 Vulkan 逐像素一致；HD::Fog 只在 AR 执行，`HdFog.cpp:471` 对 `Visuals::Current()!=Visuals::AzerothRemastered` 直接 return）；AC-10 夜晚/沙漠/转向；AC-11 p50 ≤±5% 且日志无新错；AC-12 exe SHA/mtime/内嵌 SPIR-V 可复现。

## 6. 风险与回归范围

- **sky 分支是全局的**：影响 AR 所有天空像素（本帧全帧 sky 只 0.81%，开阔天空场景占比更高）；r12 正是为“5000m sun in-scatter 洗白天”才把 sky sun 归零。BoundSun+Composite cap 把峰值封在 ≤238，但色相/饱和度仍可能偏青/偏粉，必须白天/黄昏/夜晚都实拍对照。
- **阴影侧 ambient 抬升**：影响 AR 所有阴影雾（夜/昼/沙漠），可能降低明暗层次或碰 AC-3 的 bottom35 线；需按场景 A/B。
- **性能**：BoundSun 已在非 sky 路径计算，扩到 sky 只多几条 ALU，无新 pass/资源/采样，预计 p50 影响可忽略（仍需 AC-11 实测）。
- **回滚**：独立任务/独立 commit，只改 `Fog.comp` Scatter 的 sky/阴影端与重生 `Spirv.inc`；不得与 r18 路线 A diff 混合；回滚即恢复 `check-r18-contract` 的 sky 零太阳不变量。

## 7. 后续任务（backlog 单列）

- 建议标题：**r19 AR 天空带与阴影雾 ambient 连续性修复（Fog.comp Scatter sky/阴影端，bounded sun in-scatter）**
- 写范围：`WoW/Source/WorldClient/HD/Shaders/Fog.comp`（104-107, 144-149 附近）、`WoW/Source/WorldClient/HD/Shaders/Spirv.inc`；新 checker（允许面）、复用 `r18_metrics.py` / `r18_roi.py` / `r18-evidence` 口径。
- 首轮步骤：选项 A（kSky 0.5/1.0 两档，用 `r18_sim.py` 先筛）→ 实拍 21:40 同条件 → `r18_roi.py` + `r18_metrics.py`；若 ratio 仍 >0.10（预期 ~0.20），加选项 B（kHaze 0.5）再实拍；随后白天/三模式/夜/沙漠回归。
- 本轮 `TECH-CHANGE.md` 已把 AC-6 如实标 FAIL；路线 A commit 不夹带本方案任何改动。
