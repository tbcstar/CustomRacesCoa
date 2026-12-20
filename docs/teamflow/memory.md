# 产品记忆（TeamFlow · CoA64）

## 约定

- 20261218-r1 移植约定：Vulkan/地形改进按组（①②③④⑤）独立提交、独立可回滚，① 为②③④前置；不整包 cherry-pick 上游提交。
- 上游权威实现固定在 `D:\DSH-source\wowdecomp`（Esteria 分支），需要细节时用 `git show b6b85a39:<path>` 取，不在工作区内再存副本。
- 管线缓存：`Cache/VulkanPipelines.bin` 为唯一磁盘缓存（vendor/deviceID/UUID 校验 + temp/rename 原子替换），格式升 v2 后旧文件按未命中重建，不做迁移；不引入上游第二个 wide 缓存文件。
- 注释纪律：行内注释 1-2 行只写 why；新增注释后同步 `Tools/comment_budget.json` 基线，`node --test "Tools/__tests__/*.test.mjs"` 把关。
- 20261219-r15：r14 的 `ray.raw >= 0.998046875` 实机仍泛白粉（top35 (206.3,149.3,207.9)、≥245 51.3%）；`hdFogDebug 2` 89.3% 纯白、仅少量蓝斑 ⇒ 天空几乎处处 raw≤0.995，不是 clear 1.0；debug2 因 saturate 无分辨率、且仍经 Bloom/Grade 无 bypass 而不可读。禁止再猜常量：先加 hdFogDebug 5（raw 16bit 编码 + bypass）取真值，分阶段 depth 快照定写者，再修写者/clear 生命周期并回归 sky 带常量。详见 docs/teamflow/20261219-r15-shadowglen-fog-depth/TECH-CHANGE.md。
- 20261219-r16：r16 的 depth 证据自相矛盾——gx.log（hdDepthProbe=1，16fps）说 afterOpaque 后 skyFrac 0.426→0.011（raw≈0.938）；同 exe 的 hdFogDebug 5 截图（19:46，18fps）解 raw 得 top band 90.1% ≥0.998，默认图 ≥245 像素 98.9% 正落其中。先同帧同开两 cvar 分辨是探针扰动还是真写者，再只改被证实的一处；未分辨前不得改渲染。详见 docs/teamflow/20261219-r16-hd-fog-sky-overexposure/TECH-CHANGE.md。
- 20261219-r16 交付自检：T1 诊断改动 3 文件（Readback.cpp/HdFog.cpp/WorldFrame.cpp）git diff --check 通过；node --test 12/13（唯一 fail=delivery_contract 任务夹缺 PRD/ACCEPTANCE 的既有文档项）；Wow 构建 exit 0，exe SHA256 AF8551B8…F818（mtime 20:09:29）已拷贝到 D:\Game\ascension-live - 副本\CoA64.exe（SHA 一致）；hdDepthProbe/hdFogDebug 默认 0、0.998046875/LUT 8248427/hdGrade=1/hdFog 默认值未动，Fog.comp/Spirv.inc/Lumenveil 无 diff。T1 实机同帧取证未做，T2/T4 门禁未过未开工。
- 20261219-r16 round5：hdFogDebug 5 的图被 FFX glow 改写（默认 ffx=1）；加 `if (!HD::Fog::DebugView()) FFX::Finish();` 后 debug5 解码 skyFrac .013==日志 .011。z 天空判据是改口径（等效 raw .9381641）→ 回退 raw 0.998046875 并重生成 Spirv.inc（与 HEAD 同）。注意：只改 Spirv.inc 时 ninja 不重编 HdFog.cpp.obj（无依赖边），要删 obj 强制重编。回退后过曝复发：raw 判据下真 sky 仅 1.1%，T4『raw≥.998 仍白』不成立，根因是远树几何的 sun in-scatter（Composite peak 压缩饱和到 1.0→255），需 PRD 决策（Scatter/tonemap 或批准口径变更）。exe 87E97781…3FEA6B。
- 20261220-r19 HD 后处理移植（B-0）：先 B 后 A——先适配编排层（插入点/阶段注册）再逐模块追平；上游 wxl 为 GPL-3，禁止复制源码/注释，只对齐接口形状自写；每步单 commit 可回滚，r18 的 BoundSun（Fog.comp:92）与 C1 肩部（Fog.comp:166）不得回退。
- 20261220-r20（B-1 判据评估）：上游三条判据（sky 口径 raw>=0.99999||zv>=c_cam.w、天空零雾、水面只切天）只做 `hdPostfxFogRef` 位掩码 0..7 的第二分支，默认 "0"；BoundSun/C1 肩部只能被 C2 天空直通旁路、不得删；天空零雾必须连带 Composite 直通（否则 ×0.75+肩部把天空压暗 → 与 AC-6 无新暗块冲突）；判据加位走 Parameters 新增 `flags` 行，不新增 binding/工作图。是否转正默认值为用户裁决。详见 docs/teamflow/20261220-r20-hd-fog-sky-ab/TECH-CHANGE.md。
- 20261220-r20 交付（dev）：T1/T2 已落 —— `Parameters` 37 行（新增 `flags`，位掩码只在 `RefBit()` 单点解码）、`Composite(sceneRGB,fogLT,sky)` 天空直通且 `c_vp.z<=2.5` 不直通（保 debug3）、默认 0 由契约闸 54 asserts + `Spirv.inc` 重编逐字节相等共同钉死；八组 A/B 与碎块同源仍待实机。回滚=把 `hdPostfxFogRef` 改回 0（与 `hdFog` 同在 Config.wtf）。

