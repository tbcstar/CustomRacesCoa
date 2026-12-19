# QA 功能测试报告 · r8 AR 剩余过曝（Grade LUT 线性光域修复）

- 任务夹：`docs/teamflow/20261219-r8-exposure-residual-fix/`；分支 CoA64；HEAD `3c5ebb6a`；工作区仅 3 文件改动（`Grade.comp`、`Spirv.inc`、`docs/teamflow/memory.md`）。
- **结论：暂不可判过（P1 open ×0）。** 代码级、构建级、SPIR-V 一致性、数值级与真实 Vulkan 设备上的 compute 执行验证均通过；但 TECH-CHANGE §4.3 明确「实机必做…无实机截图不得判过」，实机 A/B 与三模式回归在本沙箱不可执行（环境受限，非交付缺陷），须完成 §4 人工补测 M1–M5 后方可判过。

## 1 范围与环境
- 交付范围：AR-only 的 HD 颜色分级 pass。`Grade.comp` else 分支由「gamma 帧直接采线性 LUT」改为 `pow(max(c,0),2.2) → Lut(线性) → mix(strength) → pow(1/2.2)`；debug 分支、alpha、Lut()、绑定、push 布局、驱动、cvar 默认、LUT 数据均未改；`Spirv.inc` 由 glslang 16.6.0 经 `Compile.py` 重生。
- 验证环境：Windows；Python `C:\Program Files\python\python.exe` 与打包 Python（含 numpy）；Node v22.18.0（`node --test` 可用）；VS 18 vcvars64 + cl/cmake；glslang 16.6.0 `C:\Users\yuan\AppData\Local\Temp\glslang-16.6.0\bin\glslang.exe`；**真实 Vulkan 设备 AMD Radeon RX 9070 XT（Vulkan 1.4.367）可用于 headless compute**。
- 实机不可执行证据：部署机 `D:\Game\ascension-copy\CoA64.exe` 为 14:30:59、sha256 `1dd3ea91…`，二进制内仅含**旧** kGradeComp（不含新）；本轮构建产物 `bin/Win/CoA64.exe` 为 14:46:53、sha256 `5a432819…`，仅含**新** kGradeComp（853 words / 3412 B，sha256 `654fbf35…e53cb`），晚于 `Spirv.inc` 14:43:31。未部署、未启动客户端；实机截图不可得。

## 2 执行验证（命令 + 退出码 + 断言）
| # | 命令 | 退出码 | 结果 / 断言 |
|---|---|---|---|
| V1 | `python logs/teamflow/tf-mxu0yw7u-01x1nq/scripts/check-r8-grade-spirv.py <glslang.exe>` | 0 | 30 符号仅 `kGradeComp` 变（812→853 words）；fresh glslang 16.6.0 直编 Grade.comp == 嵌入 kGradeComp；`GRADE SPIRV CHECK PASS` |
| V2 | `<bundled python> logs/teamflow/tf-mxu0yw7u-01x1nq/scripts/check-r8-delivery-scope.py <glslang.exe>` | 0 | 17/17 PASS：范围恰 3 文件、memory 仅 r8 一行、else 仅 2→3 行、debug/alpha 逐字保留、`Compile.py` 全表重生字节一致（sha256 `ea5935de…92b5`, 802475 B, 30 数组）、15361 个 [0,1] 半浮点 strength=0 最大误差 5.96e-8（0/1 端点精确）、lin∈[0,1]、随机 20 万输出∈[0,1]、5 个 cvar 默认仍为 1 |
| V3 | `python logs/teamflow/tf-mxu0yw7u-01x1nq/scripts/check-r8-grade-gpu.py`（本轮新增，真实 GPU） | 0 | **GPU GRADE CHECK PASS 4/4**：从 `Spirv.inc` 抽 kGradeComp → Vulkan compute（20×16 RGBA16F storage，LUT 1024×32 线性采样，绑定 0/1/17，16B push），对照 CPU 双线性参考：C1 blend=0/strength=1 maxErr 5.66e-4；C2 blend=.35/strength=.5 maxErr 5.06e-4；C3 strength=0 恒等 maxErr 4.88e-4；C4 debug=1 左 8 列原样+2 列白线(x=8,9)+右 10 列分级 maxErr 5.66e-4；alpha 全像素逐位不变；24×16 超发线程被 `pixel>=size` 守卫。同帧若为旧 gamma 直采公式偏差最大 0.2070 → 证明执行的确是修复后 SPIR-V |
| V4 | `cmd /c logs\teamflow\tf-mxu0yw7u-01x1nq\scripts\build-wow.bat` | 0 | `Wow` 目标增量构建成功（T2 14:46:53 已重编 9 个含 Spirv.inc 的 obj + WorldClient.lib + CoA64.exe；本轮增量 no-op，exit 0） |
| V5 | `node --test "Tools/__tests__/*.test.mjs"` | 1 | 12/13 通过；唯一失败 `delivery_contract.test.mjs` D4：`task folders missing artifacts: 20261219-r6-azeroth-exposure-hang/PRD.md, 20261219-r8-exposure-residual-fix/PRD.md, 20261219-r8-exposure-residual-fix/ACCEPTANCE.md`（既有文档流程缺件，非本次 3 文件引入；见 §6 B1） |
| V6 | `git diff --check`；`git status --porcelain` | 0 | 无空白问题；写本报告前仅 3 个 M 文件（Grade.comp / Spirv.inc / memory.md），无未跟踪污染；`out/`、`bin/`、`logs/`、`__pycache__/` 均被 `.gitignore` 覆盖；`QA-REPORT.md` 为本轮唯一新增交付物 |
| V7 | exe 字节嵌入检查（见 §1 数据） | 0 | 构建产物含新 kGradeComp 不含旧；部署机 exe 含旧不含新 |

