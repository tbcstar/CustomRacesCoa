# r21 · Aetheria 斗篷弹簧物理移植 · QA-REPORT

> 阶段：QA（round 1）· 分支 `CoA64` · HEAD `304a19b2` · 日期 2026-12-20 · 工作区 `D:\DSH-source\CustomRacesCoa`
> **结论：离线可验部分通过，未发现 P0–P2 交付缺陷；不能判「验收通过」**——实机表现 / 三模式画面 / 性能日志 / 取证执行仍记「待人工实机验证」（§6），验收阶段据此不得写已通过。

## 1. 范围与环境

- **被测交付**：新增 `Engine/Source/Retail/CapePhysics.h`（纯算法头/Template）、`CapePhysicsRig.h`（CVar/命令/状态表/时钟）、`CoA/Tests/CapePhysicsTests.cpp`、`Tools/coa/audit_cape_chains.py` + `Tools/coa/tests/test_cape_audit.py`、`Tools/__tests__/cape_r21_contract.test.mjs`、`VERIFY-GUIDE.md`、审计 `CAPE-AUDIT.md`/`cape-audit.json`；修改 `M2Model.h`（+`GetBoneAnimatedMatrix`）、`Unit_C.cpp`（PreAnimate 挂钩）、`Client_CVar.cpp`、`Client.cpp`、`Tools/comment_budget.json`。
- **交付形态**：C++ 客户端运行期模块 + 控制台 CVar/命令；无新增 UI（craft 评分 N/A）。可在本机编译并跑测试；**真实客户端登录/画面/性能不在沙盒内**，列 §6。
- **环境**：Windows + MSVC 18（vcvars64）+ CMake/Ninja `out/build/x64-Release`；Node.js；Python 3（bundled）；git。部署件在 `D:\Game\ascension-live - 副本\CoA64.exe`（只读核对）。
- **本轮未做**：未启动/登录真实客户端、未覆盖部署件、未创建验收副本、未提交 git。

## 2. 已执行检查（命令 + exit + 断言）

