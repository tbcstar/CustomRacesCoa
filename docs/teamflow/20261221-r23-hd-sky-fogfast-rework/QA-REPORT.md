# r23 · HD 天空碎块返工 + hdFogFast 收敛 — QA-REPORT

- 需求 req-23 · runId `tf-mxw3qexh-bekvok` · 分支 CoA64 · 基线 `9b4abd9a` · 任务夹 `docs/teamflow/20261221-r23-hd-sky-fogfast-rework/`
- QA 依据：`TECH-CHANGE.md`（合同）、`TECHNICAL.md`（dev 自检）、源码与可执行产物。QA 未改源码/冻结文件/部署件。
- **结论：离线通过、有条件通过（未发现 P0–P2 缺陷；P3 观察 4 条，不阻断）。实机画质/性能未测，待人工实机验证，阻断无条件验收，不得记作已修复。**

## 1. 验证范围与环境

- 改动：`HD/HdSky.cpp/.h`、`HD/HdFog.cpp`、`HD/Shaders/Fog.comp`、`HD/Shaders/Spirv.inc`、`Tools/__tests__/r22_sky_contract.test.mjs`、新增 `r23_sky_fogfast_contract.test.mjs` 与任务夹；`comment_budget.json`、`memory.md`；另有一处既有脏文件 `20261220-r22-hd-sky-fragment-perf/ACCEPTANCE.md`（非本轮产生，未触碰）。
- 未改边界已复核：`DayNight.cpp`、`DayNightRender.cpp`、`World.cpp`、`WorldFrame.cpp`、`HdStages.h/.cpp`、`Client_CVar.cpp` 对基线零 diff；CloudPS/CloudVS 逐字节同基线。
- 构建产物：`bin/Win/CoA64.exe` = 20,495,360 B，mtime 2026-12-21 01:40:03 +08:00，SHA256 `127D09E9A3FCD02254653A691E12A27455CD058FCAD61D1BA1FDEA86ABEF2D05`（同 TECHNICAL §4）；实测新于 HdSky.cpp/.h、HdFog.cpp、Spirv.inc。部署件 `D:\Game\ascension-live - 副本\CoA64.exe` 未变（SHA256 `B95EA8C2E317DDE75C6F4C16D4FD6992BFFF32C89DBCF423284AF04A3E3D096F`）。
- 环境：Windows；Node v22.18.0；fxc 10.0.26100.0；glslang 16.6.0；VS 18 `vcvars64.bat`。无运行中游戏客户端、无 GPU PresentMon 采集条件，因此像素观感与性能未执行；本机有 `CoA::Hd::Available()` 的系统态，属既有环境差异。
- QA 探针：`logs/teamflow/tf-mxw3qexh-bekvok/scripts/qa-r23-dxbc.mjs`、`.../qa-r23-spirv-embed.mjs`（仅检查脚本；日志目录为瞬态，不提交）。

## 2. 用例与结果（全部为 QA 本轮实际执行）