- 20261220-r21 斗篷弹簧：纯头 `Engine/Source/Retail/CapePhysics.h`（模板算法，nowSeconds 注入）+ `CapePhysicsRig.h`（`coaCapePhysics` flags=0 默认 "0"、`coaCapeSet` 18 名、独立 `States()`）；`Unit_C.cpp` PreAnimate 末尾对全部 unit 挂钩，只写/清 0x80、不复用 BodyShape 状态表；空链/坏链安全跳过；默认关。审计脚本 `Tools/coa/audit_cape_chains.py` 判定与 Detect 逐条同构，M2 布局只取 `M2Data.h`。
- 20261221-r23 HD 天空碎块返工（tech 合同，基线 9b4abd9a）：复核认定 r22「hdSkyFix 顶点色主修 + hdSkyFix 0 复现」因果不成立（图3 时 ref 仍为2；图2/3/4 同状态）；`hdFogFast 1` 双向直通使 ref0/2 对天空应一致，碎块候选=就绪态/主修未生效/覆盖不全（SkyPS alpha、CloudPS 顶点色、glow 硬边、ray.sky 分类）。T2 删除 `hdSkyFix` 旧路径（默认/ref2/无该 cvar 都无碎块）；`hdFogFast` 必须关帧率上限用 PresentMon GPU 时间 A/B 测收益（GPU p50 -3% 且帧 p50 +2%），不过就撤回 F1/F2 并删 cvar；`hdPostfxFogRef` 默认仍 "0"。详见 docs/teamflow/20261221-r23-hd-sky-fogfast-rework/TECH-CHANGE.md。

