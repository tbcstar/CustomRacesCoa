# 验收报告 · 20261219-r12 · 「艾泽拉斯重置版」剩余过曝 → Fog pass F1

- 验收时间：2026-12-19 16:13–16:20 +08 ・ runId tf-mxu48mrq-yjusqs ・ 分支 CoA64 @ HEAD 98e20f0b（未新 commit）
- 依据：r10 PRD AC-1..AC-11（r12 为 tech-driven rework，无新 PRD）、TECH-CHANGE.md、QA-REPORT.md、dev 自检
- 交付：`WoW/Source/WorldClient/HD/Shaders/Fog.comp`（Scatter 内 ray.sky 守卫 +5/−4）、`Spirv.inc`（804875 B，仅 kFogSingle/kFogMarch 变）、`bin/Win/CoA64.exe`（018B4861…D0B8D6E1，16:00:43）

**验收结论：❌ 不通过（证据缺失阻断，非代码缺陷）。** 代码、构建、SPIR-V、合成视口 GPU 全过；但新 exe 未部署，无修后实机截图与新游戏日志 → AC-2/3/6/7/8 未验、AC-9 未达成，R12-QA-01（P0）仍开放。不要再派 dev 返工；需 lead/用户按 §4 补取证后复验。

## 1. 本轮独立复核

| 项 | 命令 | 结果 |
|---|---|---|
| 验收门禁 | `node logs/teamflow/tf-mxu48mrq-yjusqs/scripts/check-r12-acceptance-gate.mjs` | exit 1・3 blockers：部署 exe sha ≠ 工作区 exe；无晚于 exe 的实机截图；无晚于 exe 的游戏日志 |
| 范围 / F1 契约 | `node logs/teamflow/tf-mxu48mrq-yjusqs/scripts/check-r12-f1-scope.mjs` | exit 0・RESULT PASS（24/24：仅 2 文件、hd* 默认值与 AR 守卫未动） |
| SPIR-V 逐符号 | `python logs/teamflow/tf-mxu48mrq-yjusqs/scripts/check-r12-f1-spirv.py` | exit 0・30 符号：changed 2 = kFogSingle 4255→4351 words、kFogMarch 3287→3383；same 28（含 kFogBlur/kFogComposite/kGradeComp）；802475→804875 B |
| exe 内嵌 | `node logs/teamflow/tf-mxu48mrq-yjusqs/scripts/check-r12-f1-binary.mjs` | exit 0・exe 含新 kFogSingle/kFogMarch、不含 HEAD 版；kFogBlur/kFogComposite/kGradeComp 同 HEAD；exe mtime 16:00:43 ≥ Fog.comp 15:58:03 |
| exe 指纹 | `Get-FileHash -Algorithm SHA256` | 工作区 018B4861…D0B8D6E1（20,419,584 B，16:00:43）≠ 部署 5A432819…C967A8（20,224,512 B，14:46:53） |
| 证据新鲜度 | attachments / Logs | 最新附件 15:50:20；最新 gx.log 15:46:43；均早于 exe 16:00:43；≥exe 的截图 0、日志 0 |
| 代码状态 | `git status --porcelain` | `Fog.comp`、`Spirv.inc` 仍未 commit（TECH §4 要单 commit）；`docs/teamflow/memory.md` 为先前阶段所改 |

依赖 QA-REPORT §2 的其它证据（未自行重跑）：真实 Vulkan compute（RX 9070 XT，32×24 合成视口）kFogSingle 天空均值 211.6/162.7/228.1 → 49.6/28.4/63.2、hi245 23.4% → 0.0%、地面 384 像素逐位同、kFogMarch 透射率不变；build exit 0；node --test 12/13（唯一 fail 为历史任务夹缺 PRD/ACCEPTANCE 的 delivery_contract 断言，与本改无关）。

## 2. 逐条 AC 判定（AC-1..AC-11；AC-12..30 属其它需求，不适用）

