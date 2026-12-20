# 技术变更单 · r23 HD 天空碎块返工 + hdFogFast 收敛

- 需求 req-23 · runId tf-mxw3qexh-bekvok · 分支 CoA64 · 基线 `9b4abd9a`（r22）。
- 基线依赖：`docs/teamflow/20261220-r22-hd-sky-fragment-perf`（TECH-CHANGE §4.2/§4.3、TECHNICAL §1–2、ACCEPTANCE §7）。
- 取代：r22 §4.2「顶点色主修 + hdSkyFix 0 回旧路径」、§4.3「hdFogFast 默认 1」、§6.2 V5（hdSkyFix 0 复现即因果）；不改写 r18–r22 任何 PRD/AC。r18 BoundSun/C1、r19 阶段顺序、r20 `hdPostfxFogRef` 默认 "0" 与位语义、r21 斗篷全部保持。

## 1. 背景与目标（一句话）
r22 实机验收不通过：默认图干净但切过 cvar 后碎块不消，ref 2 / hdSkyFix 0 仍暴露碎块，且 hdFogFast 无量化帧收益；本单复核根因假设，把默认、ref 2、hdSkyFix 0 三态都修到稳定无碎块，并对 hdFogFast 做出有量测的保留/撤回裁决。

## 2. 复核结论（静态，不等于实机结论）
- **r22 的因果证据不成立**：图 3（`hdSkyFix 0`）时 ref 仍为 2；图 2/3/4 在碎块框内互差 0.06–0.55（同状态）→ fix 0/1 无可见差别。r22 主修「顶点色插值」未被证明是根因。
- **cvar 读路径无缓存**：HdSky.cpp:336 每帧读 `s_fix`；HdFog.cpp:517-518 / :283-285 每帧读 `s_ref`/`s_fast` 并写 `flags.x/y`。纯「切回不生效」可能低，但须用日志证实。
- **ref 0/2 对天空应一致**：`hdFogFast 1` 在 Scatter 与 Composite 双向直通天空（Fog.comp:108/:181），ref 位不影响已直通的天空；图 1 与图 2 却不同 → 不是 ref 位，指向就绪态/时间或 cvar 实际值未如预期。
- 候选根因（T1 判）：R1 就绪态（HdSky 异步编译，就绪前画 Blizzard 天空，HdSky.cpp:225-248，图 1 可能「还没出现」）；R2 主修未生效（`c_fix` 常量/重译的 SkyPS 模块未进实际绘制；须 `install_hd_shaders.py --client`）；R3 主修覆盖不全（只改 SkyPS RGB，仍保留 `i.col.a` :110、CloudPS 的 `i.col.rgb`+alpha :125-137、glow 硬边 `saturate(i.dir.w*50)` :104、雾的 `ray.sky` 分类 Fog.comp:81）；R4 暴露通道（`hdFogFast 1` 使天空不过雾、raw 天空碎块露出；fast 0 用雾盖住，图 8；r21 默认干净只因雾压暗）。
- **性能口径不成立**：HUD 170 vs 170、FrameBudget total 5.9–7.1 ms 恒定、fog 0.000 说明 `FrameBudget::Fog` 是 CPU scope（异步 compute 不计 GPU 时间）；170 可能受帧率上限。既不能判「无收益」，也不能据此默认开。

