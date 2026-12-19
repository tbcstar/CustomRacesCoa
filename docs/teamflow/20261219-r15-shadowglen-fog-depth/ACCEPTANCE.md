# 验收报告 · 20261219-r15 · 幽影谷 HD 雾深度诊断层

- 验收时间：2026-12-19 18:31 +08 · runId `tf-mxu89hu3-6x3286` · 分支 CoA64 @ HEAD `03c1ac22`（r15 改动未提交）
- 依据：r10 PRD AC-1..AC-11（r15 为 tech 驱动的诊断迭代，未产出新 PRD）；`TECH-CHANGE.md`；`QA-REPORT.md`（QA Round 3 复验）；本轮抽查。
- 交付对象：`hdFogDebug 5`（raw 16bit）、Bloom/Grade 诊断旁路、`hdDepthProbe` 五阶段 depth 快照。**T6 真因修复未实施**。
- 范围外：AC-12..AC-30 属 RealID 另一需求，不适用于本需求。

**总体判定：❌ 不通过。** 唯一阻断是 R15-QA-01（P0，实机证据缺失，非代码缺陷）；r15 仍是诊断层，主判据 AC-2/3 未验、T6 真因修复未做，不能宣称天空过曝已修复。

## 1. 本轮独立核验与 QA 采信边界

| 项 | 本轮动作 | 结果 |
|---|---|---|
| 部署 exe | 独立 SHA256/stat（工作区与 `D:\Game\ascension-live - 副本\CoA64.exe`） | 一致：`69e2f157a17840ae90f5e8df5960051d312a09606c1d81f4f62ca80543a7080f`，20,427,264 B，mtime 10:26:25.570Z；晚于全部 r15 源文件（最新 HdFog.cpp 10:25:39Z）与 HEAD |
| 部署 exe | 独立 SHA256/stat（工作区与 `D:\Game\ascension-live - 副本\CoA64.exe`） | 一致：`69e2f157a17840ae90f5e8df5960051d312a09606c1d81f4f62ca80543a7080f`，20,427,264 B，mtime 10:26:25.570Z；晚于全部 r15 源文件（最新 HdFog.cpp 10:25:39Z） |
| 工作区 | 独立 `git status` / `git diff --stat` | 10 个已修改文件 + 未跟踪任务夹；范围符合诊断层 |
| SPIR-V / scope / probe / async / exe 内嵌 / 真 GPU | **未重跑，采信 QA Round 3** C1–C10、C12 | 全部 exit 0：scope 45、contract 38、isolation 3、async 27、spirv 19+6+6、exe 23、gate-format 18、GPU 8；comment budget 与 `git diff --check` 也通过 |
| AC-2 修后同机位阈值 | ❌ 未验/未达 | 无晚于部署 exe 的默认画面截图；r14 默认仍过曝，r15 仅诊断层、新增诊断 cvar 默认 0，T6 未修，不能宣称达标。 |

## 2. 逐条 AC 判定（r10 PRD，r15 未改 AC）

| AC | 判定 | 证据 / 未验原因 |
|---|---|---|
| AC-1 修前基线 | ✅ 沿用 | r10 的 14:56 基线 (210,175,209)/26.5%/(44,40,39)、171fps 已记录；r15 修前对照为 r14 exe 图：top35 (206.3,149.3,207.9)、亮度≥245 占 51.3%、bottom35 (43.9,37.0,40.9)。本轮未重拍。 |
| AC-2 修后同机位阈值 | ❌ 未验/未达 | 无晚于部署 exe 的默认画面截图；r14 默认仍过曝，r15 仅诊断层、默认 cvar=0，T6 未修，不能宣称达标。 |
| AC-3 不得整体压暗 | ❌ 未验 | 无修后默认画面 bottom35% 实测，无法确认 ≥(39,36,35) 与暗部纹理/角色可辨。 |
| AC-4 根因 + 单变量 A/B | ❌ 未达 | TECH 仅有已排除项、待证候选（世界视口写者 vs pending clear）；缺最终根因（文件:行+机制）与改前单变量 A/B 表，T6 未做。 |
| AC-5 不关效果/不降参 | ✅ 静态通过 | 采信 QA C1/C12：默认 cvar、LUT 8248427、strength 1.00 与 r12 sky 归零未改；Bloom/Grade 旁路仅 `hdFogDebug!=0` 生效。默认观感未实机复测。 |
| AC-6 三模式回归 | ❌ 未验 | 无 Lumenveil / 原本[Vulkan] 同机位修前后逐像素对比。 |
| AC-7 夜 / 沙漠 / 转向 | ❌ 未验 | 无 AR 夜晚、r6 沙漠、转向/相邻场景实机证据。 |
| AC-8 性能与稳定 | ❌ 未验 | 无该 exe 的 FPS p50 采样及运行日志，无法判断 ≤5% 与新报错。 |
| AC-9 部署与证据可核 | ⚠️ 部分 | 部署副本==工作区、exe 晚于全部 r15 源文件；但无该 exe 的实机日志/截图，证据出处部分未达成。 |
| AC-10 用户配合 ≤6 步 | ⏳ 待办 | QA §6 有补测清单，但尚未整合为 ≤6 步、逐条聊天栏命令 + 判读 + 收尾恢复默认的用户话术；待 lead 发出。 |
| AC-11 最终回复口径 | ⏳ 待最终回复 | 必须写明仅交付诊断层、根因未定/T6 未做、修前数值仍过曝；不得用「已修复」。 |

