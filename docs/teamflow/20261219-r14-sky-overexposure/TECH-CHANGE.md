# 技术变更单 · r14 艾泽拉斯重置版天空过曝（r12/r13 后仍过曝）

> 需求夹 `docs/teamflow/20261219-r14-sky-overexposure/` · 分支 CoA64 · 基线 r13 `016c4704`（exe SHA256 4634776C…）· 类型：tech-driven rework，不改 r10 PRD 的 AC。

## 1. 背景与目标

r12（天空 ray 的 sun in-scatter 归零）与 r13（sky 判据改 `raw > c_vp.y`）两版已部署 exe 实机仍过曝；本轮用引擎写深度时自有的深度带常量重定 sky 判据，让 r12 的归零真正命中天空，使 AR 幽影谷天空回到 emissive-only 本色。

## 2. 已核实事实（根因证据链）

- 16:41 用户图（2402x1382，默认设置，幽影谷 [44,73]，67fps）：top35 均值 (210.9,156.3,211.9)、亮度≥245 占 54.9%、全 255 占 2.1%、bottom35 (44.5,36.8,40.1)；r10 14:56 基线 (210.1,175.0,208.5)；16:20 `/console hdFog 0` 对照 top35 (77.7,46.9,76.1)。16:19 r12 图 top (205.2,152.7,205.8) → 两轮画面基本没变。
- exe：工作区 `bin/Win/CoA64.exe` = `D:\Game\ascension-live - 副本\CoA64.exe`，SHA256 4634776C…；其内嵌 kFogSingle/March/Blur/Composite 与当前 `Spirv.inc` 逐字节一致（各 1 份）→ 新 SPIR-V 已进 exe。`git` 工作树唯一改动是 r14 文档夹。
- hdFog 门控：全仓仅 `HD::Fog::World` 判 `hdFog`（HdFog.cpp:329 非 AR 或 0 则 return）。HdSky（HdSky.cpp:301，hdSky 默认 1）、HdBloom、HdGrade、HdFrame 各自 cvar/无条件，均不受 hdFog 控制；r10 A/B 里 hdFog0 下切它们顶区只 ±2 → 泛白来源不是它们。
- 深度链：CWorldScene 清 depth=1.0；DNSky/DNClouds DepthWrite=0；RenderHorizon 视口 z=.998046875..1（World.cpp:520），天空视口 .9990234375..1（DayNight.cpp:199）；世界视口 0..0.94（World.cpp:171，WorldFrame.cpp:1777）。`CopyDepth` 拷 D32_SFLOAT 原值（Readback.cpp:90；vulkan.log “depth copies in D32_SFLOAT”）；`c_vp.y = cam.maxZ` = CaptureCamera 时 gx viewport maxZ（HdCamera.cpp:40-41）。
- 上界：若 sky 分支命中，则 S=1、sun=0 → col=emissive=pow(l.emissive,2.2)*0.1615 ≤ ~0.12 → ≤ ~100–112 sRGB。实测顶区 211 ⇒ 亮像素没有走 sky 分支（r13 `raw > c_vp.y` 为假，r12 `raw>=.99999 || zv>=far` 也为假）。调参不可能解释 211。
- 自洽解释（待诊断门证实）：天空带 writer 写的 raw∈[.999,.99999) 而非 clear 1.0，且 CaptureCamera 读到的 c_vp.y 实为 ≥raw（很可能是 1.0 而非 0.94）→ 两个判据都为假。

## 3. 影响范围

- 改：`WoW/Source/WorldClient/HD/Shaders/Fog.comp` 第 73 行（1 行）；重生 `Spirv.inc`（只应 kFogSingle、kFogMarch 变）。
- 产物：`bin/Win/CoA64.exe` → 部署 `D:\Game\ascension-live - 副本\CoA64.exe`；如注释变动同步 `Tools/comment_budget.json`。
- 不动：HdFog.cpp / HdCamera.cpp / 其它 pass / 所有 cvar 默认值 / LUT / strength；不改历史任务夹与 AC。

## 4. 技术方案

