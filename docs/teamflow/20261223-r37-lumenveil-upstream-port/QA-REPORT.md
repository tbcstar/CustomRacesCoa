<!-- meta: summary="r37 QA 第2轮复验：上轮 P2（zones.ini 虚增 MoonHalo）与 P3（产物路径）均已修复并通过原检测命令；六项不适用/源码0 diff/exe 指纹/范围/门禁全部复跑成立；新发现 1 条非阻断 P3（TECHNICAL §9 残留 exe 留在构建树的旧表述）。验收就绪。" -->
基线依赖：docs/teamflow/20261223-r36-graphics-port-merge/

# r37 · Lumenveil 移植 Luxvelum v1.5.1 / v1.5.2 · QA-REPORT（第 2 轮复验）

## 1. 结论

- **判定：复验通过，可进入验收（acceptance-ready）。** P0/P1/P2 = 0；上轮 2 条缺陷均已修复并复验通过；新发现 1 条 P3 文档残留（非阻断，见 QA-R37-03）。
- 生产源码 0 diff、六项判定均「不适用」、未新增空壳/平行系统；T1 证据契约 19/19、自测 20/20；T2 交付取证 8/8；exe 指纹与上轮一致（B19DC4D9…E456），部署副本未被覆盖。
- 既有门禁与上轮同名：node 112/109/3、check.bat 1141/4、仅既有历史锚点/环境红 + ACCEPTANCE 待验收产物，无新增红。

## 2. 范围与环境

- 仓库 D:\DSH-source\CustomRacesCoa，分支 CoA64，HEAD 7a31a4b54c0e747253922abe1cd79ade820acf36。
- 环境：Windows；Node v22.18.0；Python 3.8.6；git；VS vcvars64 + Ninja out/build/x64-Release；参考树 D:/DSH-source/Luxvelum（e452be0..ff07217）。
- 本轮改动面：仅 docs/teamflow/20261223-r37-lumenveil-upstream-port/TECHNICAL.md（§4 数值表、§2/§5.3 路径）；check-r37-delivery.mjs 的 DOCUMENTED_EXE_REL 同步为 bin/Win/CoA64.exe；无生产源码、无 exe 重编译。
- 范围：git status --porcelain 仅任务夹未跟踪；git diff --check exit 0；T2 assertScope outOfScope=0、productChanged=0。

## 3. 上轮缺陷逐条复验（仅对比，不计入缺陷表）

| 编号 | round-1 级 | 修复/复验 | 原检测命令结果 | 状态 |
| --- | --- | --- | --- | --- |
| QA-R37-01 | P2 | TECHNICAL §4 删除虚增的 [MoonHalo] 行，保留 SunHalo/Density 两行，数值与 Luxvelum 实际 diff 一致 | qa-r37-zone-evidence-check.mjs：修复前 exit 1（1 extra: MoonHalo）→ 现 exit 0；actual changed zone sections: Density, SunHalo = TECHNICAL claims: Density, SunHalo，无 extra/missing | 已修复 |
| QA-R37-02 | P3 | TECHNICAL §2/§5.3 与脚本 DOCUMENTED_EXE_REL 改为 bin/Win/CoA64.exe | check-r37-delivery.mjs exit 0，8/8，path warning 消失；TECHNICAL 中旧产物路径 out/build/x64-Release/bin/Win 命中 0 | 已修复 |

### 同一缺陷类命中数复算（与修复摘要对照）

| 类别 | 修复前 | 修复后 | 对照结果 |
| --- | --- | --- | --- |
| TECHNICAL 中 data/zones.ini 数值行 | 3 行（1 虚增 MoonHalo） | 2 行（SunHalo, Density） | 一致 |
| TECHNICAL 中旧产物路径 out/build/x64-Release/bin/Win | 2 | 0 | 一致 |
| TECHNICAL 中 out/build/x64-Release 相关表述 | 3 处 | 3 处（构建命令/扫描说明正确；§9 第 158 行仍称 exe 留在构建树） | **不一致 → QA-R37-03** |

## 4. 用例与结果（本轮复跑）

