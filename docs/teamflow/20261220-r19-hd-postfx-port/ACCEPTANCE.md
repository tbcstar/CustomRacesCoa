# r19 验收报告 · HD 后处理编排接缝（B-0，默认零视觉变化）

- 验收时间：2026-12-20 03:21 +08；分支 `CoA64`；HEAD `c7e3f27b`；任务夹 `docs/teamflow/20261220-r19-hd-postfx-port/`；runId `tf-mxur4w91-ev4zux`
- 验收依据：需求原文（先 B 后 A——先把上游 `Mados-Azeroth-Remastered` 的 HD 后处理编排适配进本仓库，保留现有 Vulkan 后端与视觉）+ [TECH-CHANGE.md](<D:/DSH-source/CustomRacesCoa/docs/teamflow/20261220-r19-hd-postfx-port/TECH-CHANGE.md>)（本单契约）+ 产品 AC 索引 AC-1..AC-14（r18 视觉单延续）。**本夹无 PRD.md（meta.mode=tech，流水线未产 PRD）**，故下表分「本单契约 R1–R8」与「产品级延续 AC」两组；未验项显式标注，不以「结构等价」推断像素通过。
- 交付 exe：`bin/Win/CoA64.exe` 20,468,224 B @ 2026-12-20 03:13:04，SHA256 `9D43971F4077FB4589E76D45E93A4AB7D29E2C6627CC8C1D70699846F3C1A2C8`，晚于最后源改动（`HdStages.h` 03:11:42）。

## 1. 本单契约逐项（验收人自验，非转述 QA）

| # | 判据 | 结果 | 证据（本轮实跑） |
|---|---|---|---|
| R1 编排层接缝 | 点表 0/4/3/2/5/7/6 + Count=8、Context、Stage、16 槽、Register/Run | ✅ 通过 | [HdStages.h](<D:/DSH-source/CustomRacesCoa/WoW/Source/WorldClient/HD/HdStages.h>):21 点值；[HdStages.cpp](<D:/DSH-source/CustomRacesCoa/WoW/Source/WorldClient/HD/HdStages.cpp>):12-19 八条 static_assert、:21 定长表、:26-27 拒空 run/越界点/满表、:48-56 同点按 order 稳定排序；头文件仅 `<cstdint>`；`check-r19-stages.mjs` exit 0 |
| R2 雾自注册 | AfterLiquids 注册、`World()` 逐字节不变、`HdFog.h` 不动 | ✅ 通过 | `HdFog.cpp` +10 行；注册 `{AfterLiquids,100,"HD.Fog",nullptr,&StageRun,nullptr}` 位于 `s_enabled` 幂等门内，表满走 `Info`；`check-r19-fog-registration.mjs` 全断言通过 |
| R3 帧所有者唯一调用点 | 一处 `Run(AfterLiquids)`、雾直调 0、帧序不变 | ✅ 通过 | `git grep Stages::Run` 全仓仅 `WorldFrame.cpp:1890`；`afterFog` 探针紧邻下移；帧序 afterTransparent(1881) < Run(1890) < afterFog(1891) < Bloom(1904) < Grade(1905) < FFX(1934)，`check-r19-frame-order.mjs` 11/11 |
| R4 依赖方向与「零视觉变化」 | module→Stages、Stages 不认模块、无 Vulkan 头、不做 pass break | ✅ 通过（结构面） | `HdStages.cpp` 无任何 HD 模块名、无 Vulkan include；`Context` 由 Run 一次性填（`TargetSize`+`ProbeStamp`，均只读取值）；`HdFrame.cpp`/四模块 Open/Close 未动 |
| R5 范围与 GPL 边界 | 白名单 + 上游文本指纹 | ✅ 通过 | `check-r19-scope.mjs --base c7e3f27b` exit 0：11 路径（8 owned + 3 声明携带），138 新增行、0 donor 指纹（70 donor 文件×12 词）；`WoW/.../Shaders`、`Engine` 相对基线零 diff |
| R6 量化脚本 | r19_metrics.py 口径与退出码 | ✅ 通过（脚本维度） | `check-r19-metrics.py` 39/39；失败优先 exit 1、缺图/缺基线 exit 2；口径对齐 `logs/r10_ab_quick_metrics.py`（240x130、top35/bot35、hi245、BOX 缩略防过冲）。r19 图未产生，判读待素材 |
| R7 构建与既有测试 | 构建新鲜 + 既有套件 | ✅ 通过 | `build-wow.bat Wow` exit 0（无待编）；`node --test "Tools/__tests__/*.test.mjs"` 25/25；`python -m unittest discover -s Tools/coa/tests -t Tools/coa` 32 OK；`CoATests.exe` 1100 例 2 失败（Dxvk/Streamline，既有环境无 Vulkan 驱动，与 QA 基线一致） |
| R8 回滚点 | C0/C1/C2 可单 commit 回退 | ◐ 部分实证 | 实现仅 2 文件改动 +12/−1 + 2 个新文件，`git revert` 单 commit 可回 C0；本轮未实演 revert 后构建（流程性观察，不阻断） |

