# 验收记录 · 20261219-r8-exposure-residual-fix

- 验收基线：`TECH-CHANGE.md`（tech 模式，无独立 PRD 功能 AC）§4.1 主修、§4.2 备选、§4.3 回归与验证、§5 兼容、§6 风险与回滚；采信 `QA-REPORT.md`（P1 open ×0，暂不可判过）并独立复跑关键检查。30 条历史 Real ID AC 无变更，本轮未触碰相关文件。
- 交付快照：分支 `CoA64`，HEAD `3c5ebb6a`，未提交。改动面 3 个 M 文件：`Grade.comp` +3/−2 行、`Spirv.inc` 仅 `kGradeComp`（812→853 words）、`docs/teamflow/memory.md` 仅 r8 一行；另有未跟踪 `QA-REPORT.md` 与本报告。产物 `bin/Win/CoA64.exe` 14:46:53，20,224,512 B，sha256 `5A432819…C967A8`，晚于 `Spirv.inc` 14:43:31。
- 验收人独立复跑：`check-r8-grade-spirv.py` exit 0（30 符号仅 `kGradeComp` 变；glslang 16.6.0 重编 == 嵌入，853 words，sha256 `654fbf35…e53cb`）；`check-r8-grade-gpu.py` exit 0（AMD RX 9070 XT 真实 Vulkan compute 4/4，修后公式 maxErr ≤5.66e-4，同帧旧公式差 0.2070，alpha 逐位保留，24×16 超发线程被守卫）；`check-r8-delivery-scope.py` 16/17 PASS——唯一 FAIL 是 scope 计数把本轮新增未跟踪 `QA-REPORT.md` 算入（脚本写于 QA 报告落盘前，固定「恰 3 路径」），人工核对 3 个 M 文件即授权范围，其余 16 项全 PASS；`git diff --stat` 与 memory diff 人工核对无误。

## 逐项验收（TECH-CHANGE §4 / §5 / §6 + M3）

| # | 判据 | 结论 | 证据 |
|---|---|---|---|
| A1 | §4.1 主修：`Grade.comp` else 分支 `pow(max(c,0),2.2)` 线性化 → `mix(Lut(lutA,lin), Lut(lutB,lin), blend)` → `mix(lin,g,strength)` → `pow(clamp,1/2.2)` 回编码 | ✅ 通过 | diff 仅 else 由 2 行变 3 行；GPU C1 maxErr 5.66e-4（blend=0,strength=1）、C2 maxErr 5.06e-4（blend=.35,strength=.5） |
| A2 | §4.1 debug 分支（左 c / 右分级 / 4px 白线）与 alpha=`original.a` 一字不动；`Lut()`、绑定、push 布局未改 | ✅ 通过 | scope 检查 PASS；GPU C4：左 8 列原样 + 2 列白线(x=8,9) + 右 10 列分级，alpha 全像素 0 bad |
| A3 | §4.1 `hdGradeStrength 0` 恒等（含 0/1 端点）；LUT 输入 lin∈[0,1]；输出 clamp 到 [0,1] | ✅ 通过 | 15361 个 [0,1] 半浮点全量 max err 5.96e-8（≤1 ulp）、端点精确；GPU C3 maxErr 4.88e-4；20 万随机输出∈[0,1] |
| A4 | §4.1/§6 不改 cvar 默认值、LUT 数据、HdGrade 驱动与备选 pass；不靠调低 strength 止血 | ✅ 通过 | hdGrade/hdGradeStrength/hdSky/hdFog/hdBloom 默认仍 1；`HdGrade.cpp`、`Fog.comp`、`Bloom.comp`、`HdSky.cpp`、`HdFrame` 均不在 diff；hdGrade 默认 1 |
| A5 | §4.1 用 glslang 16.6.0 运行 `Compile.py` 重生 `Spirv.inc`（严禁手改），仅 `kGradeComp` 变 | ✅ 通过 | `Compile.py` 全表重生字节一致（sha256 `ea5935de…`，802475 B，30 数组）；仅 `kGradeComp` 812→853 words；fresh compile == embedded |
| B1 | §4.1 实机判据：AR 幽影谷 (45,74) 14:00 无 255 白块（太阳盘除外）、远树本色、debug 左右不再从正常变 clip、hdGrade 0/1 接近 | ⏸ 未验证（环境） | 无实机窗口/登录驱动；部署机 exe 14:30:59、sha256 `1DD3EA91…` 仍只含旧 kGradeComp（未部署本修）；待 M1/M2 |
| B2 | §4.3 必做截图：修前/修后、hdGradeDebug 1、hdGrade 0、AR 夜晚、r6 沙漠 | ⏸ 未验证（环境） | QA-REPORT §4 人工补测清单 M1–M5；本轮无截图 |
| B3 | §4.3 回归底线：AR/Lumenveil/原本[Vulkan] 同地点均不过曝/变黑，Lumenveil 与 stock 逐像素不变，帧率 p50 劣化 ≤5%，无新崩溃/启动报错 | ⏸ 未验证（环境） | QA-REPORT §4 M3–M4；待实机 |
| B4 | §4.2 备选 pass 仅在 A/B 指到时单点改、独立 commit、不叠加 | ✅ 通过（无 A/B 证据故未做） | diff 只含 Grade 相关 3 文件，Fog/Bloom/HdSky 零改动；主假设若被 M5 否定再按 §4.2 单点处理 |
| C1 | §4.3 构建 `cmake --build … --target Wow` exit 0，产物含本轮改动 | ✅ 通过 | QA V4 `build-wow.bat` exit 0（重编 9 个含 Spirv.inc 的 obj → WorldClient.lib → CoA64.exe）；exe 14:46:53 晚于 Spirv.inc 14:43:31，且仅含新 kGradeComp |
| C2 | §4.3 `node --test "Tools/__tests__/*.test.mjs"` | ⚠ 既有基线红，非本轮引入 | V5 12/13 通过；唯一失败 `delivery_contract.test.mjs:47` 任务夹缺件（r6 夹缺 PRD.md、r8 夹缺 PRD.md）；r8 为 tech 模式无 PRD，属文档流程旧账（见遗留 6）；`check.bat` 既有假绿，仅参考 |
| C3 | §5 行为兼容：无功能 AC 变更、其它画质不变、cvar 名/默认值不变 | ✅ 通过 | 仅 3 文件 diff；30 条历史 AC 不涉及；数值上 c 负值归 0、alpha 保留、无新增截断路径（c>1 与旧版同 clamp） |
| C4 | §6 风险/回滚：单 shader 变更可 revert，无 HD 数据/Cache/存档迁移，不默认关效果 | ✅ 通过 | 未改 HD 数据/Cache/存档；hdGrade 仍默认 1；3 文件未提交，按 lead 决定落 commit；revert 即回 |
| C5 | 架构一致性 M3：按蓝图不抽新模块、唯一主修 `Grade.comp`、装配与接口不动，无重复实现/坏结构 | ✅ 通过 | 无新增模块/文件；`WorldFrame.cpp` 装配 1879 Fog→1892 Bloom→1893 Grade→1894 Close 未动；set0 b0/b1/b17 绑定、16B push、dispatch `(w+7)/8` 与 local_size 8×8 一致，GPU harness 按同契约实跑通过；gamma↔linear inline 重复属既有且蓝图明确不抽公共 GLSL include |

