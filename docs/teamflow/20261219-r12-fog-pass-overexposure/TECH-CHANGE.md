# 技术变更单 · 20261219-r12 · 「艾泽拉斯重置版」天空过曝 → Fog pass

- 需求 req-12 · runId tf-mxu48mrq-yjusqs · tech-driven rework · 分支 CoA64 · 上游 r10（docs/teamflow/20261219-r10/TECH-CHANGE.md §3 F 分支）、r8
- 结论：证据只指向 Fog pass。方案 F1：对天空射线去掉太阳 in-scatter，只留雾的 emissive 环境色；几何雾与 hd* 默认值原样。不改 r6/r8 已落修复。

## 1. 背景与目标（一句）
用户按 r10 §2 实机 A/B 后报告：hdFog 0 天空曝光基本恢复，还原默认即复发 → 只改 Fog pass 的天空射线，使 AR 同机位 top35 三通道均值 <200、≥245 ≤2%，同时几何与 bottom35 不动（≥90%）。

## 2. 证据核对（r10 七图，独立复算与用户数 ±1）
| step | 生效开关 | top35 三通道均值 | ≥245 | bottom35 |
|---:|---|---|---:|---|
| 1 | hdFog 0 | 76.4,46.5,73.7 | 5.2% | 34.4,29.7,29.7 |
| 2 | +hdSky 0 | 77.9,46.5,73.7 | 5.2% | 30.6,25.3,25.9 |
| 3 | +hdGradeDebug 1 | 78.2,46.5,74.8 | 5.2% | 36.1,36.0,28.2 |
| 4 | +hdGrade 0 | 78.4,46.4,74.9 | 5.2% | 30.4,28.2,26.1 |
| 5 | +hdBloom 0 | 78.4,46.3,74.9 | 5.2% | 30.2,28.0,25.9 |
| 6 | +hdTerrainLight 0 | 78.4,46.4,74.9 | 5.2% | 35.7,35.7,27.8 |
| 7 | 全部还原默认 | 214.6,170.8,213.6 | 56.1% | 42.3,35.7,40.7 |

- 读法：2–6 都叠在 hdFog 0 上（未还原），不构成各自单变量；唯一翻转是 step1 vs step7（hdFog 开 → 天空从暗紫翻回过曝）。14:56 基线 (210,175,209)/26.5%/(44,40,39) 与 step7 同量级。
- ⚠ 混杂（必须写进 QA 判读）：step1–6 彼此取景相近（240×138 平均绝对差 1–15），与 step7 差 ~70–76；step1–6 面向树干（背阳），step7 与 14:56 基线面向太阳。七图不是严格同机位单变量 A/B，只能靠「用户现场观察 + step7 还原复发 + 离线复算」三证合一锁定 Fog pass。
- 反例排除：hdFog 0 会把 bottom35 从 (42.3,35.7,40.7) 压到 (34.4,29.7,29.7)（≈81%，低于 AC-3 的 90% 地板）→ hdFog 0 不能当修法（且违反 AC-5）。

## 3. 根因（文件:行 + 机制）
- Fog.comp:70 raw≥0.99999 或 zv≥c_cam.w 标为 ray.sky；:97 对 sky 令 D = c_range.x = 5000（HdFog.cpp:236 装配 {5000,1/5000}）。
- Fog.comp:114-117 x=(tm-start)/5000、ramp=1+strength·x^exponent：s7516 的 layer2（flags11、strength=100、g=.5、intensity=1.413）走到 101×；layer1（flags10、intensity=12、g=0、start=2000）走 2km。
- Fog.comp:91-93 sun0..2 = diffuse^2.2·intensity·lit·Phase(cosSun,g)；:131 S；:134-136 col=emissive+sun·S；:140 L += T·rgb·(1-Ts)/σ；:152-155 Composite 线性→roll-off→gamma。
- 离线复算（真实 hd_forever_fog.txt，setting 7516，t=1792=14:56，cvar 默认）：太阳项占 L 的 94–96%（例 el20/az90：L=.648,.332,.929，sun=.622,.324,.881，emissive 仅 .026,.008,.048）；天顶 gamma 亮度 ~150–220，与 215/171/214、56%≥245 同量级。→ 过曝不在 Grade（r8 已线性化正确），也不是 HdSky/Bloom，而是 Fog 对天空的 sun in-scatter 被 5000m 满程 × strength/far ramp 放大。
- 为何 r6/r8 没解：r6 修 ambient band、r8 只改 Grade 的采样与回编码，二者都不改 Fog 的天空 L。r10 §3 F 分支成立，且 F1 子项（sun 项）是主因。