| 编号 | 检查 | 命令 | 结果 | 判定 |
|---|---|---|---|---|
| QA-01 | r23 合同机器闸（白名单/冻结/删除项/六带/诊断/生成物一致/fxc/测试/注释/budget） | `node docs/teamflow/20261221-r23-hd-sky-fogfast-rework/scripts/check-r23-contract.mjs` | exit 0，34 passed / 0 failed；人工 TODO 未计入 | 通过 |
| QA-02 | 全量 Node 测试 | `node --test "Tools/__tests__/*.test.mjs"` | exit 0，54/54 passed | 通过 |
| QA-03 | r22 减法 + r23 新契约测试 | `node --test Tools/__tests__/r22_sky_contract.test.mjs Tools/__tests__/r23_sky_fogfast_contract.test.mjs` | exit 0，14/14 passed | 通过 |
| QA-04 | 注释棘轮 | `node Tools/comment_budget.mjs` | exit 0，`OK, 349 grandfathered files` | 通过 |
| QA-05 | 差异/工作树卫生 | `git diff --check`；`git status --porcelain` | diff exit 0（仅 LF→CRLF 提示）；status 仅预期 9 个 M + 2 个 `??`（r23 跑完后 `Data/`、`WTF/` 已清理、不在 status）；无依赖/构建产物/IDE/密钥 | 通过 |
| QA-06 | 已编译 SkyPS 真读六带 | `node logs/teamflow/tf-mxw3qexh-bekvok/scripts/qa-r23-dxbc.mjs` | exit 0，36/0。fxc `ps_3_0` 编译成功；反汇编实际引用 c26 c27 c28 c29 c30 c31 c32（无 c9..c19，无 >c32），有 `lrp`/trig 链（例：`add r5.xyz, -r4, c32`；反汇编注释将 c32 映射到 c_band5） | 通过 |
| QA-07 | 新产物确实进了 exe | 同上（字符串检查）+ `node .../qa-r23-spirv-embed.mjs` | 36/0 中 exe 含 `c_band5`、`hdFogFast=absent`、`hdSkyDiag %s`、`hdSky=%d state=%s ps=%s info=%s`；不含 `hdSkyFix`/`FastBit`/`c_zenith`。嵌入探针 exit 0，10/0：5 个 SPIR-V 数组首 96B 与末 64B 均在 exe 中，magic 0x07230203 | 通过 |
| QA-08 | 六带分段公式数值核对（独立同式模型，不替代实机像素） | `qa-r23-dxbc.mjs` | exit 0：天顶 u≈0→band0，地平线 u≈0.25→band5，地平线下 clamp band5；u 随仰角单调；5 个节点连续；knot0..5 分别返回 band0..5 | 通过（仅公式） |
| QA-09 | 既有 CoA 客户端检查 | `$env:VCVARS=<vcvars64>; cmd /c Tools\coa\check.bat`（干净 Data/WTF，随后再次清理） | exit 1，1125 tests / 2 failed = 既有 `CoA/Tests/DxvkTest.cpp:92`、`CoA/Tests/StreamlineTest.cpp:111`，无新增。带 Data/WTF 残留复跑曾 4 failed（多 HotPatchTest.cpp:216、RealmDataTest.cpp:27），清理后回到 2，符合既有非幂等 | 既有红，非本交付引入 |
| QA-10 | 交付物是否有可执行主路径证据 | 组合：构建产物新鲜度/哈希 + 新标记嵌入 + c26..c32 反汇编 + 契约测试 | 通过（见上）；未在 QA 阶段重跑完整编译（使用 dev 已构建 exe，mtime 新于全部源文件且 hash 与 TECHNICAL 一致） | 通过（离线） |

**QA 未伪通过项**：实机 60s 画质、HdSky-* 4 模块重译与 SHA256、真实 GPU 的 hdSkyDiag/hdFogDiag 判读、PresentMon/CapFrameX 性能 A/B 均未执行 → §5 人工补测清单。QA 侧不把包含旧 cvar 的 Config.wtf 行为当作已验证。

## 3. 接口一致性与架构核对（蓝图 = 注入架构段 + TECH-CHANGE）

