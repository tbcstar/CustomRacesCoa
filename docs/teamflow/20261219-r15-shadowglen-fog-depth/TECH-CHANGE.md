# r15 技术变更单 · 幽影谷天空泛白粉：深度真值与天空区写入者

- 基线：docs/teamflow/20261219-r14-sky-overexposure/（r14 已部署，实机仍泛白粉）
- 输入：r15 实机两图（17:40，幽影谷 [44,73] 附近）：默认设置图、`/console hdFogDebug 2` 图
- 约束：不关效果、不降 strength、不改默认值 / Config.wtf；不猜常量；不改前轮 PRD 的任何 AC

## 1. 背景与目标
r14 的 `ray.raw >= 0.998046875` 实机仍泛白粉：本次先取得可读的深度真值、定位谁在天空区写入深度、解释 hdFogDebug 2 为何不蓝，再只修证据指认的一方。

## 2. r15 已确认事实
- 图一：top35% 三通道均值 (206.3,149.3,207.9)，亮度≥245 占 51.3%，bottom35% (43.9,37.0,40.9)。r14 未解决（r10 基线 top (210.1,175.0,208.5)）。
- 图二：top55% 89.3% 像素为纯 (255,255,255)，b>r+20 仅 0.57%。Fog.comp:163-166 的 debug2 = ray.sky ? 纯蓝 : saturate((1-raw)*200).xxx（display 值）⇒ 白 = raw≤0.995；仅少量蓝斑=raw≥0.998046875。
- 结论：**天空区多数像素 raw 不是 clear 1.0**（落在世界深度带 ≤0.94 附近）：某阶段写了深度，或 CopyDepth 读到的不是本帧值。不是「0.998 猜错」这么简单。
- debug2 不能当数值仪器：① saturate((1−raw)*200) 在 raw≤0.995 全饱和（零分辨率）；② 其颜色照常经 HD::Bloom::World(WorldFrame.cpp:1892) 与 HD::Grade::World(:1893)，两者无 debug bypass；③ 按 display 值写出（不经 pow）。图二不蓝=raw<0.998 + 被后处理变形。

## 3. 已排除 / 待证候选
排除（均 DepthWrite 0）：DNSky:162→:176、DNStars:61、DNPlanet:95→:139、DNClouds:200→:220、DNGlare:3104→:3139/:3141、GetQueryOcclusion:3190→:3207。HD 无 gl_FragDepth；Frame::Open/Close、AO、ContactShadow、GI 的 GxEffects pass 无 depth 附件（Effects.cpp 注释）。
深度视口仅三处改：sky [.9990234375,1]（DayNight.cpp:1882/3133/3225）、horizon [.998046875,.9990234375]（World.cpp:6000）、world [0,.94]（WorldFrame.cpp:1777；CWorld::s_unk_ADEEE4=0.94，World.cpp:171）。Vulkan 忠实 clamp minDepth/maxDepth（CGxDeviceVulkanDraw.cpp:444-453）。
WorldClient 显式 DepthWrite=1 仅 5 处：DetailDoodad.cpp:688、MapObj.cpp:3963（碰撞调试）、SurfaceCover.cpp:1753/1918、World.cpp:4087。
候选（未证实，禁止照此直接改）：
- (a) 世界视口写者：草/DetailDoodad + SurfaceCover（≤0.94）、M2PASS_1 透明模型/天气、CWorldScene::RenderPortalList（World.cpp:4135/4156：identity 投影、clip z=1.0、DepthWrite 1 DepthTest 1 → 视口 0..0.94 下 raw≈0.94；调用 CWorldSceneRender.cpp:325/329；Shadowglen 是否激活未知）。
- (b) 深度生命周期：Frame::Clear() 的 pending clear 在 SetTarget 换目标时被丢弃（Frame.cpp:410-421）；depth 按 extent 复用 slot（Targets.cpp:152-233）；CopyTargetDepth 按 extent 取 depth（Readback.cpp:90-145）→ 旧帧/别的 depth。