## 2. 产品级延续 AC（AC-1..AC-14）

| AC | 判据要点 | 结果 | 依据 |
|---|---|---|---|
| AC-1 修前基线可复算 | 基线数值可复现 | ◻ 不适用本轮 | 本单无新像素交付；基线在 r18 报告，本轮未动 shader/阈值 |
| AC-2 白天主判据 | top35<200、≥245≤2%、无成片 255 | ⬜ 未验 | 仓库与部署目录均无 r19 同机位图；脚本就绪，待用户回填 |
| AC-3 不整体压暗 | bottom35 ≥ 修前 90% | ⬜ 未验 | 同上 |
| AC-4 根因 + 单变量 A/B | TECH 给 file:line/机制/表 | ◻ 不适用 | 属 r18 视觉单；本单为架构单，只承诺结构等价，未宣称视觉修复 |
| AC-5 碎块同源判定 | 修渲染前判同源 | ◻ 不适用 | r18 已判「同源」，本单不重判、不夹带修复 |
| AC-6 碎块修复（r18 P0） | ROI 命中≤10%、无新暗块 | ❌ 未达成 | `R18-QA-01` 仍开；本单明确不声称修复碎块，不得据此关闭 |
| AC-7 不同源分支 | 独立方案 | ◻ 不适用 | AC-5 判同源 |
| AC-8 不关效果/不挪阈值 | hdGrade/LUT/strength/默认/阈值不变 | ✅ 通过（静态） | `Shaders/`、`Engine/` 零 diff；`Fog.comp:76 ray.sky = ray.raw >= 0.998046875` 原样、`:92 BoundSun` 保留；hdGrade/hdFog/hdBloom 默认未触碰 |
| AC-9 三模式回归 | 两原模式逐像素一致、AR 不过曝 | ⬜ 未验 | 无三模式修前/后逐像素对照；本轮未起游戏 |
| AC-10 多时段/场景 | 夜/沙漠/转向/相邻场景 | ⬜ 未验 | 无 r19 实机图 |
| AC-11 性能稳定 | p50 劣化≤5%、无新崩溃 | ⬜ 未验 | 无 p50 采样；本单仅每帧多两次只读 getter（QA-07），量级可忽略但未实测 |
| AC-12 部署可核 | 两端 SHA 一致、mtime 晚于源码 | ❌ **不通过** | 部署件 `D:\Game\ascension-live - 副本\CoA64.exe` 20,467,712 B @02:21:04 SHA `B2A41937…B779` ≠ 工作区 `9D43971F…A2C8`（旧构建） |
| AC-13 用户配合 | ≤6 步可执行脚本 | ⬜ 未验 | 无脚本核对；待闭合阶段随截图一并给出 |
| AC-14 中文说清 | 如实区分已验/未验 | ◐ 部分 | 本单回复无「已修复」类宣称；最终用户沟通待闭合后给出终版 |

## 3. 架构一致性（M3 强制）