| 调用点 | 被调符号（声明 / 定义） | 形状核对 | 结果 |
|---|---|---|---|
| `DayNightRender.cpp:182/192/236/246`（零 diff） | `HD::SkyBeginDraw(int32_t)` `HD::HdSky.h:20` / `HdSky.cpp:379`；`HD::SkyEndDraw()` `:22` / `:461`；枚举 `SkyPass_Dome=0` `SkyPass_Clouds=1` `HdSky.h:12-15` | 实参为枚举值可隐式转 int32_t；成对调用只在返回 true 时 EndDraw | 一致，exe 链接成功 |
| `HdFog.cpp:470` | `size_t HD::SkyDiagText(char*, size_t)` `HdSky.h:25` / `HdSky.cpp:467` | 实参 `char sky[600]`→`char*`，`sizeof sky`→`size_t` | 一致 |
| `HdSky.cpp:363` | 同上 | `char text[640]`→`char*`，`sizeof text`→`size_t` | 一致 |
| `HdSky.cpp` PS 常量上传 | `kPsFirst=20` `kPsCount=13` → c20..c32；`c_sky c26`，`c_band0..5 c27..c32` | `CGxDevice::s_shadowConstants[].constants` 容量 `ShadowConstants::Count=1024`（`Engine/Source/Gx/CGxDevice/CGxDevice.h:39-46`），c32 越界不可能；`s_savedPs` 同步改为 13×4 | 一致；反汇编已证 c26..c32 被读 |
| `HdFog.cpp` 常量与 flags | `sizeof(Parameters)==37*16`；`p.flags.x=refMask`；无 flags.y 写入；shader `c_ref=fog.flags.x` | `HdFog.h` 四个入口未改；`BuildLayers/Parameters` 未改布局 | 一致 |

- 蓝图一致性：未新增模块；`HdSky` 独占四模块 HLSL 生命周期、就绪态与 SkyPS FNV-1a64 指纹；`HdFog` 只调用 `HD::SkyDiagText`（全仓调用点仅 HdSky 内部与 HdFog.cpp:470），未复制状态探测；r19 阶段链/`HdStages` 装配未动；`Fog.comp→Spirv.inc` 仍为 Compile.py 单向生成（checker 在临时目录重跑比对一致）。
- 重复实现/抽象：`SkyBand` 的 6 个节点数值在 HLSL 与冻结的 `DayNight.cpp:190` `s_skyThetaTable` 各存一份；本期两者一致（数值模型 knots 与源码断言），但没有跨文件绑定断言，未来改 DayNight 表时可能漂移（非阻断观察，不另列 P 级缺陷）。`HdFog` 诊断复用同一文本，无第二套指纹逻辑。既有结构未被破坏。
- 未发现需要 P1「架构」缺陷的偏离；未发现重复安全包装/存储适配器漂移之类问题。

## 4. 缺陷/观察表（HOST 导入格式）

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
|---|---|---|---|---|---|---|---|---|
| QA-R23-01 | P3 | 天空诊断（新 SkyDiagText） | 读 `HdSky.cpp:210-238` 与 `:467-485`；启动期 `StateCompiling` 时 `HdFog.cpp:470` 每帧调用 `SkyDiagText` | 主线程读取诊断文本时不与编译线程写入竞争 | `SkyDiagText` 无状态门地逐字节读非原子 `s_threadInfo`，而编译线程正 `snprintf` 写它；日志 `info=` 可能撕裂（仅诊断文本，缓冲区有界，不影响画面/不崩） | 诊断合同（TECH-CHANGE §4.1/§6） | - | 建议仅在 `s_state` 为 Ready/Failed 后读，或加锁/原子快照；修复后可复跑 `qa-r23-dxbc.mjs` |
| QA-R23-02 | P3 | 天空诊断 API 返回语义 | 读 `HdSky.h:24-25` 注释与 `HdSky.cpp:467-485` 的 `snprintf` 返回 | 注释称返回实际写入字符数 | 截断时返回 `snprintf` 的“本应写入长度”而非实际写入数；当前 600/640 缓冲与最长约 360B 输出下不触发，属潜在语义偏差 | 诊断 API 合同 | - | 可改为 `min(returned, size-1)` 或修正注释；当前调用方不使用返回值 |
| QA-R23-03 | P3 | 雾诊断 flags.x | 读 `HdFog.cpp:464-478` 与 `:500-560`：`LogFogDiag` 在 World 开头、所有早退之前 | 诊断行只报当帧真正上传的 `flags.x` | 无雾数据/无设备/`Ready` 失败等早退帧仍先打印 `flags.x=<ref>`，而该帧未进 `BuildLayers`、未设置常量；属“配置值”而非“当帧生效值” | 诊断合同（flags.x 当帧值） | - | 可把 `LogFogDiag` 移到实际构建常量成功后或显式标注未派发；不影响常量布局与数值 |
| QA-R23-04 | P3 | CoATests 幂等（既有，非本轮） | 先跑 `cmd /c Tools\coa\check.bat`（残留 `Data/`、`WTF/`）再同 cwd 复跑 | 复跑结果与首跑一致 | 残留后 4 failed（多 `HotPatchTest.cpp:216`、`RealmDataTest.cpp:27`）；清残留后 1125/2 既有红；`Data`、`WTF` 未被 `.gitignore` 覆盖但当前均已清掉、`git status` 无它们 | 回归/版本控制（既有） | - | 沿用 r22 的 P3 观察；本轮测试后已删除自产残留 |