| # | 检查 | 命令 | exit | 结果 / 断言 |
| --- | --- | --- | --- | --- |
| G1 | 交付单测 | `out/build/x64-Release/bin/CoATests.exe CapePhysics` | 0 | `25 tests, 0 failed checks`（含全部 `CapePhysics*` 用例名） |
| G2 | **QA 独立 C++ 探针**（真实 `CapePhysics.h`，FakeModel，不链接引擎） | `logs\teamflow\tf-mxv4jcu1-3asfo3\scripts\qa-cape-probe\build.bat` → `...\qa_cape_probe.exe` | 0 / 0 | `QA_CAPE_PROBE checks=179 fails=0`，覆盖见 §2.1 |
| G3 | 审计单测 | `python -m unittest discover -s Tools/coa/tests -t Tools/coa -p test_cape_audit.py` | 0 | Ran 17 tests OK |
| G4 | Tools/coa 全量 Python | `python -m unittest discover -s Tools/coa/tests -t Tools/coa` | 0 | Ran 49 tests OK |
| G5 | 审计复算（确定性） | `python Tools/coa/audit_cape_chains.py --json logs/teamflow/tf-mxv4jcu1-3asfo3/audit-rerun.json --md logs/teamflow/tf-mxv4jcu1-3asfo3/audit-rerun.md` | 0 | roots=8 models=74 eligible=6 appended=0 missing-model-races=69；产物 SHA256 与交付件逐一相同（§7） |
| G6 | 源码契约 | `node --test Tools/__tests__/cape_r21_contract.test.mjs` | 0 | 15/15 pass |
| G7 | 注释预算 | `node Tools/comment_budget.mjs` | 0 | `comment_budget: OK`（350 grandfathered files） |
| G8 | Node 全量 | `node --test "Tools/__tests__/*.test.mjs"` | 1 | 40 tests / 39 pass / 1 fail：仅 `delivery_contract.test.mjs:34/47` 缺 `ACCEPTANCE.md`（验收阶段产物；单文件复跑 5 pass 1 fail 同） |
| G9 | check.bat（BUILD OK） | `cmd /c Tools\coa\check.bat`（`VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat`） | 1 | `BUILD OK`；全量 CoATests `1125 tests, 2 failed checks`（既有环境，§4）；本脚本在 CoATests 处退出，Python 段已由 G3/G4 单独跑通 |
| G10 | 全量 CoATests（隔离 CWD） | `out/build/x64-Release/bin/CoATests.exe`，cwd=`logs/teamflow/tf-mxv4jcu1-3asfo3/coatests-cwd` | 2 | `1125 tests, 2 failed checks`，仅 `DxvkTest.cpp:92` 与 `StreamlineTest.cpp:111`（既有环境失败）；无 r21 新增失败 |
| G11 | Wow 构建 | `cmd /c logs\teamflow\tf-mxv4jcu1-3asfo3\scripts\build-wow.bat` | 0 | 无待编译文件，生成 WaystoneVersion 后 exit 0；构建后 `bin/Win/CoA64.exe` 哈希仍 `9A5573FD…8954E` |
| G12 | 空白错误 | `git diff --check` | 0 | 无输出（仅 LF/CRLF 提示 warning，不属 whitespace 错） |
| G13 | **QA 独立门禁** | `node logs\teamflow\tf-mxv4jcu1-3asfo3\scripts\qa-r21-gate.mjs` | 0 | `QA_GATE checks=79 fails=0`：audit 计数/派生链一致、diff 白名单、无资产新增、无构建缓存噪声、头文件纯净、VERIFY-GUIDE=6 步、exe 新鲜度、双 exe 哈希 |
| G14 | 部署件/新构建核对 | `Get-FileHash … -Algorithm SHA256`、`git status --porcelain` | 0 | 部署件哈希未变；status=5 modified + 仅预期 untracked（§7） |

### 2.1 QA 自写探针覆盖（G2，非只存在性检查）

以最小 QA-only shim（`C3Vector` / `C44Matrix`，行向量布局）编译**真实** `Engine/Source/Retail/CapePhysics.h`，`FakeModel` 按真实掩码公式 `(mask & flags) | (old & ~mask)` 记账并记录每次写入：
- 常量/默认值逐项、`StrengthFlare`、`WithinRange`（45 与 45.0001）、`VisibleForPhysics` 谓词表（含未加载/隐藏/disablePending/alpha=0/fadeAlpha=0）。
- 坏链（缺 key / 断父 / 枢轴 z 不递减）`Detect` 不成立 → `Update(run=true)` 零写入；正常链取到 key 36..40、parent 链、`tip[4].z = pivot[4].z−0.27`。
- run=false 全新状态零写入；首个 run 帧 5 次变换 + 5 次 flag（mask 只 0x80），首帧为单位旋转；24 帧移动后输出有限、角度 >1e-3 且 ≤0.7+2e-3 rad；随后 run=false：恰 5 次清 flag（0x80→0）、无变换、5 个弹簧未 primed、world/have 状态全清；再从静止重启：首帧单位旋转、随后重新起摆；`badFlagArgs==0`。
- dt=0.30 s 长帧：仍 applied、不因旧速度 kick（`!hasLastVel`）、旋转有界有限；时钟倒退 / `now=NaN` → Release 并清 5 个 flag；`IsLoaded()==false` → 零写入。
- appended 7 骨链静止帧：恢复 flare 角 ≈ `0.82·(k+1)/15` rad（±2e-3），目标骨为末尾 5 根，flag=0x80。

## 3. 验收标准逐条结论（离线 vs 待人工实机分列）

