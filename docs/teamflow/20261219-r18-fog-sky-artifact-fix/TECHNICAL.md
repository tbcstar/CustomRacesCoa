# r18 技术设计 · AR 幽影谷路线 A 过曝修复 + 天空开口深紫碎块同源判定与修复

- 任务夹：`docs/teamflow/20261219-r18-fog-sky-artifact-fix/`（PRD 为本设计唯一需求源；基线 `docs/teamflow/20261219-r16-hd-fog-sky-overexposure/`）
- 机器蓝图 / 状态：`logs/teamflow/tf-mxugv5xl-kectub/blueprint.json`、`logs/teamflow/tf-mxugv5xl-kectub/state/tech.json`
- 分支与基线：`CoA64` @ `0cf025be`（r16 诊断版 exe SHA256 `87E97781…3FEA6B`）。保留未跟踪的 r17/r18 任务夹；不新建分支、不 rewrite 历史、不 `git clean`/`reset --hard`；不动 r16 等历史任务夹；不改 `AGENTS.md`、`docs/teamflow/memory.md`。
- 性质：**只改 shader 内两个算子 + 重生 `Spirv.inc`**，不改 C++、不新增 cvar/模块/资源/pass，不改默认值/阈值/统计口径。证据与验证脚本放 `logs/teamflow/tf-mxugv5xl-kectub/`（staging，不进版本控制）。

## 1. 架构判断

问题完全落在既有 `HD::Fog` 的 compute 链内：`Fog.comp` 的 `Scatter`（太阳 in-scatter 累加）与 `Composite`（色调映射）把远景几何射线推入「逼近 1.0 的肩部」→ 大片 255/≥245 平台；碎块则须先用现有 cvar/探针证明它是不是这两个算子（或 HD::Fog 其它段）的产物。设计不新增架构，只做两件事：

1. **先证后修**（T1，AC-5）：复用既有 `hdFog 0` / `hdFogSun 0` / `hdGrade 0` / `hdGradeDebug 1` / `hdFogDebug 5|2|3|4|1` 与 `hdDepthProbe`/`fog rawInfo`，在同一机位给出「同源 / 不同源 / 未判定」裁决，写在 `logs/teamflow/tf-mxugv5xl-kectub/r18-evidence.md|json`。G1 未过（未判定）则不进入 T2。
2. **最小修改**（T2a/T2b，AC-4）：只在 `WoW/Source/WorldClient/HD/Shaders/Fog.comp:92-152` 的 `sun0/sun1/sun2` 太阳散射项与 `:154-163` 的 `Composite` 内做有界化/色调映射；用 `Compile.py` + glslang 16.6.0 重生 `Spirv.inc`；每个贡献点独立 commit、可单独 revert。

渲染装配顺序（只读，不改）：`WorldFrame.cpp:1889 HD::Fog::World()` → `:1903 HD::Bloom::World()` → `:1904 HD::Grade::World()` → `:1933 if (!HD::Fog::DebugView()) FFX::Finish()`。`HD::Fog::World()` 仅在 `Visuals::Current()==AzerothRemastered && hdFog` 时执行（`HdFog.cpp:471`），`DebugView()` = AR && hdFog && `hdFogDebug != 0`（`:464-466`）。所以：Lumenveil / 原本[Vulkan] 不派发雾 compute（静态上不受影响，仍须 QA 实拍逐像素确认）；`hdFogDebug != 0` 时 Bloom/Grade/FFX 已早退（`HdBloom.cpp:236`、`HdGrade.cpp:277`、`WorldFrame.cpp:1933`），debug 视图的语义不能被本修改破坏。

## 2. 现有渲染链与根因（设计输入）

### 2.1 数据流（file:line）