## 3 功能边界、接口一致性与架构核查（M3 轻量 + 0a/0a2）
- **架构蓝图符合性：符合。** 蓝图要求「不抽新模块、唯一主修 Grade.comp + 重生 Spirv.inc + memory 一行、驱动/Fog/Bloom/HdSky/Frame 全不动」。实际 diff 仅 `Grade.comp`（+3/-2 行）、`Spirv.inc`（仅 kGradeComp）、`docs/teamflow/memory.md`（r8 行替换）；没有新增模块、没有触碰备选 pass 或 cvar；memory 未加历史段落。
- **接口一致性（静态）**：`HD::Grade::Ready` 调 `device->CreateProgram(kGradeComp, sizeof kGradeComp, "HD Grade")`（HdGrade.cpp:254）与 `GxEffects::Device::CreateProgram(const uint32_t*, size_t, const char*)`（GxEffects.h:105）签名一致；`Compute` 的 `program/groupsX/groupsY/textures[0..1].linear/images[0]/push/pushBytes` 字段存在（GxEffects.h:43-48,72-82；HdGrade.cpp:311-321），分组 `(width+7)/8, (height+7)/8` 与 `local_size 8×8` 一致；绑定 set0 b0/b1 sampler2D、b17 rgba16f image2D、push_constant vec4 未变，GPU harness 按同布局实跑通过；装配点 `WorldFrame.cpp:1879 Fog → 1892 Bloom → 1893 Grade → 1894 Frame::Close` 保持，`Frame::Close` 亦在 1846 调用；`HD::Frame::Open/Close` 声明未动。
- **重复实现 / 抽象**：gamma↔linear 在 Grade/Fog/HdSky 的 inline 重复是既有事实；蓝图为不扩大面积明确不抽 GLSL include，本轮未新增重复实现或坏结构。**无架构缺陷。**
- **数值边界**：`strength=0` 时 `pow(pow(c,2.2),1/2.2)=c`（含 0/1，最大 1 ulp 半浮点误差）；输入 LUT 前 `lin∈[0,1]`；任意 LUT/strength 下输出经 clamp 后 ∈[0,1]；c>1 的 HDR 输入与旧版同样被 clamp 到 1，无新增截断路径；负值被 `max(c,0)` 归零，alpha 走 `original.a` 不受影响。
- **工作区卫生**：`git status --porcelain` 仅有 3 个已授权改动文件；无依赖/构建产物/缓存进入版本控制；`logs/` 仅本轮临时检查脚本（不入库）。