| AC | 判定 | 依据 |
|---|---|---|
| AC-1 修前基线 | ✅ 已有（沿用） | 14:56 基线 top35 [210.13,174.98,208.52]、hi245 26.465%、bottom35 (43.55,39.85,38.82)；上轮实机，本轮未重拍 |
| AC-2 修后同机位数值 | ❌ 未验 | 无修后实机截图；合成 GPU 辅证（均值 49.6/28.4/63.2、hi245 0%）不替代实机阈值 |
| AC-3 不整体压暗 | ⚠️ 未验 | 无修后实机图；合成 GPU 地面 old==new 逐位同仅辅证；不得拿 hdFog 0 的 bottom 当参照 |
| AC-4 根因 + 改前 A/B | ⚠️ 部分 | TECH §3 有 文件:行+机制（Fog.comp:70/91-93/97/114-117/131/134-136/140、HdFog.cpp:236），并解释 r6/r8 为何未解；§2 七图自述非严格同机位单变量（1–6 背阳、2–6 未还原），靠现场观察+step7+离线复算；改法未 commit |
| AC-5 不关效果/不降参 | ✅ 静态通过 | scope 24/24：hdFog=1 / Density=3 / Sun=1 / Ambient=4.75 / Shadow=1、Grade/LUT/strength 未动；运行态未重测 |
| AC-6 两模式逐像素 + 三模式 | ⚠️ 未验 | 需 Lumenveil / 原本[Vulkan] 修前后同机位实机对照 |
| AC-7 夜/沙漠/转身 | ⚠️ 未验 | 需 AR 实机图 |
| AC-8 帧率 / 稳定 | ⚠️ 未验 | 需新 exe 的 WorldPerf.log p50 与崩溃/启动日志 |
| AC-9 部署与证据可核 | ❌ 未达成 | 部署 exe 5a432819…（14:46:53）≠ 工作区 018b4861…（16:00:43）；无出自新 exe 的截图/日志 |
| AC-10 用户 ≤6 步 | ⏳ 待 lead 发出 | 用户取证未发出/未执行；§4 给出 6 步（聊天栏命令+截图+还原，不手改 Config.wtf） |
| AC-11 最终回复口径 | ⏳ 待最终回复 | 本报告与 QA 均未把合成视口当实机；最终回复不得称「已修复」 |

统计：通过 2（AC-1；AC-5 静态）・部分 1（AC-4）・未验 4（AC-3/6/7/8）・未达成 2（AC-2/9）・待人 2（AC-10/11）。

## 3. 架构一致性（强制质量门）

- 蓝图符合：唯一改动在共享 `Scatter()` 的 ray.sky 守卫（sun0..2、useShadow 归零 ⇒ S=1、col=emissive），FOG_PASS 0/1 共用 → kFogSingle/kFogMarch 同变，GPU 实跑两条路径均变暗；其余 28 符号（含 kFogBlur/kFogComposite/kGradeComp）逐字节同；HdFog.cpp/h、HdFrame.h、WorldFrame.cpp、Compile.py、cvar 默认与 AR-only 守卫未动（scope 24/24）。无新模块、无重复实现、接口/绑定/std140 布局未变。
- 架构结论：PASS，无架构返工项。
- 卫生遗留：Fog.comp + Spirv.inc 未 commit（TECH §4 要单 commit）；delivery_contract 因历史任务夹缺 PRD/ACCEPTANCE 失败（R12-QA-02 P3，非阻塞）。

## 4. 待补取证（非代码返工；可直接发用户的 6 步）

1. 退出游戏；由 lead 把 `bin/Win/CoA64.exe`（SHA256 018B4861…D0B8D6E1）覆盖 `D:\Game\ascension-live - 副本\CoA64.exe` 后启动 →「艾泽拉斯重置版」。
2. 到幽影谷 (45,74)、14:56、面向太阳、默认 cvar，截整屏 1 张（修后）。
3. 聊天栏 `/console hdFog 0` → 同机位截 1 张 → `/console hdFog 1` 还原（只作对照，不设标准）。
4. 同机位切「Lumenveil」截 1 张后切回 AR；再拍 AR 夜晚、沙漠、原地转身各 1 张。
5. 退出游戏，回传以上截图 + `D:\Game\ascension-live - 副本\Logs\` 的 gx.log / vulkan.log / WorldPerf.log（不手改 Config.wtf）。
6. lead/验收：收到后跑 `check-r12-acceptance-gate.mjs` 与 `python logs/teamflow/tf-mxu48mrq-yjusqs/scripts/r12_shot_metrics.py <after>`，按 QA-REPORT §5 M1–M6 复验 AC-2/3/6/7/8/9。

判读线：AC-2 top35 三通道均值 <200、≥245 占比 ≤2%、无成片 255；AC-3 bottom35 ≥ 修前 90%；任一不达 → F1 不成立，按 TECH §4 走 F2。

## 5. 开放缺陷 / 意见

| 编号 | 级 | 说明 | 检测 |
|---|---|---|---|
| R12-QA-01 | P0 | 证据缺失阻断（非代码缺陷）：部署 exe 未换、无修后实机图与日志 → AC-2/3/6/7/8 未验、AC-9 未达成 | gate exit 1（3 blockers）；通过 = exit 0 且 `R12 ACCEPTANCE GATE PASS` + AC-2/3 阈值达 |
| R12-QA-02 | P3 | delivery_contract：r11/r12 缺 PRD.md+ACCEPTANCE.md、r6/r8 缺 PRD.md（历史/流程缺件，非本轮引入） | `node --test "Tools/__tests__/*.test.mjs"` 13/13 |

- 意见：F1 的静态与 shader 级证据成立，根因方向有据；但 PRD 核心 AC-2/3 需实机判定，当前不能算修复交付。下一步不是 dev 返工，而是用户补部署+截图；若实机不达阈值再转 F2。
- 遗留：未 commit（待复验通过后按 TECH §4 单 commit 提交 Fog.comp + Spirv.inc）。

验收结论：❌ 不通过