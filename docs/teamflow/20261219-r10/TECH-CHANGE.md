# 技术变更单 · 20261219-r10 · 艾泽拉斯重置版剩余过曝

- 日期：2026-12-19
- 分支：`CoA64`；HEAD `38534ab1e3d95d6fcad150e657aa00b2c0e98687`（本轮未新增 commit）
- 基线：PRD AC-1 的 14:56 整屏截图（sha256 `8d814dd1…d43780eb`，2402×1382，AR 全默认，幽影谷 (45,74)）；已部署/工作区 exe `5A432819…C967A8`（14:46:53）
- **本轮结论（先说清）**：TECH §2 硬门未满足——没有用户 6 步 A/B 表，**未定位根因、未改任何渲染源码、未重生或提交 shader、未实机验证**。本轮交付 = 判定门清单 + 度量脚本 + 可复跑自检 + 本文；**不是修复交付**。
- **QA 返工第 1 轮（§9，15:21–15:25）**：R10-QA-01 复核仍成立（状态事实：缺用户 A/B，非代码缺陷，dev 无代码可修）；R10-QA-02 已修（§6 #1 数字与脚本现输出一致，并把断言加进 `check-r10-baseline-metrics.py` → 8/8）。

## 1. 交付状态

| 项 | 状态 |
|---|---|
| T1 度量脚本 + 基线复算 | 完成：`logs/teamflow/tf-mxu2gcnb-hv2jjz/scripts/r10_shot_metrics.py`（§6 #1 复算） |
| T2 A/B 判定门 | **阻断**：无用户 6 步 A/B 截图/数值表（见 §1.1、`r10-ab-gate-status.md`） |
| T2 单支修复 | 未执行（无被指到的 pass；无源码 diff / commit） |
| T3 自检 + TECH-CHANGE | 完成（本文 + scope/spirv 检查脚本）；构建/静态门见 §6 |
| 根因 / PRD AC-4 | **未达成**：根因未定，A/B 表为空，无修法 diff |
| AC-2/3/6/7/8/9/11 | **未验证**（需修后同机位实机截图与部署核对；本轮未改代码） |
| AC-5 默认值/守卫不变量 | 静态通过：20 个 cvar 默认值、4 个 AR 守卫、调用序未变（§6 #6）；运行态 `hdGradeInfo` 未重测 |

### 1.1 无 A/B 数据的核对（截至 15:16）

- 运行镜像 `C:\Users\yuan\.dsh\teamflow\ws-CustomRacesCoa-8a65672c\runs\tf-mxu2gcnb-hv2jjz.json` mtime 15:08:10，无用户补充/新阶段；
- `C:\Users\yuan\.dsh\attachments\v1\objects` 15:00 之后只有无 `r10-step*` 命名的文件（无本轮步骤截图）；
- `r10-step*` 在 attachments / 游戏目录 / logs 下均无命中；
- 游戏 `WTF\Config.wtf`（15:00:45）无 `hd*` 覆盖行（仅默认配置会话，不能当 A/B）。
- **QA 返工第 1 轮复核（15:23）仍为 0**：运行镜像 `requirementSupplement=null`、`qaReworkRound=1`，无新增用户补充；attachments 最新仍是 15:11:15 的 7 张裁图（480×400 – 1200×600，均非 2402×1382 整屏），`r10-step*` 0 命中；游戏 Logs 最新写入 15:00:48（之后无新会话），无 Screenshots 目录，无游戏进程在跑；Config.wtf 仅有 `hd*Info` 运行输出（`hdGradeInfo` LUT 8248427 100% / strength 1.00、`hdFogInfo` fog 1.00），无 `hdFog/hdSky/hdGrade/hdBloom/hdTerrainLight` 覆盖行。

## 2. A/B 表（TECH §2.1 · 待用户取证）

判读口径（TECH §2.2）：**恢复** = top35 三通道均值至少一项降 ≥20，或 ≥245 占比 ≤10%，且 bottom35 ≥ 基线 90%；**已修** = AC-2 全部阈值。同一机位、14:00–15:00、AR、幽影谷 (45,74)；每步只改一项、立即整屏截图、再还原。

