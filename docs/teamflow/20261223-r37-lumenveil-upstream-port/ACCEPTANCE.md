# r37 · Lumenveil 移植 Luxvelum v1.5.1 / v1.5.2 · 验收报告

- 验收对象：`docs/teamflow/20261223-r37-lumenveil-upstream-port/`（PRD / TECHNICAL / QA-REPORT 第 2 轮）
- 基线：`docs/teamflow/20261223-r36-graphics-port-merge/`；分支 CoA64；HEAD `7a31a4b54c0e747253922abe1cd79ade820acf36`
- 验收日期：2026-12-23；角色：产品经理（acceptance lead）

## 1. 结论与判定说明

- 六项 v1.5.1/v1.5.2 改进在 CoA64 原生 Lumenveil 均无对应语义载体：逐项判定「不适用」并给出两侧文件:行号证据；生产源码 0 diff，未新增空壳开关/平行系统；按 Ninja 重建 `Wow` 产出 `bin/Win/CoA64.exe` 并记录指纹；部署件未被覆盖；既有门禁无新增红。
- 判定为「✅ 通过」而非「需求不适用」：PRD 未断言六项必然适用，而是把「经证据判不适用」写入 AC-1/2/3–8 作为合法验收结果；本轮实质交付（评估矩阵、三条证据契约脚本、重建 exe、门禁复跑）全部完成并被独立复验，需求并非与现状不符而作废。
- 遗留 P3 仅 1 条：TECHNICAL §9 第 158 行仍沿用 PRD 假设写 exe 留在 `out/build/x64-Release`（实际按 CMake RUNTIME_OUTPUT_DIRECTORY 输出 `bin/Win/CoA64.exe`）；仅文档表述，不影响构建/指纹/验收。

## 2. 验收阶段独立复验（亲跑）

| 命令 | 结果 |
| --- | --- |
| `node logs/teamflow/tf-my007a3g-8qfzry/scripts/check-r37-applicability.mjs` | exit 0；19/19；六项 not-applicable；22 条 evidence |
| 同上 `--self-test` | exit 0；20/20（18 载体变异全部被检出） |
| `node …/check-r37-delivery.mjs` | exit 0；8/8；exe 20666368 B、mtime 2026-12-23T18:55:46+08:00、SHA `B19DC4D973E73FA90F2058E61B0583A906115E7E6F2CFA2B1A87948FD396E456`；baseline `F66A0904…A2B3`；scope 4 changes / outOfScope=0 / productChanged=0；source since r36 0 diff；deployment untouched |
| `node …/qa-r37-verify.mjs` | exit 0；9/9（接口、evidence 引用 14/14、指纹、范围、部署分离） |
| `node …/qa-r37-zone-evidence-check.mjs` | exit 0；实际改动节 = Density、SunHalo，与 TECHNICAL §4 数值表一致 |
| `git status --porcelain` | 仅 `?? docs/teamflow/20261223-r37-lumenveil-upstream-port/`；HEAD 未变 |

## 3. 逐条 AC 核验（PRD AC-1..AC-14）