## 条件与遗留（验收后闭合）

1. **M1 实机修前/修后截图**：先部署 `bin/Win/CoA64.exe`（14:46:53，sha256 `5A432819…`）替换部署机旧 exe（14:30:59）；AR 幽影谷 (45,74) 14:00 同机位修前/修后各 1 张。判据：hdForeverInfo 仍 85 ambient settings、上半均 <200、无连续 255 白块（太阳盘除外）、远树本色、hdGradeInfo 仍有 LUT。
2. **M2 对照**：`hdGradeDebug 1`（左正常、右不再从正常变 clip）、`hdGrade 0`（与 1 接近，仅轻微调色，非整体 +0.5EV）；结束恢复 debug 0 / hdGrade 1 及全部默认（1/1/1/1）。
3. **M3 三模式回归**：AR / Lumenveil / 原本[Vulkan] 同地点各一次 + AR 夜晚 + r6 沙漠各 1 张；Lumenveil 与 stock 画面逐像素不变、无新崩溃/启动报错。
4. **M4 帧率**：同机位 WorldPerf/CSV，p50 劣化 ≤5%。
5. **M5 主假设是否成立**：以 §4.0 A/B #0–#6 截图判读为准；若主假设不成立按 §4.2 单点修（独立 commit、不叠加）；若需把 AR 下 hdGrade 默认改 0 止血，须用户同意 + memory TODO。
6. **文档流程旧账**：r8 为 tech 模式故无 PRD.md（r6 夹亦缺 PRD.md），`delivery_contract.test.mjs:47` 因此失败；属既有文档流程缺件，非本轮交付缺陷，由文档产出方处理（本轮已补 ACCEPTANCE.md）。

## 结论

- 代码级交付成立且符合蓝图：唯一主修 `Grade.comp`（LUT 前线性化、后回编码，debug/alpha/布局不动）+ `Compile.py` 重生 `Spirv.inc`（仅 kGradeComp 变）+ memory 一行；驱动/绑定/push/cvar 默认/LUT 数据及其它 pass 均未动。真实 Vulkan 设备执行嵌入的 kGradeComp 4/4 与 CPU 参考一致（旧公式同帧偏差 0.2070），无 P1 open，无架构偏离、无重复实现。
- 但 TECH-CHANGE §4.3 明确「无实机截图不得判过」：部署机 exe 仍是旧 shader，实机 A/B、三模式回归与帧率 p50 无证据（环境受限，非交付缺陷），故不能给 ✅ 通过。与 r6 同例判 **⚠️ 有条件通过**：可进入真机确认；M1–M5 闭合前不应把主修当作实机已验证的最终结案。
- 30 条历史 Real ID AC 不受影响（本轮无相关文件改动）。

验收结论：⚠️ 有条件通过
