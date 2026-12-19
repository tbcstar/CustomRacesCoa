# r16 技术变更单 · 幽影谷天空仍泛白：depth 写者与取证口径的矛盾

- 基线：docs/teamflow/20261219-r15-shadowglen-fog-depth/（HEAD a19cebeb，exe 69e2f157…080f）
- 输入：r16 用户回传默认图（19:45）、`/console hdFogDebug 5` 图（19:46）、`D:\Game\ascension-live - 副本\Logs\gx.log`
- 约束：不改前轮 PRD 的 AC；不关效果、不降 strength、不改 LUT、不整体压暗；Lumenveil/原本 Vulkan 逐像素一致；不改 Config.wtf

## 1. 背景与目标
用 r16 的 5 阶段 depth 快照 + hdFogDebug 5 真值，定位并把天空从 ~0.938 拉回 sky 带（≥0.998），使 AR 幽影谷天空不再泛白（AC-2）。

## 2. r16 新事实（本单依据）
- 默认图 2402×1382（含窗框，游戏区 2400×1350）：top35% 均值 (132.2,143.0,197.0)（r14 为 206.3,149.3,207.9）；max 通道≥245 占 38.5%；bottom35% (37.7,37.6,37.9)。
- debug5 图按 Fog.comp:169 编码解 raw=R/255+G/65025：top band（473 行）**90.1% raw≥0.998**（≈1.0 的 sky），0.8% 在 0.9~0.98；默认图 ≥245 的亮像素 98.9% 正落在这批 sky 像素上 ⇒ 白块=天空，且该帧 fog 采样到的 raw≈1.0（ray.sky 应为 true）。
- gx.log 19:45:46.950–19:46:01.194 共 250 行=50 帧（≈16fps）：afterWorld p50 .939920 p90 1.0 skyFrac .426 → afterOpaque p50 .938076 p90 .939713 p99 .998218 skyFrac .011 → afterHdOpaque/afterTransparent/afterFog 全 .011。
- **矛盾**：probe 日志说 afterOpaque 后 sky 只剩 1.1%（afterWorld 亦仅 0.426），debug5 帧却说 sky=90%。同 exe 不同状态（图 59/18fps，日志段 16fps；日志 19:46:01 停=hdDepthProbe 已关）。候选：(P) hdDepthProbe=1 每帧 5 次 CopyDepth 自身扰动帧；(D) debug5 帧与日志帧状态/相机不同或被别的东西写深。**未分辨前不得按「M2PASS_0 写坏 depth」改渲染。**

## 3. 技术方案（先分辨，再只改被证实的一处）
T1 分辨 P/D（仅诊断，默认不变）：
- 同帧对照：`/console hdDepthProbe 1` 后再 `/console hdFogDebug 5`，一张图+同秒日志。图仍 90% sky 而 log afterFog skyFrac=.011 → 读数假（P）；图也掉到 ~1% sky → 探针路径改帧（P 另一面）。
- 探针侧查：`HD::Fog::DepthProbe`(HdFog.cpp:533)→`frame::CopyTargetDepth`(Frame/Readback.cpp:90) 的 `Outside()`(Frame/Uploads.cpp:79) 在帧中 EndPass；随后 `BeginPass`(Frame.cpp:236) 的 depthClear/initialised/clearDepthPending、`frame::SetTarget`(:410) 丢 pending clear、st.depth/st.probe 单份复用(HdFog.cpp:371)。修成零副作用（快照不改引擎 pass/clear 状态），修后同帧 log 与图须一致。
- 若 P 不成立（probe 忠实）：在 afterWorld→afterOpaque 内加诊断 tag 逐段二分：CMap::RenderFootprints、UnitPostAnimateProc 段、Lumenveil::OpaqueBegin、`scene->Draw(M2PASS_0)` 主表 vs m_doodadElements(M2Scene.cpp:2379)、`RigidDepth::EndOpaque`；第一个把 sky 打到 0.938 的即写者。线索：0.938≈0.94×0.998，疑世界带内远几何/α-test 叶卡/portal 列表晚到；按原语义恢复该 pass 的 DepthWrite/DepthTest(RsPush/RsPop)，不得把 0.998 改成 0.94 凑数，不得关 pass。
T2 真因修复：只改 T1 指认的一处（≤2 文件）；改 GLSL 须 glslang 16.6.0 经 `WoW/Source/WorldClient/HD/Shaders/Compile.py` 重生 Spirv.inc 并核对只有预期符号变。
T3 保留：r12 的 ray.sky 天空归零 sun0/1/2=0、Fog.comp:76 的 0.998046875、hdGrade 默认 1 / LUT 8248427 strength 1.00、hdSky/hdFog/hdBloom 默认值。
T4 分叉：若分辨后确认真是 sky(raw 1.0) 却仍白，则转查 `Scatter` 天空分支(Fog.comp:104 D=c_range.x 的 5000m emissive 累积)；不得与 T1/T2 混修。

