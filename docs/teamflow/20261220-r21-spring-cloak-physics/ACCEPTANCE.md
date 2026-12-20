# r21 · Aetheria 斗篷弹簧物理移植 · 验收报告（ACCEPTANCE）

> 阶段：验收（acceptance）· 分支 `CoA64` · 基线 HEAD `304a19b2` · 日期 2026-12-20 · runId `tf-mxv4jcu1-3asfo3`
> 任务夹：`docs/teamflow/20261220-r21-spring-cloak-physics/` · 判定依据：PRD 18 条 AC（AC-1..18）+ 架构蓝图（TECHNICAL §2–§4）+ QA-REPORT round 1

## 1. 结论

**离线交付通过验收；实机 / 人工取证项未回填，按 AC-17 一律记「待人工实机验证」，不得写作通过。** 本轮验收未发现 P0–P2 缺陷，未发现偏离蓝图或重复实现，结构面无需返工。待人工实机回填并复验后方可给最终结论，故本次判 **⚠️ 有条件通过**。

- 18 条 AC：离线可验部分全部有通过证据（§3）；AC-7 全部、AC-13 画面、AC-14 性能/日志、AC-15 验收副本、AC-16 六步执行，以及 AC-3/8/9/10 的运行期半边仍为「待人工实机验证」。
- 遗留条件见 §6；P3 观察 6 条见 §5。

## 2. 本轮验收独立复核（acceptance 实跑，HEAD 304a19b2 + 未提交工作区）

| 检查 | 命令 | 结果 |
| --- | --- | --- |
| 契约测试 | `node --test Tools/__tests__/cape_r21_contract.test.mjs` | exit 0，15/15 pass |
| 交付单测 | `out/build/x64-Release/bin/CoATests.exe CapePhysics` | exit 0，25 tests / 0 failed checks |
| 审计单测 | `python -m unittest discover -s Tools/coa/tests -t Tools/coa -p test_cape_audit.py` | exit 0，Ran 17 tests OK |
| 注释预算 | `node Tools/comment_budget.mjs` | exit 0，`comment_budget: OK, 350 grandfathered files` |
| QA 独立门禁 | `node logs/teamflow/tf-mxv4jcu1-3asfo3/scripts/qa-r21-gate.mjs` | exit 0，`QA_GATE checks=79 fails=0` |
| Wow 构建 | `cmd /c logs\teamflow\tf-mxv4jcu1-3asfo3\scripts\build-wow.bat` | exit 0（无待编译，WaystoneVersion 重生成）；`bin/Win/CoA64.exe` 09:17:03 / 20491776 / `9A5573FD…8954E` 未变 |
| 全量 Node | `node --test "Tools/__tests__/*.test.mjs"` | 写本文件前 39/40（唯一红 = 本文件缺失，属验收阶段产物）；写后复跑 40/40 pass |
| 空白错误 | `git diff --check` | exit 0，无输出 |
| 哈希 | `Get-FileHash … -Algorithm SHA256` | 部署件 `A69803D2…A51C` / 08:23:20 / 20475392 未动；新构建 `9A5573FD…8954E` 与 QA 记录一致（§7） |
| diff 面 | `git diff --name-only 304a19b2` + `git ls-files --others --exclude-standard` | 5 个已跟踪修改 + r21 新增文件；无 HD/Vulkan/r19/r20/r18 路径，无 .mpq/.m2/.blp |

## 3. 验收标准逐条核对（18 条）