## 4. 技术方案（先测后改，每步独立 commit）
T1 可读真值：hdFogDebug 加 5 = raw 16bit 两通道编码（hi=floor(raw*255)/255, lo=fract(raw*255)），不 saturate 不 pow；hdFogInfo 同时打 raw min/max/分位。hdFogDebug!=0 时 HD::Bloom::World / HD::Grade::World 提前 return（仅诊断 bypass，默认 0 不变）。
T2 找写者：WorldFrame.cpp 1791(CWorld::Render 后)/1830/1846/1870/1879(Fog 前) 对天空矩形（图二白区坐标）做分阶段 depth 快照统计（min/max/分位，一行 log）：第一次 raw 从 1.0 掉到 ≤0.995 的阶段即写者所在。若 raw 恰 0.94→portal 列表/远平面；在 (0,.94)→世界几何；等于上一帧→clear 丢失。探针仅 debug 开。
T3 只修被证实的写者：若是某 pass，按原引擎语义恢复其 DepthWrite/DepthTest（RsPush/RsPop），停止写天空；若是 clear 生命周期，修 Clear/SetTarget 的 pending 语义，保证每帧从 1.0 起。之后 sky 判据用引擎波段常量（World.cpp:520 的 0.998046875），且只有 T1/T2 证明天空 raw 已恢复 1.0 或落在 sky 带才保留该式；不得改成 0.94 之类凑数。
T4 不动：r12 sky 分支 sun0/1/2=0、hdGrade strength 1.00 / LUT 8248427、hdSky/hdFog/hdBloom 默认值。改 Fog.comp → glslang 16.6.0 经 Compile.py 重生 Spirv.inc 并核对 kFog* 符号。

## 5. 行为兼容性
- 无功能 AC 变更（r10/r12/r14 PRD 的 AC 不改）；用户可见行为维持 AC-2/3/6/7/8。
- 仅 AR 且 hdFog 开的路径受影响；Lumenveil/原本[Vulkan] 必须逐像素不变。
- 诊断 1..4 的观感会因 bypass 变为 Fog 原输出（仅诊断，默认 0 无影响）。
- 若修的是某 pass 的 depth 写：该 pass 的遮挡可能变化，需 AR 同机位、夜、沙漠三处确认。

## 6. 回归与验证计划
- 静态：`git diff --check`；scope 检查（白名单=§4 files）；`node --test "Tools/__tests__/*.test.mjs"`。
- SPIR-V：`python WoW/Source/WorldClient/HD/Shaders/Compile.py <glslang.exe>` 后比对符号哈希（只允许 Fog 相关变）。
- 构建：`cmake --build out/build/x64-Release --target Wow` → bin/Win/CoA64.exe；记 SHA256/mtime；部署到 D:\Game\ascension-live - 副本\CoA64.exe 后 SHA 与工作区一致，截图须来自该 exe。
- 实机（同机位，默认设置）：top35% 三通道<200、亮度≥245≤2%（太阳盘/HUD 不计）；bottom35% ≥ (39,36,35)；三模式不过曝不全黑无新报错；AR 夜/沙漠不差；p50 劣化≤5%。
- 诊断验收：`hdFogDebug 5` 天空 raw≈1.0 或 ≥.998；`hdFogDebug 2` 天空大面积蓝；用后 `/console hdFogDebug 0` 恢复。
- 度量：`<bundled python> logs/teamflow/tf-mxu89hu3-6x3286/scripts/measure15.py <shot.png>`（numpy；r15 两图用此脚本）。
- 回归底线：r10 AC-2/3（top35 三通道<200 且 ≥245≤2%；bottom35≥修前 90%）；Lumenveil/stock 逐像素一致；AC-9 部署 SHA 可核。

## 7. 风险与回滚
- 风险：找错写者改到别处渲染；快照/读数探针默认关且验后删；诊断 bypass 改诊断观感；Spirv.inc 误生。
- 回滚：探针与修法分 commit；逐 commit revert；回滚后重新部署 r14 exe（SHA b8e5bdd1…）并保留基线图；全程不碰 Config.wtf。
- 硬停止：若 T1 显示 raw=1.0 而 debug2 仍白 → 转查 CopyDepth/采样绑定；若按 T3 修完 top35 仍≥200 → 不得停在阈值/默认值上掩盖，上报未解决。

## 8. 假设与待澄清
- A1 r15 两图为默认设置（无 hd* 覆盖）且 hdFog 开；图二只加了 hdFogDebug 2。不成立则先取 Config.wtf 实值。
- A2 需用户再做 ≤6 步（AC-10 预算）：`/console hdFogDebug 5`→截图→`/console hdFogDebug 0`；不能配合则 T1 改走 hdFogInfo 文本。
- A3 若写者是引擎有意行为（原生天空覆盖世界视口语义）：可选改 sky 判据为带内常量，或加独立「天空未写深度」标记；按 T1/T2 数据选不改画面的那个（默认不改语义）。
