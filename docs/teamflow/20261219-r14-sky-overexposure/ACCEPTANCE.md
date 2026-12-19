# 验收报告 · 20261219-r14 · 「艾泽拉斯重置版」天空过曝 —— ray.sky 改用深度带常量

- 验收时间：2026-12-19 17:12 +08 ・ runId `tf-mxu64un9-kj50ot` ・ 分支 CoA64 @ HEAD `016c4704`（改动未提交）
- 依据：r10 PRD AC-1..AC-11（r14 为 tech-driven rework，无新 PRD）、TECH-CHANGE.md、QA-REPORT.md、dev 自检
- 交付：`WoW/Source/WorldClient/HD/Shaders/Fog.comp:72` 单判据 + 注释（`ray.sky = ray.raw >= 0.998046875;`）・`Spirv.inc` 801763 B sha256 `fe953047…b12ed` ・`bin/Win/CoA64.exe` 20419072 B sha256 `b8e5bdd1…f786`（17:03:58），已部署到 `D:\Game\ascension-live - 副本\CoA64.exe` 同 sha 同 mtime

**验收结论：❌ 不通过（实机证据缺失阻断，非代码缺陷；R14-QA-01 P0 仍开放）。** 代码、SPIR-V、exe 内嵌、部署与真实 Vulkan compute 合成测试全过；但新 exe（17:03:58）部署后没有任何实机日志或截图 → AC-2/3/6/7/8 未验、AC-9 未达成。不要派 dev 返工；需用户按 §4 实机取证后复验。

## 1. 本轮独立复核

| 项 | 命令 | 结果 |
|---|---|---|
| 验收门禁 | `node logs/teamflow/tf-mxu64un9-kj50ot/scripts/check-r14-acceptance-gate.mjs` | exit 1 ・2 blockers：无晚于 exe（09:03:58Z）的 gx.log/vulkan.log（最新 08:41:15Z）；无晚于 exe 的截图附件（最新 08:41:20Z）。PASS：deploy sha == workspace；exe 晚于 Fog.comp（09:02:27Z）/ Spirv.inc（09:02:33Z） |
| SPIR-V / 范围 | `node logs/teamflow/tf-mxu64un9-kj50ot/scripts/check-r14-spirv.mjs` | exit 0 ・25/25：30 符号恰 4 个 kFog* 变（Single/March/Blur/Composite 各 +4 words），其余 26 逐字节同；阈值字面量 == World.cpp:520 `s_horizonMinZ`；hdFog=1 / Density=3 / Sun=1 / Ambient=4.75 / Shadow=1 与 AR-only 守卫未动 |
| exe 内嵌 | `node logs/teamflow/tf-mxu64un9-kj50ot/scripts/check-r14-exe.mjs` | exit 0 ・36/36：30 符号各嵌入 1 份；exe sha `b8e5…`、Spirv.inc sha `fe95…`；部署 exe sha/mtime == 工作区 |
| 范围 | `git status --porcelain`; `git diff --stat HEAD -- WoW` | 仅 `Fog.comp`（+3/−4 单 hunk）与 `Spirv.inc`；`memory.md` 的 M 为 tech 阶段既有；任务夹未跟踪 |

依赖 QA-REPORT §2.1 的其它证据（未重跑）：真实 Vulkan compute（AMD RX 9070 XT，32×24 合成视口）新旧 kFogSingle/kFogMarch 实跑 —— 4 个 sky 带（1.0 / .9995 / .9985 / .998046875）Single 均值 197/187/156/139 → 59/52/45/43，对 CPU emissive-only 参考 maxErr ≤ 0.00025；恰等阈值命中 sky、下一 float32 及 ground 带 old==new 逐位同；新路径不依赖 c_vp.y。**合成视口只证判据语义与 pass 行为，不能替代实机 AC-2/3 阈值。**

## 2. 逐条 AC 判定（AC-1..AC-11；AC-12..30 属其它需求，不适用）