**开放 P0–P1–P2 缺陷：未发现缺陷。** 上表四条均为 P3 观察，不阻断；其中 QA-R23-04 为既有问题。

## 5. 人工补测清单（环境限制，非交付缺陷；均未测 = 未通过）

| 编号 | 项目 | 方法 / 工具 | 通过判据 |
|---|---|---|---|
| M1 | 实机画质 | 新 exe 进 AR 幽影谷同机位，默认 `hdSky=1` 等 60s；分别 `hdSky 2`、`hdPostfxFogRef 2`、`hdFog 0`；旧命令 `hdSkyFix`/`hdFogFast` 不再存在 | 默认、ref 2 均无深紫碎块/斜带；`hdSky 2` 保 3.3.5 观感；`hdFog 0` 无暗斑；r18 曝光阈值（top35<200、≥245≤2%、bottom35≥基线 90%）仍满足；截图回填 |
| M2 | HdSky-* 4 模块重译 + SHA256 | 新 exe 启动一次生成 `VulkanShaders*\hd-pending\HdSky-*.bin` → `python Tools/HdMaterials/install_hd_shaders.py --client "<验收客户端>"` → 重启；读 `gx.log` | 4 个 HdSky 模块重译并回填 SkyVS/SkyPS/CloudVS/CloudPS 与 manifest 的 SHA256，指纹匹配；`hdSkyDiag` 有 `state=ready` 且 `ps=` 非 `none` 的 16 位十六进制 |
| M3 | 诊断日志 | 实机改 `hdFog`/`hdPostfxFogRef`/`hdSky`，读 `gx.log` | `hdSkyDiag` 只在 mode/state/ps 变化时一行；`hdFogDiag` 随 fog/ref/sky 变化，始终含 `hdFogFast=absent`，且值与当帧命令/生效一致 |
| M4 | 性能 A/B | 关闭 vsync/帧率上限；PresentMon 或 CapFrameX 采集 GPU 时间与帧时间（3 轮） | 只有合格 A/B CSV 且 GPU 时间 p50 改善≥3%、帧时间 p50 改善≥2%、p99 不劣化，才可另立需求恢复 F1/F2；本轮按“未测=未过”保持撤回 |

## 6. 结论

- **离线通过、有条件通过。** 代码/契约层无 P0–P2 缺陷；可执行证据：机器闸 34/34、全量 node 54/54、r22+r23 14/14、预算 OK、diff 卫生干净；独立探针 36/36 + 10/10（编译后 SkyPS 反汇编实读 c26..c32 并含 6 带插值链；5 个 SPIR-V 数组与新 HLSL 标记嵌入 exe；exe 与部署件哈希核对）。
- **条件（阻断无条件验收）**：M1–M4 全部未在真实客户端/GPU 上执行，属环境限制；`HdSky-*` 四模块 SHA256、实机画质、日志判读、性能 A/B 仍「待人工实机验证」。r22 的“hdSkyFix 顶点色因果”未被本 QA 证实，根因亦保持待人工实机证据。
- 实机通过前不得写“已修复碎块/性能已改善”；F1/F2 撤回状态按合同保留。