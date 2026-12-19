# 验收报告 · 20261219-r10 · 艾泽拉斯重置版剩余过曝根因修复

- 验收日期：2026-12-19 15:27–15:32
- 工作区：D:\DSH-source\CustomRacesCoa；分支 CoA64；HEAD 38534ab1（与 r8 相同，本轮无新 commit）
- 依据：PRD.md（11 条 AC）、TECHNICAL.md §2 判定门、TECH-CHANGE.md、QA-REPORT.md（复验第 3 轮）
- 交付性质：**不是修复交付** —— 根因未定案、0 源码改动、无修后截图（TECH §2 A/B 硬门未满足）

## 1. 验收方式与独立核验（未重跑 QA 全套）

| # | 本轮自验 | 结果 |
|---|---|---|
| 1 | git 状态 | CoA64 / HEAD 38534ab1；`git status` 仅 5 个未跟踪 r10 文档；`git diff --stat HEAD -- WoW/Source/WorldClient/HD` 空；近期提交无 r10 修复 |
| 2 | exe 哈希 | 部署 `D:\Game\ascension-live - 副本\CoA64.exe` 与工作区 `bin/Win/CoA64.exe` 同为 14:46:53、20224512 B、SHA256 `5A43281987321B901F84A081D251D41D668FD6AFB0D1DA3BFCBCE465B3C967A8` —— 仍是 r8 基线 exe，r10 无新 exe |
| 3 | 阻断检测命令 | `check-r10-acceptance-gate.py` → exit 1，3 blockers：tracked HD diff 空 / A/B 7 行未取证 / 无 `--after` 截图 |
| 4 | 基线度量复算（14:56 整屏 2402×1382，sha256 8d814dd1…d43780eb） | top35 [210.13,174.98,208.52]、≥245 26.465%、bottom35 [43.55,39.85,38.82]、白块 350 / large 5 / 最大 163490px；AC-2 三阈值全 false，AC-3 仅基线参照 true |
| 5 | 证据新鲜度 | attachments 最新 15:11:15（7 张基线裁图）；`r10-step*` 0 命中；无 CoA64 进程 |

**依赖 QA 证据（未自行重跑）**：QA 复验第 3 轮 §3 的基线检查 8/8、metrics CLI 8/8、scope 7/7、SPIR-V byte-identical、`cmake --build out/build/x64-Release --target Wow` exit 0、node 测试 12/13（唯一失败为 delivery_contract：r10 ACCEPTANCE.md 缺件 + r6/r8 历史 PRD 缺件）；以及 run 镜像 `qaReworkRound=3` / `requirementSupplement=null`、Config.wtf 无 hd* 覆盖、`hdGradeInfo` 运行态 `LUT 8248427 (100%), strength 1.00`（PRD 基线回显）。QA 三轮结论一致：不可验收。

## 2. 逐条 AC 判定（PRD 11 条）

| AC | 级 | 判定 | 证据 |
|---|---|---|---|
| AC-1 修前基线 | P0 | ✅ 通过 | 自验 #4：top35 [210.13,174.98,208.52]、hi245 26.465%、bottom35 [43.55,39.85,38.82]；exe 哈希/截图路径/Config 回显已记入 PRD 与 QA-REPORT；QA 基线检查 8/8 |
| AC-2 修后主判据 | P0 | ❌ 未达成 | 无修后截图（无 `--after`）；基线三阈值全 false（均值<200、hi245≤2%、无大块白均不满足；large 5，最大 163490px）；无源码改动 |
| AC-3 不整体压暗 | P0 | ⚠️ 未验证 | 无修后截图；仅基线 bottom35 作 90% 参照（≥(39,36,35) 为 true） |
| AC-4 根因 + A/B 证据链 | P0 | ❌ 未达成 | TECH-CHANGE §2 七行均「未取证」；§3 根因「未定案」仅候选机制；0 tracked HD 改动、无 diff/commit；§4 的 r6/r8 解释为假设非证据 |
| AC-5 不靠关效果/降参 | P0 | ✅ 静态通过（运行态未重测） | 自验 #1 无源码改动；QA scope 7/7：20 个 cvar 默认值、4 个 AR 守卫、WorldFrame 调用序未变；运行态仅有基线 hdGradeInfo 回显 |
| AC-6 三模式回归 | P0 | ⚠️ 未验证 | 无修后截图 / 逐像素对照 |
| AC-7 夜/沙漠/转向 | P1 | ⚠️ 未验证 | 无修后截图 |
| AC-8 性能与稳定 | P1 | ⚠️ 未验证 | 无修后 p50 / 日志取证 |
| AC-9 部署与证据可核 | P0 | ❌ 未达成 | 两 exe 同哈希 5A432819…C967A8 / 14:46:53，但这是 r8 exe；无 r10 源码/shader 改动、无出自新 exe 的修后截图 |
| AC-10 用户取证 ≤6 步 | P1 | ✅ 形式通过（用户未执行） | TECH-CHANGE §2 六步 + 收尾 1 步：每步一条 `/console cvar …`、截图名、判读、还原；不改 Config.wtf；用户未执行→无证据 |
| AC-11 给用户说清 | P1 | ❌ 未达成 | 无根因、无改动、无修前/修后对比；TECH-CHANGE 正确未宣称「已修复」 |