- `HdFog.cpp:469 World()`：`CurrentForeverFog()`（:209-276）→ `BuildLayers()`（:279-317）打包 `Parameters r[34]+viewport+extra` → `March(FOG_PASS=1) → Blur(2) → Composite(3)` 三 pass；`Single`（FOG_PASS=0）用于 `hdFogDebug` 1/2/4/5（:516-524）。
- 参数：`lit = hdFogSun * .88`（:298）；每层 `b.rgb = diffuse^2.2 * intensity * lit`、`b.w = g`（:309）；`density = hdFogDensity * weight`、`base = hdFogAmbient * .034`（:297,299）；`r[33].z = clamp(sunz*4+.2,0,1)`（:316）。`hdFogSun=0` 时 `sun0/1/2` 必为 0。
- `Fog.comp:64-89 PixelRay`：`ray.sky = ray.raw >= 0.998046875`（:76，**禁改**）；world 几何 raw ≤0.94 带；水面位面覆盖（:84-87）。
- `Fog.comp:92-152 Scatter`：`sun0/1/2 = ray.sky ? 0 : fog.r[10|15|20].rgb * Phase(cosSun, g)`（:98-100）；`Phase` HG（:56-60）在 `g→.95, cosSun→1` 时 →1；每步 `col_i = mix(shadow_i, emissive_i, S_i) + sun_i * S_i`（:141-143）、`rgb = Σ col_i d_i`（:145）、`L += T * rgb * (1−Ts)/max(σ,1e-6)`、`T *= Ts`（:146-148），32 步（:111-150）。**只有 sky 射线把太阳项归零（r12）；远景树/地形射线（raw<0.998）仍吃满太阳 in-scatter**。
- `Fog.comp:154-163 Composite`：`col = max(scene*fogLT.a + fogLT.rgb, 0)`（:159）；`peak = max(col.r, max(col.g, col.b))`；`if (peak > 0.7) col *= (0.7 + 0.3*(1 - exp(-(peak-0.7)/0.3))) / peak`（:161）；`return pow(saturate(col), vec3(1/2.2))`（:162）。
- `Fog.comp:226-241 Blur`：深度感知 9-tap 高斯（`w = kGauss[|i|] * exp(-|ViewDepth(tap)-zc| / (.03*zc+.15))`，:228-232）。`Fog.comp:165-183 FogPixel` debug 分支（1 距离、2 原始深度、3 雾单独、4 太阳阴影、5 raw16 编码 `floor(raw*255)/255, fract(raw*255)`）。

### 2.2 路线 A 根因（r16 实测 + 本设计对算子的解读）

- r16 QA 4 张默认白天图：`top35` 均值 (60.9,91.1,134.7)/(60.3,89.3,132.4)/(58.8,85.2,127.6)/(58.2,83.0,125.2) 均 <200，但**亮度 ≥245 占 10.2/9.8/8.6/8.0%**（限 ≤2%）；`bottom35` 28–34，4/4 低于 90% 线 (30.4,32.4,36.7)；`all255=0%`。真 sky（raw≥0.998）仅 ~1.1%（afterSceneDraw skyFrac .011），`hdFogSun 0` 能还原暗林但 bottom 仅 27（破 AC-3）。
- **机制**：Composite:161 的肩部在 `peak` 超过 0.7（线性域）后把峰值压向渐近线 **1.0**（`0.7+0.3*(1-exp(-x)) → 1.0`，线性 1.0 = 显示 255），且按同一比例缩放三通道。`peak≈1.0` 时输出显示 ≈242，`peak≈1.5` 时 ≈252.5，`peak≈2.0` 时 ≈254.6 → 只要 `col = scene*T + L` 的 peak 被太阳 in-scatter 推高到 1.0–2.0，就落进 ≥245 近乎白的平台，且色相不变（泛粉白/泛蓝白）。不是 r12 的天空分支（sky 太阳项已为 0）：`afterSceneDraw` 后真 sky 只剩 1.1%，亮像素 98.9% 落在**远景几何射线**上——它们经 `Scatter` 累加了 `sun0/1/2`（:98-100,141-147），在 `Composite:161` 被肩部压到接近 1.0。
- **为什么 r6/r8 没解**：r6 修的是 HD ambient band / 深度带（ambient 设置），r8 修的是 `Grade.comp` 的 LUT 采样线性化（`pow(.,2.2)` → Forever LUT 8248427 → strength mix → `pow(.,1/2.2)`）；二者都没动 `Scatter` 的太阳 in-scatter 累加，也没动 `Composite:161` 的 1.0 渐近肩部——白块的源头未触碰（r16 QA 已用 4 张默认图复证）。
- **AC-3 的含义**：bottom35 要在「不整体降曝光」的前提下 ≥ 修前同条件基线 90%（白天 30.4,32.4,36.7；21:40 ≈ 28.8,26.7,28.5）。仅减少太阳 in-scatter 会进一步变暗（`hdFogSun=0` → bottom 27），所以路线 A 的 Composite 色调映射除了「去掉 1.0 渐近肩部」，还必须在同一 tone curve 内**保持/适度提亮暗部与中调**（不得改 `hdGradeStrength`/LUT/曝光 cvar）。是否达标以实拍 `r18_metrics.py` 复算为准，不靠假设。

### 2.3 深紫/近黑碎块：候选机制（**未裁决，AC-5 先证**）

用户 21:40 截图（2394×1358，幽影谷 [44,72]，169 fps）：`top35` (69.2,95.3,132.5)、`≥245`≈0.75%、`bottom35` (32.0,29.7,31.7)；红框 A 最暗 10% 均值 (45.3,56.8,106.5)/最亮 (108.4,252.6,252.9)，红框 B 最暗 (48.2,53.7,107.8)/最亮 (65.3,102.6,170.6)。以下候选都只在 T1 证据裁决后成立，**禁止凭外观定案**：

