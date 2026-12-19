# r18 · 幽影谷雾天空过曝与深紫碎块修复 · QA-REPORT（复验 round 3）

## 0. 结论

**不可验收（QA FAIL）**。dev round 3 未产生任何产品改动（`git diff` 空，HEAD 仍 `5ab079eb`；kSkySun 1.0 / kLift .8 / kSun 3.0 试验全回退，未提交），仅重建部署了同内容的 exe。本轮重跑全部 checker 结果与 round 2 一致：静态契约 47/47、SPIR-V 11/11、exe 9/9、CPU 曲线 PASS、T1 证据复算同源；**唯一 OPEN 缺陷 R18-QA-01（P0，AC-6 深紫碎块）仍未闭合**——`fix6-rot8` ROI 门 exit 1（28816/11201，ratio 2.5726，newDarkBlocks 8），round-1 原命令 exit 1（11895/11201，ratio 1.0620，newDarkBlocks 1），同视角 N0 10919/11201 仍暗（sky 8609/8802）。round-2 已关闭的 R18-QA-02（AC-2 白天过曝）、R18-QA-03（AC-4 双 commit）保持关闭。AC-3 同机位 BLOCKED；AC-9/10/11/13 未验。

## 1. 范围与环境

- 依据：`docs/teamflow/20261219-r18-fog-sky-artifact-fix/{PRD.md,TECHNICAL.md,TECH-CHANGE.md,ARTIFACT-PLAN.md,QA-REPORT.md}`、`logs/teamflow/tf-mxugv5xl-kectub/r18-dev-fix-round3.md`。
- 代码：分支 CoA64，HEAD `5ab079eb`（`b075fc1d` T2a、`5ab079eb` T2b）。`git diff --stat` 空；`git status --porcelain` 仅 `?? docs/teamflow/20261219-r17-fog-scatter-tonemap-fix/`、`?? docs/teamflow/20261219-r18-fog-sky-artifact-fix/`；`git diff --check` exit 0。
- 本轮 exe：dev round 3 回退后重建部署；workspace=`deploy`，20430848 B，SHA256 `286D6FFDE60DA8EBA113937D0124B562285BEE0329D5C9C8909449652219D843`，mtime 2026-12-20 00:04:58，晚于 Fog.comp 00:04:14 / Spirv.inc 00:04:19 / Compile.py；`check-r18-exe` 9/9。`Spirv.inc` sha256 `B2D767EE3CE13FB8E3BBF14AC9D945C413BB4D7CCDA2D6C030EFDC2B06EE049D` 与 round 2 实机测试时逐字节相同（Fog.comp 与 HEAD 同）。
- 环境状态：游戏未运行；`WTF/Config.wtf` 无 `hdTime` 行（默认；dev 笔记称残留 21.667，实测文件无该行）；无 Error.txt 新条目/崩溃记录（本轮未起游戏）。
- 工具：bundled python `C:/Users/yuan/.dsh/dsh-runtimes/dsh-primary-runtime/dependencies/python/python.exe`；glslang 16.6.0 `C:/Users/yuan/AppData/Local/Temp/glslang-16.6.0/bin/glslang.exe`。
- 本轮证据：`logs/teamflow/tf-mxugv5xl-kectub/qa3-evidence.json`（证据复算输出）；实机截图沿用 round 2 的 `shots/qa2-*.png`（同一 shader sha）。

## 2. 验收项结果

