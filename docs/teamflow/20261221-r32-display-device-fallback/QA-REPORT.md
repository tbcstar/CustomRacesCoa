# r32 显示设备兜底 · QA-REPORT

- 任务夹：`docs/teamflow/20261221-r32-display-device-fallback/`
- 阶段：qa（agent-283）；基线 HEAD：`b1624b4a`（分支 CoA64）；日期：2026-12-21
- **结论：离线验收通过，未发现 P0/P1/P2 缺陷；实机 5 项环境受限，待人工补测。**

## 1. 范围与环境

- 范围：r32 未提交工作树（9 个已跟踪修改 + 5 个新文件）：`WoW/Source/ConsoleDevice/DisplayFallbackPolicy.h/.cpp`、`ConsoleDetect.cpp`、`Engine/Source/Gx/Gx.h/.cpp`、`CoA/Tests/DisplayFallbackPolicyTest.cpp`、`CoA/Tests/CMakeLists.txt`、`Tools/__tests__/r32_display_fallback_contract.test.mjs`、`Tools/__tests__/r24_body_shape_contract.test.mjs`、r26/r29/r30/r31 四个历史门禁、任务夹（PRD/TECHNICAL/scripts）。
- 环境：Windows、MSVC 18（vcvars64）、Ninja x64-Release、Node、CMake；无真实客户端运行与 GPU/显示设备切换能力（离线 QA）。
- 构建产物（重建后校验不变）：

| 产物 | 大小 | mtime | SHA256 |
|---|---|---|---|
| `bin/Win/CoA64.exe` | 20,507,648 | 2026-12-21 21:53:26 | `B62BC77F9905A52D709867AA0508AD33ED3B5A80ABE473564A412E6950EAB7AB` |
| `out/build/x64-Release/bin/CoATests.exe` | 9,354,240 | 2026-12-21 21:52:30 | `5CF4FCA596598742E953FC5A42537DA450947236AB1A8F42958187FBEA32C6D2` |
| 部署件 `D:/Game/ascension-live - 副本/CoA64.exe`（未覆盖） | 20,504,576 | 2026-12-21 20:47:00 | `67435ACD4BAE3C432506EE22148E9AFEDC0B0AA76F6B9797D2BAB0861C59B9A9` |

## 2. 可执行验证结果（命令 → 退出码 / 断言）

| ID | 检查 | 命令 | 结果 |
|---|---|---|---|
| E1 | Release 构建 Wow | `cmd /c 'call "…vcvars64.bat" >nul && cmake --build out/build/x64-Release --target Wow'` | exit 0，链接成功 |
| E2 | 构建 CoATests | 同上 `--target CoATests` | exit 0，`ninja: no work to do.` |
| E3 | 9 个 COA_TEST | `out/build/x64-Release/bin/CoATests.exe DisplayFallback` | exit 0，9 tests / 0 failed checks |
| E4 | r32 node 契约 | `node --test Tools/__tests__/r32_display_fallback_contract.test.mjs` | exit 0，11 pass / 0 fail |
| E5 | 旧版本证伪 | `$env:R32_SOURCE_REV='b1624b4a'; node --test Tools/__tests__/r32_display_fallback_contract.test.mjs` | exit 1，11 fail（预期必红） |
| E6 | 范围门禁自检 | `node docs/teamflow/20261221-r32-display-device-fallback/scripts/check-r32-contract.mjs --self-test` | exit 0，9 checks passed |
| E7 | r32 总门禁 | `node docs/teamflow/20261221-r32-display-device-fallback/scripts/check-r32-contract.mjs` | exit 0，12 checks（policy purity、allow-face、diff --check、gitignore、r32 node、CoATests、r26/r28/r29/r30/r31 门禁、comment_budget） |
| E8 | 历史门禁回归 | 逐个执行 `check-r26/r28/r29/r30/r31-contract.mjs` | 全部 exit 0（r26 PASS、r28 PASSED、r29 4 checks、r30 3 checks、r31 4 checks） |
| E9 | 注释预算 | `node Tools/comment_budget.mjs` | exit 0，OK |
| E10 | 空白检查 | `git diff --check` | exit 0 |
| E11 | 全量 node 套件 | `node --test "Tools/__tests__/*.test.mjs"` | **exit 1，92 tests / 91 pass / 1 fail**（唯一失败见 §6，既有红项） |
| E12 | QA 独立策略探针 | `logs/teamflow/tf-mxxajidn-mwyv09/scripts/r32_qa_policy_probe.exe` | exit 0，`QA_POLICY_PROBE checks=141 failed=0` |
| E13 | 工作树卫生 | `git status --porcelain` | 仅 r32 源文件/测试/任务夹，无构建/依赖/缓存/密钥（见 §7） |
| E14 | exe 内取证字符串 | 读取 `bin/Win/CoA64.exe` ASCII 串 | 含 `DisplayProbe: branch=`、`fallback_synthetic`、`fatal_no_device`、`dbReadFailed file=`、`rawDeviceIdStatus=` |

