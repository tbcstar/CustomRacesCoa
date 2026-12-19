# QA 复验报告（Round 3）· r15 幽影谷 HD 雾深度诊断层

**结论：仍不可验收（非代码缺陷）。** Round 3 两项 P3（R15-QA-04 `lowFrac→skyFrac` 命名、R15-QA-07 `Ready()` 丢弃 pending 前 `CancelRead`）已修复并经独立复核关闭；Round 2 的 P1/P2 回归仍全过。**唯一阻断仍是 R15-QA-01：新 exe 的实机证据缺口**（gate exit 1，3 blockers）；r15 仍只是诊断层，T6 真因修复未做。

## 0. 范围与环境
- 本轮为 **QA Round 3 复验**（只读验收，不改产品代码）；对象 = dev Round 3 修复后的工作区与部署 exe。
- 任务夹 `docs/teamflow/20261219-r15-shadowglen-fog-depth/` 仍只有 `meta.json`、`TECH-CHANGE.md`、`QA-REPORT.md`，缺 `PRD.md`/`ACCEPTANCE.md`；`state/tech.json.blueprintPath` 指向不存在的 `blueprint.json` → 无架构蓝图可依，走通用架构与接口一致性检查。
- 分支 CoA64，HEAD 03c1ac22；`git status --porcelain` = 10 个已修改文件（Tools/comment_budget.json、docs/teamflow/memory.md、WoW/Source/Ui/WorldFrame.cpp、HD/{HdFog.h,HdFog.cpp,HdBloom.cpp,HdGrade.cpp,Shaders/Compile.py,Shaders/Fog.comp,Shaders/Spirv.inc}）+ 未跟踪任务夹；无依赖目录/构建输出/缓存/IDE/密钥噪声。`git diff --stat` = 10 files，+731 −500。
- Round 3 改动（dev 自述，已逐条核实）：`HdFog.cpp` 中 `lowFrac` 字段/日志/`hdFogInfo` 统一改名 `skyFrac`，gate 与 contract 同步；`Ready()` 中 `st = State()` 前逐个 `st.device->CancelRead(p.read)`；`check-r15-async-probe.mjs` 原 P3 WARN 改为硬断言。未改 shader / 阈值 / 默认值 / cvar 名。
- 交付 exe：`bin/Win/CoA64.exe` = 部署 `D:\Game\ascension-live - 副本\CoA64.exe`，20,427,264 B，mtime 均 2026-12-19T10:26:25.570Z，SHA256 `69e2f157a17840ae90f5e8df5960051d312a09606c1d81f4f62ca80543a7080f`；晚于全部 r15 源文件（HdFog.cpp 10:25:39Z）与 HEAD；5 个 `kFog*` 符号各内嵌 1 份，内嵌新格式串 `skyFrac=%.3f`，无 `lowFrac` 字符串。
- 环境：Windows 沙箱（不能驱动游戏实机）；AMD Radeon RX 9070 XT / Vulkan 真 compute；glslang 16.6.0。

## 1. 上轮缺陷复核（对比表；列名非「严重级」，不进缺陷跟踪）

| 编号 | round-2 级 | 上轮问题 | 本轮复核 | 证据 |
|---|---|---|---|---|
| R15-QA-01 | P0 | 实机证据缺口 | **仍 OPEN** | gate exit 1，3 blockers（见 §4）；gx.log 09:58:42.261Z 早于 exe 10:26:25.570Z，`hdDepthProbe` 行 0，最新图片附件 09:40:26.005Z |
| R15-QA-02 | P1 | 同步 `device->Read` 切帧污染 pending clear | **已关闭（回归仍过）** | `check-r15-depthprobe-isolation.mjs` exit 0 PASS 3/3；`HdFog.cpp` 无 `device->Read(` / `FinishFrame` / `WaitSerial` |
| R15-QA-03 | P2 | `afterWorld` 早于 `CaptureCamera` | **已关闭（回归仍过）** | isolation PASS 3/3；WorldFrame.cpp:1793 `CaptureCamera()` → :1794 `DepthProbe("afterWorld")` |
| R15-QA-04 | P3 | `lowFrac` 名实相反（实为 sky 占比） | **已关闭** | `HdFog.cpp` `lowFrac` 6 → 0，`skyFrac` 6；gate 正则消费 `skyFrac`（lowFrac 0）；新 `check-r15-gate-format.mjs` exit 0 PASS 18/18 |
| R15-QA-05 | P3 | 任务夹缺 PRD/ACCEPTANCE，blueprintPath 失效 | **仍 OPEN** | `node --test "Tools/__tests__/*.test.mjs"` exit 1，12/13；`delivery_contract.test.mjs` 5/6（缺 r15 及 r6/r8/r11/r12/r14 文档） |
| R15-QA-06 | P3 | 工艺（craft） | 不适用 | r15 无新增可见 UI，仅诊断 cvar |
| R15-QA-07 | P3 | `Ready()` 用 `st = State()` 丢弃 `pending` 未 `CancelRead` | **已关闭** | `HdFog.cpp` `->CancelRead(` 0 → 1，位于唯一 `st = State();` 之前（`:340`）；async checker 24 → 27 条硬断言全过；`CancelRead` 实现 Effects.cpp:1119-1124 调 `frame::CancelImageRead` + `delete r` |