| # | 聊天栏命令（一次一项） | 截图 | 判读（看到什么 → 分支） | 还原 | 结果 |
|---|---|---|---|---|---|
| 1 | `/console cvar hdFog 0` | `r10-step1-hdFog0.png` | 顶不粉白（top35 均值 <200 或 ≥245 <10%）→ **F**；只暗一点仍有 255 白块 → 部分；与基线一致 → Fog 无关 | `/console cvar hdFog 1` | **未取证** |
| 2 | `/console cvar hdSky 0` | `r10-step2-hdSky0.png` | 恢复 → **S**；与基线一致 → HdSky 没参与 | `/console cvar hdSky 1` | **未取证** |
| 3 | `/console cvar hdGradeDebug 1` | `r10-step3-hdGradeDebug1.png` | 左（未分级）正常、右（分级）白 → **G**；左也白 → 上游 F/S/B；左右一样白 → Grade 无贡献 | `/console cvar hdGradeDebug 0` | **未取证** |
| 4 | `/console cvar hdGrade 0` | `r10-step4-hdGrade0.png` | 恢复 → **G**（与 #3 合看） | `/console cvar hdGrade 1` | **未取证** |
| 5 | `/console cvar hdBloom 0` | `r10-step5-hdBloom0.png` | 恢复 → **B**；不变不排除 rays（`hdRays` 仍开） | `/console cvar hdBloom 1` | **未取证** |
| 6 | `/console cvar hdTerrainLight 0` | `r10-step6-hdTerrainLight0.png` | 对照，不应变好；变好 → **T**（回 r6 ambient 路径另查，不顺手修） | `/console cvar hdTerrainLight 1` | **未取证** |
| 7 | 收尾确认回到默认 | `r10-step7-default.png` | 应与基线逐像素一致（动态像素除外）→ A/B 未留状态 | 默认：`hdGrade 1`、`hdGradeDebug 0`、`hdBloom 1`、`hdFog 1`、`hdSky 1`、`hdTerrainLight 1` | **未取证** |

- 若 `/console cvar` 不生效，改用 `/run SetCVar("hdFog",0)` 并在表里注明。
- 第二轮（`hdFogSun/hdFogAmbient/hdFogDebug`、`hdSkyGlow/hdSkyCloudSun`、`hdRays`、LUT 取证等）仅在首轮指到某支后按 TECH §2.1 发起；当前**未触发**。
- 硬门：表中没有任何一格被真实截图/数值指认 → 不改任何渲染代码（T2 已遵守）。

## 3. 根因（文件:行 + 机制）

**未定案。** 按 TECH §2，根因只能来自 §2 的 A/B 结果；当前无任何 pass 被指认。下表只是 TECH §3 的**候选机制**（未验证，不得当结论或据此改代码）：

| 分支 | 候选机制（file:line） | 若被 A/B 指到才执行的单支修法 |
|---|---|---|
| F | `Fog.comp:70` 把天空记作 sky ray；`:97` `D = ray.sky ? c_range.x : min(ray.dist, c_range.x)` 对天空整程 5000m 步进（`HdFog.cpp:236` 装配 `c_range=5000`）；`:148-155` 线性域 `scene*T+L` 及 peak>0.7 的 roll-off 后回 gamma | 天空射线去太阳 in-scatter，或天空不整程 5000m 雾（TECH §3.1） |
| S | `HdSky.cpp:318-324` 装配 `glow=0.35/fade/storm`、`glowHorizon=0.8`、`glowSize=50°`、`cloudSun=1`（`SkyBeginDraw`），HLSL glow 线性插值可把天穹推向太阳色 | 只改 `HdSky.cpp` 常量/参数（不碰 HLSL；TECH §3.2） |
| B | `Bloom.comp:29-33` 在 gamma 帧用 `l > 0.7` 取亮部（阈值/soft knee）；`:62-75` Composite 在 gamma 上 `light+orig*(1-light)` screen 到 1 | 线性化 Bright/RayMask/Composite（TECH §3.4） |
| G | `Grade.comp:34-36` r8 的 `pow(2.2)→Lut→mix(str)→pow(1/2.2)`；`HdGrade.cpp:268-271` LUT 8248427/strength 1 | 先做 LUT/分屏数值取证，只在域换算里改（TECH §3.3） |

### 3.1 离线 LUT 取证（T2 只读数值，**不是 A/B 判定**）