统计：通过 1（AC-1）+ 静态/形式 2（AC-5、AC-10，不含实机效果）+ 未达成 4（AC-2、4、9、11）+ 未验证 4（AC-3、6、7、8）。

## 3. 架构一致性与仓库卫生（强制质量门）

- 架构蓝图（不新增模块；A/B 指认后只改 F/S/B/G 一支、各自独立 commit、默认值与 AR 守卫不动）：本轮 0 源码改动 → 无违背、无模块漂移、无重复实现或接口破坏；但「无改动」源于 A/B 硬门未过，不是通过理由。
- 仓库卫生：仅 `?? docs/teamflow/20261219-r10/`（5 个文档）；无构建产物/缓存入库；logs 临时区被 .gitignore 忽略；未修改 r6/r8/r9 历史任务夹。
- 重复实现：度量口径仅 `r10_shot_metrics.py` 一份；无新增 helper。

## 4. 仍开放的阻断缺陷

| 编号 | 严重级 | 模块 | 破坏了什么 | Check command | 通过判据 |
|---|---|---|---|---|---|
| R10-QA-01 | P0 | 渲染 / 交付完整性（证据缺失阻断，非代码回归） | 根因未定案、0 源码改动、无修后截图；AR 过曝仍在（top35 [210.13,174.98,208.52]、≥245 26.465%、5 个 ≥250 大块、最大 163490px）；AC-2、AC-4 未达成，连带 AC-3/6/7/8/9/11 未验证 | `& "C:\Users\yuan\.dsh\dsh-runtimes\dsh-primary-runtime\dependencies\python\python.exe" logs/teamflow/tf-mxu2gcnb-hv2jjz/scripts/check-r10-acceptance-gate.py` → 本轮 exit 1（3 blockers） | 同命令 exit 0：存在 tracked HD 改动 + TECH-CHANGE A/B 无「未取证」+ 提供 `--after <修后截图>` 时 AC-2 三阈值与 AC-3 均通过（可带 `--exclude-hud`、`--sun cx,cy,r`） |

- 成因是**用户 A/B 取证输入缺失**，不是 dev 代码缺陷：TECH §2 硬门规定 A/B 未指认前不得改渲染代码，dev 三轮遵守（本轮仅追加 TECH-CHANGE §10，0 源码改动）。第 3 轮复验达 rework 上限 → 已标记 needs-human。
- 已关闭：R10-QA-02（P3，度量数字与脚本不一致）第 2 轮已修并保持（§6 #1 与 float32 现输出一致，基线检查 8/8）。

## 5. 人工补测清单（均未补，阻断）

| 项目 | AC | 方法 | 状态 |
|---|---|---|---|
| 用户 6 步 A/B 截图 r10-step1..7 | AC-4、AC-10 | 按 TECH-CHANGE §2 逐条 `/console cvar` → 整屏截图 → 还原；AR 幽影谷 (45,74)、14:00–15:00 同机位 | 未补 |
| 修后同机位整屏 + AC-2/3 度量 | AC-2、AC-3、AC-9 | `r10_shot_metrics.py <after> --exclude-hud --sun cx,cy,r --compare <before>`；`check-r10-acceptance-gate.py --after <after>` | 未补 |
| 三模式回归（Lumenveil / 原本[Vulkan] 逐像素一致） | AC-6 | 修前/修后同机位整屏 + `--compare` | 未补 |
| AR 夜晚 / r6 沙漠 / 原地转向 | AC-7 | 同机位截图 | 未补 |
| p50 劣化 ≤5%、无新错 | AC-8 | WorldPerf.log；Error.txt / gx.log / vulkan.log | 未补 |
| 运行态 hdGradeInfo 等 | AC-5 | 游戏内 `/console cvar hdGradeInfo` | 未补 |

## 6. 意见与遗留

- 本轮交付只有判定门清单 + 度量脚本 + 自检脚本 + 文档；PRD 核心目标「真正修掉 AR 过曝」尚未进入实现（被流程硬门正确阻断）。
- R10-QA-02 已关闭；基线复算数字为 float32 [210.13,174.98,208.52]，与 PRD (210,175,209) 一致。
- 无新增技术约定/待办变更，不改 docs/teamflow/memory.md（grep 无 r10 条目）。

## 7. 需人工决定（产品经理决定权交人工，本报告不代做）

本 run 已因 QA 返工上限停止并标记 needs-human。以下三选一由产品负责人 / 用户决定：
1. **接受现状、带已知问题收口**：r10 不算修复交付；已部署 exe 仍为 r8 的 `5A432819…C967A8`，AR 过曝依旧；不改源码、不部署。
2. **继续返工（需用户配合）**：lead 把 TECH-CHANGE §2 六步取证发给用户 → 回传 r10-step1..7 截图 → 回填 A/B → 重派 T2 只修被指认的一支 → QA 重测 → 再验收。
3. **放弃 / 关闭本需求**：若用户无法配合取证，按 TECH §2/§7 以「未定位根因、未实机验证」收口，不称已修复。

验收结论：❌ 不通过