统计：通过 2（AC-1、AC-5 静态）・部分 1（AC-9）・未验/未达 6（AC-2/3/4/6/7/8）・待办 2（AC-10/11）。

## 3. 架构一致性（强制质量门）

- **蓝图**：无注入蓝图，`state/tech.json.blueprintPath` 指向的 `blueprint.json` 不存在（QA R15-QA-05）；按 `TECH-CHANGE.md` + tech state 核对。
- **符合性**：诊断收口于 HD::Fog：`DebugView()` 单点判定、`DepthProbe(tag)`、`RawStats()` 统计单点；Bloom/Grade 各仅 1 行早退 + include；WorldFrame 恰 5 个 tag；新 R32F probe（binding 17）随既有 scatter/depth 生命周期重建。QA 静态、SPIR-V 与真实 Vulkan compute 证据通过。
- **结构质量**：未见重复实现、适配漂移、破损既有结构或需抽取而未抽取的模块；无架构返工项。缺蓝图文件是 P3 文档问题，不是本次阻断原因。

## 4. 开放缺陷（含阻断项）

| 编号 | 级 | 模块 | 问题 / 影响 | Check 命令与结果 |
|---|---|---|---|---|
| R15-QA-01 | P0（验收证据，非代码缺陷） | 实机日志/截图 | gx.log 09:58:42.261Z 早于 exe 10:26:25.570Z；`hdDepthProbe` 行=0（五个 tag 均 NO）；最新附件图 09:40:26.005Z，无晚于 exe 截图。阻断 AC-2/3/4/6/7/8/9 的实机结论。 | `node logs/teamflow/tf-mxu89hu3-6x3286/scripts/check-r15-acceptance-gate.mjs` → exit 1，3 blockers；通过判据 exit 0 / 0 blockers。 |
| R15-QA-05 | P3 | 任务夹文档 | r15 缺 PRD.md（本报告补上 ACCEPTANCE 后仍有 PRD 缺口）；blueprintPath 失效；历史任务夹同缺导致交付契约测试失败。 | `node --test Tools/__tests__/delivery_contract.test.mjs` → 5/6（采信 QA C13）；不影响本轮功能判定。 |

## 5. 人工决定请求与下一步

- Host 已因 QA 返工上限将本需求置 needs-human。**请人类决定**：① 接受这个仅诊断层的中间交付，安排用户实机取证后再推进 T6；或 ② 打回 / 暂停；或 ③ 放弃本需求。验收侧不代作产品决定。
- 验收建议（仅为建议）：**不要派 dev 返工**（R15-QA-01 非代码缺陷）。先让用户用部署的 `69e2…` exe 按 QA §6 取证：幽影谷开 `/console hdDepthProbe 1` 测出五阶段 `skyFrac` 行、`/console hdFogDebug 5` 取 raw 16bit 图并补默认画面截图，随后关闭探针与调试、确认恢复默认；重跑 gate 直到 exit 0，再进入 T6 定因修复与 AC-2/3/6/7/8 复验。
- 最终给用户的话：当前已静态验证的是诊断层与部署一致性；根因尚未被实机日志证实、天空过曝尚未修复。

验收结论：❌ 不通过