- 解码 `forever_data/grading/8248427.blp` 并按 `Grade.comp` 公式采样：灰阶输入 0.5→0.521、0.6→0.641、0.7→0.768、0.8→0.901、0.9→0.991（高光约 1.10–1.13×，非指数级放大器）；把天空色 (210,175,209) 再喂一次 Grade → (238,191,237)。
- 把 14:56 基线沿 LUT 反演（最大残差 1.3e-4）预测 `hdGrade 0`：top35 ≈ (203.2,164.2,201.8)、≥245 ≈ 15.6%、bottom ≈ (43.3,39.6,38.5)；相对基线降幅 6.5/10.6/6.4（<20），≥245 仍 >10% → 按 TECH §2.2 不满足「恢复」。
- 解读（仅离线假设）：Grade 可能只是最后放大器，主源可能在上游 F/S/B；**不能替代 A/B**。

## 4. 为何 r6 / r8 没解决

- **r6（`f38cb64d`）**：修的是 `HdForever`/`HdTerrain` 的 ambient 带表解析/查找（band 18/19）与 terrain/mapobj 半球环境光；它针对地形环境光路径，没有单变量证据证明它是 AR 整屏过曝的唯一来源。
- **r8（`38534ab1`）**：把 `Grade.comp:34-36` 由「gamma 帧直接采 LUT」改为 `pow(2.2)→Lut→mix→pow(1/2.2)`；TECH §1 记录该线性化已由 r8 QA 真实 Vulkan GPU 对照证明数学正确（strength=0 恒等、alpha 保留），本轮保留不动。但 r8 `TECH-CHANGE` §4.0/§4.1 的逐项 A/B 未实际执行，修的是被猜测的 Grade 域换算。
- 结合 §3.1 离线反演：即使 `hdGrade 0` 也预测 top35 ≈ (203,164,202)、≥245 15.6%，按同一口径不达「恢复」，只改 Grade 域不可能达标；主源应在上游，但**究竟是 F/S/B 哪一支（或其它）仍需用户 A/B 指认**。这是当前「未解决」的解释，不是定案根因。

## 5. diff 范围与 commit

- 工作区跟踪文件 diff：**空**（`git diff --stat` 无输出）；`git status --porcelain --untracked-files=all` 只有 `?? docs/teamflow/20261219-r10/{PRD.md,TECHNICAL.md,meta.json,TECH-CHANGE.md}`。
- 独立 commit sha：**无**（没有 pass 被 A/B 指到；TECH §6 硬门不改代码；host 在验收后统一提交）。HEAD 仍 `38534ab1`，分支 `CoA64`。
- 范围：当前改动 ⊆ `docs/teamflow/20261219-r10/`；F/S/B/G 四支源码文件（`Fog.comp`、`HdSky.cpp`、`Bloom.comp`、`Grade.comp`、`HdFog.cpp`、`HdBloom.cpp`、`HdGrade.cpp`、`Spirv.inc`、`Compile.py`）与 HEAD 逐字节相同，未触碰 `Lumenveil`/`GxEffects`/`WorldFrame.cpp`。
- 可回滚性：无需回滚（无源码改动）。`logs/teamflow/tf-mxu2gcnb-hv2jjz/` 被 `.gitignore:34` 的 `[Ll]ogs/` 忽略，是临时检查脚本区，不进提交。

## 6. T3 自检结果（可复跑）

环境：Windows；Node v22.18.0；Python 3.8.6；glslang 16.6.0（`C:\Users\yuan\AppData\Local\Temp\glslang-16.6.0\bin\glslang.exe`）；VS18 bundled cmake（不在 PATH，用绝对路径）。