## 4. 改法（只动 Fog.comp 的 ray.sky 分支）
- Scatter()（Fog.comp:91-94）在 ray.sky 时把三个 sun 项与 useShadow 归零：
  - sun0 = ray.sky ? vec3(0.0) : fog.r[10].rgb * Phase(cosSun, fog.r[10].w);（sun1/sun2 同）
  - useShadow = ray.sky ? vec3(0.0) : vec3(fog.r[11].w, fog.r[16].w, fog.r[21].w);
  → :131 S=1，:134-136 col=emissive；:129 的 SunVisible 因 base*useShadow=0 自动跳过。
- 其余一律不动：D=5000、ramp、fade、density、32 步、Composite(:152-155)、HdFog.cpp 参数装配、cvar 默认、几何/地形/水面射线的逐条指令。
- 必须：python WoW/Source/WorldClient/HD/Shaders/Compile.py <glslang.exe> 用 glslang 16.6.0 重生 Spirv.inc，核对只有 Fog 的 SPIR-V 变；cmake --build out/build/x64-Release --target Wow。注释只写 1 行 why，必要时同步 comment_budget。单个 commit（Fog.comp + Spirv.inc）。
- F1 不达标才降到 F2 备选：Scatter 里 ray.sky 直接 return vec4(0.0,0.0,0.0,1.0)（天空不步进雾，= hdFog 0 只看天 = step1 的 76,46,74）。不得再叠猜改。

## 5. 行为兼容影响
- 仅 AR（Visuals::Current()==AzerothRemastered 且 hdFog 仍默认 1）；Lumenveil / 原本[Vulkan] 不经此分支 → 逐像素同。
- 可见变化：AR 天空/超远裁剪物体不再吃太阳相位的 in-scatter 泛白，回到雾 emissive 本色；几何雾、地平线以下、角色、HUD、夜晚、沙漠不变。sim 预估 F1 top35≈(54,32,67)（step1 hdFog0 为 76,46,74）。
- 无接口/数据/默认值变更，不加 cvar。

## 6. 回归与验证计划（verifyScripts）
- 静态：git diff --check；git diff --stat 只含 Fog.comp + Spirv.inc（+docs）；Compile.py 重跑 hash 一致；cmake --build out/build/x64-Release --target Wow；node --test "Tools/__tests__/*.test.mjs"（不得新增失败，历史缺件不算）；comment budget。
- 数值：python logs/teamflow/tf-mxu48mrq-yjusqs/scripts/r12_shot_metrics.py <shot.png>（本轮 7 图复算一致）。
- 实机（QA，部署 exe 后）：exe = D:\Game\ascension-live - 副本\CoA64.exe，SHA256 = bin/Win/CoA64.exe 且晚于最后改动。幽影谷 (45,74) 面向太阳、默认 cvar，同机位修前/修后各 1 张：
  - AC-2：top35 三通道均值 <200、≥245 ≤2%、无成片 255；AC-3：bottom35 ≥ 修前 90%（step7 口径 ≈(38.1,32.1,36.6)；r10 口径 (39,36,35)）。不得拿 hdFog 0 的 bottom 当参照。
  - 同机位（面向太阳）补拍 1 张 hdFog 0 对照，收口 r10 七图的朝向混杂（hdFog 0 不设为交付标准）。
  - 回归地板：Lumenveil / 原本[Vulkan] 同机位逐像素一致；AR 夜晚/沙漠/转身各 1 张无过曝无全黑；p50 劣化 ≤5%；无新报错。
  - 任一不达 → F1 不成立，走 §4 F2 或带证据回下一轮，不猜改。

## 7. 风险与回滚
- 天空变暗/发灰（F1 ≈54,32,67，比 hdFog0 的 76,46,74 更深）→ QA 判观感不可接受则走 F2；数值仍满足 AC-2。
- ray.sky 含 zv≥c_cam.w 的贴远裁剪几何（远景山脊）→ 其 sun 项同消失；影响限 AR。
- 回滚：git revert 单个 commit → 同 glslang 重跑 Compile.py → 重建；无数据迁移。
- 证据不确定性：若同机位复拍证明 hdFog 不是主因 → 撤回本轮，按 r10 §2 在同一机位重做单变量 A/B。

## 8. 假设与待澄清
- 假设（唯一事实缺口）：r10 七图非同机位；采纳用户现场观察为 hdFog 命中的判据。用户若愿再拍 1 张同朝向 hdFog0/default 对照，可把假设换实证（不改方案）。
- F1 与 F2 都可辩护：选 F1（保留天空雾的散射/地平线衔接，仅去占比 94–96% 的太阳项）；若用户/QA 更偏好「天空与 hdFog0 完全一样」→ 换 F2（单行）。
- 无其他待澄清：默认值不动（AC-5）、只改 AR Fog 路径（AC-6）。
