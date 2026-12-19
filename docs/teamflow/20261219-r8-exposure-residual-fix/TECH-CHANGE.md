# 技术变更单 · 20261219-r8-exposure-residual-fix

- 类型：tech-driven 返修（无新功能 AC）；分支 CoA64；基线 8498efff（r7）；曝光前作 f38cb64d / docs/teamflow/20261219-r6-azeroth-exposure-hang/TECH-CHANGE.md
- 取代：无；不改任何历史 PRD 的 AC，不改历史任务夹

## 1. 背景与目标

「艾泽拉斯重置版」(visuals=2) 仍整片过曝：幽影谷 14:00、170fps、HUD 正常；天空大面积 (255,255,255)、远树 (255,168,255)，上半均 214/183/212，下半 46/42/40 正常。r6 已生效（hdForeverInfo 85 ambient settings）但症状未变；Lumenveil、原本[Vulkan] 正常。目标：定位并修掉 AR-only 的剩余过曝，不动其它画质与功能。

## 2. 定位结论（已核实）

1. 不是 r6 band 问题复发，也不是用户改坏参数：Config.wtf 无 hd* 覆盖，Lua / 预设层无写 hd* 的代码；hdSky 1、hdFog 1、hdBloom 1、hdGrade 1（strength 1.00）全是 C++ 注册默认值。回答“是预设参数问题吗”：是默认值本身（AR 默认全开 HD 后处理），不是用户调参。
2. 范围收在 AR-only 的天空/后处理链：HdSky → HdFog → HdBloom → HdGrade（Frame::Close 前）。地形环境光 r6 后正常（下半暗、纹理可见），HdForever/HdTerrain 不再动。
3. 主假设（证据最强）：HdGrade 把 gamma 世界帧直接送 Forever LUT（Grade.comp:27 的 c 未 Linear）。14:00 命中 LUT 8248427 (100%)，中性灰曲线 128→164、160→203、192→245、224→253：天空 0.75 量级直接被推到 ≥0.96 再 clamp ⇒ 白。Forever 的帧是线性光域，HdSky/HdFog 都做了 Lin↔Gam 往返，Grade 是唯一没做的。
4. 候选：HdSky glow（只挂 DN dome/cloud，DayNightRender.cpp:182/236；有 skybox 时 DayNight.cpp:1888 不画 g_sky，截图巨树剪影疑似 Teldrassil skybox，未证）；HdFog 天空也按 5000m 散射（Fog.comp:93-97）；HdBloom 在 gamma 帧取 0.7 阈值，composite screen blend 只能到 1。三者都只影响亮部，截图分不出，须 A/B。

## 3. 影响范围

| 文件 | 内容 |
|---|---|
| WoW/Source/WorldClient/HD/Shaders/Grade.comp (+ HdGrade.cpp, Spirv.inc) | 主修：线性化输入/输出（§4.1） |
| HdSky.cpp / HdFog.cpp+Fog.comp / HdBloom.cpp+Bloom.comp | 仅在 A/B 指到该 pass 时按 §4.2 单点改 |
| docs/teamflow/memory.md | r8 结论/待办一行 |

不改：HdForever/HdTerrain 的 r6 逻辑、Lumenveil、原本[Vulkan]、GxRecording、HD 数据、Cache 格式、任何网络/UI/脚本。

## 4. 技术方案

### 4.0 先 A/B 定位（一轮实机，不改代码；与 r6 “禁止无证据盲改”一致）
AR，幽影谷 (45,74)，游戏时间 14:00，朝太阳同机位；聊天栏 `/console cvar v`（或 `/run SetCVar(...)`）每次只改一项，每步整屏截图。

| # | 操作 | 判读 |
|---|---|---|
| 0 | 记录 GetCVar hdGradeInfo、hdForeverInfo | 应见 LUT 8248427 (100%)…strength 1.00、85 ambient settings |
| 1 | hdGradeDebug 1 | 中线左=未分级、右=分级。左正常右白 ⇒ Grade 推手；左也白 ⇒ 上溯到 2–5 |
| 2 | hdGradeDebug 0; hdGrade 0 | 恢复 ⇒ Grade 必要（配合 #1 定主因） |
| 3 | hdGrade 1; hdBloom 0 | 恢复 ⇒ Bloom |
| 4 | hdBloom 1; hdFog 0 | 恢复 ⇒ Fog |
| 5 | hdFog 1; hdSky 0 | 恢复 ⇒ HdSky；与 #0 逐像素一致 ⇒ HdSky 未参与（skybox 路径） |
| 6 | hdTerrainLight 0 | 对照，不应变好；变好则另认 |

结束后全部恢复默认（1/1/1/1、debug 0）。判读只看截图（255 白块有无），不靠“感觉暗了一点”。

