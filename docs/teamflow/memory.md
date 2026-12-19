# 产品记忆（TeamFlow · CoA64）

## 约定

- 20261218-r1 移植约定：Vulkan/地形改进按组（①②③④⑤）独立提交、独立可回滚，① 为②③④前置；不整包 cherry-pick 上游提交。
- 上游权威实现固定在 `D:\DSH-source\wowdecomp`（Esteria 分支），需要细节时用 `git show b6b85a39:<path>` 取，不在工作区内再存副本。
- 管线缓存：`Cache/VulkanPipelines.bin` 为唯一磁盘缓存（vendor/deviceID/UUID 校验 + temp/rename 原子替换），格式升 v2 后旧文件按未命中重建，不做迁移；不引入上游第二个 wide 缓存文件。
- 注释纪律：行内注释 1-2 行只写 why；新增注释后同步 `Tools/comment_budget.json` 基线，`node --test "Tools/__tests__/*.test.mjs"` 把关。
- 20261219-r15：r14 的 `ray.raw >= 0.998046875` 实机仍泛白粉（top35 (206.3,149.3,207.9)、≥245 51.3%）；`hdFogDebug 2` 89.3% 纯白、仅少量蓝斑 ⇒ 天空几乎处处 raw≤0.995，不是 clear 1.0；debug2 因 saturate 无分辨率、且仍经 Bloom/Grade 无 bypass 而不可读。禁止再猜常量：先加 hdFogDebug 5（raw 16bit 编码 + bypass）取真值，分阶段 depth 快照定写者，再修写者/clear 生命周期并回归 sky 带常量。详见 docs/teamflow/20261219-r15-shadowglen-fog-depth/TECH-CHANGE.md。

## 待办

- 待办（未开始）：① 核心（管线 last-hit、PaletteVersions 分段写、描述符跨帧保留、缓存 v2 融合、Shaders 审计表）。
- 待办（未开始）：② FrameBudget/TurnCosts/PerfFrame(10s) → ③ GxRecording 异步录制 → ④ Rigid M2 实例化 → ⑤ 地形可见性/地平线/流送。
- 待办（可选）：移植 `Tools/VulkanTests/{rigid_device,terrain_window}` 作为 ④⑤ 无窗口回归装置。
- 20261219-r6：原版 Vulkan 挂起未定案（先查 stock `psLiquidWater` 液面 draw 后的路径；r6 已用 GxRecording 默认关止血）；HD ambient band 已修（85 settings）。
- 20261219-r8：AR 剩余过曝已排除 ambient band；范围=AR-only 天空/后处理（HdSky→HdFog→HdBloom→HdGrade）。主修已落：Grade.comp 线性化（pow2.2 采样 Forever LUT 8248427 → strength mix → pow1/2.2 回编码，debug/alpha/布局不动）+ Spirv.inc 用 glslang 16.6.0 重生（仅 kGradeComp 变）；hd* 全是 C++ 默认值，无预设层。§4.2 备选 pass（Fog/Bloom/HdSky）未动；实机 A/B 与回归待 QA。详见 docs/teamflow/20261219-r8-exposure-residual-fix/TECH-CHANGE.md。
- 20261219-r12：dev 已落 Fog.comp sky 分支 + 重生 Spirv.inc（仅 kFogSingle/kFogMarch 变）+ 构建（工作区 exe 018b48…，16:00:43）；静态/GPU 全过但验收 ❌ 不通过——部署 exe 仍 5a4328…（14:46）、无修后实机截图，AC-2/3/6/7/8 未验、AC-9 未达成。待用户部署新 exe 并按 QA-REPORT §5 同机位（面向太阳）复拍后复验；hdFog 0 的 bottom35 仅 81% 不能当修法。