- **蓝图符合 ✅**：只加一层「插入点 + 阶段注册表」接缝（`HdStages.h/.cpp` 为唯一新文件，58+62 行）；点值照抄上游（0/4/3/2/5/7/6）并用 8 条 `static_assert` 钉死；16 槽定长表、零分配、无锁；`Run` 先按点筛、无命中即返回（不碰 device）；`Register` 拒绝空 run/越界点/满表；模块自注册（module→Stages），Stages 不认识任何模块；不做 pass break、不搬帧纹理所有权；`serial` 走 `frame::ProbeStamp` 而非 `stall::Scope`（WoW 目标无 Vulkan 包含路径，TECH-CHANGE §4 已改口径）；帧的所有者只改一处调用（`WorldFrame.cpp:1890`），`HD::Fog::World()` 实现未动 ⇒ 默认零视觉变化有机械保证。
- **重复实现/适配漂移检查**：无第二份编排副本；`Visuals::Current()==AzerothRemastered && cvar` 仍有 4 份等价谓词（蓝图列为已知重复、明确本轮不动），未新增第 5 份；设备代际重置样板未扩散进 HdStages；未新增直调旁路。
- **设计偏离（P3，登记不阻断）**：① 同一阶段重复注册不会被识别（QA-06），当前靠各模块 `RegisterCVars()` 幂等门兜住，头注释已写明「不得同点注册两次」；② 非 AR 模式每帧多两次只读 getter（QA-07），无 GPU 副作用；③ 两个新文件沿用 `HD/` 既有 SPDX `GPL-3.0-or-later` 头，而仓库 LICENSE 为 proprietary——这是 TECH-CHANGE §10-3 已列的法务口径问题（目录既有惯例 vs 仓库许可），非本单引入，需产品负责人确认。
- **结论**：符合蓝图，无「应抽取未抽取/重复实现/结构破坏」，**无需架构返工**。

## 4. 缺陷与开口项

| 编号 | 级别 | 状态 | 说明 |
|---|---|---|---|
| R19-QA-05 | P3 | 既有、未闭合 | `CoATests.exe` 连续两次结果非幂等（首跑 2 失败，紧接再跑多出 `HotPatch_CapabilityAfterWorldEntry` @`CoA/Tests/HotPatchTest.cpp:216`）；`Data/`、`WTF/` 未被 `.gitignore` 覆盖（本轮自跑后已清理，提交面干净） |
| R19-QA-06 | P3 | 观察 | 重复注册同一阶段会让其在一帧内执行两次；当前仅靠模块侧幂等门兜住。建议后续单加 name 去重/断言，不阻断本单 |
| R19-QA-07 | P3 | 观察 | 非 AR 模式每帧多 `TargetSize`+`ProbeStamp` 两次只读取值，未实测 |
| AC-12 | 验收阻断（非代码缺陷） | 开口 | 部署件仍为 02:21 旧构建；用户覆盖后重算 SHA 即可闭合 |

## 5. 闭合条件（用户侧，逐条可执行）

1. **AC-12 部署**：用工作区 `bin/Win/CoA64.exe`（SHA `9D43971F…A2C8`、@03:13:04）覆盖 `D:\Game\ascension-live - 副本\CoA64.exe`，`Get-FileHash` 两端一致且 mtime 晚于 `HdStages.h` 03:11:42。
2. **AC-2 / AC-3**：回填白天 AR 幽影谷 (45,74) 14–15 点与 21:40 [44,72] 的 r18/r19 同机位图；先 `python logs/teamflow/tf-mxur4w91-ev4zux/scripts/r19_metrics.py <r18.png> --json` 冻结基线，再判 r19 图（`--baseline <r18.png>`），exit 0 为双 AC 通过。
3. **AC-9 / AC-10 / AC-11**：Lumenveil、[Vulkan]、AR 三模式修前/后逐像素对照（HUD 动态像素除外）+ AR 夜/沙漠/原地转向/相邻场景 + 同机位 60s p50 采样（劣化≤5%）+ `Error.txt`/`gx.log`/`vulkan.log` 无新错。
4. **AC-13**：≤6 步聊天栏命令脚本，每步一图，结束恢复默认 cvar。
5. **r18 P0（AC-6 深紫/近黑碎块）** 不在本单范围，随「A 路线」独立单关闭；本单及其结构等价证据**不得**作为 AC-6 关闭依据。

## 6. 结论

- **判 ⚠️ 而非 ✅**：结构面全绿（自跑 build、三套测试、六道契约闸门、32 项注册表探针零失败；架构无偏离、无重复实现），但 AC-12 实测不通过（部署件旧），AC-2/3/9/10/11/13 无任何实机证据，产品级 r18 P0 仍开。把「结构等价」当「像素已验」正是本产品前几轮踩过的坑。
- **判 ⚠️ 而非 ❌**：r19 自身契约逐项达成，无 P0/P1/P2 代码缺陷，未改 shader/阈值/默认 cvar，未破坏既有结构；阻碍项全部落在用户侧证据/部署，而非实现。
- **可接受动作**：B-0 可作为后续 A 路线的结构底座合入并进入下一单；产品视觉验收待第 5 节 1–4 闭合后人工复核（re-accept），届时再出终版结论。

验收结论：⚠️ 有条件通过