| AC | 验收判定 | 证据与说明 |
| --- | --- | --- |
| AC-1 程序化槽接入、不改动画流程 | 通过（离线） | 挂钩在 `WoW/Source/Object/ObjectClient/Unit_C.cpp:1727`（BodyShape 块后、RotateWheels 前），对每个 unit 调用一次；只调用 `SetBoneProceduralTransformByIndex` 与 `SetBoneFlagsByIndex(idx, 0x80, 0x80)`（`Engine/Source/Retail/CapePhysics.h:497-500`）；不改 Animate / 模型数据 |
| AC-2 算法与默认值 | 通过（离线） | `Engine/Source/Retail/CapePhysics.h:19-34`：hz 3.2/2.8/2.4/2.1/1.9、zeta .42、gain 2.0、heightPower 1.6、maxBack .30、maxForward .012、maxSide .10、windMix .045、windMax .22、worldMix .10、turnMix .6、flare 0、customFlare .82 逐项同上游；`CoATests.exe CapePhysics` 25/25；QA 自写 C++ 探针 179 断言 0 失败 |
| AC-3 控制面 | 离线通过（静态+单测）；实机回显待人工 | `Engine/Source/Retail/CapePhysicsRig.h:39` `CVar::Register("coaCapePhysics", …, flags=0, "0", …)`；`CommandCapeSet` 18 行白名单（enabled + hz1..5 + 12 浮点），无参回显、错值/越界 unchanged（`:168-220`）；`CapePhysicsSetCommandApplies` / `SetCommandBadInputKeepsState` 通过。⚠ 口径：PRD AC-3 写「17 项」但列名与实现均 18 项（含 `enabled`），TECH 注「以枚举为准」→ ACC-01 |
| AC-4 默认关闭零副作用 | 通过（静态+契约）；实机画面待人工 | `Unit_C.cpp:1485` 总开关 0 且 States 空直接 return；`:1488-1495` 关时 Release+erase；`Config().enabled` 门在写入前；契约测试钉默认关、无 Config.wtf 写入；AC-13 同机位画面待人工 |
| AC-5 自定义种族链审计 | 通过（范围内 8 roots） | `CAPE-AUDIT.md`/`cape-audit.json`：74 模型、0 解析错；eligible 6 行 / 5 唯一模型 → 3 个可归属种族：Slime Giant 104（链 94,112,117,157,185；1502..1506）、Venthyr 101（无 1502..1510）、Thin Twins 96（1502..1510 全中）；appended=0；skip：missing-key 68、missing-model 69；Ethereal 109 / Centaur 75,102 / Sylvari 110 → missing-key；Nightborne 63 → missing-model；另 1 行未归属 stock HD 不计覆盖。局限见 ACC-03 |
| AC-6 无链/坏链安全跳过 | 离线通过；实机日志待人工 | `NoChainNoWrites` / `RejectsBrokenParent` / `RejectsPivotGeometry` / `BoneCountChangeReDetects` / `ModelSwapResetsState` 通过；QA 探针坏链 `Update(run=true)` 零写入；实机 Error/gx/vulkan 无新错待步 6 |
| AC-7 有链种族实机表现 | **待人工实机验证** | 无任何实机画面/连续帧；按 `VERIFY-GUIDE.md` 步 1→2→3 回填前不得判通过 |
| AC-8 45 码作用域 | 逻辑离线通过；实机待人工 | `CapePhysicsWithinRangeBoundary` + QA 探针 45 / 45.0001；`Unit_C.cpp:1500-1506` 自己始终参与、其他玩家按 `GetPosition()` 欧氏距离、范围外 run=false→Release 不步进；双开/小号实机待步 4 |
| AC-9 释放无残留 | 离线通过；实机帧对比待人工 | `CapePhysicsReleaseClearsOnly0x80` / `ReleaseResetsSprings`；QA 探针：run=false 恰 5 次清 flag 仅 0x80、弹簧/平滑速度/朝向复位、0→1 首帧单位旋转；1→0 同机位实机对比待步 6 |
| AC-10 不可见释放 | 谓词离线通过；实机待人工 | `CapePhysicsVisiblePredicateTable`；`Unit_C.cpp:1510-1514` 用 `m_staticFlags & 0x4`、`m_modelFlags & 0x100000`、`m_alpha`/`m_alphaScale`/`m_fadeAlpha`，不用 `m_culled`；实机隐身/淡出待步 4 |
| AC-11 帧率无关/数值稳定 | 离线通过 | `FramerateIndependence`（30/60/144 fps，2 s 后逐节角差 ≤0.02 rad）、`LongFrameNoKick`、`ZeroInputStatic`、`NoNanOnExtremeInput` 全过。⚠ 口径：`steps=ceil(simDt*120)`、`h=simDt/steps ≤ 1/120`（144 fps 时 1/288），同上游，TECH §4 已声明「固定上限子步」→ ACC-02 |
| AC-12 门禁 | 部分通过（r21 自身门禁全绿；2 条既有环境红） | §2：contract 15/15、CapePhysics 25/25、audit 17/17、tools python 49 OK、comment_budget OK、build exit 0、`git diff --check` 干净、QA gate 79/0、写本文件后 node 全量 40/40。`Tools\coa\check.bat` 仍 exit 1：`BUILD OK` 后 `CoATests.exe` 1125 tests / 2 failed（`CoA/Tests/DxvkTest.cpp:92`、`CoA/Tests/StreamlineTest.cpp:111`，r19 QA-REPORT:80 同样记录，非 r21 引入）；脚本在 CoATests 处退出，Python 段已独立复跑通过 |
| AC-13 零回归 | diff 面通过；三模式画面待人工 | 无 HD/着色器/Vulkan/r19/r20/r18 路径 diff；无新资产；三模式默认关同机位截图与开总开关 HD 不受影响待步 1/6 |
| AC-14 性能与稳定 | **待人工实机验证** | 无 p50 采样与三日志实机记录 |
| AC-15 部署与构建 SHA256 | 记录完成；验收副本待人工 | 部署件 `A69803D2…A51C` 未覆盖（本轮复核 hash/size/mtime 一致）；新构建 `9A5573FD…8954E` 09:17:03 / 20491776；验收副本尚未创建（待按 VERIFY-GUIDE 准备 1–2 回填，§7） |
| AC-16 ≤6 步取证指引 | 结构通过；执行待人工 | `VERIFY-GUIDE.md` 恰 6 个「步骤」段（QA gate 校验）；每步一条聊天栏命令、拍照/判读/撤销、结束回 0、不手改 Config.wtf；六步实际执行与截图待人工回填 |
| AC-17 如实报告与中文回复 | 通过 | QA-REPORT §3/§6 已分列；本报告 §3 逐项分列「离线已验」与「待人工实机验证」；最终中文回复按此 |
| AC-18 出处、署名与无上游资产 | 通过 | `TECHNICAL.md:5` 上游 URL + 提交 `81d7cd05e23a5eb87b37fd72a625bf7a872bca95`；`:424-425` 署名 Rwise 参数 / Kalibros 框架 / Esteria·wowdecomp 血统；`git ls-files --others` 无 .mpq/.m2/.blp；算法自写 |