| 候选 | 机制 / file:line | T1 应看到的判别特征 |
|---|---|---|
| H_same-A 几何 + 太阳散射/Composite | 几何射线 raw<0.998 吃 `sun0/1/2`（Fog.comp:98-101,141-147），在亮青雾背景的深度边缘与周围形成深紫/近黑硬边；`Composite:161` 压缩使邻近亮区饱和 | 碎块像素 raw<0.998；`hdFog 0` 后深紫硬边消失/变回正常几何剪影；`hdFogSun 0` 使掩膜显著改变（≥50% 命中下降或形态改变）；`hdGrade 0` 基本不变 |
| H_same-B HD::Fog 其它段（超出允许面） | sky/emissive 支路 (:104)、深度感知 blur 跨深度边泄漏 (:226-241)、Composite 对 sky 带的作用 | sky 带 raw≥0.998 或深度边缘；`hdFog 0` 后消失；`hdFogSun 0` 不变；`hdFogDebug 3`（雾单独）出现对应暗块 |
| H_diff 远景 M2 树叶/透明材质/排序 | 非 HD::Fog：M2 透明/alpha-test 卡写深度与颜色（需 T1 指到 pass/材质 file:line） | 碎块像素 raw<0.998；`hdFog 0` 后剪影/硬边**仍在且形状不变**；`hdFogSun 0` 与 `hdGrade 0` 不改形状；`hdFogDebug 3` 雾图无对应暗块 |

## 3. 同源判定协议（T1，不改渲染，G1 门禁）