## 4 人工补测清单（环境限制，非交付缺陷；来自 TECH-CHANGE §4.0/§4.3，前置：先部署 `bin/Win/CoA64.exe`，当前部署机 exe 不含本修）
### 4.1 实机 A/B 表（TECH-CHANGE §4.0 原表；AR 幽影谷 (45,74) 14:00 朝太阳同机位，每步只改一项并整屏截图）
| # | 操作 | 判读 |
|---|---|---|
| 0 | 记录 GetCVar hdGradeInfo、hdForeverInfo | 应见 LUT 8248427 (100%)…strength 1.00、85 ambient settings |
| 1 | hdGradeDebug 1 | 中线左=未分级、右=分级。左正常右白 ⇒ Grade 推手；左也白 ⇒ 上溯到 #2–#5 |
| 2 | hdGradeDebug 0; hdGrade 0 | 恢复 ⇒ Grade 必要（配合 #1 定主因） |
| 3 | hdGrade 1; hdBloom 0 | 恢复 ⇒ Bloom |
| 4 | hdBloom 1; hdFog 0 | 恢复 ⇒ Fog |
| 5 | hdFog 1; hdSky 0 | 恢复 ⇒ HdSky；与 #0 逐像素一致 ⇒ HdSky 未参与（skybox 路径） |
| 6 | hdTerrainLight 0 | 对照，不应变好；变好则另认 |
结束后全部恢复默认（1/1/1/1、debug 0）。判读只看截图（255 白块有无），不靠「感觉暗了一点」。
### 4.2 截图与回归判定（TECH-CHANGE §4.3）
- 必做截图：AR 幽影谷 (45,74) 14:00 同机位修前/修后各 1 张；`hdGradeDebug 1` 一张；`hdGrade 0` 一张；AR 夜晚 1 张；r6 沙漠场景 1 张不回归。
- 通过判据：`hdForeverInfo` 仍 85 ambient settings；上半均 < 200 且无连续 255 白块（太阳盘除外）；远树恢复本色；`hdGradeInfo` 仍有 LUT。
- 回归底线：AR / Lumenveil / 原本[Vulkan] 各进同地点一次均不出现过曝或变黑；Lumenveil 与 stock 画面逐像素不变；帧率 p50 劣化 ≤5%；无新崩溃、无新启动报错。
### 4.3 补测项
| 项 | 内容 | 方法 / 工具 | 通过判据 |
|---|---|---|---|
| M1 | 部署新 exe 与 AR 同机位修前/修后截图 | 部署 `bin/Win/CoA64.exe`（14:46:53，sha256 `5a432819…`），AR 幽影谷 (45,74) 14:00，整屏截图 | §4.2 截图判据全过（上半均 <200、无连续 255 白块、远树本色、85 ambient settings、hdGradeInfo 有 LUT） |
| M2 | hdGradeDebug 1 与 hdGrade 0 对照 | 同机位 `/console cvar hdGradeDebug 1` 截图；恢复 0 后 `/console cvar hdGrade 0` 截图 | 分屏左正常右不再从正常变 clip；hdGrade 0 与 1 接近（仅轻微调色，非整体 +0.5EV） |
| M3 | 三模式回归（AR / Lumenveil / 原本 Vulkan） | 各进同地点一次并截图对比；night + r6 沙漠各 1 张 | 均不出现过曝/变黑；Lumenveil 与 stock 逐像素不变；无新崩溃/启动报错 |
| M4 | 帧率 p50 回归 | 实机帧时统计（WorldPerf.log 或 CSV），改前/改后同机位 | p50 劣化 ≤5% |
| M5 | 若主假设不成立按 §4.2 单点 A/B | 以 4.1 #0–#6 的截图判读为准，每次只关一项；备选 pass 修改须独立 commit | 依据截图确定唯一 pass，不叠加、不盲改 |

## 5 缺陷表（本轮）
| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
|---|---|---|---|---|---|---|---|---|
| — | — | — | — | — | — | — | — | — |
**未发现缺陷**（P0/P1/P2 open ×0）。实机不可执行属环境受限（§4），不计缺陷；既有文档缺件见 §6。

## 6 既有/基线问题（非本轮交付引入，不计入缺陷表）
- **B1（文档流程）**：`docs/teamflow/20261219-r8-exposure-residual-fix/` 目前仅有 `meta.json` 与 `TECH-CHANGE.md`；缺 `PRD.md`、`ACCEPTANCE.md`（r6 夹也缺 `PRD.md`）。因 `meta.json.mode="tech"` 不被 `delivery_contract.test.mjs` 的 patch 豁免，V5 因此红 1 项。QA 按边界只写本 `QA-REPORT.md`，缺件应由文档产出方/lead 补落盘。
- **B2（部署状态）**：部署机 `D:\Game\ascension-copy\CoA64.exe` 仍是 14:30:59 旧 shader 版本（含旧 kGradeComp）；实机验证前必须替换为 `bin/Win/CoA64.exe`（14:46:53，含新 kGradeComp），否则任何实机截图都不能作为本修证据。
- **B3（旧账）**：r6 的 M1–M4 实机项仍未做（记忆与 r6 QA-REPORT 已记录），与本次不混记。

## 7 结论
**暂不可判过（P1 open ×0）。** 本修的核心目标（Grade LUT 线性光域换算）已用真实 Vulkan 设备执行嵌入的 `kGradeComp` SPIR-V 验证：gamma→线性→LUT A/B→strength→回编码 4/4 数值场景通过（最大误差 ≤5.7e-4，RGBA16F 精度量级），strength=0 恒等、debug 分屏/白线与 alpha 保留逐项通过；`Grade.comp` 与 `Spirv.inc` 同源、仅 kGradeComp 变化、`Compile.py` 全表重生字节一致；`Wow` 构建 exit 0 且 exe 已嵌入新 shader；范围仅 3 文件，符合蓝图，接口一致，无架构缺陷。

按 TECH-CHANGE §4.3「实机必做…无实机截图不得判过」，且当前部署机 exe 仍是旧 shader，本轮缺少真实客户端截图与三模式/帧率回归（环境受限，非交付缺陷）。待 §4 的 M1–M5 由人工补测并附截图判定后，本交付可判通过；在此之前结论保持「待实机验证」，不判过。