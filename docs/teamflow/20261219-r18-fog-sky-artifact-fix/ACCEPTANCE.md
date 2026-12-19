# r18 验收报告 · 幽影谷雾天空过曝与深紫碎块（QA 返修 round 3 后 · 存在未关闭 P0）

- 验收时间：2026-12-20 00:07 +08；交付对象：分支 CoA64，HEAD `5ab079eb`（含 `b075fc1d` T2a、`5ab079eb` T2b，产品工作区 `git diff` 为空）。
- 交付 exe：`bin/Win/CoA64.exe` = `D:\Game\ascension-live - 副本\CoA64.exe`，20,430,848 B，mtime 2026-12-20 00:04:58 +08，SHA256 `286D6FFDE60DA8EBA113937D0124B562285BEE0329D5C9C8909449652219D843`。
- 验收依据：`docs/teamflow/20261219-r18-fog-sky-artifact-fix/PRD.md` AC-1..AC-14；QA-REPORT round 3；TECH-CHANGE / ARTIFACT-PLAN。
- 本轮状态：QA 返修已达轮次上限、需求标记 needs-human；dev round 3 无新提交，仅重建同内容 exe。本报告为交付级验收结论，不代替人工裁决。

## 1. 逐项验收

| AC | 判据要点 | 结果 | 证据（自验 / 采信 QA） |
|---|---|---|---|
| AC-1 修前基线 | 默认 cvar 修前基线可复算 | ✅ 通过 | 自验 21:40 用户图复算：top35 (68.65,94.83,132.08)、≥245 luma 0.636%、bottom35 (32.23,29.86,31.83)；白天 r16 4 图基线按 PRD 记录（≥245 8.0–10.2%） |
| AC-2 白天主判据 | top35<200、≥245≤2%、无成片255、本色 | ✅ 通过（机位偏差） | 采信 QA round-2 实机 `qa2-day145.png`（[44,68]，非 (45,74)）：top35 80.78/53.47/74.33；ge245_luma .072%、ge245_max .241%；all255 .1254%、largest255Block 63<400 |
| AC-3 非压暗 | bottom35 ≥ 修前同条件 90% | ⬜ 未验 | 同机位不可复现：21.667 bottom35 28.95/34.07/25.64 对夜线 28.85/32.66/27.41（蓝不足）；14.5 35.17/35.68/28.82 对白线 30.4/32.4/36.7（蓝不足）；机位异于基线，不判缺陷 |
| AC-4 根因与最小改动 | 证据链 + 只改允许区段 + 独立 commit | ✅ 通过 | TECH-CHANGE 有 file:line / A-B 表 / r6、r8 说明；两 commit 各仅 Fog.comp+Spirv.inc；自验 `check-r18-contract` 47/47 |
| AC-5 同源判定 | 改渲染前判同源/不同源 + 证据 | ✅ 通过 | 采信 QA 复算 `r18_evidence.py` exit 0：verdict=同源、N0=11201、f_sky=.7858、debug3=.9646 |
| AC-6 碎块修复 | 两 ROI 无碎块，命中≤10% N0 且无新暗块 | ❌ 失败 | 自验 `r18_roi.py` exit 1：before 11201→after 28816，ratio 2.5726，newDarkBlocks 8；round-1 原命令 ratio 1.0620 new 1；同视角 N0 10919/11201 仍暗；目视 `_qa2_rot3_crop.png` 天空开口仍有深色树影 |
| AC-7 不同源分支 | 独立修复方案 | ➖ 不适用 | AC-5 判同源 |
| AC-8 不关效果/不挪阈值 | hdGrade/LUT/strength/默认/阈值不变 | ✅ 通过 | 自验 contract 47/47（0.998046875 L76、debug/blur/cvar 默认/RawStats/LUT 未动）；采信 QA round-2 回显 LUT 8248427 100%、strength 1.00、hdFog 1.00 |
| AC-9 三模式回归 | 两原模式逐像素一致 + AR 不过曝 | ⬜ 未验 | 无同机位修前/后逐像素对 |
| AC-10 多时段/场景 | 夜/沙漠/转向/相邻场景/碎块不复发 | ⬜ 部分未验 | 夜 + 14.5/21.667 + rot1–5 有图；沙漠/相邻场景未验；[44,72] 碎块仍失败（AC-6） |
| AC-11 性能与稳定 | p50 劣化≤5%，无新卡顿/崩溃 | ⬜ 未验 | 无修前/后 p50 基线；仅 HUD 168–170 fps 旁证；本轮未起游戏、无新崩溃记录 |
| AC-12 部署可核 | 两端 SHA 一致、mtime 晚于源、截图出自该 exe | ✅ 通过 | 自验 `check-r18-exe` 9/9：SHA 286D6FFD…19D843、mtime 00:04:58 晚于所有源、5 个 kFog 数组内嵌一致；round-2 截图同 shader sha |
| AC-13 用户配合 | ≤6 步可执行脚本 | ⬜ 未验 | 未核对用户配合脚本 |
| AC-14 给用户说清 | 中文如实说明已验/未验 | ➖ 待最终交付 | 验收阶段未进行；最终用户回复不得称「已修复」 |

## 2. 未关闭的阻断缺陷