## 3. 影响范围（白名单，超出即拒）
| 文件 | 允许改动 |
|---|---|
| `WoW/Source/WorldClient/HD/HdSky.cpp/.h` | 天空/云逐像素重建、诊断日志与临时 `hdSkyDiag`；删除 `hdSkyFix` 与 `c_fix` 旧路径门 |
| `.../HD/HdFog.cpp/.h`、`HD/Shaders/Fog.comp`、`HD/Shaders/Spirv.inc` | 仅 T1 证实分类/雾路径问题的天空判据；F1/F2 保留或撤回；Spirv 同步重编 |
| `WoW/Source/WorldClient/DayNight.cpp`、`DayNightRender.cpp`、`World.cpp` | 仅 T1 证实云/天空深度带写者缺口时 |
| `Tools/__tests__/r23_*.test.mjs`、`Tools/__tests__/r22_sky_contract.test.mjs`、`Tools/comment_budget.json` | r23 契约测试；r22 测试仅改被本单取代的断言与白名单 |
| `docs/teamflow/20261221-r23-hd-sky-fogfast-rework/**`、`docs/teamflow/memory.md` | 本需求产物与记忆 |
禁区：HdStages 编排、r18 BoundSun/C1 数值、r20 位语义与默认 0、r21 斗篷、第三方/MPQ/M2/BLP、部署件 `CoA64.exe`（A69803D2…51C）。

## 4. 技术方案
### 4.1 T1 定因门（已有证据复核见 §2；dev 补诊断）
- dev 必加：`SkyBeginDraw` / `HdFog::World` 在 `s_fix`/`s_ref`/`s_fast` 值变化或就绪态变化时写 `gx.log` 一行（含 cvar 值、hdSkyInfo 就绪态、所用 SkyPS 模块指纹），使「改了没生效」可判。
- dev 可选：临时 `hdSkyDiag`（bit1=天空 alpha 强制 1，bit2=不画云层，bit4=不画天穹）；T2 后删除或改为安全值。
- 用户实机判别（同机位 08:40、2402×1375、不重启；每步等 3 s 再截，≤6 步）：① 进图等 `hdSkyInfo` 显示 compiled 拍 D0，30 s 不操作拍 D1（D1≠D0⇒R1/时间态）；② `hdFogFast 0`→D2，回 1→D3（D2 碎块被雾盖⇒R4；D3≠D0⇒切换残留）；③ `hdSkyFix 0`→D4，回 1→D5（D4 与 D0 同有碎块⇒R2/R3）；④ `hdPostfxFogRef 2`→D6，回 0→D7（fast=1 时 D6≠D0⇒违背双向直通，查日志 flags.x）；⑤ 按需 `hdSkyDiag 1/2/4` 各一张（碎块随哪项消失⇒该发射源）。
- 收尾全部回默认；D0–D7、gx.log、hdSkyInfo 文本入任务夹；「根因=…」一行写 TECHNICAL。未取得判别证据前不得宣称根因成立。

### 4.2 T2 天空修复（硬约束：默认 / ref 2 / hdSkyFix 0 三态都无碎块）
- **删除 `hdSkyFix` 及 `c_fix` 旧顶点色分支**（`hdSkyFix 0` 不得再能切回坏路径；cvar 不再注册，Config.wtf 旧值无效果）。r23 后 HD 天空只走修好的路径。
- 按 T1 命中项只落一处主修：R1→首次绘制前确保 SkyPS 编译/翻译就绪，消除「先 Blizzard 后 HD」抖动；R2→核对 c_fix 常量上传与新 SkyPS 模块重译（记 4 模块 SHA256）；R3→把命中的发射源（SkyPS alpha / CloudPS 顶点色与 alpha / glow）改逐像素连续求值，保留原混合与 Forever 语义；分类→`ray.sky` 与天空 pass 深度带/显式标记同源统一。
- 观感边界：不得靠 Composite/ambient 压暗或回退 BoundSun/C1 来遮；曝光用 r18 阈值兜底。