## 4. 架构一致性（强制检查）

| 蓝图模块 | 实际 | 核对 |
| --- | --- | --- |
| `Engine/Source/Retail/CapePhysics.h` | 506 行，仅标准库 + Tempest C3Vector/C44Matrix 头；常量 Links=5/FirstKey=36/ProcedurallyDriven=0x80/RangeYards=45；`Config()` 函数内静态；`State.model` 归属；nowSeconds 注入；无 `m_culled`/0x100 | 符合 |
| `Engine/Source/Retail/CapePhysicsRig.h` | 232 行；`States()` 独立 `std::map<CM2Model*, State>`；`RegisterCVar` flags=0 默认 "0"；18 行 SettingTable；不写 Config.wtf | 符合 |
| `Engine/Source/Model2/M2Model.h` | 仅 +1 inline `GetBoneAnimatedMatrix`（`:271`，越界返回 false，读 `m_boneMatrices`） | 符合 |
| `WoW/Source/Object/ObjectClient/Unit_C.cpp` | `OnUnitPreAnimate` 定义 `:1484`、调用 `:1727`；门控：总开关/States 早退 → 关时 Release+erase → 非玩家 return → 自己/45 码 → try_emplace → 可见性 → Motion → Update；只清 0x80 | 符合 |
| 注册点 | `WoW/Source/Client_CVar.cpp:713`（HD::Fog::RegisterCVars 后）、`WoW/Source/Client.cpp:1821`（timingInfo 后） | 符合 |
| 测试/审计/契约/指引 | 25 COA_TEST；`Tools/coa/audit_cape_chains.py` + 17 单测；唯一一份 `Tools/__tests__/cape_r21_contract.test.mjs`（15 用例）；VERIFY-GUIDE 6 步；CAPE-AUDIT.md/json | 符合 |