| AC | 离线结论 | 离线证据（命令见 §2） | 待人工实机 |
| --- | --- | --- | --- |
| AC-1 程序化槽/不改流程 | 通过 | 挂钩在 `Unit_C.cpp:1727`（BodyShape 块后、RotateWheels 前，所有 unit 一次）；只调 `SetBoneProceduralTransformByIndex` 与 `SetBoneFlagsByIndex(idx,0x80,0x80)`；G6 契约含挂点顺序/仅 0x80/白名单；G13 diff 门；G1/G2 | AC-13 默认关实机画面 |
| AC-2 算法/默认值 | 通过 | G1 全 25 项（Defaults、Detect、Limits、Angle≤0.7、Depth、WindTurn 等）；G2 179 断言 | — |
| AC-3 控制面 | 通过（静态+单测） | G6：`coaCapePhysics` flags=0 默认 `"0"`、18 个 `coaCapeSet` 名称/顺序、无 Config.wtf 写入；G1 `SetCommandApplies` / `SetCommandBadInputKeepsState` | 实机 `/console` 回显（VERIFY-GUIDE 步 3/4/5） |
| AC-4 默认零副作用 | 通过（静态+契约） | `MasterEnabled()` 假且 `States()` 空时早退（`Unit_C.cpp:1484` 起）；`Config().enabled` 门在写入之前；G6 默认关契约 | AC-13 同机位画面 |
| AC-5 审计 | 通过（有限 roots；OBS-3） | G5/G13：84 entries/94 ids、74 models（21 loose/53 mpq）、0 parse error；eligible 6 行/5 唯一路径；appended 0；skip missing-key 68、missing-model 69；具名 Ethereal/Centaur/Sylvari 为 missing-key，Nightborne 为 missing-model | —— |
| AC-6 坏链安全跳过 | 离线通过 | G1 `NoChainNoWrites`/`RejectsBrokenParent`/`RejectsPivotGeometry`/`BoneCountChangeReDetects`/`ModelSwapResetsState`；G2 坏链零写入 | 实机日志无新错（步 6） |
| AC-7 有链种族实机表现 | **待人工实机验证** | — | 全部（步 1–3） |
| AC-8 45 码 | 逻辑离线通过 | G1 `WithinRangeBoundary`；G2 45/45.0001；挂钩按 `ClntObjMgrGetActivePlayer` 判自己/他玩家距离（读码） | 双开/小号实机（步 4） |
| AC-9 释放无残留 | 离线通过 | G1 `ReleaseClearsOnly0x80`/`ReleaseResetsSprings`；G2 run=false 清 flag 恰 5 次仅 0x80、弹簧/速度/朝向复位、重启首帧单位旋转；时钟倒退与 NaN 释放 | 1→0 实机帧对比（步 6），0→1 从静止（步 2） |
| AC-10 不可见释放 | 谓词离线通过 | G1 `VisiblePredicateTable`；G2 同表；`Unit_C.cpp` 用 `m_staticFlags&4`、`m_modelFlags&0x100000`、alpha/alphaScale/fadeAlpha（不用 m_culled） | 隐身/淡出实机（步 4） |
| AC-11 帧率无关/稳定 | 离线通过 | G1 `FramerateIndependence`：30/60/144 fps 2 s 巡航后逐节角差 ≤0.02 rad；`LongFrameNoKick`、`ZeroInputStatic`、`NoNanOnExtremeInput`；G2 同上（子步口径见 OBS-5） | 实机帧率仅记录 |
| AC-12 门禁 | **部分**：r21 自身门禁通过，2 项既有环境红 + 1 项验收阶段缺件 | §4：G7/G11/G12 通过；G1/G3/G4/G6 通过；G9 的 check.bat 因既有 Dxvk/Streamline 环境失败非 0；G8 唯一红为缺 ACCEPTANCE.md | — |
| AC-13 零回归 | diff 面通过；画面待人工 | G13：无 HD/Vulkan/r19/r20/r18 路径 diff、无 .mpq/.m2/.blp 新增；G6 白名单 | 三模式同机位截图（步 1/6），开总开关 HD 不受影响 |
| AC-14 性能 | **待人工实机验证** | — | 步 6 + 采样 p50 ≤5% + 三日志无新错 |
| AC-15 构建哈希 | 记录完成；验收副本待建 | §7：新构建/部署件路径、size、mtime、SHA256；部署件为基线未动 | 验收副本由人工按准备 1 建立并回填 |
| AC-16 ≤6 步指引 | 静态通过 | G13：`VERIFY-GUIDE.md` 恰 6 个「步骤」段；每步命令+取景+判读+可逆；结束回 0；不手改 Config.wtf | 六步逐项执行并附截图/连续帧（步 1–6） |
| AC-17 如实报告 | 通过 | 本报告 §3/§6 分列；最终回复中文 | — |
| AC-18 出处/无上游资产 | 通过 | `TECHNICAL.md:5` 上游 URL+提交 `81d7cd05e23a5eb87b37fd72a625bf7a872bca95`；`:424-425` 署名（Rwise/Kalibros/Esteria·wowdecomp）；`PRD.md:11`；G13 无资产新增、untracked 无 mpq/m2/blp | — |