### 4.3 hdFogFast 性能裁决（先测后留）
- 口径：必须关 vsync/帧率上限，同 exe `hdFogFast 1` vs `0` 交替 A/B×3 轮×60 s（同机位/2402×1375/同设置），PresentMon 或 CapFrameX CSV 取 GPU 时间与帧时间 p50/p99，附 HUD FPS 截图；CSV 路径+SHA256 入任务夹。
- 通过线：GPU 时间 p50 改善 ≥3% 且帧时间 p50 改善 ≥2%，3 轮对里 ≥2 轮成立且 p99 不劣化 → 保留 `hdFogFast` 默认 "1"；否则**撤回 F1/F2 并删除 `hdFogFast`**（回 32 步雾，不留只改画面不加帧数的 cvar）。只过 F2（无观感变化）则仅留 F2，同线通过才默认开；未过即删。
- 无论去留，默认与 ref 2 都不得暴露碎块；若撤回 F1，默认回到天空过雾的 r21 观感，仍须过 §6 画质闸。

## 5. 行为兼容性（用户可见变化显式写）
- `hdSkyFix` 被删除（cvar 消失）；HD 天空恒走修好的路径。`hdPostfxFogRef` 默认 "0"、位语义不变，ref 2 也应无碎块。
- `hdFogFast` 过性能闸→保留默认 1（天空直通观感保留）；不过→撤回并删 cvar，默认回 r21 天空过雾观感。
- 非 HD、`hdSky 0`、`hdFog 0` 引擎原生路径不改；r18/r19/r20/r21 行为与数值不回退。

## 6. 回归与验证计划（未回填一律写「待人工实机验证」）
- 机器门：`cmake --build out/build/x64-Release --target Wow`；`node --test "Tools/__tests__/*.test.mjs"` 无新增红（r22 白名单/旧断言按本单更新）；`node Tools/comment_budget.mjs`；`Tools\coa\check.bat` 不新增既有红（DxvkTest.cpp:92、StreamlineTest.cpp:111）；改 Fog.comp 须 `Compile.py <glslang>` 重生 Spirv.inc 并删 HdFog.cpp.obj 重建；改 HdSky HLSL 须 `install_hd_shaders.py --client` 并记模块 SHA256；`node docs/teamflow/20261221-r23-hd-sky-fogfast-rework/scripts/check-r23-contract.mjs`；`git diff --check`。
- 画质闸：V0 默认进图后等 60 s 仍无碎块；V1 ref 2 无碎块（≤r18 N0 11201 的 10%、newDarkBlocks=0）；V2 `hdSkyFix` 已删，原命令不再改变画面/不暴露碎块；V3 `hdFog 0` 去雾无暗斑；V4 `hdSky 0/2`、非 HD 与 r21 无可归因差异；V5 曝光阈值 top35<200、≥245≤2%、bottom35≥基线 90%（30.4/32.4/36.7）。
- 性能闸：§4.3 CSV+截图+日志哈希；Error.txt / gx.log / vulkan.log 无新错。

## 7. 风险与回滚
- 删 `hdSkyFix` 后无运行期 A/B：以 r22 基线 exe/截图对照；新修法引入观感回归则整单 `git revert` 回 `9b4abd9a`。
- 逐像素重建改变天空色相/亮度：V5 阈值 + V4 对照兜底，不回退 r18 数值；云/alpha 改动须保 Forever 混合，V4 看云与天气。
- 性能测量受帧率上限/后台负载污染：先确认无上限并复跑；未过即撤回 cvar。
- 部署件 `CoA64.exe`（A69803D2…51C）全程不碰；验收副本另记 SHA256/mtime；回滚不依赖运行期 cvar。

## 8. 假设与待澄清
- A1 由用户「hdSkyFix 0 也不得暴露碎块」推出删除 `hdSkyFix`；若用户要保留 A/B，只能保留不改变正确性的安全变体（另定）。
- A2 性能线（GPU p50 −3% 且帧 p50 +2%）为 tech 建议；用户若只要求「能测到」，以实测正收益且可复现为准。
- A3 若 T1 推翻 r22 主修（R3/R4 命中）：主修改为对应发射源/分类；r22 的 SkyPS 逐像素重建可保留为修复的一部分。
- A4 T1 诊断需用户实机执行；dev 期间可先落 R2/R3 的候选修复，但未取得判别证据前根因一律写「待人工实机验证」。
