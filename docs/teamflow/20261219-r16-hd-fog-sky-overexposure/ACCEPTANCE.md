# r16 验收报告 · 幽影谷天空仍泛白（round-5 交付 · 存在未关闭阻断）

- 验收时间：2026-12-19 21:29 +08；交付对象：dev round-5 返修后的工作区（分支 CoA64，HEAD a19cebeb + 未提交改动）
- 交付 exe：`bin/Win/CoA64.exe` = `D:\Game\ascension-live - 副本\CoA64.exe`，20,428,800 B，mtime 2026-12-19 21:22:34 +08，SHA256 `87E9778184AE3F2EBB62F0E1DE18725AB24FFE8940ED37EFD0B749330C3FEA6B`
- 验收依据：r10 PRD AC-1..AC-11（r16 沿用）+ r16 门禁 G1–G4
- 本轮状态：QA 返修已达轮次上限，需求标记 needs-human；本报告为交付级验收结论，不代替人工裁决。

## 1. 逐项验收（r10 AC 沿用）

| AC | 判据要点 | 结果 | 证据（自验 / 采信 QA） |
|---|---|---|---|
| AC-1 修前基线 | 当前 exe 基线可复现 | ✅ 通过 | QA 重记：top35 (87.7,132.0,186.7)、≥245 30.0%、bottom35 (33.8,36.0,40.8)；本轮 90% 线=(30.4,32.4,36.7) |
| AC-2 修后主判据 | top35 三通道<200、≥245≤2%、无成片255、恢复本色 | ❌ 失败 | 均值<200 与 all255=0% 达标；但 4/4 张 ≥245=10.2/9.8/8.6/8.0%，全部>2%；验收人目视 `probe/qa-r5-now.png`：天空仍蓝紫泛白、远树亮蓝 |
| AC-3 非压暗 | bottom35 ≥ 修前 90% | ❌ 失败 | 4/4 低于 (30.4,32.4,36.7)：dev 两图 (34.1,34.4,34.1)/(32.1,32.6,34.3)，QA 两图 (30.0,30.5,32.4)/(28.3,28.2,30.0) |
| AC-4 根因证据链 | 文件:行+机制+A/B 表+r6/r8 未解原因；只改被指认 pass | ❌ 未达成 | T1 同帧证据已定位写者在 afterSceneDraw 段（skyFrac .428→.011）；但 T2 真因修复未做，G2/G3 不成立，无最终修复 diff 可审 |
| AC-5 不以关效果掩盖 | hdGrade=1、LUT 8248427 100%、strength 1.00、hd* 默认不变 | ✅ 通过 | QA `check-r16-fix-contract` 22/22、`check-r16-sky-threshold` PASS；验收人自查 diff 未动 Fog.comp / Spirv.inc / 默认值 / LUT |
| AC-6 三模式回归 | Lumenveil / 原本[Vulkan] 修前后逐像素一致 | ⬜ 未验 | 无同机位修前/后像素对；仅静态说明非 AR 早退（QA §5 人工补测清单） |
| AC-7 多时段/场景 | 夜晚、r6 沙漠、转向不复发 | ⬜ 未验 | 无截图；本轮只验幽影谷默认 |
| AC-8 性能与稳定 | p50 劣化≤5%、无新卡顿/崩溃 | ⬜ 未验 | 无 p50 采样，仅现场 HUD 170 fps 旁证；无新崩溃记录 |
| AC-9 部署可核 | 两端 SHA 一致、mtime 晚于最后改动、截图出自该 exe | ✅ 通过 | 验收人复核：两端 SHA256 一致（87E97781…3FEA6B）；exe 21:22:34 晚于最后源码 21:18:39；QA 截图出自该 exe |
| AC-10 用户配合步骤 | ≤6 步、可逆、不手改 Config | — 不适用 | 本轮无新增用户配合步骤 |
| AC-11 给用户说清 | 根因/改动/未验如实说明 | ⬜ 未完成 | 尚未交付最终用户说明；本报告不得被表述为「已修复」 |

## 2. r16 门禁与架构一致性（M3）