## 4. 门禁红项归因（均非 r21 引入）

- **G8 Node 40 中 1 红**：`Tools/__tests__/delivery_contract.test.mjs:34/47` — `task folders missing artifacts: 20261220-r21-spring-cloak-physics/ACCEPTANCE.md`。ACCEPTANCE 是验收阶段产物，QA 不写；其余 39 项全绿。
- **G9/G10 全量 CoATests 2 红（既有环境依赖，r5 QA-07 / r19 QA-REPORT 已记录）**：`DxvkTest.cpp:92: !CoA::Hd::Available()`（Dxvk_UnusableVulkanSkipsTheLoadAndLeavesHdOff）；`StreamlineTest.cpp:111: s_loads.size() == 1 && s_loads[0] == L"D:\\WoW\\Coa\\x64\\sl.interposer.dll"`（Streamline_LoadsTheInterposerBesideDxvkAndWaitsForTheDevice，本机无该路径）。隔离 CWD 复跑仍恰为这 2 条；`CapePhysics` 子集全绿。
- **工具链噪声**：`vcvars64.bat` 的 `'vswhere.exe' is not recognized` 为既有 stderr 噪声，不影响构建 exit 0。
- **check.bat 的 CWD 副作用**：从仓库根直跑会生成 `Data/`（2 文件）与 `WTF/`（4 文件），已在确认绝对路径后清除（QA 未改其内容）；两者由 `.gitignore:424-425` 覆盖，清后 `git status` 只余预期改动（R19-QA-05 既有非幂等问题，不计 r21 缺陷）。

## 5. 架构核对（蓝图 vs 实现）与接口一致性