| AC | 结果 | 依据 |
|---|---|---|
| AC-1 | PASS | round-1 复算 21:40 用户图：top35 [68.65,94.83,132.08]、ge245_luma 0.636%、bottom35 [32.23,29.86,31.83]；本轮未变。 |
| AC-2 | PASS（round-2 实机 [44,68]） | 实机 hdTime 14.5 `qa2-day145.png` 本轮复算一致：top35 [80.78,53.47,74.33]<200；ge245_luma 0.072%、ge245_max 0.241% 均 ≤2%；all255 0.1254%、largest255Block 63<400。本轮未改 shader，沿用；非原 (45,74) 机位（见 §7）。 |
| AC-3 | BLOCKED（同机位不可复现） | hdTime 21.667：bottom35 [28.95,34.07,25.64] 对夜线 [28.85,32.66,27.41]（蓝 25.64<27.41）；hdTime 14.5：bottom35 [35.17,35.68,28.82] 对白天线 [30.4,32.4,36.7]（蓝 28.82<36.7）。机位 [44,68] 与基线不同，不判缺陷。 |
| AC-4 | PASS | 根因 file:line、A/B 矩阵、r6/r8 说明在 TECH-CHANGE；`b075fc1d` / `5ab079eb` 两 commit 各自仅 Fog.comp+Spirv.inc；contract 47/47 含 split 门。 |
| AC-5 | PASS（复算一致） | `r18_evidence.py` 重跑 exit 0：verdict=同源，N0=11201，sky-band 0.7858，debug3 0.9646（输出到 qa3-evidence.json）。 |
| AC-6 | **FAIL** | 见 §5 R18-QA-01；fix6-rot8 ROI exit 1（ratio 2.5726，newDarkBlocks 8）；round-1 原命令 exit 1（ratio 1.0620，newDarkBlocks 1）；`r18_qa01_probe.py`：同视角 N0 仍暗 10919/11201（sky 8609/8802，geom 2310/2399）。 |
| AC-7 | N/A | AC-5 判同源。 |
| AC-8 | PASS | contract 47/47（只 Fog.comp 允许区段 + Spirv.inc；0.998046875/L76、debug、blur、cvar 默认、RawStats、HdGrade/Grade.comp 未动）；round-2 实机回显 LUT 8248427 100%、strength 1.00、hdFog 1.00。 |
| AC-9 | BLOCKED 未验 | 三模式逐像素对比未做。 |
| AC-10 | BLOCKED 部分 | 夜间 + 14.5/21.667 两条件与转向 rot1–5；未验沙漠/相邻场景。 |
| AC-11 | BLOCKED 未验 | 无修前/修后 p50 基线；round-2 仅 HUD 168–170 fps 参考。本轮未起游戏。 |
| AC-12 | PASS | check-r18-exe 9/9：workspace=deploy SHA `286D6FFD…19D843`、mtime 00:04:58 晚于源、5 个 kFog 数组内嵌一致。 |
| AC-13 | BLOCKED 未验 | 未核对 ≤6 步用户配合脚本。 |
| AC-14 | N/A | 验收阶段未进行。 |

## 3. 本轮（round 3）复验执行记录