**蓝图偏差（均为良性，不构成返工）**：
a) `try_emplace` 在非玩家筛选之后（不给非玩家建条目）；45 码外/不可见玩家仍会建 State 并走 run=false → Release（不步进、不写骨）→ ACC-04。
b) `CapePhysics::Forget` 仅声明/定义（`CapePhysicsRig.h:29`），`Unit_C.cpp` 无调用者；模型卸载走 `!IsLoaded()` 分支 erase（`:1496`），不调用 Release（模型已卸载，重载从 M2 数据重建 flag）→ ACC-04。
c) `State` 增加 `spineBone` 内部字段（Detect 记录 key 4 骨索引）；接口面未变。
d) 挂点 `:1727` 与蓝图 ~1682 不同，是文件增长后的同一语义位置（BodyShape 之后、RotateWheels 之前）。

**重复实现 / 结构检查**：未复用 BodyShape 的 0x80/状态表/Forget/释放；斗篷独立 `States()`，只清 0x80。无上游源码副本、无第二份默认值；唯一契约测试；审计 M2 布局只取 `M2Data.h`。**结论：符合蓝图，无架构级返工项。**

## 5. 问题与观察（无 P0–P2）

| 编号 | 级 | 内容 | 处置 |
| --- | --- | --- | --- |
| ACC-01 | P3 | PRD AC-3 写「17 项」，但同名 AC 的列名、`SettingTable()` 与契约测试均为 18 项（`enabled` + 12 浮点 + hz1..hz5） | 文档口径差；实现/契约一致且 TECH 注明以枚举为准；PRD 不可改，回填时不按「17」核 |
| ACC-02 | P3 | PRD AC-11 写「固定 1/120 s 步进」；实现同上游为 `steps=ceil(simDt*120)`、`h=simDt/steps ≤1/120`（144 fps 时 1/288），TECH §4 已声明「固定上限子步」；30/60/144 fps 差 ≤0.02 rad 通过 | 记为口径注记，非缺陷 |
| ACC-03 | P3 | 审计覆盖边界：默认 8 roots（仓库 races-extras），84 entries / 94 ids → 74 模型；69 个 race 条目 missing-model（未扫活客户端 Data）；归属为路径 token 启发式、非 DBC 反查；eligible 仅 3 族 | 结论按「本次 roots 内」表述；扩面可用 `--root` 追加复算 |
| ACC-04 | P3 | `Forget()` 无调用者；45 码外/不可见玩家条目留在 `States()` map（弹簧已释放、不写骨、不解引用；`!IsLoaded()` 时 erase） | 本轮接受；后续如做生命周期清理再接 Forget |
| ACC-05 | P3 | 为过既有整文件注释预算（`--tighten` 收 3 条 slack），`M2Model.h`/`Client.cpp`/`Unit_C.cpp` 内与斗篷无关的既有注释被缩短/删除，无逻辑改动 | 接受；三文件均在契约白名单 |
| ACC-06 | P3 | `Tools\coa\check.bat` 仍 exit 1：`CoATests.exe` 1125 tests / 2 failed（`CoA/Tests/DxvkTest.cpp:92` `!CoA::Hd::Available()`；`CoA/Tests/StreamlineTest.cpp:111` 固定路径 `D:\WoW\Coa\x64\sl.interposer.dll`），r19 QA-REPORT:80 同样记录；另 Data/WTF 夹具连跑会多 2 条既有非幂等失败，已清理 | 既有环境/测试卫生，非 r21；不阻断 r21 自身门禁 |

## 6. 未关闭条件（回填前不得声称无条件通过）