E12 探针（QA 自写，位于共享日志 scripts/）：32 组 `DisplayPolicyInput` 真值表逐项比对判定顺序与枚举值；合成记录 safe/ID=1/vendor=0xFFFF/resolutionIdx=4；8 个索引上下越界各被拒；空指针 override 被拒；日志 23 个字段名齐全；size 1..64 截断均 NUL 终止；null/0 不崩。

## 3. 验收条款对照

| AC | 判定 | 依据 |
|---|---|---|
| AC-1 回归排查 | PASS（静态/文档） | r30 仅 7 条 `s_formats` 的 vsync 实参（1→0）与 `gxVSync` 默认；r31 仅 `maxFPS` 200→300、`maxFPSBk` 30→60；均不触及检测链；r27 候选路径确认：`WowClientDB.h:196-226` 的 `LoadRecords` 不检查 `VideoHardwareRec::Read` 返回值 |
| AC-2 gx.log 四类归因 | PASS（离线）+ 待实机 | `DisplayProbe` 的 branch/dbLoaded/dbNumRecords/dbReadFailed/matchStage/setVideoIdxHit 可区分 A 未收录 / B 空 DB / C 读失败（另有 `dbReadFailed` 行）/ D 真无设备（`fatal_no_device`）；真实日志形态待人工 |
| AC-3 回归结论 | PASS（分析） | TECHNICAL 记录 r27 候选路径与「需现场 gx.log 定因」，未把兜底冒充根因；现场定因待人工 |
| AC-4 兜底继续 | PASS | 纯函数判定 + `ConsoleDetect.cpp:310-450` 接线；fallback 赋值有效 `m_videoHw` 与 `m_videoID=1`；无 GPU 实机 |
| AC-5 证据驱动 | PASS | `PickFallbackRecord` 优先 DB 通用记录（1/168/169/170，vendor=0xFFFF 且 Safe），否则合成记录；不删失败分支、无白名单硬编码 |
| AC-6 真无设备致命 | PASS | `DisplayFallback_NoDeviceIsFatal`；仅 `Fatal` 分支弹框并 exit；`DisplayFallbackDecide` 第 4 级才 fatal |
| AC-7 正常命中零变化 | PASS | `SetVideoIdx` 未改；两级命中顺序未改；契约测试钉住 r30/r31 默认值（gxVSync=0/maxFPS=300/maxFPSBk=60） |
| AC-8 不冒充、重复稳定 | PASS | 兜底 branch 为 `fallback_*`、`s_usedDisplayFallback` 标记；`DisplayFallbackVideoId()=1` 确定性、无随机 |
| AC-9 日志字段 | PASS | QA 探针 23 个字段 token 齐全；`ConsoleDetect.cpp` 采集 EnumDisplayDevices 原串/DB 状态/GxAdapterID/Infer/SetVideoIdx/finalVideoId |
| AC-10 致命前 flush | PASS | `GxLogFlush`（Gx.cpp:966-968 → `SLogFlushAll`）在 Fatal 与 Fallback 分支、致命框之前调用；契约测试覆盖 |
| AC-11 安全/健壮 | PASS | 索引/指针边界校验 + QA 探针越界/空指针/截断测试；hook 日志清 CR/LF |
| AC-12 离线分支矩阵 | PASS（含 P3-01 观察） | 9 个 COA_TEST + 32 真值表 + 契约测试；⑦ 以 `ProbeLogFields` 的字段组合 + 契约测试覆盖（无独立决策用例） |
| AC-13 可证伪/套件 | PASS（附既有红项） | E5 旧版 11/11 必红；全量 node 91/92，唯一失败为 r22 既有白名单漂移（§6） |
| AC-14 构建与门禁 | PASS | E1/E2/E3/E4/E6/E7/E8/E9/E10 |
| AC-15 范围/零回退 | PASS | r27 语义未改（钩子只读转发、无条件调用旧钩子）；DBC 致命面未改；cvar 默认未改；r26/r28/r29/r30/r31 门禁全绿 |
| AC-16 实机待人工 + 指引 | BLOCKED（环境限制） | 见 §5 人工补测清单（TECHNICAL §12 的 ≤6 步指引仍在） |
| AC-17 产物记录 | PASS | 见 §1 表；部署件未覆盖 |