| 检查 | 命令（cwd=产品根） | 退出码 | 结果 |
|---|---|---|---|
| 静态契约 | `node logs/teamflow/tf-mxugv5xl-kectub/scripts/check-r18-contract.mjs` | 0 | 47 passed / 0 failed |
| SPIR-V 可重现 | `node .../check-r18-spirv.mjs C:/Users/yuan/AppData/Local/Temp/glslang-16.6.0/bin/glslang.exe` | 0 | 11 passed / 0 failed；sha B2D767EE…049D 前后一致；仅 kFogSingle/March/Composite 变 |
| exe 内嵌 | `node .../check-r18-exe.mjs` | 0 | 9 passed / 0 failed；SHA 286D6FFD…19D843 |
| CPU 曲线 | bundled python `.../r18_sim.py` | 0 | PASS：exposure .75、kSkySun .35、kLift .45、knee .40、cap .50；显示峰值 186.08<245 |
| T1 证据 | bundled python `.../r18_evidence.py --shots .../shots --gxlog "D:/Game/ascension-live - 副本/Logs/gx.log" --out .../qa3-evidence.json` | 0 | verdict=同源 N0=11201 f_sky=0.7858 debug3=0.9646 |
| 缺陷门（round-2 原命令） | bundled python `.../r18_roi.py --before .../shots/ab-default.png --after .../shots/fix6-rot8.png --rois .../r18-rois.json` | 1 | beforeHits 11201，afterHits 28816，ratio 2.5726，newDarkBlocks 8 → FAIL |
| 缺陷门（round-1 原命令） | bundled python `.../r18_roi.py --before .../shots/ab-default.png --after .../shots/t2b-world.png --rois .../r18-rois.json` | 1 | beforeHits 11201，afterHits 11895，ratio 1.0620，newDarkBlocks 1 → FAIL |
| 暗块定位 | bundled python `.../r18_qa01_probe.py` | 0 | N0 仍暗 10919/11201；sky 8609/8802，geom 2310/2399；new dark 976（sky 491/geom 485） |
| dev 白天图 | bundled python `.../r18_metrics.py .../shots/fix6-day.png --condition day` | 0 | PASS：top35 154.27/106.83/152.22，ge245_luma .074%，ge245_max 6.543%，all255 .0775%，largest255 89 |
| dev 夜图 | bundled python `.../r18_metrics.py .../shots/fix6-night.png --baseline-json .../r18-baseline-2140.json` | 0 | PASS：top35 50.23/70.25/104.63，bottom35 33.28/34.79/29.92，ge245_luma .073%，ge245_max 2.378% |
| round-2 实机 3 图复算 | `r18_metrics.py shots/qa2-{day145,hdtime2167,default-night}.png …` | 1×3 | 与 round-2 数值一致；pass_ac2=True，pass_ac3=False（异机位） |
| 仓库测试 | `node --test "Tools/__tests__/*.test.mjs"` | 1 | 12 pass / 1 fail：`delivery_contract.test.mjs:47`（既有文档完备性，与本 diff 无关） |
| whitespace | `git diff --check` | 0 | — |

## 4. 缺陷复验对照表（非当前缺陷表）

| 编号 | round-2 级 | 功能模块 | round-3 复验状态 | 证据 |
|---|---|---|---|---|
| R18-QA-01 | P0 | HD::Fog · 碎块（AC-6） | **仍 OPEN（无产品改动）** | fix6-rot8 ROI exit 1：28816/11201，ratio 2.5726，newDarkBlocks 8；round-1 原命令 exit 1：11895，ratio 1.0620，newDarkBlocks 1；同视角 N0 10919/11201 仍暗（sky 8609/8802）。 |
| R18-QA-02 | P0 | HD::Fog · 白天过曝（AC-2） | 已关闭（round 2），本轮复算 | qa2-day145 指标重算一致：ge245_luma .072%、ge245_max .241%、largest255Block 63；fix6-day PASS。 |
| R18-QA-03 | P1 | 流程/版本控制 · AC-4 | 已关闭（round 2），本轮复算 | HEAD 5ab079eb；两 commit 各自仅 Fog.comp+Spirv.inc；contract 47/47。 |

## 5. 缺陷表（仍 OPEN）

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
|---|---|---|---|---|---|---|---|---|
| R18-QA-01 | P0 | HD::Fog · 碎块（AC-6） | 部署 exe（HEAD 5ab079eb，SHA 286D6FFD…）→ AR 幽影谷 `/console hdTime 21.667` → 面向雾开口（dev 同 shader fix6-rot8；QA round-2 实机 [44,68] 转向 rot3）→ 跑 r18_roi.py 对比 ab-default | AC-6：afterHits≤N0 的 10%（≤1120）且 newDarkBlocks=0；两 ROI 无深紫/近黑硬边碎块，修前命中 ≤10% 且无新暗块/光晕 | exit 1：beforeHits 11201、afterHits 28816、ratio 2.5726、newDarkBlocks 8；round-1 原命令复跑 exit 1：11895、ratio 1.0620、newDarkBlocks 1；同视角 N0 仍暗 10919/11201（sky 8609/8802） | AC-6（AC-5 同源） | `C:/Users/yuan/.dsh/dsh-runtimes/dsh-primary-runtime/dependencies/python/python.exe logs/teamflow/tf-mxugv5xl-kectub/scripts/r18_roi.py --before logs/teamflow/tf-mxugv5xl-kectub/shots/ab-default.png --after logs/teamflow/tf-mxugv5xl-kectub/shots/fix6-rot8.png --rois logs/teamflow/tf-mxugv5xl-kectub/r18-rois.json` | exit 0：beforeHits=11201，afterHits≤1120，ratio≤0.10，newDarkBlocks=0，且提供可复现同机位修前/修后截图对 |