| 编号 | 严重级 | 功能模块 | 破坏的验收项 | 现象 / 根因状态 |
|---|---|---|---|---|
| R18-QA-01 | P0 | HD::Fog · 碎块 | AC-6（连带 AC-10） | 21:40 AR 幽影谷两红框内仍见深紫/近黑碎块；ROI 门 exit 1（28816/11201，ratio 2.5726，newDarkBlocks 8）；同视角 N0 仍暗 10919/11201（sky 8609/8802）。round-3 试验 kSkySun 1.0/kLift .8/kSun 3.0 无效已回退；需在 Scatter 加逐层 debug 定位「同方向 sky 远暗于 geometry」；残余命中多在 AC-4 允许面外的 sky 分支 / 阴影侧 ambient（ARTIFACT-PLAN 已列选项 A/B） |

**Check command（验收人已复跑，exit 1）**

```
C:/Users/yuan/.dsh/dsh-runtimes/dsh-primary-runtime/dependencies/python/python.exe logs/teamflow/tf-mxugv5xl-kectub/scripts/r18_roi.py --before logs/teamflow/tf-mxugv5xl-kectub/shots/ab-default.png --after logs/teamflow/tf-mxugv5xl-kectub/shots/fix6-rot8.png --rois logs/teamflow/tf-mxugv5xl-kectub/r18-rois.json
```

通过判据：exit 0 且 beforeHits=11201、afterHits≤1120、ratio≤0.10、newDarkBlocks=0，并提供可复现同机位修前/修后截图对。当前实测 exit 1（beforeHits=11201 afterHits=28816 ratio=2.5726 newDarkBlocks=8）。

已关闭缺陷：R18-QA-02（P0，白天过曝）与 R18-QA-03（P1，AC-4 双 commit）保持关闭（采信 QA round 3）。

## 3. 未验 / 阻塞项（非已判缺陷，但阻断全面通过）

- **AC-3**：需在 (45,74) 14–15 或 [44,72] 21:40 同机位复拍并跑 `r18_metrics.py --condition day` / 21:40 基线；当前 bottom35 数值受异机位影响，不能判过也不能判败。
- **AC-9**：三模式（Lumenveil、原本[Vulkan]、AR）同机位修前/后逐像素对比未做（HUD 动态像素除外）。
- **AC-10**：AR 沙漠、相邻场景未验；21:40 [44,72] 碎块复发项由 AC-6 阻断。
- **AC-11**：无修前/后 p50 基线；需 PresentMon/WorldPerf 各 ≥300 采样比 p50，并核 Error.txt/gx.log/vulkan.log。
- **AC-13**：如有用户配合，核对 ≤6 步脚本与结束恢复默认。

## 4. 架构一致性（M3 质量门）

- **蓝图符合性 ✅**：只改 `WoW/Source/WorldClient/HD/Shaders/Fog.comp` 的 Scatter 太阳项（BoundSun 92-96、sun gain/sun0-2 103-111）与 Composite（164-174）；`Spirv.inc` 经 Compile.py + glslang 16.6.0 重生；未改 C++ / cvar / 新 pass / 资源；BoundSun 单定义 3 调用，无第二套 tone 曲线，debug3 走同一 `pow(saturate)` 返回路径；自验 contract 47/47、exe 9/9。
- **偏差 P3（不阻断）**：`TECHNICAL.md` 仍写「sky 零太阳」不变量，round-2 已改为 sky 有界太阳 `kSkySun=.35` + 阴影侧 `kLift=.45`（contract 已同步放行）；需 TECH 同步表述。未发现重复实现 / 适配漂移 / 结构破坏。
- 架构符合不改变功能结论：AC-6 为 P0 FAIL。

## 5. 验收人自验 vs 采信 QA

- **自验**：`git rev-parse --short HEAD`=5ab079eb、产品工作区无 diff；`check-r18-contract.mjs` 47/47；`check-r18-exe.mjs` 9/9；`r18_roi.py` 复跑 exit 1；`r18_metrics.py` 复算 21:40 用户图（数值一致）；读 Fog.comp L91-174；目视 `_qa2_rot3_crop.png`。
- **采信 QA-REPORT（round 3）未重跑**：`r18_evidence.py` 同源 verdict、`check-r18-spirv` 11/11、`r18_sim` PASS、AC-2 实机指标、AC-8 实机回显、`node --test` 12/13（既有 fail），以及 AC-3/9/10/11/13 的阻塞说明。

## 6. 待人工裁决（产品负责人决定，验收人不自决）

1. **带已知问题接受**：把 R18-QA-01 记为已知遗留，以当前 286D6FFD exe 结束本轮（AC-6/AC-3/AC-9/10/11/13 未闭合，不得表述为已修复）。
2. **退回返修**：批准把范围扩到 sky 分支 / 阴影侧 ambient（ARTIFACT-PLAN 选项 A/B）→ 先给 Scatter 加逐层 debug 定位根因 → 修 R18-QA-01 并补测 AC-3/9/10/11/13 → 再交 QA 复验。
3. **关闭 / 放弃**本需求。

未获人工裁决前，本报告判定不通过，不代表接受该交付。

验收结论：❌ 不通过