### 4.1 主修：Grade 按线性光域取样（A/B #1 左正常或 #2 恢复后落）
- `Grade.comp`：`lin = pow(max(original.rgb,0), vec3(2.2))`；`g = mix(Lut(lutA,lin), Lut(lutB,lin), pc.grade.x)`；`out = pow(clamp(mix(lin,g,pc.grade.y),0,1), vec3(1/2.2))`，写回 `original.a`。
- debug 分支左半仍原样输出 c（不改白线）；`hdGradeStrength 0` 必须逐像素等于输入（恒等性）。
- 保持 `hdGrade` 默认 1、strength 1，不改 LUT 数据、不靠调低 strength 止血。
- 改完 Grade.comp 必须运行 `python WoW/Source/WorldClient/HD/Shaders/Compile.py <glslang.exe>` 重生 `Shaders/Spirv.inc` 并一起提交；不得手改 inc（glslang 说明见 docs/graphics/AZEROTH_REMASTERED_PORT.md:180）。
- 复验：同机位无 255 白块（太阳盘本体除外）；hdGradeDebug 1 左右不再从正常变 clip；hdGrade 0 与 1 接近（只应轻微调色，非整体 +0.5EV）。

### 4.2 备选：仅在 A/B 明确指到该 pass 时做对应一行（各自独立 commit，不叠加）

| A/B 结果 | 单点修 |
|---|---|
| Grade 0 无效、Fog 0 恢复 | `Fog.comp` 天空分支（93-97）：sky 不做 5000m HG 太阳散射，只留地平线雾色；太阳项只对几何体。 |
| 只 hdSky 0 恢复 | `HdSky.cpp` SkyPS：glow 的 `Gam(Lin(c)+k*(c_glow-Lin(c)))` 输出 clamp 到 1 前不得过冲；按 Forever dnsky 原式复核 c_glow.w/c_parm.x 插值与 50° 锥；仍超则 AR 下 hdSky 默认 0 + memory 记 TODO。 |
| 只 hdBloom 0 恢复 | `Bloom.comp`：Bright 与 Composite 按 gamma 帧先 pow2.2 线性化、结束 pow1/2.2，threshold 0.7 按线性语义；仍不行则 AR 下 hdBloom 默认 0。 |
| 关一项只降一半 | 先修 #1 证实的 Grade 上游第一项，复测后再定第二项；不一次全关。 |
| 全部无效 | 不写死结论：保留日志/截图，改查 Frame::Close 之后输出截断与 visuals 专属的其它 pass。 |

### 4.3 回归与验证
- 构建：`cmake --build out/build/x64-Release --target Wow`；`Tools\coa\check.bat`（r6 QA 记它假绿 + CoATests 既有链接失败，只作参考）；`node --test "Tools/__tests__/*.test.mjs"`。
- 实机必做（QA 证据）：AR 幽影谷 (45,74) 14:00 同机位修前/修后各 1 张；hdGradeDebug 1 一张；hdGrade 0 一张；AR 夜晚 1 张 + r6 的沙漠场景 1 张不回归。
- 通过：hdForeverInfo 仍 85 ambient settings；上半均 < 200 且无连续 255 白块（太阳盘除外）；远树恢复本色；hdGradeInfo 仍有 LUT。
- 回归底线：AR / Lumenveil / 原本[Vulkan] 各进同地点一次均不出现过曝/变黑；Lumenveil 与 stock 画面逐像素不变；帧率 p50 劣化 ≤5%；无新崩溃；无新启动报错。
- QA-REPORT 必须抄 A/B 表与截图判定；无实机截图不得判过（r6 的 M1–M4 未做仍是旧账，不与本次混记）。

## 5. 行为兼容性影响
- 无功能 AC 变更：历史 30 条 AC、UI/网络/脚本全部不变。
- 用户可见：AR 模式天空/远树/高光不再过曝；中暗部可能略变暗（线性化后）。其它画质不变；cvar 名/默认值不变（hdGrade 仍 1）。

## 6. 风险与回滚
- 风险：线性化后 AR 可能偏暗或偏色 → 以同机位与 18% 灰卡对照；若观感不可接受，AR 下把 hdGrade 默认改 0 止血（1 行）并在 memory 记 TODO，不再留白屏。
- 风险：改 shader 忘重生 Spirv.inc → 以 hdGradeInfo/画面验证（见 §4.1 末）。
- 风险：误调 hdSkyGlow/hdFog/hdBloom 等“调参默认值”掩盖根因 → 只有在 §4.2 判定为纯参数问题并由用户点头才调。
- 回滚：每个单 shader/单 pass 一个 commit，`git revert <sha>` 即回；不改 HD 数据、Cache、存档，无迁移。
- “默认关掉效果”不算根因修复；用止血时 memory 必须留待办。

## 7. 假设与待澄清
- 假设截图=AR visuals=2 且全默认（Config.wtf 无 hd* 覆盖、日志 hdForeverInfo 85 支持）；用户若改过 hd* 请给 Config.wtf。
- “预设参数”无独立脚本/文件，是 C++ 默认值；若用户指别的“画质预设”入口，请给路径再核。
- 假设 Forever LUT 为线性光输入（Forever 线性帧）；若线性化后颜色不对，判“LUT 数据不适用”→按 §6 止血并记录，不继续猜。
- 未证幽影谷天空是 skybox 还是 HD 穹顶（DayNight.cpp:1888）；由 A/B #5 定；若是 skybox，HdSky 不列入修复面。
- 备选修法未实机验证；谁被 A/B 指到谁才做。若需要用户选（改默认 vs 线性化观感），先上报再改。