**说明**：AC-3 在本轮机位字面不达线但机位与基线不同，列 BLOCKED 不冒充缺陷（§7）。

## 6. 架构 / 接口一致性（轻量）

- **蓝图符合性 PASS**：改动只在 `Fog.comp` 的 Scatter（BoundSun 92-96；kSkySun/kLift/sunGain；sun0/1/2 104-106）与 Composite（exposure .75、kKnee .40、kCap .50）区段；未改 C++/cvar/新 pass/新资源；`Spirv.inc` 经 glslang 16.6.0 重生且 exe 内嵌 5 个 kFog 数组一致；debug3 仍走同一 pow(saturate) 返回路径。
- **接口一致性 PASS**：`BoundSun` 单处定义 3 处调用；`kKnee/kCap/kSkySun/kLift` 各单点出现；Scatter/Composite 签名与调用点未变（无跨 C++ 接口改动）；contract 47/47、spirv 11/11、exe 9/9 交叉验证。
- **无重复实现**：无第二套 tone 曲线/BoundSun 拷贝；blur/probe 数组未变。
- **P3 观察（偏差，不阻断）**：r18 原技术约定「sky 零太阳」被 round-2 修复改为 sky 取有界太阳 lobe 的 kSkySun=.35 + 阴影侧 kLift=.45；`check-r18-contract.mjs` 已同步放行。仍在 PRD 允许的 Scatter/Composite 区段内且有 round-1 AC-6 驱动；建议 T4/TECH 更新 `TECHNICAL.md` 的 invariant 表述。
- **§0d 工艺**：纯渲染修复，无新增可见 UI 元件，不另列 P3 视觉观察。

## 7. 未验 / 阻塞与人工补测清单

- **同机位限制**：登录落点 [44,68]，PRD 的 [44,72]/[45,74] 与 dev 的 [45,71] 均无法复原（每次重登坐标漂移 1 格且朝向不同）。AC-3、以及与 round-1 修前图的严格同机位对比均因此 BLOCKED。
- **人工补测**：① 在 PRD 的 (45,74) 14:00–15:00 同机位复拍并跑 `r18_metrics.py --condition day`，同时核 AC-3 白天线；② AC-9 三模式（Lumenveil、原本 [Vulkan]、AR）同机位截图逐像素对比；③ AC-10 沙漠/相邻场景/原地转向/夜晚；④ AC-11 用 PresentMon 或 WorldPerf.log 修前/修后各 ≥300 采样比 p50（≤5%）；⑤ AC-13 ≤6 步用户配合脚本核对。均为环境/实机限制，非已判缺陷。
- **dev round 3 遗留信息**：dev 在 HEAD 上实测放大 kSkySun 1.0 / kLift .8 / kSun 3.0 仍无法消除 sky-band 暗块（yaw sweep dark-sky 34–100%），需在 Scatter 内加逐层 debug 输出定位「同方向 sky 远暗于 geometry」的根因；这些试验均未提交、已回退。

## 8. 结论

**不可验收**。dev round 3 只做了回退，没有产品修复；R18-QA-01（P0，AC-6）仍未闭合（两项 ROI 门 exit 1、同视角 N0 10919/11201 仍暗，sky 8609/8802）。dev 自己测出加大 kSkySun/kLift/kSun 也清不掉 sky-band，需要按 dev 计划给 Scatter 加逐层 debug 输出定位天空带暗块根因，再交付可复现同机位修前/修后对并通过 `r18_roi.py`（afterHits≤1120、newDarkBlocks=0）。AC-3 同机位及 AC-9/10/11/13 待实机人工补测。