1. **F1 唯一代码改动**：`Fog.comp` PixelRay 里 `ray.sky = ray.raw > c_vp.y;` → `ray.sky = ray.raw >= 0.998046875;`（引擎 horizon 深度带下界常量），覆盖 horizon(.998..1)+sky(.999..1) 带；世界几何带 ≤0.94 不受影响。不再依赖运行期 c_vp.y。r12 的 :95-98 归零与 r13 其它行保留，r13 判据被本行取代。debug 视图 1/2 已有 `ray.sky` 自动跟随。
2. 行内注释 1–2 行只写 why；如改注释跑 `node --test "Tools/__tests__/*.test.mjs"` 并同步 `Tools/comment_budget.json`。
3. 重生 SPIR-V：`python WoW/Source/WorldClient/HD/Shaders/Compile.py <glslang 16.6.0 glslang.exe>`（前轮：C:\Users\yuan\AppData\Local\Temp\glslang-16.6.0\bin\glslang.exe）；比对只有 kFogSingle、kFogMarch 变（其余 28 符号字节同）；`cmake --build out/build/x64-Release --target Wow`，确认 bin/Win/CoA64.exe 晚于 Spirv.inc。
4. **先做零重建诊断门**（现 r13 exe 可做）：聊天栏 `/console hdFogDebug 2` → 截图：蓝=ray.sky 真；灰 G=(1-raw)*200 → raw=1-G/200；再 `/console hdFogDebug 0` 还原。亮区灰且 raw≥.998 → 本修法成立；raw<.998 → 停止改代码回取证（亮区属 <0.94 的几何雾，另案）。共 2 步。
5. 若 debug 图看不出 raw：dev 可在 HdFog.cpp 成功 Info 追加 cam.minZ/maxZ 诊断打印（仅日志，不改渲染）重建确认 c_vp.y。
6. 部署后核对：新 exe SHA = 工作区且晚于 Spirv.inc，日志 gx.log/vulkan.log 时间来自新构建。

## 5. 行为兼容性影响

- 预期无用户可见功能变化：只让 AR（Visuals 2）在 hdFog=1 时天空/地平线带恢复本色。Lumenveil、原本[Vulkan] 在 `Fog::World` 早退，逐像素不变。
- hdFog=1、hdFogDensity 3、hdFogSun 1、hdFogAmbient 4.75、hdFogShadow 1 默认不变；hdGrade LUT 8248427 100% / strength 1.00；hdSky/hdSkyGlow、hdBloom 不变；不关效果、不降强度。
- 只影响 raw≥.998 的像素（天空带 + RenderHorizon 低模远景）：从“含 sun in-scatter”变“emissive-only”。若地平线远景变暗超预期，改常量 .9990234375（仅 sky）复测（§7）。

## 6. 回归与验证计划（底线＝r10 PRD AC-2/3/5/6/7/8/9）

- 静态：`git diff --check`；改动仅 Fog.comp + Spirv.inc（+注释基线）；SPIR-V 比对如上。
- GPU 合成门：r12 harness 补 raw 边界 .998046875 / .9990234375 → 变暗到 emissive 上限内；raw=0.94 → 不变；raw=1.0 维持 211.6→49.6。
- 实机同机位（默认设置、面向太阳、幽影谷）：top35 三通道均值 <200；亮度≥245 占比 ≤2%（太阳盘/HUD 不计）；无成片 255；bottom35 ≥ 修前 90%（约 (39,36,35)）；远树恢复本色。
- 不回退：AR 夜晚不过曝/不全黑；r6 沙漠不变差；转向/相邻场景不复发；Lumenveil/原本[Vulkan] 同地点修前后逐像素一致；三模式不过曝不全黑；无新报错；fps p50 劣化 ≤5%。
- 用户步骤（AC-10 ≤6 步）：诊断 2 步 + 修后复拍 1 步，结束 `/console hdFogDebug 0`；不手改 Config.wtf。
- 度量：bundled python `…\.dsh\dsh-runtimes\dsh-primary-runtime\dependencies\python\python.exe logs/teamflow/tf-mxu64un9-kj50ot/scripts/shot_metrics.py <png>`（现成）。

## 7. 风险与回滚

- 风险 A：.998 把 RenderHorizon 低模远景（深 .998..1）也当天空 → 其 sun in-scatter 被删，远景可能偏暗；若实机出现改 .9990234375（只覆盖 sky）复测。
- 风险 B：诊断门若显示 raw<.998 → 假设不成立，本修无效：停改回取证（可能是几何雾 sun in-scatter），不进本 commit。
- 回滚：单提交回退 Fog.comp 一行 + Compile.py 重生 Spirv.inc + 重建（或 `git revert <commit>`）；无数据/配置/存档改动。

## 8. 假设与待澄清

- A1（待实测）：CaptureCamera 的 c_vp.y 不是 0.94（很可能是 1.0），sky raw∈[.999,.99999)；`/console hdFogDebug 2` 可判。若不成立，修法作废另案。
- A2（技术选项）：常量取 .998046875（horizon+sky）还是 .9990234375（仅 sky）都自圆；本轮取 .998 兼收 RenderHorizon 远景。若用户只要“天空”，改 .9990234375（结果：天空变暗，地平线远景可能仍亮）。
- A3：不新增 cvar/可调项、不动默认值；若用户想要开关，需新增 cvar 且默认行为与本次一致。
- A4：是否在 HdFog.cpp 加 cam minZ/maxZ 的诊断 Info 打印由 dev 判断（只写日志）。