1. **固定条件**：头部记录的修前 exe（`D:\Game\ascension-live - 副本\CoA64.exe` = `bin/Win/CoA64.exe`，SHA256 `87E97781…3FEA6B`），AR 幽影谷 21:40 [44,72] 同机位；记下 `gx.log`/cvar 回显。若无法复现同一机位/时段，如实写「未判定」并给下一步，不猜。
2. **ROI 与掩膜（AC-6 口径，前后同法）**：从用户截图红框标注确定两个归一化矩形，写入 `r18-evidence.json` 的 `rois`；掩膜 `R >= 0.8*G && (R+G+B)/3 < 130`，落在两 ROI 内，并剔除红框标注像素（红色笔画：`R>180 && G<80 && B<80`，按笔画膨胀 1–2px）与 HUD 区域。修前命中数 `N0` 与占比入证据。**不得为凑 ≤10% 而改掩膜阈值**。
3. **静态深度分类**：`/console hdFogDebug 5` 截图按 `Fog.comp:169` 解码：`hi=round(R*255)`、`lo=round(G*255)`、`raw = hi/255 + lo/65025`（debug 视图已绕开 Bloom/Grade/FFX）。对掩膜像素统计 `f_sky = P(raw >= 0.998046875)`；再用 `hdFogDebug 2`（sky=纯蓝 `vec4(0,0,1)`、几何=灰 `saturate((1-raw)*200)`，:173）交叉确认。
4. **单变量 A/B**（同机位、每次只改一项、截后还原；命令走聊天栏 `/console`，≤6 步见 `7.4）：`hdFog 0`、`hdFogSun 0`、`hdGrade 0`、`hdGradeDebug 1`（左原本/右分级，只看对应半屏）、`hdFogDebug 5`、`hdFogDebug 2`；必要时补 `hdFogDebug 3`（雾单独）、`hdFogDebug 4`（雾所见太阳阴影）、`hdFogDebug 1`（距离）。每张与 default 在同一 ROI 比掩膜命中比与形态，记「恢复 / 部分恢复 / 无变化」。
5. **补充取证**：读 `gx.log` 的 `hdDepthProbe`（afterWorld…afterFog 8 tag，`WorldFrame.cpp:1794-1890`）与 `fog … rawInfo`（`HdFog.cpp:407-414`）确认 depth 带；不新增探针/cvar/字段。
6. **裁决规则（写进 `r18-evidence.md`，必须含 file:line + 机制 + A/B 表）**：
   - **同源**：满足 (a) 或 (b) 并被 A/B 交叉支持：(a) 掩膜像素属 sky 带（raw≥0.998）且 `hdFog 0` 后消失/改变，或 `hdFogDebug 3` 在这些像素出现对应暗块（Fog 的 emissive/Composite 造成）；(b) 掩膜像素属几何（raw<0.998），`hdFog 0` 后深紫硬边消失/变回正常几何，且 `hdFogSun 0` 或 `hdGrade 0` 使掩膜显著变化（命中比降 ≥50% 或形态改变），机制可落到 `Scatter` 太阳项/`Composite`。
   - **同源-超允许面**：证据指到 HD::Fog 但不在 `Fog.comp:92-152/154-163`（如 blur :226-241、:104）：仍记同源，但**不得夹带改**；按 AC-7 同规格给独立方案并请 PRD/lead 定范围。
   - **不同源**：掩膜像素 raw<0.998（几何）且 `hdFog 0` 后剪影/硬边仍在、形状不变，`hdFogSun 0` 与 `hdGrade 0` 不改其形状，`hdFogDebug 3` 无对应暗块；并且给出 writer 的 file:line（M2 pass/alpha-test/透明排序等，必要时用现有探针/日志补证）。
   - **未判定**：证据不足或相互矛盾 → 明写「未判定」+ 缺什么 + 下一步；不改渲染、不报已修。
7. **产出**：`logs/teamflow/tf-mxugv5xl-kectub/r18-evidence.md` + `r18-evidence.json`（`rois`、`mask` 统计、`rawDepthClass`、`abMatrix`、`verdict`、`fileLine`、`nextStep`）；截图存 staging，不进版本控制。

## 4. 路线 A 修复设计（T2a / T2b）

### 4.1 修改面白名单 / 不变量（每 commit 由 `check-r18-contract.mjs` 验）

| 允许 | 禁止 |
|---|---|
| `Fog.comp:92-152` 内 `sun0/sun1/sun2` 的定义/使用/累加（太阳 in-scatter 项） | 改 `Fog.comp:76` 的 `0.998046875` 判据、`PixelRay`(:64-89)、`Phase`(:56-60) 函数体、`D`(:104)、blur(:219-241)、debug 编码(:165-183) |
| `Fog.comp:154-163` 内 `Composite` 的色调映射（解码/编码可保留，曲线与 cap 可改） | 改 `HdFog.cpp` cvar 注册/默认值（`hdFog=1`、`hdFogSun=1`、`hdFogDensity=3`、`hdFogAmbient=4.75`、`hdFogShadow=1`、`hdFogDebug=0`、`hdDepthProbe=0`，:454-461）、`RawStats`（:126）、`r[10/15/20]` 打包（:298-309） |
| 新增 `static` 辅助函数只放在这两个区段内（如 `BoundSun`） | 改 `HdGrade`/`Grade.comp`/`HdSky`/`HdBloom`/`WorldFrame.cpp`、LUT 8248427、`hdGradeStrength=1`、统计/遥测口径、新增 cvar/默认关闭开关/pass/纹理 |
| 用 `Compile.py` 重生 `Spirv.inc`（glslang 16.6.0） | 手改 `Spirv.inc`；不动 `docs/teamflow/memory.md`、历史任务夹、`AGENTS.md` |

### 4.2 T2a · Scatter 太阳散射项（独立 commit 1）

- **目标**：给远景几何上的太阳 in-scatter 一个有界、色相保持的峰值，使 `scene*T + L` 的 peak 不再被推到 Composite 的 1.0 渐近平台；同时保留 AR 青蓝雾氛围与 `hdFogSun` 语义（=0 时太阳项仍严格为 0）。
- **做法（推荐实现，常量由 CPU 复算 + 实拍标定；允许等价的有界形式但须落在允许行内）**：在 `Scatter` 内对每层太阳源辐射做线性域色相保持软限幅，再进 `:141-143` 的 `+ sun_i * S_i`：

```glsl
vec3 BoundSun(vec3 s) {              // 线性域：p=0 恒等，p→∞ 渐近 kSun，色相不变
    float p = max(s.r, max(s.g, s.b));
    const float kSun = 0.85;         // 标定：与 T2b 的 cap 联合满足 AC-2/3
    return p > 1e-5 ? s * (kSun * (1.0 - exp(-p / kSun)) / p) : vec3(0.0);
}
vec3 sun0 = ray.sky ? vec3(0.0) : BoundSun(fog.r[10].rgb * Phase(cosSun, fog.r[10].w));
// sun1、sun2 同理，仅替换 :99-100
```

- **契约/边界**：`ray.sky` 仍为 0（:98-100 的 ternary 保留）；`hdFogSun=0` → `fog.r[10|15|20].rgb=0` → `BoundSun(0)=0`，行为与现状一致；`hdFogSun` 0..5 单调有界；`Phase` 函数体不动；`:101 useShadow`、`:141-147` 之外不改；`L` 仍以 vec4(L,T) 返回。
- **标定**：`r18_sim.py` 用 CPU 复算 `BoundSun + Composite` 的单调性/上界（输出显示峰值 <245 的安全线、暗部不降），再以实拍 `r18_metrics.py` 的 `top35/bottom35/≥245` 定常量；取值取满足 AC-2 且尽量保留雾色/层次者。若 T1 裁为同源且机制落在此项，修后 `r18_roi.py` 须过 10% 门。
- **产物**：`Fog.comp`（仅 Scatter 太阳项）+ `Spirv.inc` 重生（仅预期 `kFog*` 变）+ commit 1；附「单独只有 T2a」的数值/截图证据（若可拍）。

### 4.3 T2b · Composite 色调映射（独立 commit 2）

- **目标**：去掉 `:161` 渐近 1.0（显示 255）的肩部，改成**有界、色相保持、单调**的肩部；暗部（≤ knee）保持恒等，必要时在同一 tone curve 内做**色相保持、单调的暗部/中调提亮**以满足 AC-3。
- **肩部（推荐）**：

```glsl
if (peak > knee) {
    float outPeak = knee + (cap - knee) * (1.0 - exp(-(peak - knee) / (cap - knee)));
    col *= outPeak / peak;           // 三通道同比例：色相不变；outPeak→cap < 1
}
// 常量（标定）：knee ∈ [0.55, 0.70]；cap 取线性域使 cap^(1/2.2)*255 < 245（cap < 0.916，实操 0.86–0.90）
```

- **为什么过 AC-2**：该曲线在 `peak=knee` 处 C1 连续（导数 1），`peak→∞` 时显示峰值 = `cap^(1/2.2)*255`（cap=0.86 → ≈239）严格 <245，因此「≥245 占比 ≤2%」由构造成立（除非 Bloom/Grade 之后再抬高，需实拍复核）；scaling 保色相、无通道单独截断 → 无新色边/白块。`c_vp.z > 2.5`（hdFogDebug 3，雾单独）分支与最终 `pow(saturate(col),1/2.2)` 保留。
- **AC-3 的暗部**：肩部对 `peak ≤ knee` 恒等，不得单独压暗；若实拍 `bottom35` 仍低于 90% 线（白天 30.4,32.4,36.7；21:40 ≈28.8,26.7,28.5），**仅在同一 Composite tone curve 内**加一个色相保持的单调增益/曲线（如线性域 exposure 增益 α∈[1.0,1.15] 或 toe 曲线，α 由标定定，不得动 `hdGradeStrength`/LUT/曝光 cvar）。若在允许面内无法同时满足 AC-2/3 且不损雾色，**如实报失败**，不挪阈值。
- **产物**：`Fog.comp`（仅 Composite）+ `Spirv.inc` 重生 + commit 2；证据附 T2a 前后与 T2a+T2b 前后对比（若可拍）。

### 4.4 碎块分支处理（依赖 T1 裁决）

- **同源且机制落在 Scatter 太阳项/Composite**：随 T2a/T2b 一并修；修后同机位/时段用 `r18_roi.py` 验：修后 ROI 掩膜命中 ≤ 修前 `N0` 的 10%，且无新增暗块/黑边/光晕；白天 AC-2 同过。若命中仍 >10%，不得宣称修好，按未解决上报。
- **同源-超允许面（HD::Fog 其它段）**：不夹带改；在 `TECH-CHANGE.md` 记裁决与证据，按 AC-7 同规格出 `ARTIFACT-PLAN.md` 并请 lead 定范围/开新任务。
- **不同源**：路线 A 的 commit **不得**夹带任何压暗/掩盖碎块的非 Fog 改动；交付 `docs/teamflow/20261219-r18-fog-sky-artifact-fix/ARTIFACT-PLAN.md`：根因 file:line 与机制、最小改动点（哪个 pass/材质/alpha/排序）、是否需 shader 重生或涉默认值、验收口径（同机位前后对比 + AC-6 同口径 `r18_roi.py` ≤10% + AC-2）、风险与回归范围、后续任务（backlog 单列）。仅当证据充分、改动小且不触碰 Lumenveil/原本[Vulkan] 时，可另起独立 commit 在本轮按 AC-6 同标准验收；否则本轮以「证据+方案，未修」结案。默认（PRD Q2）：本轮交证据+方案，另开任务。

## 5. 模块边界与接口契约（不改名、不新增模块）

| 模块（蓝图键） | 职责 / 既有契约 | r18 改动 |
|---|---|---|
| `/WoW/Source/WorldClient/HD/Shaders/Fog.comp` | 5 个 compute kernel（FOG_PASS 0 Single / 1 March / 2 Blur / 3 Composite / 4 Probe）；`struct Ray`、`Ray PixelRay(vec2 fullUV, vec2 uv)`、`vec4 Scatter(vec2 vpos, Ray ray)`（rgb=线性 in-scatter，a=T）、`vec3 Composite(vec3 sceneRGB, vec4 fogLT)`、`vec4 FogPixel(vec2 vpos, vec2 fullUV, vec2 uv, vec3 sceneRGB)`、`vec4 Blur(ivec2 pixel, ivec2 step, ivec2 size)` | **唯一产品真源**：仅 Scatter 太阳项 + Composite 两区段 |
| `/WoW/Source/WorldClient/HD/Shaders/Spirv.inc` | 生成物：`static const uint32_t kFogSingle[]/kFogMarch[]/kFogBlur[]/kFogComposite[]/kFogProbe[]` | 由 `Compile.py` 重生，随每个 commit 一同提交 |
| `/WoW/Source/WorldClient/HD/Shaders/Compile.py` | `python Compile.py <glslang.exe>` → 依次编译并重写 `Spirv.inc`（glslang 16.6.0，Vulkan 1.0） | 不改；T2/T3 的命令入口 |
| `/WoW/Source/WorldClient/HD/HdFog.cpp` | `void HD::Fog::RegisterCVars(); void HD::Fog::World(); bool HD::Fog::DebugView(); bool HD::Fog::DepthProbe(const char* tag)`；cvar 默认值 :454-461；参数 `p.r[10/15/20]` :309 | 不改（不改默认值/遥测/探针） |
| `/WoW/Source/WorldClient/HD/HdFog.h` | 上述 4 个静态入口唯一对外契约 | 不改 |
| `/WoW/Source/Ui/WorldFrame.cpp` | 装配顺序 `Fog::World`(:1889) → `Bloom::World`(:1903) → `Grade::World`(:1904) → `FFX::Finish` 守卫(:1933)；8 个 DepthProbe tag(:1794-1890) | 不改 |
| `/WoW/Source/WorldClient/HD/HdGrade.cpp`、`/WoW/Source/WorldClient/HD/Shaders/Grade.comp` | `HD::Grade::World()`；`hdGrade=1`、`hdGradeStrength=1`、`hdGradeDebug=0`（:269-273）；DebugView 早退（:277） | 不改（A/B 用 cvar） |
| `/WoW/Source/WorldClient/HD/HdBloom.cpp` | `HD::Bloom::World()`；DebugView 早退（:236） | 不改 |
| `/logs/teamflow/tf-mxugv5xl-kectub/scripts/r18_metrics.py` | `python r18_metrics.py <shot>... [--baseline-json b.json] [--json out]` → `{top35, ge245, all255, bottom35, pass_ac2, pass_ac3}`；exit 0 全过 | 新建（PRD 口径；参数化尺寸，不硬编码 r16 的 2416×1389） |
| `…/scripts/r18_roi.py` | `python r18_roi.py --before <shot> --after <shot> --rois rois.json [--json out]` → `{beforeHits, afterHits, ratio, newDarkBlocks}`；exit 0 当 after ≤10%·before 且无新增暗块 | 新建 |
| `…/scripts/r18_evidence.py` | `python r18_evidence.py --shots <dir> --gxlog <gx.log> --out r18-evidence.json` → 汇总掩膜/深度分类/A-B 矩阵/裁决定稿 | 新建（T1 产出 evidence.md/json） |
| `…/scripts/check-r18-contract.mjs` / `check-r18-spirv.mjs` / `check-r18-exe.mjs` | 静态契约（修改面/不变量）、Spirv.inc 可重现且仅预期符号变、exe 内嵌 SPIR-V 逐字节与部署 SHA/mtime | 新建（以 r16 归档 check-r16-fix-contract/spirv/exe 为种子） |

## 6. 任务拆解（与 blueprint.tasks 一致）

| 任务 | 修改文件（ownership） | 读取（排序信号） | 验收 / 门禁 |
|---|---|---|---|
| **T1 碎块同源判定 + 根因 A/B（不改渲染）** | `logs/.../scripts/r18_metrics.py`、`r18_roi.py`、`r18_evidence.py`、`r18_sim.py`；`logs/.../r18-evidence.md|json` | PRD、Fog.comp、HdFog.cpp、WorldFrame.cpp、r16 TECH-CHANGE/QA-REPORT | G1：`verdict` ∈ 同源/不同源/未判定；A/B 表 + raw 深度分类 + file:line + 机制；**未过 G1 不得进 T2** |
| **T2a Scatter 太阳项（commit 1）** | `WoW/Source/WorldClient/HD/Shaders/Fog.comp`、`Spirv.inc` | r18-evidence.md/json、Compile.py、HdFog.cpp、PRD | 只动太阳项；`0.998046875`/sky 归零/其它段不变；Spirv.inc 重生 + 删 `HdFog.cpp.obj` 重编；`check-r18-contract/spirv` 过；单独 commit |
| **T2b Composite 色调映射（commit 2）** | `Fog.comp`、`Spirv.inc` | **Fog.comp、Spirv.inc（T2a 产出）**、r18-evidence.md、Compile.py、PRD | 只动 Composite；cap < 0.916、C1 连续、暗部恒等/按需提亮；独立 commit；`check-r18-*` 过 |
| **T3 验证脚本（静态/SPIR-V/exe）** | `logs/.../scripts/check-r18-contract.mjs`、`check-r18-spirv.mjs`、`check-r18-exe.mjs` | Fog.comp、Spirv.inc、HdFog.cpp、Compile.py、r18-evidence.* | 三脚本 exit 0；覆盖白名单 diff、不变量、Spirv 可重现仅预期符号、exe 内嵌与部署 SHA/mtime |
| **T4 交付自检 + TECH-CHANGE（不是 QA）** | `docs/teamflow/20261219-r18-fog-sky-artifact-fix/TECH-CHANGE.md`（不同源时另 `ARTIFACT-PLAN.md`） | 所有上游产出 + PRD | 证据齐全；`git diff --check`、`node --test`、构建、部署、SPIR-V 嵌入、SHA；未验项如实列；**不写 QA-REPORT/ACCEPTANCE** |

依赖链：T1 → T2a → T2b → T3 → T4（T2a/T2b 同写 Fog.comp+Spirv.inc，必须序列，不能并行；T3 的 reads 含两文件故排在 T2b 后）。

## 7. 测试与验证策略

### 7.1 静态 / 构建 / 部署
- `git diff --check`；`node --test "Tools/__tests__/*.test.mjs"`（历史既存 1 fail 不属本轮引入，不得新增 fail）；改注释须同步 `Tools/comment_budget.json`；`git status --porcelain` 只应有本需求源码/shader/任务夹文档（`bin/`、`out/`、`logs/` 不进版本控制）。
- `python WoW/Source/WorldClient/HD/Shaders/Compile.py <glslang-16.6.0.exe>` → 与 HEAD 比较 `Spirv.inc`，仅预期 `kFog*` 数组变（T2a/T2b 各记）；`cmake --build out/build/x64-Release --target Wow`（先删 `HdFog.cpp.obj` 强制重编，r16 教训）→ `bin/Win/CoA64.exe`；拷到 `D:\Game\ascension-live - 副本\CoA64.exe`；记 size/mtime/SHA256，SHA 两端一致且 mtime 晚于最后源码/shader 改动；`check-r18-exe.mjs` 确认 exe 内嵌 5 个 kFog* 数组逐字节 = `Spirv.inc`。

### 7.2 指标门（`r18_metrics.py`，口径与 PRD 逐字一致）
- **统计口径**：截图全宽；顶部与底部各 35% 像素行（含 HUD）；亮度 = RGB 三通道算术平均。AC-2 的「亮度 ≥245 占比」仅在 top35 内按亮度定义；PRD 写「亮度≥245」，r16 脚本用 `max(2)>=245`——本轮统一按 PRD 的「亮度 = 三通道算术平均」为门限，并同时报 `ge245_luma` 与 `ge245_max` 供对照，evidence 记两值；剔除 HUD 与太阳盘本体/紧邻光晕，太阳盘不可见则不扣。**不得挪阈值/口径**。
- **AC-2**：AR 幽影谷 (45,74) 14:00–15:00 同机位整屏默认图：top35 三通道均值 <200；亮度 ≥245 占比 ≤2%；全图无成片 255；天空/远树恢复本色层次（人眼+数值同看）。
- **AC-3**：bottom35 三通道各 ≥ 修前同条件基线 90%：白天 (30.4,32.4,36.7)；21:40 [44,72] ≈ (28.8,26.7,28.5)。不得整体降曝光/亮度，角色/草丛纹理可辨。
- **AC-1 基线**：4 张 r16 默认图 + 21:40 用户图（数值见 PRD `1 与 `2.3；修前 exe SHA/mtime 路径）记入 QA/ACCEPTANCE；脚本与口径存档。
- **AC-6 碎块**：`r18_roi.py` 修前 N0、修后命中 ≤10% N0、无新增暗块/黑边/光晕；两红框 ROI 内无深紫/近黑硬边碎块。

### 7.3 回归（AC-8/9/10/11）
- **AC-8**：`hdGrade` 默认 1；`hdGradeInfo` 见 `LUT 8248427 (100%)`、`strength 1.00`；`hdSky/hdFog/hdBloom` 默认未变；`0.998046875` 与统计口径未动（`check-r18-contract.mjs` 静态 + 实机回显）。
- **AC-9**：同地点/时段/机位，Lumenveil 与原本[Vulkan] 修前/修后逐像素一致（HUD 动像素除外）；AR 不过曝；三模式不全黑、无新报错。静态依据：`HdFog.cpp:471` 只在 AR 执行雾 compute；仍须实拍 diff。
- **AC-10**：AR 夜晚、r6 沙漠、原地转向/相邻场景、21:40 [44,72] 不复发泛白或碎块。
- **AC-11**：同机位 p50 劣化 ≤5%（`WorldPerf.log` 或多次采样）；无新卡顿；`Error.txt`/`gx.log`/`vulkan.log` 无新增崩溃/启动错误。

### 7.4 需要用户配合时的 ≤6 步（AC-13；每步只改一项、可逆、不手改 Config.wtf）
1. `/console hdFog 0` → 截图 → `/console hdFog 1`
2. `/console hdFogSun 0` → 截图 → `/console hdFogSun 1`
3. `/console hdGrade 0` → 截图 → `/console hdGrade 1`
4. `/console hdGradeDebug 1` → 截图 → `/console hdGradeDebug 0`
5. `/console hdFogDebug 5` → 截图（raw16 深度）→ `/console hdFogDebug 0`
6. `/console hdFogDebug 2` → 截图 → `/console hdFogDebug 0`
结束恢复默认：`hdFog 1`、`hdFogSun 1`、`hdGrade 1`、`hdGradeDebug 0`、`hdFogDebug 0`、`hdDepthProbe 0`、`hdBloom 1`、`hdSky 1`、`hdTerrainLight 1`（按当前默认回显）；在回复中写明每步要截的图与判读。

### 7.5 未验即写未验
实机截图依赖用户/QA 环境（本机无登录窗口）；未拍的 AC-2/3/6/9/10/11 必须在 `TECH-CHANGE.md`/最终回复逐条列「未验」并给命令/下一步，不得以静态或模拟代替实机结论。

## 8. 风险、回滚与硬停止

- **R1 证据不足**：未判定 → 不改渲染，交付证据缺口与下一步。**R2 同源但超面**（blur/emissive）→ 不静默扩面，走独立方案。**R3 改观感**：保留青蓝雾色与层次（PRD Q1 默认），前后大范围色调变化先给对比图请用户定。**R4 Spirv.inc 未生效**：删 obj 重编 + exe 内嵌校验。**R5 只验一个机位**：按 `7.3 覆盖。**R6 挪阈值/口径**：`check-r18-contract.mjs` + 人工复核禁止。
- **回滚**：T2a/T2b 各自独立 commit 可单独 revert；回滚后 `Compile.py` 重生并用 HEAD 的 `Spirv.inc` 一致化、重建部署，保留基线图；不动 `Config.wtf`。
- **硬停止**：G1 未判定不改渲染；修后 AC-2/AC-3 未过如实报未解决（不得靠关雾/降 strength/改 LUT/挪阈值）；不同源不得用路线 A 压暗掩盖。