## 2. 本轮新覆盖的表面（上轮未覆盖）
上轮只证明了异步路径存在；Round 3 改了两处上轮没有断言覆盖的表面：
1. **字段改名后 producer ↔ consumer 契约**：新增 `logs/teamflow/tf-mxu89hu3-6x3286/scripts/check-r15-gate-format.mjs` → exit 0 PASS 18/18：
   - 从 `HdFog.cpp` 提取 `hdDepthProbe %s … skyFrac=%.3f` 与 `fog %.2f raw … skyFrac=%.3f` 两条格式串，printf 占位符数 == 实参数（各 11 == 11），均含 `skyFrac` 不含 `lowFrac`；
   - 提取 `check-r15-acceptance-gate.mjs` 的正则并 `new RegExp` 编译，对按生产者格式构造的 5 个 tag 合成行（每行 12 个捕获组：tag + rect4 + 6 数值）全部匹配；gate `TAGS` 仍为 5 个且与 WorldFrame.cpp 5 处 `DepthProbe("<tag>")` 一致；
   - 已部署 exe 内嵌 `skyFrac=%.3f`、不含 `lowFrac`；`HdFog.cpp` 与 gate 中 `lowFrac` 命中 0。
   说明：未用真实 `gx.log` 跑 gate（沙箱无实机日志），只验证格式可直接被 gate 解析——不伪造证据。
2. **`CancelRead` 生命周期**：复核 dev 更新的 `check-r15-async-probe.mjs` 27/27（非被削弱：检查 `CancelRead` 位于 `st = State()` 前、全文恰 1 处），并对照 `Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Effects.cpp:1119-1124` 确认 `CancelRead` = `frame::CancelImageRead(r->read)` + `delete r`，与 `gx.h:126-129` 接口声明一致；`Ready()` 仅在 `device != st.device` 分支执行，`pending` 只在 `ProbeDepth` 成功入队，此时 `st.device` 必非空。

## 3. 用例与结果（cwd = 工作区；每条命令单独执行，逐条重跑上轮全部 checker）

| # | 检查 | exit | 结果 |
|---|---|---|---|
| C1 | `node logs/teamflow/tf-mxu89hu3-6x3286/scripts/check-r15-scope.mjs` | 0 | PASS 45 asserts, 0 failed（新增 QA 脚本后重跑仍 45/45；允许范围未变） |
| C2 | `node logs/teamflow/tf-mxu89hu3-6x3286/scripts/check-r15-probe-contract.mjs` | 0 | PASS 38/38（上轮 37；新增 skyFrac 断言） |
| C3 | `node logs/teamflow/tf-mxu89hu3-6x3286/scripts/check-r15-depthprobe-isolation.mjs` | 0 | PASS 3/3（Round 2 修复回归） |
| C4 | `node logs/teamflow/tf-mxu89hu3-6x3286/scripts/check-r15-async-probe.mjs` | 0 | PASS 27/27（上轮 24/24+1 WARN；3 条新断言含 CancelRead 与 skyFrac 内嵌） |
| C5 | `node logs/teamflow/tf-mxu89hu3-6x3286/scripts/check-r15-spirv.mjs <glslang>` | 0 | PASS 19/19：31 个 kFog*，重生字节 == 工作区；相对 HEAD 仅 kFogSingle 变 |
| C6 | `node logs/teamflow/tf-mxu89hu3-6x3286/scripts/check-r15-spirv-probe-diff.mjs` | 0 | PASS 6/6：old 30 → new 31 |
| C7 | `node logs/teamflow/tf-mxu89hu3-6x3286/scripts/check-r15-probe-glslang.mjs <glslang>` | 0 | PASS 6/6：Probe writeonly binding 17 set 0 R32f；DepthTex binding 0 |
| C8 | `node logs/teamflow/tf-mxu89hu3-6x3286/scripts/check-r15-exe.mjs` | 0 | PASS 23/23：workspace == deployed `69e2f157…080f`，晚于全部 r15 源文件与 HEAD；5 个 kFog* 各内嵌 1 份 |
| C9 | `python logs/teamflow/tf-mxu89hu3-6x3286/scripts/check-r15-probe-gpu.py` | 0 | PASS 8/8（真 Vulkan compute，AMD RX 9070 XT；debug5 8 带 maxErr 4.75e-4；kFogProbe 768/768 texel 逐位相等） |
| C10 | `node logs/teamflow/tf-mxu89hu3-6x3286/scripts/check-r15-gate-format.mjs`（本轮新增） | 0 | PASS 18/18（字段改名 producer↔consumer 契约，见 §2） |
| C11 | `node Tools/comment_budget.mjs` | 0 | OK（353 grandfathered files） |
| C12 | `git diff --check` | 0 | 无空白错误 |
| C13 | `node --test "Tools/__tests__/*.test.mjs"` | 1 | 12/13：唯一失败 `delivery_contract.test.mjs:34/47`（缺 PRD.md/ACCEPTANCE.md），同 R15-QA-05 |
| C14 | `node logs/teamflow/tf-mxu89hu3-6x3286/scripts/check-r15-acceptance-gate.mjs` | 1 | FAIL 3 blockers，见 R15-QA-01 |