| # | 命令（已实际运行） | exit | 结果 |
|---|---|---|---|
| 1 | `python logs/teamflow/tf-mxu2gcnb-hv2jjz/scripts/r10_shot_metrics.py <14:56 基线.png>` | 0 | top35 mean `[210.13,174.98,208.52]`（`r10_shot_metrics.py:210-211` float32 累加，与 PRD AC-1 的 (210,175,209) 一致；float64 旧值 209.51/174.74/207.99 已废弃，见 R10-QA-02）、`top35_hi245=26.465%`、bottom35 `[43.55,39.85,38.82]`、white_blocks 350 块/large 5/最大 163490 px（4.925%，bbox [728,31,1073,614]）。基线口径复算通过 |
| 2 | `python logs/teamflow/tf-mxu2gcnb-hv2jjz/scripts/check-r10-spirv.py <glslang.exe>` | 0 | `R10 SPIRV CHECK PASS`：副本中 Compile.py 全表重生（30 数组）与工作区 `Spirv.inc` **字节一致**，802475 B，sha256 `ea5935de6fb4bf82207f492b7b9ca4b04f91ba1105a363f07dc70a0b9dcb92b5`；工作区文件未被改写（前后 hash 同）。无 shader 改动可重生，本项证明基线自洽 |
| 3 | `& 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' --build out/build/x64-Release --target Wow` | 0 | 仅 `[0/2] Re-checking globbed directories` + `[1/2] GenerateWaystoneVersion.h`，无源码重编译/无重链（符合无源码改动）。`bin/Win/CoA64.exe` 仍 14:46:53、20224512 B、sha256 `5A432819…C967A8`，与部署副本一致 |
| 4 | `node --test "Tools/__tests__/*.test.mjs"` | **1** | 13 tests：**12 pass / 1 fail**。唯一失败 `Tools/__tests__/delivery_contract.test.mjs:34`：`task folders missing artifacts: 20261219-r10/ACCEPTANCE.md, 20261219-r6-azeroth-exposure-hang/PRD.md, 20261219-r8-exposure-residual-fix/PRD.md`。后两项是 HEAD 已有历史缺件（`git ls-tree HEAD <folder>` 只有 ACCEPTANCE/QA-REPORT/TECH-CHANGE/meta，无 PRD.md）；`r10/ACCEPTANCE.md` 是验收阶段产物，dev 规则禁写 QA-REPORT/ACCEPTANCE。comment_budget 4 项、release manifest 等均 pass；无源码/测试逻辑相关新增失败 |
| 5 | `git diff --check`；`git diff --cached --check`；`git diff --stat`；`git status --porcelain --untracked-files=all` | 0 | 空白错误 0；无跟踪修改；仅 `?? docs/teamflow/20261219-r10/` 的文档 |
| 6 | `node logs/teamflow/tf-mxu2gcnb-hv2jjz/scripts/check-r10-scope.mjs` | 0 | `R10 SCOPE CHECK PASS: 7/7`：无跟踪源码改动；未跟踪文件仅在 r10 文档夹；20 个 cvar 默认值全部保持（`hdGrade 1`、`hdGradeStrength 1`、`hdGradeLut 0`、`hdFog 1/3/1/4.75/1`、`hdBloom 1/1/0.7`、`hdRays 1/1`、`hdSky 1/0.35/0.8/50/1/1`、`hdTerrainLight 1`）；4 个 AR 守卫仍在 `HdFog.cpp:329`/`HdSky.cpp:303`/`HdBloom.cpp:238`/`HdGrade.cpp:276`；WorldFrame 调用序 `1879 Fog < 1892 Bloom < 1893 Grade < 1894 Close < 1905 endWorld < 1916 Lumenveil::WorldDone`；未触碰 Lumenveil/GxEffects/WorldFrame/Compile.py |

> 说明：构建命令因 shell PATH 无 `cmake` 首次调用报 `CommandNotFoundException`，改用本机 CMakeCache 记录的 VS18 bundled `cmake.exe` 绝对路径成功；未改任何环境。

## 7. 剩余工作（下一步）

1. **lead 发用户取证**：把 §2 的 6 步聊天栏命令（+收尾默认确认图）发用户，同机位取 `r10-step1..7-*.png`；回传后逐张跑 `r10_shot_metrics.py`（可 `--exclude-hud --sun`），把数值与判读填进 §2 结果列。
2. **重派 T2（拿到表后）**：按 TECH §2.3 只做被指到的一支（F/S/B/G；T 只记录另排；X = 六步全无效 → 不改代码，下一轮扩表查 `Frame::Close` 后路径）。各自独立 commit（host 统一提交）；改 `.comp` 必须用 glslang 16.6.0 重跑 Compile.py/`check-r10-spirv.py` 并 `cmake --build ... --target Wow`，scope 用 `node .../check-r10-scope.mjs <F|S|B|G>` 复查。
3. **QA/验收**：修后做 AC-2/3/6/7/8/9 实机复测并写 QA-REPORT/ACCEPTANCE；届时 `20261219-r10/ACCEPTANCE.md` 补齐会让 §6 #4 的 r10 缺件消失（r6/r8 的 PRD 历史缺件另计）。
4. 若用户无法配合：按 TECH §2/§7 以「未实机验证、未定位根因」收口，不称已修复。