| 蓝图模块 | 实际 | 核对 |
| --- | --- | --- |
| `CapePhysics.h` 纯算法头（Settings/Config、Spring、State、Motion、Detect/Release/Update 模板、nowSeconds 注入） | 506 行，仅标准库头，不含引擎头；`Config()` 为函数内静态；模板用 `Model&` 概念（FakeModel 可直测，G2 独立编译通过）；常量 Links=5/FirstKey=36/ProcedurallyDriven=0x80/RangeYards=45 | 符合 |
| `CapePhysicsRig.h`（States/Forget/RegisterCVar/MasterEnabled/SecondsNow/CommandCapeSet/RegisterCommands/OnUnitPreAnimate 声明） | 232 行；States() 函数内静态 `std::map<CM2Model*, State>`；CVar flags=0 默认 `"0"`；18 行设置表+范围校验+原样回显；`MasterEnabled` 每调用读 `m_intValue` | 符合 |
| `M2Model.h` 仅加 1 个 `GetBoneAnimatedMatrix` | `M2Model.h:271` inline 只读访问器，越界/空矩阵返回 false；`M2Model.cpp:2275` `SetBoneFlagsByIndex` 做 `(mask&flags)\|\(old&~mask)`，`:2281` 程序化变换 setter | 符合 |
| `Unit_C.cpp` 动画后全 unit 挂钩 | `OnUnitPreAnimate` 定义 `:1484`，调用 `:1727`（BodyShape 后、RotateWheels 前）；门控顺序：开关/States 早退→关时 Release+erase→非玩家不建 State→45 码→try_emplace→visible/Config→Motion→Update；只清 0x80 | 符合（行号随文件变化；见偏差 a/b） |
| 注册点 | `Client_CVar.cpp:713` 在 `HD::Fog::RegisterCVars()` 后；`Client.cpp:1821` 在 `ConsoleCommandRegister("timingInfo",…)` 后 | 符合 |
| 测试/审计/契约/指引 | `CapePhysicsTests.cpp` 25 COA_TEST（FakeModel）；`audit_cape_chains.py`（`parse_m2/parse_skin/detect_chain/main`）+17 单测；唯一一份 `cape_r21_contract.test.mjs`；`VERIFY-GUIDE.md` 6 步；audit 报告两件 | 符合 |

**偏差（均良性/已接受）**：
a) `try_emplace` 放在「非玩家/自身」筛选之后（比 TECH 伪代码更晚建 State）：不给非玩家建条目；45 码外但可见的玩家仍会建 State 并 `run=false`，Release 清 0x80 与弹簧。
b) `CapePhysics::Forget` 仅声明/定义（`CapePhysicsRig.h:29`），`Unit_C.cpp` 无调用者；TECH §7 风险 ⑥ 已接受本轮不接模型卸载/删除点（OBS-1）。
c) `State` 另含 `spineBone` 字段（Detect 记录 key4 骨索引，超蓝图字段清单的加法式内部字段）；调用面不变。
d) 挂点在 `:1727` 而非蓝图写的 ~1682：文件已增长，位置语义（动画程序化段、BodyShape 之后、RotateWheels 之前）一致。

**重复实现检查**：未发现重复。BodyShape 的 0x80/`std::map<CM2Model*,State>` 状态表未被复用（斗篷独立 `States()`，只清 0x80）；无上游源码副本或第二份默认值；无第二份契约测试；M2 布局仅取自 `M2Data.h`；`CapePhysics.h` 不含 `m_culled`/`0x100`。

**接口一致性静态核对（并用编译链接作最终证据）**：`SetBoneProceduralTransformByIndex(uint32_t,const C44Matrix&)`、`SetBoneFlagsByIndex(uint32_t,uint32_t,uint32_t)`、`GetBoneCount`/`GetBoneInfoByIndex`/`FindBoneIndexByKey`/`GetBoneAnimatedMatrix(uint32_t,C44Matrix&)`、`CVar::Register`/`LookupRegistered`、`ConsoleCommandRegister`、`ClntObjMgrGetActivePlayer`/`ClntObjMgrObjectPtr`、`GetPosition`/`GetRenderFacing`、`m_worldObject->m_staticFlags`、`m_modelFlags`、`m_alpha`/`m_alphaScale`、`m_fadeAlpha`、`m_boneMatrices` 均在目标模块存在且签名/参数形状与调用一致（grep 命中 `M2Model.h:271/286/287` 等；G1/G2 编译通过，G11 链接 exit 0 为最强行）。无 P1 接口不一致。

## 6. 人工补测清单（环境限制，非交付缺陷）