## 4. 行为兼容性
- r10/r14/r15 PRD 的 AC 不改，无新增用户可见验收项。
- 只 AR(visuals=2)+hdFog 路径受影响；`hdDepthProbe`/`hdFogDebug` 默认 0，默认画面只在被修写者处变化。
- 若修的是某 pass 的 depth 写，该处遮挡会变：需 AR 同机位/夜/沙漠确认；Lumenveil/原本 Vulkan 逐像素一致。

## 5. 回归与验证计划（含回归底线）
- 静态：`git diff --check`；`node --test "Tools/__tests__/*.test.mjs"`；改注释须同步 Tools/comment_budget.json。
- 构建：`cmake --build out/build/x64-Release --target Wow` → `bin/Win/CoA64.exe`，记 SHA256/mtime；部署 `D:\Game\ascension-live - 副本\CoA64.exe` 后 SHA 一致且晚于最后改动。
- 诊断：同帧 hdDepthProbe 的 afterOpaque/afterFog skyFrac≈afterWorld（≥0.40）且 debug5 解 raw≥0.998；afterOpaque 的 p50 不再挤在 .938。
- 实机默认设置：top35 三通道<200、亮度≥245≤2%、bottom35≥(39,36,35)；三模式不过曝不全黑无新报错；AR 夜/沙漠/转向；p50 劣化≤5%；每步一条聊天命令、≤6 步、结束恢复 cvar 0。
- 回归底线：AC-2/3、AC-6 逐像素一致、AC-9 部署 SHA 可核；r15 的 measure15.py 已随日志清理不在工作区，r16 度量用 Pillow 现算（top35 均值 / ≥245 占比 / debug5 解 raw）并在 QA 记脚本与哈希。

## 6. 风险与回滚
- 风险：把仪器扰动当渲染真因去改渲染；探针 Dispatch/读回影响帧；Spirv.inc 误生；修 depth 写者致遮挡变化。
- 回滚：T1 诊断与 T2 修复分开 commit，逐 commit revert；回滚后部署 r15 exe（69e2f157…080f）并保留基线图；不碰 Config.wtf。
- 硬停止：T1 矛盾未分辨 → 不进入 T2；修后 top35 仍≥200 或 ≥245 占比>2% → 上报未解决，不靠调阈值/默认值掩盖。

## 7. 假设与待澄清
- A1 r16 两图+log 为同一 exe 69e2f157…080f、同机位 [44,73]（19:45/19:46）。若中途切过 cvar，需用户按 T1 再拍一组同帧图+log。
- A2 debug5 解码按 R=hi/255、G=lo（无 sRGB 变换）：世界区 R≈240 与 log p50 .938 对得上故成立；不成立则该图只能定性。
- A3 需用户 ≤6 步：`/console hdDepthProbe 1` → `/console hdFogDebug 5` → 截图 → `/console hdFogDebug 0` → `/console hdDepthProbe 0`。
- A4 若 P 成立，r16「M2PASS_0 写坏天空」的结论撤回，真因按 T4 另证；本单不预设答案。