| AC | 判定 | 依据 |
| --- | --- | --- |
| AC-1 六项矩阵 | PASS | 矩阵覆盖①–⑥，Luxvelum 提交/文件与 Lumenveil 文件:行号双侧证据；T1 19/19、引用 14/14 命中 |
| AC-2 移植准入 | PASS | 六项均不适用，无空壳开关/死代码/平行系统；生产源码 0 diff |
| AC-3 ①对比度 | PASS | 无 Contrast/WorldContrast，仅亮度/饱和度；不适用证据成立，未新增曲线 |
| AC-4 ②日月晕树叶遮挡 | PASS | 无独立 halo 通道/输入，WithSunAndMoon 只做 IsSky 逐像素剔除；未新增 halo pass，未改 lightShadow |
| AC-5 ③草地风 | PASS | 无草叶/风动系统，Wind* 只喂雾/尘/云，reliefGrass 仅地形分类；未新增草地风 |
| AC-6 ④水面/区域值 | PASS | Luxvelum 数值改动逐条列出；WaterClarity 同名异义（0..1 混合权重 vs 0.25..4），其余无等价键，zones.ini 不被 Lumenveil 读取；zones 数值表经原检测命令复核一致 |
| AC-7 ⑤光晕平滑 | PASS | 无天体遮挡影响雾/光晕的等价路径；不适用证据成立 |
| AC-8 ⑥M2 物体雾 | PASS | 无 transparent_fog/FitObjectFog/M2 钩子；未新增 M2 钩子 |
| AC-9 出处署名 | PASS | 无新增源码/注释；comment_budget 退出 0；无新增 mpq/m2/blp |
| AC-10 默认行为 | PASS | 生产代码/配置零 diff，lumenveil=0 路径未触动；运行时观感留人工冒烟（见 §5） |
| AC-11 新 exe | PASS | Wow 构建 exit 0；产物大小/SHA/mtime 已独立读取；SHA 与 r36 不同由生成头 WaystoneVersion.h（build 925→928、commit c26a7d9→7a31a4b）解释，无源码改动故不要求不同；部署副本未被覆盖。P3 文本见 §1 |
| AC-12 门禁与测试 | PASS | 写入本文件后复跑 `check-r37-selfcheck.mjs`：exit 0，9 gates（7 exit 0 + 2 pass-with-known-red），newFailures=0；node 112/110/2（仅 r22:46、r24:215 历史锚点）；check.bat 1141/4（Dxvk:92、HotPatch:216、RealmData:27、Streamline:111 存量）；T1 自测 20/20 可证伪 |
| AC-13 实机清单 | PASS | 无适用项故未编造实机步骤；通用人工冒烟 ≤6 步列于 QA §7，标注待人工 |
| AC-14 范围受控 | PASS | 未提交改动仅任务夹与忽略的 logs 区；无 Luxvelum 源码/资产/submodule；.gitignore 已覆盖 out/、logs/、*.obj |

## 4. 架构一致性（M3 质量门）

- 蓝图三脚本落位、职责分离：T1 `check-r37-applicability.mjs`（六项证据契约 + selfTest 18 变异）、T2 `check-r37-delivery.mjs`（指纹 + 范围）、T3 `check-r37-selfcheck.mjs`（串跑门禁）；未重建既有系统、未扩散重复实现。
- 导出接口实测（qa-r37-verify 9/9）：`assertSixVerdicts()` → ok=true / 19 checks / 22 evidence；`selfTest()` → true；`computeFingerprint(exePath)` → 四字段；`assertScope(HEAD)` → ok=true / 4 允许文件；`runGates([...])` → 真实退出码原样返回。
- T1 断言与 TECHNICAL §3/§4 是同一事实两处表达，失败信息指向 TECHNICAL 重判；T2 JSON 为 exe 指纹唯一数值来源。结论：**符合蓝图，无架构返工项**。

## 5. 缺陷、遗留与取舍

- QA-R37-01（P2 zones.ini 虚增 MoonHalo）/ QA-R37-02（P3 产物路径）已修复并经原检测命令复验通过。
- QA-R37-03（P3，开放、非阻断）：TECHNICAL.md §9:158 旧产物路径表述；任务夹文档不做追改，后续维护可顺手订正。
- 验收阶段补齐本文件后复跑：node 套件 112/110/2（此前 109/3 中的 `delivery_contract.test.mjs` 待验收红已转绿）；selfcheck exit 0，newFailures=0。
- 实机：无适用项、无必须人工实机项；QA §7 通用冒烟（默认配置启动一次 + gx.log 取证 + lumenveil=0 对照）仍为「待人工」，不计缺陷。
- 备注：注入状态中 AC-19..AC-30（RealID 备注/私聊）属其它需求，不参与本轮验收；本轮以 PRD 的 AC-1..AC-14 为准。
- 取舍：无阻断项，无需返工；建议 lead 接收交付，exe 实际替换由用户/发布环节人工执行。若用户要求「不适用也仿制」，按 PRD openQuestions 默认属新需求。

验收结论：✅ 通过