| 门禁 | 结果 | 说明 |
|---|---|---|
| G1 同帧 P/D 证据 | ✅ 通过 | `check-r16-acceptance-gate` exit 0（hdDepthProbe 744 行、shared frames 93）；`check-r16-evidence-consistency` exit 0：afterWorld/Footprints/PostAnimate .428 → afterSceneDraw .011 → afterOpaque .011 → fogRaw .011；debug5 解码 .012/.013 vs log .011 |
| G2 T2 真因修复 | ❌ 未达成 | T1 证据已收齐，但 T2 未开工，无「只改被指认一处（≤2 文件）」的修复 diff |
| G3 T4 门禁 | ❌ 不成立 | afterSceneDraw 后真 sky 仅 1.1%，不满足「raw≥0.998 的 sky 仍白」；亮来自远树几何的 sun in-scatter（Composite peak>0.7 被压到 1.0） |
| G4 回归底线 | ❌ 失败 | AC-2/AC-3 4/4 不达标；AC-6/7/8 未验 |

- **架构一致性：✅ 增量符合蓝图。** 仍为 HD::Fog 四入口单例，无新模块、新 cvar、第三套采样器；新增的 FrameProbe.h（12 行纯声明）+ Readback.cpp 的 ProbeStamp/ProbeSuspend/ProbeRestore + WorldFrame 8 个 tag 与 FFX 守卫均在蓝图边界内；Fog.comp/Spirv.inc 已回退到 HEAD，阈值 0.998046875 / 默认值 / LUT 未动。未发现重复实现或适配漂移。
- **缺位性质**：T2 真因修复缺位属于功能未交付（R16-QA-02），不是结构性偏离或重复实现。
- **既有失败**：旧 T1 三套静态契约（check-r16-qa/t1/delivery）失败源于断言写死 T1 期状态、已被修后契约替代（QA §2 Q1），不计新回归；`node --test` 12/13，唯一 fail 为旧任务夹缺文档的既有项。
- 已关闭缺陷：R16-QA-05（FFX::Finish DebugView 守卫，现场解码 .012/.013≈log .011）、R16-QA-06（sky 判据回退 raw、阈值口径一致）本轮关闭；R16-QA-01/03/04 已在 round-4 关闭。

## 3. 未关闭的阻断缺陷

| 编号 | 级别 | 模块 | 破坏的验收项 | 现象与根因状态 |
|---|---|---|---|---|
| R16-QA-02 | P0 | HD::Fog / 默认画面（afterSceneDraw 段 depth 写者） | AC-2、AC-3、G4（连带 AC-4、G2/G3） | 当前 exe 4/4 张默认图 ≥245=8.0–10.2%>2%，4/4 bottom35 破修前 90% 线；T2 真因修复未做；QA 提出需 PRD 对路线裁决（批准改 Scatter/tone-map，或批准 z 归一化口径并同步遥测与门禁） |

**Check command（验收人复核用，未重跑 QA 全量套件）**

```
C:/Users/yuan/.dsh/dsh-runtimes/dsh-primary-runtime/dependencies/python/python.exe logs/teamflow/tf-mxucrpvc-6bhhpa/scripts/check-r16-metrics.py
```

通过判据：exit 0 并输出 `R16 QUALITY GATE PASS: all default captures meet AC-2/AC-3`。当前实测：exit 1，`R16 QUALITY GATE FAIL: 4/4 default captures miss AC-2/AC-3`。

## 4. 验收人自验范围 vs 采信 QA

- 自验：`git status --porcelain`（5 M + FrameProbe.h + 任务夹）；两端 exe SHA256 与 mtime；目视 QA round-5 默认截图 `qa-r5-now.png`；核对 PRD AC 原文。
- 采信 QA-REPORT（round 5）而未重跑：`check-r16-metrics.py` 数值结论、`check-r16-acceptance-gate` / `check-r16-evidence-consistency` 同帧证据、`check-r16-fix-contract` / `check-r16-sky-threshold` / `check-r16-debugview-postfx` 结果、AC-6/7/8 未验的环境说明。

## 5. 待人工裁决（产品负责人决定，验收人不自决）

1. **带已知问题接受**：把 R16-QA-02 记为已知遗留，以当前 87E97781 exe 结束本轮（画面仍不达 AC-2/AC-3）。
2. **退回返修**：先裁决 R16-QA-02 路线（批准改 Scatter/tone-map，或批准 z 归一化口径并同步遥测/门禁）→ 实现 T2 并重测 AC-2/3、补 AC-6/7/8 → 再交 QA 复验。
3. **关闭 / 放弃**本需求。

未获人工裁决前，本报告判定为不通过，不代表接受该交付。

验收结论：❌ 不通过