## 待办
- 待办（未开始）：r21 已离线验收为 ⚠️ 有条件通过 —— 按 `docs/teamflow/20261220-r21-spring-cloak-physics/VERIFY-GUIDE.md` 六步实机回填 AC-7/13/14/16 及 AC-8/9/10 运行期半边（AC-15 验收副本）；回填前一律「待人工实机验证」不得写通过。既有红 `DxvkTest.cpp:92`、`StreamlineTest.cpp:111` 挡 `check.bat` exit 0（r19 已记，非 r21）。
- 待办（未开始）：① 核心（管线 last-hit、PaletteVersions 分段写、描述符跨帧保留、缓存 v2 融合、Shaders 审计表）。
- 待办（未开始）：② FrameBudget/TurnCosts/PerfFrame(10s) → ③ GxRecording 异步录制 → ④ Rigid M2 实例化 → ⑤ 地形可见性/地平线/流送。
- 待办（可选）：移植 `Tools/VulkanTests/{rigid_device,terrain_window}` 作为 ④⑤ 无窗口回归装置。
- 待办（未开始）：r20 B-1 需 8 组位掩码同机位截图 + R18-QA-01 碎块同源判定才能出结论表；未回填前记「待人工实机验证」，P0 不得关。验收（2026-12-20）为⚠️有条件通过，附加三项：①人工实机回填 §3.5 并做同源判定；②订正 TECH-CHANGE §5.1 两处旧结论（重复「2.」条目 / 「仓库未 ignore」与 `.gitignore:424-425` 相抵）；③bit1 单独开使 0.998..0.99999 带被踢出天空类，不得记作修复项。
- 待办（未开始）：r23 机器门已过（34/34，r22+r23 14 tests、全量 54 tests、comment_budget OK、Spirv 重编一致、git diff --check 干净）；dev 已删 `hdSkyFix`/`hdFogFast`、Forever 六带逐像素+alpha=1、按未测=未过撤回 F1/F2 回 32 步。**待人工实机验证**：① 新 exe 启动一次生成 hd-pending → `install_hd_shaders.py --client` → 回填 SkyVS/SkyPS/CloudVS/CloudPS 4 模块与 manifest SHA256，`gx.log` 的 `hdSkyDiag` 应为 state=ready 且 ps≠none；② 默认 60 s / ref 2 / hdSky 2 / 旧 cvar 无效 无碎块截图与 r18 曝光阈值；③ `hdFogDiag` 随 hdFog/ref/sky 变化且恒 `hdFogFast=absent`；④ 性能如需恢复 F1/F2 须另立需求并交 PresentMon A/B CSV。r22 的 T1/V1–V5/§6.3 已被 r23 取代；未回填前一律「待人工实机验证」。
- 待办（未开始）：r20 既有红项清理——`HD/HdStages.cpp:1`（5 行）与 `HD/HdStages.h:1`（11 行）连续头注释超 2 行上限（`b953f428` 引入），使 `node --test` 默认基 `HEAD~1` 判红；二者受契约闸「相对 BASE 零 diff」约束，须独立需求拆到 ≤2 行并视需要同步 `Tools/comment_budget.json`（r20 TECH-CHANGE §8.1）。
- 20261220-r19：B-0=编排层 HdStages + 雾模块最小打通（默认零视觉变化，判据边界见 docs/teamflow/20261220-r19-hd-postfx-port/TECH-CHANGE.md）；M1 起 AO→Bloom/Grade→天空/水体→阴影 逐模块追平，每模块独立需求+实机验收。
- 20261219-r6：原版 Vulkan 挂起未定案（先查 stock `psLiquidWater` 液面 draw 后的路径；r6 已用 GxRecording 默认关止血）；HD ambient band 已修（85 settings）。
- 20261219-r8：AR 剩余过曝已排除 ambient band；范围=AR-only 天空/后处理（HdSky→HdFog→HdBloom→HdGrade）。主修已落：Grade.comp 线性化（pow2.2 采样 Forever LUT 8248427 → strength mix → pow1/2.2 回编码，debug/alpha/布局不动）+ Spirv.inc 用 glslang 16.6.0 重生（仅 kGradeComp 变）；hd* 全是 C++ 默认值，无预设层。§4.2 备选 pass（Fog/Bloom/HdSky）未动；实机 A/B 与回归待 QA。详见 docs/teamflow/20261219-r8-exposure-residual-fix/TECH-CHANGE.md。
- 20261219-r12：dev 已落 Fog.comp sky 分支 + 重生 Spirv.inc（仅 kFogSingle/kFogMarch 变）+ 构建（工作区 exe 018b48…，16:00:43）；静态/GPU 全过但验收 ❌ 不通过——部署 exe 仍 5a4328…（14:46）、无修后实机截图，AC-2/3/6/7/8 未验、AC-9 未达成。待用户部署新 exe 并按 QA-REPORT §5 同机位（面向太阳）复拍后复验；hdFog 0 的 bottom35 仅 81% 不能当修法。