**C14 原文摘要**：workspace/deployed exe sha=`69e2f157…080f` mtime=10:26:25.570Z（PASS sha 相等）；gx.log mtime=09:58:42.261Z newerThanExe=false；hdDepthProbe lines=0；5 个 stage tag 均 NO；attachments scanned=2832，最新图片 09:40:26.005Z；post-deploy screenshots=0 → 3 blockers：gx.log 不晚于 exe；无 hdDepthProbe 行；无晚于 exe 的截图。

## 4. 缺陷表（仅列复验后仍 OPEN 的项）

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
|---|---|---|---|---|---|---|---|---|
| R15-QA-01 | P0 | 验收证据（非代码缺陷） | 用部署 exe 进世界后跑 `node logs/teamflow/tf-mxu89hu3-6x3286/scripts/check-r15-acceptance-gate.mjs` | gx.log mtime 晚于 exe 且含 afterWorld/afterOpaque/afterHdOpaque/afterTransparent/afterFog 五行 `hdDepthProbe`（skyFrac 格式）；有晚于 exe 的实机截图 | exit 1，3 blockers：gx.log 09:58:42.261Z 早于 exe 10:26:25.570Z；hdDepthProbe 行=0；无晚于 exe 的截图（最新附件 09:40:26.005Z） | AC-2、AC-3、AC-4、AC-6、AC-7、AC-8、AC-9 | `node logs/teamflow/tf-mxu89hu3-6x3286/scripts/check-r15-acceptance-gate.mjs` | exit 0、0 blockers |
| R15-QA-05 | P3 | 任务夹文档 | `node --test Tools/__tests__/delivery_contract.test.mjs` | 每个任务夹有 PRD.md/ACCEPTANCE.md；tech.json blueprintPath 有效 | r15 仅 meta.json/TECH-CHANGE.md/QA-REPORT.md（r6/r8/r11/r12/r14 同）；blueprintPath 指向不存在的 blueprint.json；6 tests 5 pass 1 fail | AC-4（追溯） | - | - |

（R15-QA-04、R15-QA-07 于本轮确认关闭，仅见 §1 对比表，不再列入本表。）

## 5. 架构与接口一致性（静态，已执行）
- **接口一致性**：`HdFog.h:13/15` 的 `bool DebugView();` / `bool DepthProbe(const char* tag);` 与 `HdFog.cpp` 定义一致；`HdBloom.cpp:236`、`HdGrade.cpp:277` include HdFog.h 并以 0 参调用 `HD::Fog::DebugView()`；`WorldFrame.cpp` include HdFog.h，恰 5 个不同 tag 的 `HD::Fog::DepthProbe("…")`；`device->BeginRead/PollRead/CancelRead` 与 `GxEffects.h:126-129` 虚函数签名匹配（async checker 27/27、gate-format 18/18 均 PASS）。
- **蓝图**：无注入蓝图（blueprintPath 不存在，见 R15-QA-05）；仅按通用检查。
- **重复实现/抽象**：无新增重复——Fog 判定单点在 `DebugView()`，统计单点在 `RawStats()`，探针单点在 `ProbeDepth()/PollProbes()`；Bloom/Grade 仅各 1 行早退；未见明显破损的既有结构。新增 R32F probe 资源随 `Ready()` 尺寸变化销毁/重建，与既有 scatter/depth 同生命周期。
- **工艺（craft）**：r15 无新增可见 UI（仅 cvar/日志），不适用。
- **残留观察（不影响本轮，不列缺陷）**：`Ready()` 的 `CancelRead` 依赖 `st.device` 仍有效；`GxEffects::Get()` 仅在 context live 时非空且 `g_device` 为进程内单例，本仓 `GxDevDestroy` 只出现在退出路径 → 该分支实际只在首次 null→device 命中（dev 已澄清），修复属防御性。