## 9. 验收对照（快速索引）

| AC | 证据 / 判定 |
|---|---|
| AC-1 | r16 4 张默认图 + 21:40 用户图及 `r18_metrics.py` 复算、修前 exe SHA/mtime → QA-REPORT/ACCEPTANCE |
| AC-2 / AC-3 | 修后默认同机位截图 → `r18_metrics.py`（top35<200、≥245≤2%、all255、bottom35≥90% 线） |
| AC-4 | `TECH-CHANGE.md` 根因 file:line + A/B 表 + r6/r8 说明；`git show <commit>` 两份独立改动与各自证据 |
| AC-5 | `r18-evidence.md/json` 裁决 + 掩膜/深度分类/A-B 矩阵 + file:line + 机制，且**早于**渲染改动 |
| AC-6 | 同源：`r18_roi.py` 命中 ≤10% N0 + 无新增暗块/光晕 + AC-2 同过 |
| AC-7 | 不同源：`ARTIFACT-PLAN.md`（根因/最小改动点/是否重生 shader 或涉默认值/验收口径/风险/后续任务），路线 A commit 不夹带 |
| AC-8 | `check-r18-contract.mjs` + 实机 `hdGradeInfo` 回显（LUT 8248427 / strength 1.00） |
| AC-9 / AC-10 / AC-11 | 三模式逐像素 diff；夜/沙漠/转向；p50 与日志（QA 实拍） |
| AC-12 | `check-r18-exe.mjs`：deploy SHA = workspace SHA、mtime 晚于最后改动、exe 内嵌 SPIR-V |
| AC-13 / AC-14 | `7.4` 的 ≤6 步与中文最终回复（根因/改动/为何 r6/r8 未解/前后对比/碎块结论与处理/明确回答 A 路线能否解决/已验未验） |
