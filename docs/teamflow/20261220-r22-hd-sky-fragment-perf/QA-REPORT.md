# r22 · HD 天空碎块修复 + HD 雾步进性能 — QA-REPORT（第 3 轮 · 回修复验）

- 需求：r22 · 基线 `e2572e40`（CoA64）· runId `tf-mxv6b3mf-h2bhyc`
- 契约：`docs/teamflow/20261220-r22-hd-sky-fragment-perf/TECH-CHANGE.md`（§4.1 T1 门、§6.1 机器门、§6.2 画质、§6.3 性能、§6.4 六步取证）
- 轮次：dev 第 2 轮回修（10:01，仅 `TECHNICAL.md` 追加 §9）后的**复验轮**（2026-12-20 10:02–10:05 +08:00）· 上轮：09:59 QA-REPORT（第 2 轮）
- **结论：✅ 离线可验项全部通过，开放 P0–P2 缺陷为 0；⚠️ 未达无条件验收通过** —— T1 定因门（QA-R22-02）经 dev 第 2 轮确认属实机环境限制，按规则转入「人工补测清单」，状态仍是「待人工实机验证」；V1–V5、§6.3 CSV、HdSky-* 模块重译、部署副本全部待人工回填。判定：**有条件通过（离线通过 / 实机待人工）**。

## 1. 本轮改动面（dev 第 2 轮，10:01）

- **零源码、零默认值、零测试改动**：唯一变更 `docs/teamflow/20261220-r22-hd-sky-fragment-perf/TECHNICAL.md`（10:01:38，19096 B，末尾追加 §9 复核记录）；`state/dev.json` 同步写盘。
- 源码 mtime 与上轮一致：`HdSky.cpp` 09:43:35、`HdFog.cpp` 09:43:38、`Fog.comp` 09:43:37、`Spirv.inc` 09:43:43、两闸（r22 test / check-r22-contract）09:56:49。
- 产物未变：`bin/Win/CoA64.exe` 20,494,848 B、mtime 09:44:35、SHA256 `B95EA8C2E317DDE75C6F4C16D4FD6992BFFF32C89DBCF423284AF04A3E3D096F`；增量构建 exit 0 且无重链（mtime/哈希未变）。
- 部署副本 `D:\Game\ascension-live - 副本\CoA64.exe`：SHA256 `9A5573FDB939AC8974A74FD8FA81B164B9262C9DB436C616A42CFB67BD48954E`、mtime 09:17:03（r21 构建）未动 → r22 新 exe **尚未部署**。
- 工作树（`git status --porcelain`）：`M Tools/__tests__/cape_r21_contract.test.mjs`、`M WoW/Source/WorldClient/HD/HdFog.cpp`、`M .../HdSky.cpp`、`M .../Shaders/Fog.comp`、`M .../Shaders/Spirv.inc`、`M docs/teamflow/20261220-r21-spring-cloak-physics/ACCEPTANCE.md`、`M docs/teamflow/memory.md`、`?? Tools/__tests__/r22_sky_contract.test.mjs`、`?? docs/teamflow/20261220-r22-hd-sky-fragment-perf/`；无依赖/构建产物/缓存/密钥噪声（`out/`、`bin/Win/` 被忽略）。

## 2. 上轮缺陷复验对照（对照表，不进 §5 开放缺陷表）

| 编号 | round-2 级 | 功能模块 | 上轮发现 | 本轮复验证据 | round-3 级 | 状态 |
|---|---|---|---|---|---|---|
| QA-R22-01 | P1 | 契约闸 / 集成 | 两闸 whitelist 误挂 r21 后置改动 | 两闸仍绿：`node --test Tools/__tests__/r22_sky_contract.test.mjs` → exit 0，7/7；`check-r22-contract.mjs` → exit 0，29 passed / 0 failed；全量 node 47/47；反证探针 22/22（pin 逐字节生效、越界仍红） | 已关闭 | **已修复（保持关闭）** |
| QA-R22-02 | P2 | 过程门禁（T1 定因） | T1 六行/根因仍「待人工实机验证」，但默认已改 `hdSkyFix=1`/`hdFogFast=1` | `node logs/.../qa-r22-t1-gate.mjs` → exit 1，T1 rows 6/6，pending 7；`TECHNICAL.md` §2 未变；dev 第 2 轮确认本机无运行中客户端、无法执行游戏内 `/console` A/B 截图，零代码改动 | 人工补测（环境限制） | **不属可离线修复的代码缺陷 → 转 §4 人工补测；状态仍「待人工实机验证」，阻断无条件验收** |
| QA-R22-03 | P3 | hdSkyFix 观感 | 重建式只用 band0/band5 + sqrt(d.z)，未含 4 条中间带与 face highlight | 源码未动，结论保持 | P3 观察 | 仍开放（待 V1/V2） |
| QA-R22-04 | P3 | hdFogFast F2 近似 | 所有非天空像元改绝对二次分层（D=20/range=200：32→11 步） | 源码未动；`qa-r22-fog-math.mjs` exit 0 复现同数 | P3 观察 | 仍开放（待 V1/V4 对照） |
| QA-R22-05 | P3 | CoATests 幂等（既有） | 旧 cwd 二次运行多 2 红（R19-QA-05） | 新建空 cwd 首跑 1125 tests / 2 failed（既有 Dxvk/Streamline） | P3 观察 | 仍开放（既有） |
| QA-R22-06 | P3 | 契约闸可移植性 | `core.autocrlf=true`，pin 为工作树原字节 SHA-256（当前 LF） | 源码未动，pin 当前吻合 | P3 观察 | 仍开放 |