| 项 | AC | 方法 / 工具 | 状态 |
| --- | --- | --- | --- |
| 实机表现：跑动拖带、急停回摆 ≤1.2 cm 不入体、转向侧摆收敛、站定回位、无穿尾/尖刺 | AC-7 | 真实客户端（验收副本）+ `VERIFY-GUIDE.md` 步 1→2→3，连续帧/录屏 | 待人工实机验证 |
| 45 码/不可见运行期半边：远者不步进并释放、不可见释放、回范围/复见从静止重启、无残留 | AC-8/9/10 | 步 4；双开/小号；隐身/遮罩/淡出 | 待人工实机验证 |
| 三模式默认关画面回归（Lumenveil / 原本[Vulkan] / AR）+ 开总开关 HD 不受影响 | AC-13 | 步 1、6 同机位截图对比；无全黑/新报错 | 待人工实机验证 |
| 性能 p50 劣化 ≤5%，Error.txt / gx.log / vulkan.log 无新增错误 | AC-14 | 步 6 + 现有 `perf` 或外部计时多次采样 | 待人工实机验证 |
| 验收副本的路径/size/mtime/SHA256 与部署件仍为基线 | AC-15 | 按 VERIFY-GUIDE「准备」复制到新目录并回填（QA 未复制、未覆盖部署件） | 待人工实机验证 |
| 六步指引实际执行并附截图/连续帧 | AC-16 | `VERIFY-GUIDE.md` 步 1→6，逐项回填表 | 待人工实机验证 |
| 实机 `/console coaCapeSet …` 回显、`coaCapePhysics 1/0` 即时生效 | AC-3 | 步 3/4/5 的聊天栏回显截图 | 待人工实机验证（离线单测已覆盖） |

未将以上任一项写作通过；沙盒无登录客户端会话，按规则声明环境限制。

## 7. 构建 / 部署 / 审计哈希记录（AC-15）

| 物件 | 路径 | 字节 | mtime | SHA256 |
| --- | --- | --- | --- | --- |
| 部署件（基线，未覆盖） | `D:\Game\ascension-live - 副本\CoA64.exe` | 20475392 | 2026-12-20 08:23:20 | `A69803D26AE86408F82AB3AE9E7FB783879450954C612AAA37DC10AD9E69A51C` |
| 本轮新构建 | `D:\DSH-source\CustomRacesCoa\bin\Win\CoA64.exe` | 20491776 | 2026-12-20 09:17:03 | `9A5573FDB939AC8974A74FD8FA81B164B9262C9DB436C616A42CFB67BD48954E` |
| 测试二进制 | `D:\DSH-source\CustomRacesCoa\out\build\x64-Release\bin\CoATests.exe` | 9351168 | 2026-12-20 09:18:17 | （晚于 `CapePhysicsTests.cpp` 09:17:48，新用例可执行） |
| 验收副本 | 尚未创建（QA 不建；待人工按 VERIFY-GUIDE 准备 1） | — | — | — |

- 构建新鲜度：`CoA64.exe` mtime 09:17:03 晚于其全部源文件（`CapePhysicsRig.h` 09:05:15、`CapePhysics.h` 09:11:07、`M2Model.h`/`Unit_C.cpp` 09:14:53、`Client.cpp` 09:15:57、`Client_CVar.cpp` 09:05:53）；QA 复跑构建 exit 0 且哈希/mtime 未变（无待编译）。
- 审计复算产物与交付件字节一致：`cape-audit.json` = `FD75AECD5BC08528811D9EF301B587A43083E90C9F93ADA7A1E11B00DE7A0EE8`；`CAPE-AUDIT.md` = `D1923D4D436A5FEB00C8F97C9A8C5CFC2ACAC4532EB66D23DDE6E03DF2DAFA81`。
- `git status --porcelain`：5 个已跟踪修改（上述 whitelist）+ 6 个新增源码/测试/审计文件 + 6 个既有任务夹文档 + 本 `QA-REPORT.md`（共 13 个 untracked 文件）；无 `out/`、`bin/`、`Data/`、`WTF/`、`__pycache__`、依赖/IDE/密钥类噪声。QA 的检查脚本/探针只在 `logs/teamflow/tf-mxv4jcu1-3asfo3/`（不入库，宿主归档）。