1. **人工实机回填（阻断最终「✅ 通过」）**：用本轮 `bin/Win/CoA64.exe`（SHA `9A5573FD…8954E`）的**验收副本**（不覆盖部署件），按 `VERIFY-GUIDE.md` 步 1→6 执行并回填：AC-7、AC-13 三模式默认关画面 + 开总开关 HD 不受影响、AC-14 p50 ≤5% 与三日志、AC-15 验收副本路径/size/mtime/SHA256、AC-16 六步执行记录；顺带回填 AC-3 实机回显、AC-8/9/10 运行期半边。未回填前这些项一律「待人工实机验证」。
2. **既有门禁红项**：`Tools\coa\check.bat` 的 exit 0 仍被 2 条既有环境依赖失败挡住（ACC-06，r19 已记）；与本单无关，需独立需求/环境处理；本单 r21 自身门禁全绿。
3. 无代码返工条件；P3 均不阻断。回填后 re-accept 一次：如人工证据齐全且无新缺陷，可改判「✅ 通过」。

## 7. 构建 / 部署 / 验收副本哈希记录（AC-15）

| 物件 | 路径 | 字节 | mtime | SHA256 |
| --- | --- | --- | --- | --- |
| 部署件（基线，未覆盖） | `D:\Game\ascension-live - 副本\CoA64.exe` | 20475392 | 2026-12-20 08:23:20 | `A69803D26AE86408F82AB3AE9E7FB783879450954C612AAA37DC10AD9E69A51C` |
| 本轮新构建 | `D:\DSH-source\CustomRacesCoa\bin\Win\CoA64.exe` | 20491776 | 2026-12-20 09:17:03 | `9A5573FDB939AC8974A74FD8FA81B164B9262C9DB436C616A42CFB67BD48954E` |
| 测试二进制 | `D:\DSH-source\CustomRacesCoa\out\build\x64-Release\bin\CoATests.exe` | 9351168 | 2026-12-20 09:18:17 | QA 未记哈希 |
| 验收副本 | 未创建（待人工按 VERIFY-GUIDE 准备 1–2 回填） | — | — | — |

- 本轮 acceptance 复核：部署件 hash/size/mtime 与 QA 记录一致、未覆盖；新构建 hash 与 QA 记录一致；`build-wow.bat` 复跑 exit 0（无待编译，exe 未变）。
- 构建新鲜度：`CoA64.exe` 09:17:03 晚于全部 Wow 相关源改动（最晚 `WoW/Source/Client.cpp` 09:15:57）；`CoA/Tests/CapePhysicsTests.cpp` 09:17:48 晚于 exe 但仅属 CoATests（09:18:17 重链）。

## 8. 意见与遗留

- 交付边界干净：新增模块/测试/审计/文档，5 个已跟踪修改均在契约白名单内；无构建缓存、日志、资产入库。
- 默认关 + 独立状态表 + 空链安全跳过符合风险偏好：审计显示本次 roots 内仅 3 个可归属自定义种族有链（96 / 101 / 104），实机取证对象从这三族选（VERIFY-GUIDE 已列）。
- `docs/teamflow/memory.md` 已追加 r21 约定与待人工回填待办各一行（不写 changelog）。

验收结论：⚠️ 有条件通过

## 9. 用户实机回填（2026-12-20 09:51）

- 用户在本机 r21 部署件（SHA `9A5573FD…8954E`）上试过 VERIFY-GUIDE 六步，并确认「看到斗篷动」。回填的 2 张静止截图（09:48，Vulpera 74 / 牛头人 31）两族不在 eligible，只作 AC-6 缺链安全跳过的实机旁证。
- 判定更新：AC-7 实机表现 — 用户人工确认看到斗篷摆动 → 通过（用户观察，非流水线实测，无运动帧）。AC-13/14/15/16 未回填，仍记「待人工实机验证」；本单结论维持「有条件通过」。
- 备注：未单独创建验收副本，用户直接在已部署的 r21 构建上测试（两个游戏目录均为 r21，r20 基线已备份为 `CoA64.exe.r20-A69803D2.bak`，hash `A69803D2…A51C` 一致）。