## 6. 人工补测清单（环境限制，非交付缺陷）
1. **用本轮 exe 采数（解除 R15-QA-01）**：启动已部署的 `69e2f157…` exe → 进幽影谷 → 聊天栏 `/console hdDepthProbe 1` → 站定 ≥2 帧 → `/console hdDepthProbe 0`；`Logs/gx.log` 应出现五行 `hdDepthProbe <tag> rect=… min=… max=… p50=… p90=… p99=… skyFrac=…`（异步，可能晚 1–2 帧；新字段名 `skyFrac`）；随后 gate 应 exit 0。
2. **hdFogDebug 5**：`/console hdFogDebug 5`，确认 Bloom/Grade 旁路下为双通道 raw 编码图（非纯白），`/console hdFogInfo on` 看 `fog x.xx raw … skyFrac=…` 统计；C9 只覆盖 shader 数值行为。
3. **AC-2/3/4 同机位**：幽影谷 (45,74) 14:56 机位截图，用 `python logs/teamflow/tf-mxu89hu3-6x3286/scripts/measure15.py <shot.png>` 量 top35% 三通道均值、亮度≥245 占比、bottom35% 均值；r15 基线 (206.3,149.3,207.9) / 51.3% / (43.9,37.0,40.9)，达标 <200、≤2%、≥(39,36,35)。T6 真因修复仍未做。
4. **AC-6/7/8/9**：Lumenveil / 原本[Vulkan] 同地点逐像素对比；夜晚、r6 沙漠、转向相邻场景；帧率 p50 劣化≤5%；截图必须晚于本轮 exe。
5. 设备切换（分辨率 / visual 切换）时观察异常或卡顿（对应 R15-QA-07 的低概率路径）。

## 7. 结论
- Round 3 两项 P3 确认关闭：`lowFrac→skyFrac`（lowFrac 6→0、skyFrac 6；gate/contract 同步；新增 gate-format 18/18）与 `CancelRead`（0→1，位于 `st = State()` 前；async 27/27）。Round 2 的 P1/P2 回归仍过。
- **仍不可验收**：R15-QA-01 实机证据缺口未变（gate exit 1，3 blockers）；r15 为诊断层，T6 真因修复未做，AC-2/3/6/7/8 无实机结论。**不是代码缺陷，勿派 dev 返工**，需用户用已部署的 `69e2f157…` exe 进游戏采数。
- R15-QA-05 文档缺口仍在（非本轮代码）。

## 验证证据（本轮 QA 执行的命令，全部 cwd 工作区）
- `node …/check-r15-scope.mjs` → 0 PASS 45/45（新增脚本后重跑 → 0 PASS 45/45）
- `node …/check-r15-probe-contract.mjs` → 0 PASS 38/38；`…check-r15-depthprobe-isolation.mjs` → 0 PASS 3/3；`…check-r15-async-probe.mjs` → 0 PASS 27/27
- `node …/check-r15-gate-format.mjs`（新增）→ 0 PASS 18/18
- `node …/check-r15-spirv.mjs <glslang>` → 0 PASS 19/19；`…check-r15-spirv-probe-diff.mjs` → 0 PASS 6/6；`…check-r15-probe-glslang.mjs <glslang>` → 0 PASS 6/6
- `node …/check-r15-exe.mjs` → 0 PASS 23/23；`python …/check-r15-probe-gpu.py` → 0 PASS 8/8（真 Vulkan compute，AMD RX 9070 XT）
- `node …/check-r15-acceptance-gate.mjs` → 1，3 blockers；`node --test "Tools/__tests__/*.test.mjs"` → 1，12/13；`node --test Tools/__tests__/delivery_contract.test.mjs` → 5/6；`node Tools/comment_budget.mjs` → 0；`git diff --check` → 0
- 缺陷类命中数复算：`HdFog.cpp` lowFrac 6→0、skyFrac 6；`->CancelRead(` 0→1、`st = State();` 1；gate lowFrac 0、skyFrac 1；exe 含 `skyFrac=%.3f` 不含 `lowFrac`。