## 4. 架构轻量核查 + 接口一致性（静态）

| 蓝图模块 | 实际 | 判定 |
|---|---|---|
| `DisplayFallbackPolicy.h`（enum/struct/5 接口） | `EDisplayPolicyDecision` 值 DbHit=0/InferHit=1/Fallback=2/Fatal=3；`DisplayPolicyInput` 5 字段；`DisplayPolicyDecision{decision,branch}`；5 个函数签名与蓝图一致 | PASS |
| `DisplayFallbackPolicy.cpp` 纯函数 | 只 include 自己的头 + `<cstdio>`，不依赖 Windows/Vulkan/Gx；判定 exact→infer→fallback→fatal；Safe/合成/ID=1/日志格式化唯一实现 | PASS |
| `ConsoleDetect.cpp` 接线 | EnumDisplayDevicesA 采集原串；包装 `g_sfileReadFailedHook` 并原样转发旧钩子（`SFile2-Core.cpp:247/855-856` 的 `(const char*, const char*)` 签名匹配）；Fatal/Fallback 前 flush；兜底置 `s_usedDisplayFallback` 抑制 changed 询问；`SetVideoIdx` 原样 | PASS |
| `Gx.h/Gx.cpp` 最小 API | `GxLogFlush` 声明 Gx.h:104，定义 Gx.cpp:966-968 转发 `SLogFlushAll()`；未改 `CGxDevice::Log` | PASS |
| `CoATests/CMakeLists.txt` + 测试 | 显式编入 `DisplayFallbackPolicy.cpp`；9 个 COA_TEST 注册并通过 | PASS |
| node 契约 + 门禁 | 11 个测试、`R32_SOURCE_REV` 证伪；`check-r32-contract.mjs` allow-face 自检 9 例 | PASS |

- 跨模块调用一致性：所有调用符号均在目标模块中存在且签名匹配；最强证据为 `Wow` 与 `CoATests` 实际编译链接 exit 0（E1/E2），非仅存在性检查。
- 无重复实现：分支判定与日志字段格式各只有一份定义（`DisplayFallbackPolicy.cpp`）。
- 复核要点：`GetVideoRecordSafe` 失败时 `setVideoIdxHit` 可能已为 1（见 P3-02）；`genericVideo` 列表在 `ConsoleDetectSaveHardware` 与 `PickFallbackRecord` 各写一份（P3-03）；`adapterInferOk` 要求 inferRet!=0 且 deviceID!=0，与 TECHNICAL 一致，非偏差。
- 下游 `m_videoID` 仅出现在 Client_CVar.cpp:508/513、ConsoleDevice_CVar.cpp:571/576、ConsoleDevice.cpp:485/490，且均配合 `m_videoHw`，无用 m_videoID 索引记录；表长与 Safe 校验范围匹配（s_farClip 10、s_formats 7、s_cpuHwSettings 2 等）。

## 5. 人工补测清单（环境限制，非交付缺陷）

| 编号 | 项 | 方法 / 工具 | 判据 |
|---|---|---|---|
| M1 | 旧 DB 未收录 / 空 DB / 读失败卡启动新 exe | 备份 Config.wtf 与 gx.log 后，用 `bin/Win/CoA64.exe` 启动一次（≤6 步见 TECHNICAL §12） | 不再弹「Failed to find a suitable display device」，能进入游戏；gx.log 出现一线 `DisplayProbe:` |
| M2 | 真无可用显示/Vulkan 设备 | 在无显示设备（或禁用显卡）环境启动 | 仍弹原文案并退出；branch=`fatal_no_device`，且之前有 flush 的日志 |
| M3 | gx.log 四类归因 | 对照日志与 `Logs/MissingFiles.txt`/`Error.txt`（C 类读失败时） | A `dbLoaded=1 dbNumRecords>0 setVideoIdxHit=0`；B `dbNumRecords=0`；C 有 `dbReadFailed` 行且 `dbReadFailed=1`；D `fatal_no_device` |
| M4 | Config.wtf 保留/重复启动 | 玩家已有配置且 hwDetect=0 时启动；恢复方法：删除 `HKCU\Software\World of Warcraft\Client` 的 `HWV*` 值或删 Config.wtf | 分辨率/画质不被覆盖；不再反复询问 Hardware changed；原生命中路径行为不变 |
| M5 | 构建物与部署件 | 人工核对 SHA256 并确认 `D:/Game/ascension-live - 副本/CoA64.exe` 未被覆盖 | 与 §1 表一致（QA 已离线核对） |