## 8. 本轮产物（T3 只写本文件）

- `docs/teamflow/20261219-r10/TECH-CHANGE.md`（本文）
- `logs/teamflow/tf-mxu2gcnb-hv2jjz/scripts/check-r10-scope.mjs`（T3 新增；可选参数 `F|S|B|G`，无参=硬门未过状态）
- `logs/teamflow/tf-mxu2gcnb-hv2jjz/scripts/check-r10-spirv.py`（T3 新增；副本重生比对）
- 既有：`logs/.../scripts/r10_shot_metrics.py`（T1）、`r10_lut_probe.py` / `r10_grade_inverse_probe.py` / `r10-ab-gate-status.md`（T2）

## 9. QA 返工第 1 轮（dev · 15:21–15:25）

| 缺陷 | 确认结果 | 处置 |
|---|---|---|
| R10-QA-01（P0） | **确认成立（状态事实，非代码缺陷）**：`check-r10-acceptance-gate.py` → exit 1，3 blockers（tracked HD diff 空 / A/B 表 7 行未填 / 无 `--after`）；`git diff HEAD -- WoW/Source/WorldClient/HD` 空；§1.1 复核无新用户取证 | **dev 不能修**：TECH §2 硬门 + PRD AC-4 禁止无 A/B 改渲染代码；须 lead 发用户 6 步截图（§2）后重派 T2。不放宽/不绕过 QA 门禁、不改 cvar 默认、不伪造截图 |
| R10-QA-02（P3） | 确认成立：§6 #1 是 15:17:54 前的 float64 旧值 `[209.51,174.74,207.99]` / `[43.51,39.84,38.81]`；现脚本 float32 输出 `[210.13,174.98,208.52]` / `[43.55,39.85,38.82]` | 已改 §6 #1 与脚本现输出一致 |

- 本轮 dev 无源码改动（`git diff --stat` 空）；仅改本文件（QA-02 数字 + §1.1 复核 + 本节）。
- 复跑：`r10_shot_metrics.py <14:56 基线>` 与 §6 #1 一致；`check-r10-scope.mjs` / `check-r10-baseline-metrics.py` / `check-r10-metrics-cli-qa.py` 通过；`check-r10-acceptance-gate.py` 仍 exit 1（预期：阻断未解）。

## 10. QA 复验第 2 轮后 dev 复核（15:25）

| 缺陷 | 确认结果 | 处置 |
|---|---|---|
| R10-QA-01（P0） | **确认仍成立（状态事实，非代码缺陷）**：`check-r10-acceptance-gate.py` → exit 1，3 blockers；`git diff HEAD -- WoW/Source/WorldClient/HD` 空；复核仍无用户 A/B（run mirror 15:25:12 `qaReworkRound=2`、`requirementSupplement=null`；attachments 最新 15:11:15 的 7 张基线裁图，`r10-step*` 0 命中；无 CoA64 进程；游戏 Logs 止 15:00:48；Config.wtf 15:00:45 无 hd* 覆盖） | **dev 不能修**：TECH §2 硬门 + PRD AC-4 禁止无 A/B 改渲染代码；须 lead 发用户 6 步截图（§2）后重派 T2；不放宽/不绕过 gate，不改 cvar 默认，不伪造截图 |

- 本轮 0 源码改动（`git diff --stat` 空），仅追加本节。
- 复跑：`r10_shot_metrics.py <14:56 基线>` exit 0（top35 `[210.13,174.98,208.52]`、hi245 26.465%、bottom35 `[43.55,39.85,38.82]`、AC-2 三阈值 false）；`check-r10-baseline-metrics.py` 8/8；`check-r10-scope.mjs` 7/7；`check-r10-spirv.py` byte_identical=True；gate exit 1（3 blockers，预期）。