| # | 验收项 | 检查内容 | 命令（摘要） | 结果 |
| --- | --- | --- | --- | --- |
| C1 | AC-1/2/3–8 | 六项适用性证据契约（独立源码 grep + Luxvelum 提交证据） | node logs/teamflow/tf-my007a3g-8qfzry/scripts/check-r37-applicability.mjs | PASS：exit 0，19/19，22 条 evidence，六项 not-applicable |
| C2 | AC-12 | T1 可证伪自测（18 变异 + 2 基线） | node …check-r37-applicability.mjs --self-test | PASS：exit 0，20/20 |
| C3 | AC-6 | zones.ini 数值表逐节对照（原 QA-R37-01 检测命令） | node …qa-r37-zone-evidence-check.mjs | PASS：exit 0，Density/SunHalo 一致，Density 40 1.00→0.64、618 新增 1.00 |
| C4 | AC-11/17 | exe 指纹、版本头、部署分离、范围（T2） | node …check-r37-delivery.mjs | PASS：exit 0，8/8，warning 0；SHA B19DC4D973E73FA90F2058E61B0583A906115E7E6F2CFA2B1A87948FD396E456，20666368 B |
| C5 | 架构/接口 | 导入导出与 CLI 契约、evidence file:line、指纹/范围/部署 | node …qa-r37-verify.mjs | PASS：exit 0，9/9（引用 14/14 命中，部署件 F66A0904…A2B3） |
| C6 | AC-12 | 9 门禁串跑（含 comment_budget/node/python/x64/diff/check.bat） | node …check-r37-selfcheck.mjs | PASS：exit 0，7 pass + 2 pass-with-known-red，newFailures=0 |
| C7 | AC-12 | node 套件 | node --test "Tools/__tests__/*.test.mjs"（随 selfcheck） | 112 tests / 109 pass / 3 fail：2 历史锚点（r22:46、r24:215）+ 1 待验收 ACCEPTANCE.md（delivery_contract:34） |
| C8 | AC-12 | 行为套 | cmd /c Tools\coa\check.bat（随 selfcheck） | BUILD OK；1141 tests / 4 failed（Dxvk:92、HotPatch:216、RealmData:27、Streamline:111，与 r36 同名既有红） |
| C9 | 范围 | git 状态与空白检查 | git status --porcelain；git diff --check | PASS：仅 ?? docs/teamflow/20261223-r37-lumenveil-upstream-port/；diff clean |
| C10 | AC-13 | 实机冒烟 | 见 §7 | 未执行（环境限制，非交付缺陷） |

## 5. 本轮新查表面（上轮未覆盖）

- 覆盖对象：修复后的 TECHNICAL §4 数值正确性（不只是节名，逐值与 git show 实际 diff 核对）与全文件产物路径表述类扫描。
- 结论：数值与节名全部一致；但全文件扫描发现 §9 第 158 行仍写「新 exe 留在 out/build/x64-Release」，与实际 bin/Win/CoA64.exe 不符（已记 QA-R37-03，P3，非阻断）。

## 6. 缺陷表（仅剩余 OPEN 项）

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| QA-R37-03 | P3 | 文档（TECHNICAL §9） | 阅读 TECHNICAL.md 第 158 行，对照实际产物 bin/Win/CoA64.exe 与 §2/§5.3 已更正路径 | 全文对 exe 位置表述一致，或明确由 CMake RUNTIME_OUTPUT_DIRECTORY 输出到 bin/Win | 第 158 行仍沿用 PRD 假设称「新 exe 留在 out/build/x64-Release」，与实际不符；仅文档表述，不影响 exe 指纹、构建或验收证据 | AC-11 | - | - |

说明：另有 1 条待验收阶段产物（ACCEPTANCE.md 缺失导致 delivery_contract.test.mjs:34 红），属阶段顺序而非缺陷；验收阶段补齐后自然转绿。除此之外未发现其他缺陷。

## 7. 人工补测清单（环境限制，非交付缺陷）