| AC | 判定 | 依据 |
|---|---|---|
| AC-1 修前基线 | ✅ 已有（沿用） | TECH §2：16:41 r13 实机图 top35 (210.9,156.3,211.9)、亮度≥245 占 54.9%、bottom35 (44.5,36.8,40.1)；本轮未重拍 |
| AC-2 修后同机位阈值 | ❌ 未验 | 无修后实机截图；合成 GPU 证据不替代实机阈值 |
| AC-3 不得整体压暗 | ❌ 未验 | 同上；合成中 ground old==new 仅辅证 |
| AC-4 根因 + 单变量 A/B | ⚠️ 部分 | TECH §2/§3 有文件:行 + 机制与 16:20 hdFog0 对照（top35 77.7/46.9/76.1 vs 默认 210.9/156.3/211.9），解释 r6/r8 未解；但关键假设 A1（c_vp.y ≥ raw）未经 hdFogDebug 2 实读，且 §3/§4.3 的「只 2 个符号变」是笔误（实测 4 个，R14-QA-03） |
| AC-5 不关效果/不降参 | ✅ 静态通过 | 25/25：cvar 默认与 AR-only 守卫原样，仅 Fog.comp + Spirv.inc 两文件，LUT/strength 未动；运行态未重测 |
| AC-6 两模式逐像素 + 三模式 | ❌ 未验 | 无 Lumenveil / 原本[Vulkan] 修前后同机位实机对照 |
| AC-7 夜 / 沙漠 / 转身 | ❌ 未验 | 无实机图 |
| AC-8 帧率 / 稳定 | ❌ 未验 | 无该 exe 的 WorldPerf.log / FPS 采样与运行日志 |
| AC-9 部署与证据可核 | ⚠️ 部分 | 部署 sha == 工作区 `b8e5…`、exe 晚于源；但无出自该 exe 的截图/日志 → 「截图出处」未达成 |
| AC-10 用户 ≤6 步 | ⏳ 待 lead | QA §5 M1–M7 共 7 项，发出前需合并至 ≤6 步、每步一条聊天栏命令 + 截图判读 + 结束 `/console hdFogDebug 0`，不手改 Config.wtf |
| AC-11 最终回复口径 | ⏳ 待最终回复 | 不得称「已修复」；须写明根因/改动/未做哪些实机验证 |

统计：通过 2（AC-1、AC-5 静态）・部分 2（AC-4、AC-9）・未验/未达成 5（AC-2/3/6/7/8）・待办 2（AC-10/11）。

## 3. 架构一致性（强制质量门）

- 蓝图符合：唯一代码改动是 `Fog.comp:72` 的 `ray.sky = ray.raw >= 0.998046875;`（蓝图记为 :73，注释 4→2 行前移 1 行，同一处）；不抽模块、不改接口/bindings/Params、不加 uniform/cvar；HdFog/HdCamera/WorldFrame/World/DayNight 全部无 diff；r12 sky 归零（:94–97）与 :64 z 线性化未动。
- SPIR-V 与蓝图一致：恰 kFogSingle/March/Blur/Composite 4 个 kFog* 变、其余 26 同，与蓝图「PixelRay 被 4 个 Fog pass 共用」的预判一致；TECH 的「2 个」为文档笔误。
- 无重复实现 / 适配漂移 / 结构破坏：只改原 PixelRay 一处，未新增第二判据；ScreenRows(0.99999) 独立路径按蓝图未动。
- 架构结论：PASS，无架构返工项。

## 4. 待补取证（非代码返工）

1. 启动已部署 `D:\Game\ascension-live - 副本\CoA64.exe` →「艾泽拉斯重置版」，幽影谷同机位（约 45,74）、面向太阳、默认 cvar，截修后 1 张；`python logs/teamflow/tf-mxu64un9-kj50ot/scripts/shot_metrics.py <png>` 判 AC-2/3。
2. （确认 A1，可选但建议）`/console hdFogDebug 2` 截天空 1 张：亮区为蓝 = sky 命中；为灰则 raw = 1−G/200，raw < .998 → 修法不成立，回炉；随后 `/console hdFogDebug 0`。
3. 看 horizon 远景（RenderHorizon 低模）：明显偏暗 → 按 TECH §7 回退 `.9990234375` 重测。
4. 同地点 Lumenveil / 原本[Vulkan] 检修前同机位逐像素；AR 夜、r6 沙、转身各 1 张；与旧 exe 比 FPS p50。
5. 取证后：`node logs/teamflow/tf-mxu64un9-kj50ot/scripts/check-r14-acceptance-gate.mjs` exit 0 且 `R14 ACCEPTANCE GATE PASS`；重跑 `check-r14-spirv.mjs` / `check-r14-exe.mjs`。
6. 复验通过后再单 commit `Fog.comp` + `Spirv.inc`。

## 5. 开放缺陷 / 意见

| 编号 | 级 | 说明 |
|---|---|---|
| R14-QA-01 | P0（证据缺失阻断，非代码缺陷） | 新 exe 部署后无该 exe 的实机截图与游戏日志 → AC-2/3/6/7/8 未验、AC-9 部分未达；gate exit 1（2 blockers） |
| R14-QA-02 | P3（观察） | delivery_contract D4：r14 无 PRD.md（tech 模式只落 TECH-CHANGE）及历史夹缺件；本轮补 ACCEPTANCE 后可缓解，非本轮引入 |
| R14-QA-03 | P3（文档） | TECH-CHANGE.md:20,28 写「只 kFogSingle、kFogMarch 变」；实测/蓝图为 4 个 kFog* 变、26 个同 |

- 意见：静态、SPIR-V、exe 与合成 GPU 证据均成立，实现遵循蓝图；但决定性的实机 AC-2/3 尚无证据，不能算修复交付。下一步是用户实机取证（非 dev 返工）；若数值不达或风险 A 出现，再按 TECH §7 回退/回炉。
- 遗留：`Fog.comp` + `Spirv.inc` 尚未 commit；A1 仍为未实测假设。

验收结论：❌ 不通过