## 6. 缺陷表与既有红项

**P0/P1/P2 缺陷：未发现缺陷。** 以下 4 条为 P3 观察，不阻断验收。

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
|---|---|---|---|---|---|---|---|---|
| QA-P3-01 | P3 | 测试覆盖 | 阅读 `CoA/Tests/DisplayFallbackPolicyTest.cpp` 与 TECHNICAL §9.1 | AC-12 ⑦ 空 DB / 记录读失败有独立的「→Fallback」决策用例 | 仅 `DisplayFallback_ProbeLogFields` 覆盖 dbNumRecords=0/dbReadFailed=1 字段组合；决策走纯函数与契约测试保证（`UnknownVideoCardStillStarts` 逻辑等价） | AC-12 | — | — |
| QA-P3-02 | P3 | 诊断日志 | 构造 `m_videoID!=0` 但记录 unsafe 的畸形 DB，走 exact 路径 | `setVideoIdxHit` 与最终分支一致 | `setVideoIdxHit=1` 但 `GetVideoRecordSafe` 失败，`matchStage=none` 后转 fallback；仅畸形 DB 观测歧义 | AC-9/AC-11 | — | — |
| QA-P3-03 | P3 | 架构（常量重复） | 比较 `ConsoleDetect.cpp` 的 `genericVideo` 与 `PickFallbackRecord` 的 `kGenericIds` | 通用记录 ID 列表单一来源 | 两处各写一份 `{1,168,169,170}`，未来改动有漂移风险（非蓝图违背） | AC-5 | — | — |
| QA-P3-04 | P3 | 范围门禁 | 查看 `git diff Tools/__tests__/r24_body_shape_contract.test.mjs` 与 r26 门禁 | 既有门禁仅 allow-face 追加 | r24 的 FORBIDDEN 正则追加 `Gx.h`/`Gx.cpp` 例外与 `.txt` 例外，r26 的 checkRenderZeroDiff 追加 r32 文件放行；均只放宽放行面，未删正向断言 | AC-15 | — | — |

**既有红项（非 r32 引入，单独列明）**：`node --test "Tools/__tests__/*.test.mjs"` 唯一失败 `not ok 26` 位于 `Tools/__tests__/r22_sky_contract.test.mjs:46/48`（r22 白名单漂移）。基线 `b1624b4a` 时 allowlist 外已有 76 个 r27–r31 路径（已失败），r32 再增 11 个（现 87）；TECHNICAL §8.7 未要求改 r22 白名单。**不影响 r32 验收**，但全量套件并非全绿，AC-13 如实记录。

## 7. 版本控制卫生

- `git status --porcelain` 仅含：`M` CoA/Tests/CMakeLists.txt、Engine/Source/Gx/Gx.cpp、Gx.h、Tools/__tests__/r24_body_shape_contract.test.mjs、WoW/Source/ConsoleDevice/ConsoleDetect.cpp、4 个历史门禁 mjs（r26/r29/r30/r31）；`??` CoA/Tests/DisplayFallbackPolicyTest.cpp、Tools/__tests__/r32_display_fallback_contract.test.mjs、WoW/Source/ConsoleDevice/DisplayFallbackPolicy.h/.cpp、任务夹。
- 无 `node_modules/`、构建输出、`__pycache__/`、IDE 文件或本地密钥；`out/`、`logs/teamflow/`、`*.log` 被 `.gitignore` 覆盖（r32 门禁已断言）；构建物在 `bin/Win/` 被忽略。

## 8. 结论

- **离线 QA 通过，建议验收（离线部分）；无 P0/P1/P2 缺陷。** 可执行证据：Release 构建 exit 0、9/9 COA_TEST、11/11 契约、旧版证伪 11/11 红、r32 门禁 12/12、QA 真值表探针 141/141、r26–r31 门禁与 comment_budget 全绿。
- 限制与未闭环：M1–M5 实机/人工项（真实 GPU、无设备、现场 gx.log 四类归因、Config.wtf 保留）无法在本环境执行，需玩家/人工回填；全量 node 唯一红项为既有 r22 白名单漂移，非 r32 引入。