| 项 | 步骤（≤6） | 方法/工具 | 预期 |
| --- | --- | --- | --- |
| M1 | 1) 备份测试客户端 exe；2) 复制 bin/Win/CoA64.exe 到独立测试客户端（不改部署目录）；3) 启动并登录进世界；4) 默认配置观察天空/水面/夜雾 1–2 分钟；5) 退出后查 Logs/gx.log；6) 用 lumenveil=0 再启一次对照 | 人工；Windows 客户端、Logs/gx.log、窗口截图 | 无崩溃/卡死；gx.log 记录本次启动与 Lumenveil 初始化（版本/构建号若显示应为 928/7a31a4b）；默认观感与 r36 基线一致，lumenveil=0 无异常 |

## 8. 架构与接口一致性（质量门）

- 蓝图落位：T1 check-r37-applicability.mjs（六项证据契约）、T2 check-r37-delivery.mjs（指纹 + 范围取证）、T3 check-r37-selfcheck.mjs（串跑门禁）职责分离，无重复实现扩散。
- 接口实测（qa-r37-verify.mjs 9/9）：assertSixVerdicts() → ok=true、19 checks/22 evidence；selfTest() → true；computeFingerprint(exePath) → 4 字段；assertScope(HEAD) → ok=true、4 个允许文件；runGates([...]) → 真实退出码 0/3 原样返回。
- 源码零改动，无跨模块调用新增；蓝图与实现一致，无 P1 级架构/接口缺陷。上轮 P3 路径偏差已修，仅剩 §9 文本残留（QA-R37-03）。

## 9. 验证证据（可复跑）

- node logs/teamflow/tf-my007a3g-8qfzry/scripts/check-r37-applicability.mjs → exit 0；19/19；六项 not-applicable；22 evidence
- node logs/teamflow/tf-my007a3g-8qfzry/scripts/check-r37-applicability.mjs --self-test → exit 0；20/20
- node logs/teamflow/tf-my007a3g-8qfzry/scripts/check-r37-delivery.mjs → exit 0；8/8；exe 20666368 B，SHA B19DC4D973E73FA90F2058E61B0583A906115E7E6F2CFA2B1A87948FD396E456
- node logs/teamflow/tf-my007a3g-8qfzry/scripts/check-r37-selfcheck.mjs → exit 0；9 gates（7 pass、2 pass-with-known-red、0 failed；newFailures=0）
- node logs/teamflow/tf-my007a3g-8qfzry/scripts/qa-r37-verify.mjs → exit 0；9/9（引用 14/14、指纹、范围、部署分离）
- node logs/teamflow/tf-my007a3g-8qfzry/scripts/qa-r37-zone-evidence-check.mjs → exit 0；Density/SunHalo 一致（修复前 exit 1）
- git status --porcelain → 仅 ?? docs/teamflow/20261223-r37-lumenveil-upstream-port/；git diff --check → exit 0

## 10. 验收对照

| AC | 结果 |
| --- | --- |
| AC-1 六项矩阵 | PASS（六项齐全、两侧证据+行号；14/14 引用核对通过） |
| AC-2 移植准入 | PASS（均不适用，未新增空壳/平行系统，源码 0 diff） |
| AC-3/4/5/7/8 | PASS（不适用证据成立，未新增开关/hook/阶段） |
| AC-6 数值改动 | PASS（SunHalo/Density 数值表已更正并通过原检测命令） |
| AC-9 出处署名 | PASS（无新增代码/注释，comment_budget OK） |
| AC-10 默认行为 | PASS（生产源码/配置零 diff；运行时观感待人工冒烟） |
| AC-11 新 exe | PASS（bin/Win/CoA64.exe，SHA 记录与上轮一致，部署未覆盖；§9 文本残留 P3） |
| AC-12 门禁与测试 | PASS（无新增红；2 历史锚点 + 4 环境红 + 1 待验收 ACCEPTANCE） |
| AC-13 实机清单 | 不适用项未编造；通用人工冒烟列于 §7，待人工 |
| AC-14 范围受控 | PASS（仅任务夹与忽略日志区；生产源码 0 diff） |