**QA-R22-02 处置说明**：本轮按 [Environment limits] 规则执行——它需要游戏内 `/console` cvar A/B 截图（A0–A5 + `hdFogDebug 2/5`），属环境限制、非交付缺陷，**不得记为已修复或通过**。dev 第 2 轮已证明该门无法靠改代码关闭（默认 1 是 TECH-CHANGE §4.2/§4.3/A1 明文，改回 0 会令两闸转红），故不再作为 dev 可修缺陷留在 §5 反复回弹，而作为**强制人工前置**列 §4：`qa-r22-t1-gate.mjs` 在 T1 表与根因回填前保持 exit 1，无条件验收在此前不成立。

## 3. 本轮执行的检查（上轮全部探针/门已复跑）

| # | 检查 | 命令 | exit | 结果 |
|---|---|---|---|---|
| 1 | r22 node 契约测试 | `node --test Tools/__tests__/r22_sky_contract.test.mjs` | 0 | 7 tests / 7 pass / 0 fail |
| 2 | r22 独立检查器 | `node docs/teamflow/20261220-r22-hd-sky-fragment-perf/scripts/check-r22-contract.mjs` | 0 | 29 passed / 0 failed（含 Spirv.inc 与 Compile.py 新跑对比一致） |
| 3 | 全量 node 测试 | `node --test "Tools/__tests__/*.test.mjs"` | 0 | 47 tests / 47 pass / 0 fail（含 r21 15/15） |
| 4 | 白名单反证探针 | `node logs/teamflow/tf-mxv6b3mf-h2bhyc/scripts/qa-r22-whitelist-negative.mjs` | 0 | 22/22 ok（两闸 pin 逐字节吻合、改 1 字节即拒；根放越界文件时 gate1 exit 1、gate2 28 passed / 1 failed 且点名该路径；临时文件已删） |
| 5 | exe 内嵌/数组 diff | `node logs/teamflow/tf-mxv6b3mf-h2bhyc/scripts/qa-r22-exe-embed.mjs` | 0 | 31 数组 28 同 BASE，仅 kFogSingle/kFogMarch/kFogComposite 变；5 个雾数组整段在 exe；3 个旧数组不在 exe；exe 含 `hdSkyFix`/`hdFogFast` |
| 6 | F2 步进仿真 | `node logs/teamflow/tf-mxv6b3mf-h2bhyc/scripts/qa-r22-fog-math.mjs` | 0 | 各 D/range 覆盖到 D 无缺、步数≤32；D=20/range=200 32→11 步；fast=0 原式 |
| 7 | HLSL→DXBC | `python logs/teamflow/tf-mxv6b3mf-h2bhyc/scripts/qa-r22-hlsl-compile.py` | 0 | d3dcompiler_47 D3DCompile 4/4 hr=0：SkyVS 328B、SkyPS 1484B、CloudVS 396B、CloudPS 1248B |
| 8 | 翻译器→GLSL→SPIR-V | `python logs/teamflow/tf-mxv6b3mf-h2bhyc/scripts/qa-r22-hlsl-translate.py` | 0 | 4/4 glslang_ok；SkyPS cmax=28 / pext_used=True；CloudPS cmax=25 / True；VS cmax=243 |
| 9 | T1 定因门 | `node logs/teamflow/tf-mxv6b3mf-h2bhyc/scripts/qa-r22-t1-gate.mjs` | 1 | T1 rows 6/6，pending 7（= QA-R22-02 未解，预期红；见 §2/§4） |
| 10 | 增量构建 | `cmd /c logs\teamflow\tf-mxv6b3mf-h2bhyc\scripts\build-wow.bat` | 0 | 无重链；exe SHA256 `B95EA8C2…D096F` / mtime 09:44:35 未变（vcvars 的 vswhere 噪声不影响） |
| 11 | 注释棘轮 | `node Tools/comment_budget.mjs` | 0 | `comment_budget: OK, 350 grandfathered files`（未改 comment_budget.json） |
| 12 | 空白检查 | `git diff --check` | 0 | 干净（仅 LF→CRLF 提示 warning） |
| 13 | Tools/coa python | `python -m unittest discover -s Tools/coa/tests -t Tools/coa` | 0 | Ran 49 tests, OK |
| 14 | CoATests 隔离 cwd | `out\build\x64-Release\bin\CoATests.exe`（cwd `logs/.../qa-coatests-verify`，新建空目录） | 2 | 1125 tests, 2 failed：`CoA/Tests/DxvkTest.cpp:92`、`CoA/Tests/StreamlineTest.cpp:111`（既有环境红，与上轮基线一致） |
| 15 | 部署副本 | `Get-FileHash -LiteralPath 'D:\Game\ascension-live - 副本\CoA64.exe'` | 0 | `9A5573FD…954E`、09:17:03（r21 构建）未动 → r22 未部署 |
| 16 | class sweep（同修复摘要口径） | 全仓 *.mjs/cjs/js/py/ps1（排 node_modules/out/.git）grep `e2572e40` | 0 | 4 文件命中：r22 test、r22 checker、r21 test（全量中 15/15 过）、QA 自有探针 qa-r22-exe-embed.mjs；越界命中 0（与 dev 摘要一致） |