## 8. 缺陷表（结构化）

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| QA-OBS-01 | P3 | 斗篷状态表（架构观察） | `rg "CapePhysics::Forget" WoW Engine`；再读 `CapePhysicsRig.h:29` | 模型卸载/删除或长期离开范围时从 `States()` 删除该 model 条目 | `Forget()` 已提供但 `Unit_C.cpp` 无调用者：模型卸载由 `!IsLoaded()` 分支 erase；45 码外/不可见玩家条目仍留在 map（弹簧已释放，不写骨；map 只按模型指针增长，不解引用） | AC-8 / AC-10 | - | - |
| QA-OBS-02 | P3 | 变更面（评审噪声） | `git diff 304a19b2 -- Engine/Source/Model2/M2Model.h WoW/Source/Client.cpp WoW/Source/Object/ObjectClient/Unit_C.cpp` 查看挂钩之外的既有注释压缩 | 改动面尽量只含挂钩/注册/新模块 | 为过既有整文件注释预算（T4 `--tighten` 3 条基线），三个文件里若干与斗篷无关的既有注释被缩短/删除；无逻辑改动，文件均在契约白名单内 | AC-1 / AC-12 | - | - |
| QA-OBS-03 | P3 | 审计覆盖边界 | `python Tools/coa/audit_cape_chains.py` 看 roots；`jq .summary` 看 skipCounts | 对 RACES.md 全部自定义种族给出 `eligible` 或 skip 原因 | 84 entries/94 ids 中 74 个模型实体被解析；69 个 race 条目 missing-model（默认 8 个 roots 仅仓库 races-extras，未含活客户端 Data）、68 模型 missing-key；可归因 eligible 仅 3 族（Slime Giant 104、Venthyr 101、Thin Twins 96）；attribution 为路径 token 启发式，非 DBC 反查 | AC-5 | - | - |
| QA-OBS-04 | P3 | 文档措辞（AC-3） | 对照 `PRD.md:36` 的「17 项」与其后列名 | 名称数量表述一致 | PRD 写「17 项」但列名与实现/契约均为 18 项（含 `enabled`）+ hz1..hz5；实现按 18 行表与契约测试一致，仅文档口径差 1，不影响行为 | AC-3 | - | - |
| QA-OBS-05 | P3 | 文档/算法措辞（AC-11） | `rg "steps|120" Engine/Source/Retail/CapePhysics.h`；`TECHNICAL.md §4` | PRD 称「固定 1/120 s 步进」 | 实现同上游：`steps=ceil(simDt*120)`、`h=simDt/steps`（h≤1/120，144 fps 时为 1/288），非严格等长 1/120；TECH §4 已声明「固定上限子步」，`FramerateIndependence` 在 30/60/144 fps 下逐节角差 ≤0.02 rad 通过；仅 PRD 简写与实现口径有差 | AC-11 | - | - |

**P0 / P1 / P2：未发现缺陷。** 上表 5 条均为 P3 观察，不阻断；无「通过判据」可执行门槛。

## 9. 结论

- **已离线验证**：AC-1、AC-2、AC-3（静态+单测）、AC-4（静态+契约）、AC-5（有限 roots）、AC-6（离线）、AC-8/9/10 逻辑半边、AC-11、AC-12 的 r21 自身门禁、AC-13 的 diff 面、AC-15 记录、AC-16 指引结构、AC-17、AC-18。
- **待人工实机验证**：AC-7 全部；AC-13 三模式画面与开开关 HD 不受影响；AC-14 性能/日志；AC-15 验收副本建立与回填；AC-16 六步执行；AC-3 的实机命令回显；AC-8/9/10 的运行期半边。
- **验收建议**：离线交付可进入验收阶段，但**不满足无条件验收通过**：请在验收记录中对上述待人工项逐条保留「待人工实机验证」，回填前不得写已通过。既有红项（Node 缺 ACCEPTANCE、check.bat 2 条既有环境测试）不属于 r21 交付缺陷。