上轮 6 个探针/脚本（exe-embed、fog-math、hlsl-compile、hlsl-translate、t1-gate、build-wow.bat）+ 新增 whitelist-negative 全部复跑；语义门（r22 test、checker、全量 node）同步复跑，结果逐项与上轮一致。

### 3.1 接口一致性（源码本轮未动，上轮结论保持，两闸静态断言本轮复跑为绿）

- 蓝图 API 零 diff：`HdSky.h`/`HdFog.h` 对 BASE 无改动；`HD::SkyPass_Dome/Clouds`、`HD::SkyBeginDraw/EndDraw/RegisterSkyCVars`、`HD::Fog::*` 原样；`WorldFrame.cpp`、`DayNightRender.cpp`、`Client_CVar.cpp`、`HdStages.*`、`DayNight.cpp`、`World.cpp` 全零 diff（两闸断言）。
- 消费链：`OptionCVars::Register/Bool` 存在；新 PS 常量 c26–c28 经翻译器 `pext=96` 进 pext（#8 实测 SkyPS cmax=28 / pext_used=True）→ `draw.pixelExtraRows` → Regs 拷贝；`ShaderConstantsSet(...,20,ps,9)` 与 `SkyEndDraw` 恢复 9 行对称。
- `Parameters` 仍 `static_assert(sizeof==37*16)`，只写 `p.flags.y`，无新 row/binding；`hdSkyFix` 只在 forever 分支生效，`hdSky 2` 仍归零；F1 两处早退均带 `c_vp.z<=2.5` 守卫。

### 3.2 架构核查（轻量，蓝图符合性）

- **通过**：改动只落两个既有 owner（HdSky 内联 HLSL+常量；HdFog/Fog.comp/Spirv.inc）+ 新契约测试；无新模块、未动编排（HdStages 0 diff）、未新增 RT/binding/DLL；`Spirv.inc` 由 Compile.py 重生且 exe 内嵌新数组（#5）。无重复实现或明显破坏的既有结构。
- 观察（非阻断）：① `hdSkyFix` 的 `lerp(skyColors[5], skyColors[0], sqrt(d.z))` 丢了天穹 4 条中间带与 `s_skyFaceCurve`/highlightSky 逐面高光，观感需 V1/V2（QA-R22-03）；② F2 默认改所有非天空像元的步进分层，条带/观感需 V1/V4 与 `hdFogFast 0` 对照（QA-R22-04）。

## 4. 人工补测清单（环境限制，非交付缺陷；未回填前一律「待人工实机验证」）

| 项 | 验收口径 | 方法 / 工具 |
|---|---|---|
| **T1 定因 A/B（强制，QA-R22-02）** | A0–A5 六变体 + `hdFogDebug 2/5`；填 `TECHNICAL.md` §2 六行并写根因一行；证因果后 `hdSkyFix 0` 复现；`node logs/teamflow/tf-mxv6b3mf-h2bhyc/scripts/qa-r22-t1-gate.mjs` exit 0 | 实机同机位 08:40、2402×1382、`hdPostfxFogRef 2`；聊天栏 `/console`；截图落任务夹 |
| V1 碎块消失 | `hdPostfxFogRef 2` 同 ROI：暗块命中 ≤1120、newDarkBlocks=0、无亮粉斜带 | r18 `r18-rois.json` + 截图度量 |
| V2 默认视图 | `hdPostfxFogRef 0`：无碎块/斜带；top35 三通道 <200、≥245 ≤2%、无成片 255、bottom35 ≥基线 90% | 截图 + r18 阈值 |
| V3 去雾视图 | `hdFog 0`：天空暗斑消失 | 截图 |
| V4 无回归 | `hdSky 0`、`hdSky 2`、非 HD 各一张，与 r21 对应视图无可归因差异 | 截图对照 |
| V5 诊断 | `hdSkyFix 0` 复现碎块/斜带；`hdSkyFix 1` 恢复 | 需先完成 HdSky-* 模块重译，否则 ShaderUsable 失败回退 Blizzard 天空 |
| HdSky-* 模块重译 | 用新 exe 启动一次让 HdShaderSwap 写 `hd-pending\HdSky-*.bin` → `python Tools/HdMaterials/install_hd_shaders.py --client "<验收客户端>"` → 4 模块写入 manifest 并记 SHA256 | 离线已用 d3dcompiler_47+仓内翻译器验证可译（#7/#8）；真实客户端待人工 |
| 性能 §6.3 | A(e2572e40 exe) / B(新 exe) 交替 3×60s：p50 ≤A×1.01（目标 ≤0.95）、p99 ≤A×1.05、GPU 中位 ≤A×1.01；另加同 exe `hdFogFast 0` 对照；记 CSV 路径+SHA256 | PresentMon 或 CapFrameX CSV；HUD FPS 截图 |
| 稳定性 | 无新卡顿；Error.txt / gx.log / vulkan.log 无新错 | 三份日志哈希/检查 |
| 验收副本 | 记验收副本 exe 路径/mtime/SHA256；部署件不回盖（现仍 r21 的 `9A5573FD…`） | Get-FileHash |

## 5. 仍开放缺陷/观察表（仅 OPEN）

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
|---|---|---|---|---|---|---|---|---|
| QA-R22-03 | P3 | hdSkyFix 观感 | 读 `WoW/Source/WorldClient/HD/HdSky.cpp:95-98` | - | 重建式只用 band0/band5 与 sqrt(d.z)，未含 4 条中间带与 face highlight；V1/V2 待人工 | V1/V2 | - | - |
| QA-R22-04 | P3 | hdFogFast F2 近似 | 读 `Fog.comp:134-135,172` 并运行 `qa-r22-fog-math.mjs` | - | 默认对所有非天空像元改绝对二次分层（D=20/range=200：32→11 步），积分更粗；条带/观感待 V1/V4 | §6.2/§6.3 | - | - |
| QA-R22-05 | P3 | CoATests 幂等（既有） | 旧 cwd 二次运行 CoATests → 4 failed；新 cwd 首跑 → 2 failed | - | 既有 R19-QA-05：测试在 cwd 残留 Data/WTF 后多 2 红，非本轮引入 | - | - | - |
| QA-R22-06 | P3 | 契约闸可移植性 | `git config core.autocrlf` = true，而两闸 pin 是工作树原字节 SHA-256（当前两文件为 LF） | - | 一旦 git 触达使 r21 两文件换 CRLF，pin 失配 → 两闸转红；当前哈希吻合、不影响本轮判定 | 契约闸 | - | - |

**开放 P0–P2 缺陷：未发现缺陷。** 上表仅 P3 观察，不阻断；QA-R22-01 已关闭（见 §2 对照表），QA-R22-02 已按环境限制规则转入 §4 人工补测（仍待人工实机验证，不计为已通过）。

## 6. 结论

**复验判定：✅ 离线可验项全部通过、开放 P0–P2 缺陷 0；⚠️ 不具备无条件验收通过条件（有条件通过）。**

- 上轮修复保持有效：QA-R22-01（P1）已关闭；两闸 7/7、29/29、全量 node 47/47、反证探针 22/22 复跑全绿。
- 本轮 dev 第 2 轮仅追加 `TECHNICAL.md` §9（零源码/零默认值/零测试），全部探针复跑与上轮一致；源码/exe 未动（`B95EA8C2…D096F`），部署件 `9A5573FD…` 未动。
- 仍待人工实机（环境限制、非交付缺陷）：T1 A0–A5 + `hdFogDebug 2/5` 并填 §2（`qa-r22-t1-gate.mjs` 在回填前保持 exit 1）、V1–V5、§6.3 性能 CSV、HdSky-* 4 模块重译与 SHA256、验收副本部署与三份日志核对。回填前本单不判无条件通过、不记已修复。
