# r25 QA-REPORT — r24 锚点返工（QA 第 2 轮复验）

- 任务夹：`docs/teamflow/20261221-r25-r24-anchor-rework/` ｜ runId `tf-mxwweb9c-q2m44u` ｜ 日期 2026-12-21
- 代码基线：`af294381`（分支 `CoA64`）；历史依据 `docs/teamflow/20261221-r24/`（`aa446694`）；本轮实测 HEAD 未变，改动仍在工作树
- 环境：Windows；VS 18 Community `vcvars64` + `out/build/x64-Release`（ninja）；**无实机客户端**（客户端无法在 agent sandbox 启动，见 §7）

## 结论：离线通过，可交付验收；实机项待人工

R25-QA-01（P1 白名单越界）与 R25-QA-02（P2 头依赖证据）**已关闭**：r24 契约 8/0、r25 门禁 10/10 PASS、全量 node 唯一红为设计内的 r22 白名单。头依赖新判据（可由他人复算的形式）与我独立复算逐类一致（62 条零记录全部可解释、`blind=0`）。R25-QA-03（P3 观察）三子项仍开放，不阻断。P0/P1/P2 现为 0。实机 12 项（穿模、滑杆矩阵、装备逐槽、动作蒙皮、其它种族、帧率）本环境不可执行，按 §7 列入人工补测，未验不记「已修复」。

## 1. 复验策略（先复跑旧契约，再补未覆盖面）

1. 复跑 `logs/teamflow/tf-mxwweb9c-q2m44u/scripts/` 里上一轮与本轮修复留下的全部探针（结果见 §3 的 E1–E12）。
2. 补三个上一轮**未覆盖**的面（E14–E16）：① 白名单对抗性负测（制造越界文件，验证两个门禁真的会红）；② 头依赖按**类**复算而非只数 0/非 0；③ 头文件改动→消费 TU 重建的**新鲜度证明**（旧轮只验了 `#deps` 记录，没验「改了头真的会重编」）。
3. 每条缺陷行按原样重跑其 Check command（R25-QA-02 逐字重跑，见 §3 E12）。

## 2. 复验对照表（round-2 级；非缺陷表，不复用「严重级」表头）

| 编号 | round-2 级 | 上一轮判据 | 本轮实测 | 结论 |
|---|---|---|---|---|
| R25-QA-01 越界改动未进门禁/TECH-CHANGE | P1 | r24 契约 8/0 + check-r25 PASS + 全量 node 仅 r22 红 | 8/0（E2）、10/10 PASS（E1）、61 过/1 红=r22（E8） | 已关闭 |
| R25-QA-02 头依赖 2145/2146 零记录 | P2 | 旧命令 `qa-r25-header-deps.mjs` exit 0 且 `zero_deps=0` | 旧命令仍 exit 1/`zero_deps=62`（E12），但 62 条**全部可解释**：门禁新判据 `expected=62/unexplained=0`，我的独立严格分类复算同类同数、`blind=0`（E14） | 已关闭（判据改为可证伪形式，非以「无证据」结案） |
| R25-QA-03 守卫/环境副作用 | P3 | 观察项 | 三子项全部复现（E19） | 仍开放（P3，不阻断） |

**一致性核对**：dev 修复摘要声明「zero_deps 62 = 57 arch32-empty + 2 rc-resource + 3 system-only」；我的独立复算（剥离 `WOWDECOMP_ARCH_32` 守卫区后要求零 include）逐类得到完全相同分布，**无分歧**。

## 3. 用例与结果（全部在本机执行，exit code 为实测）

| # | 检查 | 命令 | 结果 | 判据 |
|---|---|---|---|---|
| E1 | r25 一致性门禁 10 项 | `node docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-contract.mjs` | exit 0，10/10 PASS | RESULT: PASS，无 FAIL 行 |
| E2 | r24 交付契约 | `node --test Tools/__tests__/r24_body_shape_contract.test.mjs` | exit 0，8 pass/0 fail | 0 fail |
| E3 | 门禁先红证明 | `$env:R24_SOURCE_REV='aa446694'; node --test Tools/__tests__/r24_body_shape_contract.test.mjs` | exit 1，4 pass/2 fail/2 skipped | 失败项恰为锚点与后乘 twist 两条新断言 |
| E4 | r22 整份回滚 | check-r25 第 1–2 项 | PASS（blob `dfd7c9e1` = aa446694；1 红/6 绿，红=白名单用例） | 与设计口径一致 |
| E5 | 离线几何复算 | `python docs/teamflow/20261221-r25-r24-anchor-rework/scripts/q25_pivot_anchor_check.py` | exit 0，RESULT: PASS | 锚点=restPivot；女/男 scaledBones=17、pairs=13；jointGap **0.0000/0.0000 m**；>3× 121/147；>5× **0/17**；maxRatio 4.6×/15.0× |
| E6 | 文档一致性 | `python docs/teamflow/20261221-r25-r24-anchor-rework/scripts/q25_stale_anchor_claims.py` | exit 0，RESULT: PASS | 0 条旧声明残留 |
| E7 | 旧 r24 门禁 | `node docs/teamflow/20261221-r24/scripts/check-r24-contract.mjs` | exit 0，12 passed/0 failed | 0 failed |
| E8 | 全量 node 套件 | `node --test "Tools/__tests__/*.test.mjs"` | exit 1，62 tests / 61 pass / 1 fail | 唯一红 = r22 白名单（设计内预期红），无新增红 |
| E9 | python 单测 | `python -m unittest discover -s Tools/coa/tests -t Tools/coa` | exit 0，Ran 66 OK | 全绿 |
| E10 | 注释预算 | `node Tools/comment_budget.mjs`；`node --test Tools/__tests__/comment_budget_diff.test.mjs` | exit 0（349 基线/348 grandfather）；2/2 pass | 上轮 `BodyShape.h:22` 3 行注释已被压到 2 行，该红消失 |
| E11 | 空白/格式 | `git diff --check` | exit 0 | 无空白错误 |
| E12 | R25-QA-02 原样重跑 | `node logs/teamflow/tf-mxwweb9c-q2m44u/scripts/qa-r25-header-deps.mjs` | exit 1，objects=2146 / zero_deps=62 / with_deps=2084 | 字面判据（zero_deps==0）**仍不成立**，故缺陷按 E14 的可证伪判据结案 |
| E13 | 构建 + 全套 check.bat | `$env:VCVARS=<vcvars64.bat>; cmd /c Tools\coa\check.bat` | exit 1；`BUILD OK`；`header-dep tracking OK`；1125 tests / 4 failed checks | 4 红与修复前**同一组**：`DxvkTest.cpp:92 !CoA::Hd::Available()`、`HotPatchTest.cpp:216` 包字节期望、`RealmDataTest.cpp:27 BuildNumber("Data\area-52")==12340`、`StreamlineTest.cpp:111 sl.interposer.dll 路径`（本机环境/客户端数据相关，diff 不触及）|
| E14 | 头依赖**分类级**复算（新面） | `node logs/teamflow/tf-mxwweb9c-q2m44u/scripts/qa-r25-zero-dep-strict.mjs` | exit 0，objects=2146 zero=62 explained=62 **blind=0**，kinds={system-only:3, arch32-empty:57, rc-resource:2}；`BodyShape.h` 消费者 9 个（M2Model/RetailRace/CharacterCreation×2/Unit_C/GameUI_Scripts/EsteriaNet/EsteriaBody/EsteriaAppearance）；`M2Model.h` 119；Unit_C `#deps` 530 含 BodyShape.h | 无一条「改头文件却看不见」的记录 |
| E15 | 改头→重建**新鲜度**（新面） | `cmd /c logs/teamflow/tf-mxwweb9c-q2m44u/scripts/rebuild-consumers-after-touch.bat`（touch `Engine/Source/Retail/BodyShape.h`） | `REBUILD_EXIT=0`，ninja 实际重建 `RetailRace.cpp.obj` + `CharacterCreation_Scripts.cpp.obj` | 头依赖修复在真实构建里生效（仅 `#deps` 记录正确不算证明） |
| E16 | 白名单**对抗性负测**（新面） | `node logs/teamflow/tf-mxwweb9c-q2m44u/scripts/qa-r25-whitelist-negative.mjs` | r24 契约 exit 1（`not ok 4`，列出两个越界路径）；check-r25 exit 1（stray shape FAIL + r24 contract FAIL）；`RESULT: PASS`（探针自清理） | 门禁不是「永远绿」：`.txt` 例外规则与 docs 前缀面都真的会红 |
| E17 | 产物新鲜度 | `Get-Item bin/Win/CoA64.exe` | mtime `2026-12-21T07:39:11Z`（本地 15:39）、20496384 B；源文件 06:43:31 / 06:43:31 / 07:13:30 | 二进制晚于全部 3 个源文件 |
| E18 | 部署件未被覆盖 | `Get-FileHash 'D:/Game/ascension-live - 副本/CoA64.exe'` | `B95EA8C2…096F`，mtime `2026-12-20T01:44Z` | 与基线哈希一致 |
| E19 | R25-QA-03 三子项复现 | `Test-Path "$env:TEMP\coa_showincludes_probe"`；读 `Tools/coa/check.bat:23-33` | `True`，内含 `out.txt/p.cpp/p.h/p.obj`；guard 打印 STILL BROKEN 后仍继续构建；`chcp 65001` 仍改调用者代码页 | 三子项均未闭环 |
| E20 | 提交面洁净 | `git status --porcelain` | 10 个已跟踪修改 + 3 个未跟踪（均在 r25 夹）；`logs/`、`out/` 被 ignore | 无依赖目录/构建产物/IDE/密钥 |

产物 `bin/Win/CoA64.exe` SHA256 `07CC843265636996FC3A97536374F7DF8986264325F5DFB66E679BE3E0BAF715`（记录于 E17；E13 的构建即产出该文件）。

## 4. 架构审查（对注入蓝图的逐项核对）

| 蓝图层 | 实际落点 | 判定 |
|---|---|---|
| `M2ModelBone::m_proceduralFlags`（00AC，bit0=后乘路径收尾） | `Engine/Source/Model2/M2Model.h:467`；构造清零 `M2Model.cpp:4197` | 符合 |
| `SetBoneProceduralTransformByIndex(index, matrix, anchorPivot=false)` 意图与矩阵**同一次**写入 | `M2Model.cpp:2282-2295`（`m_proceduralFlags = anchorPivot ? 1u : 0u`）；legacy boneId 入口 `:2115` 显式清零，2 参写者不会继承旧意图 | 符合 |
| 0x100 前乘 / 后乘 0x80 共用一条世界空间收尾 | `M2Model.cpp:6003-6012`：`joint=(restPivot*animLinear+(offset-restPivot))* *parentMatrix`，`at=restPivot*boneMatrix`，`d0/d1/d2 += joint-at` | 符合 |
| twist 由 BodyShape 声明意图，乘序 A·(R·M) 不变 | `Engine/Source/Retail/BodyShape.h:601-613`（`matrix = twistBase[t]*matrix`、`anchorPivot=true`、一次调用写矩阵+意图） | 符合 |
| cape/轮子零改动，默认不锚定 | `CapePhysics.h:498` 仍 2 参；check-r25 第 7 项「cape/wheel zero diff」PASS | 符合 |
| 门禁：r24 契约改断言、r22 整份回滚、r25 检查脚本 | E1–E4 实测；r22 blob 与 `aa446694` 逐字节一致 | 符合 |
| 历史文档就地更正、AGENTS.md 不动 | `docs/teamflow/20261221-r24/TECHNICAL.md` 仅 §0.4；`git status` 无 AGENTS.md | 符合 |

**重复实现/抽象缺失/结构性破坏**：未发现。收尾逻辑只有一处（`M2Model.cpp:6003`），不是两条并行 weld；`check-r25-contract.mjs` 读 r24 契约测试里的 `ALLOWED_PATHS`/前缀常量而不是重写一份 diff 扫描（避免了「两份白名单必然漂移」）；`m_proceduralFlags` 只被 setter 与 Animate 读取，写入点集中在 3 处（构造清零、setter、legacy 清零）。`sizeof(M2ModelBone)` 的 3 处使用（`M2Model.cpp:7668/7689/7699` 分配与推进）统一走 `sizeof`，新增 4 字节不产生越界或错位。

## 5. 接口一致性（静态核对，无需运行）

| 调用点 | 目标声明 | 结论 |
|---|---|---|
| `BodyShape.h:612 model->SetBoneProceduralTransformByIndex(index, matrix, anchorPivot)` | `M2Model.h:287` `(uint32_t, const C44Matrix&, bool anchorPivot=false)` | 3 参匹配，单一重载无歧义；定义 `M2Model.cpp:2282` 签名逐字一致 |
| `BodyShape.h:613 SetBoneFlagsByIndex(index, flags, ProcedurallyDriven\|BindAxisScale)` | `M2Model.h:286` `(uint32_t, uint32_t, uint32_t)` | 匹配，语义未变（`M2Model.cpp:2278` 仍为掩码合并） |
| `BodyShape.h:592 FindBoneIndexByKey(SpineKey/HeadKey)` | `M2Model.h:268` `uint32_t FindBoneIndexByKey(uint32_t)` | 匹配；`:609 GetBoneCount()` → `:267` 匹配 |
| `CapePhysics.h:498` 两参调用 | 同一个 3 参声明（默认 `false`） | 匹配，且默认值即「无锚定意图」 |
| `M2Model.cpp:2115` legacy `MODEL_SET_BONE_PROCEDURAL_TRANSFORM`（按 boneId） | 目标 `m_proceduralFlags = 0` | 匹配：旧通道不携带意图，也不会留下上一次 twist 的 bit0 |
| `M2ModelBone::m_proceduralFlags` 读取 | `M2Model.cpp:5979` `(bone->m_proceduralFlags & 1) != 0` | 字段名/位定义与头文件一致 |

## 6. 缺陷表（仅列本轮复验后**仍开放**的缺陷）

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
|---|---|---|---|---|---|---|---|---|
| R25-QA-03 | P3 | 构建门禁 `Tools/coa/check.bat` | ① 跑一次 `check.bat` 后 `Test-Path "$env:TEMP\coa_showincludes_probe"`；② 读 `check.bat:23-28` 看守卫失败后的控制流 | 探针目录用完即删；`STILL BROKEN` 时以非零退出；不改变调用者代码页 | ① `True`，目录内残留 `out.txt/p.cpp/p.h/p.obj`；② 打印 `STILL BROKEN` 后仍继续构建（仅构建错误的 errorlevel 被修）；③ `chcp 65001` 仍改调用者代码页；另有 `vswhere.exe` 噪音 | AC-11（回归门禁） | - | - |

P0/P1/P2 缺陷：**无**。

## 7. 人工补测清单（环境限制，非交付缺陷）

客户端在本环境无法启动（agent sandbox 限制进程句柄权限，游戏与浏览器均无法起），且本轮执行者无图像输入，故以下项**只列方法不记通过**：

| # | 验收项 | 方法 | 工具 |
|---|---|---|---|
| M1 | AC-2 穿模消失（静置/转向/跑动/跳跃/拔收武器） | 同条件同角度截图对照修复前后，看有无尖刺/拉丝 | 客户端 + 截图对比 |
| M2 | AC-3 滑杆矩阵（全0/全50/全100/单项极值/5 组混合） | 逐项调到指定值截图，确认无缺陷且体型确实变化 | 客户端 |
| M3 | AC-4 显示装备逐槽（10 类）+ 切换≥3 次 | 逐槽开关装备，观察肩/胸/腿过渡 | 客户端 |
| M4 | AC-5 创建预览 / 游戏内 / 重登三处一致，男女同矩阵 | 三处截图对比 | 客户端 |
| M5 | AC-6 未靠禁用/隐藏/钳制滑杆或强关装备规避 | 确认滑杆仍可调、装备仍显示 | 客户端 + 代码面（代码面已离线核：滑杆表与 AutoMesh 系数逐项 pinned） |
| M6 | AC-7 动作蒙皮（跑/急停/转向/跳跃/坐下/攻击）≥5 种 | 逐动作录制或连续帧 | 客户端 |
| M7 | AC-8 原版牛头/默认外观/5 自定义种族/原版人形无新增穿模 | 逐种族进创建界面 | 客户端 |
| M8 | AC-9 无 NaN/Inf 与离群顶点；切换 100 次/重登 5 次/5 分钟稳定 | 重复操作 + 查看日志无新错 | 客户端 + Error.txt/gx.log |
| M9 | AC-10 / AC-14 帧时间 p50 劣化（≤2%/≤5%）、无新增 >50ms 卡顿、内存不涨 | 同场景开/关对比采集 | 客户端 + 帧时间采集 |
| M10 | AC-12 / AC-16 实机取证指引真正可执行（≤6 步、每步一条命令+判读、可逆、结束恢复默认） | 按 TECH-CHANGE 指引照做一遍 | 客户端 |

## 8. 验收项对照（本需求 face）

| AC | 状态 | 依据 |
|---|---|---|
| AC-1 根因可复算证据 | 已离线验证 | E5/E6 + `docs/teamflow/20261221-r24/TECHNICAL.md §0.4` 就地更正 |
| AC-2/3/4/5/6/7/8/9/10 | 待人工实机验证 | §7 M1–M9 |
| AC-11 回归门禁 | 已离线验证 | E1–E4、E7–E11、E13（4 条红与本需求 diff 无关，且与修复前同一组） |
| AC-12 实机指引 ≤6 步 | 文档结构已核，实机执行待人工 | TECH-CHANGE §5；M10 |
| AC-13/AC-15 构建记录与部署件 | 已离线验证 | E17/E18 |
| AC-14 性能 | 待人工实机验证 | M9 |
| AC-16 取证指引 | 文档结构已核，实机待人工 | M10 |
| AC-17 QA/验收分列 | 本报告已分列（§7/§8） | — |
| AC-18 及 AC-19..AC-30 | 不属本需求 face | AC-18 出处/署名由 `20261220-r21-spring-cloak-physics` 承载并已验；AC-19..30 属 RealID 需求 |

## 9. 环境限制说明

- 客户端无法在 agent sandbox 启动：进程被限制 token/Low IL，缺少 `PROCESS_SET_INFORMATION`(0x200) 与 `PROCESS_SUSPEND_RESUME`(0x800)，前置崩溃上报/图形初始化必然失败。因此 AC-2..AC-10 的实机项**不可**在本环境执行——不是交付缺陷。
- 本轮执行者无图像输入，无法判读截图：不猜测画面状态，实机可见项一律进 §7。
- 能给的离线最强证据是数值终态：`jointGap 0.0000/0.0000 m`、`>5× 边 0/17`、`maxRatio 4.6×/15.0×`（E5），以及门禁对源码形状的断言（E1/E3/E16）。

## 10. 复跑建议（给下一轮/验收）

```
node docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-contract.mjs      # 期望 RESULT: PASS, 10/10
node --test Tools/__tests__/r24_body_shape_contract.test.mjs                          # 期望 8 pass / 0 fail
python docs/teamflow/20261221-r25-r24-anchor-rework/scripts/q25_pivot_anchor_check.py # 期望 RESULT: PASS
python docs/teamflow/20261221-r25-r24-anchor-rework/scripts/q25_stale_anchor_claims.py # 期望 RESULT: PASS
node --test "Tools/__tests__/*.test.mjs"                                             # 期望仅 r22 白名单 1 红
node logs/teamflow/tf-mxwweb9c-q2m44u/scripts/qa-r25-zero-dep-strict.mjs              # 期望 blind=0
node logs/teamflow/tf-mxwweb9c-q2m44u/scripts/qa-r25-whitelist-negative.mjs           # 期望 RESULT: PASS
```

探针脚本位于 `logs/teamflow/tf-mxwweb9c-q2m44u/scripts/`（run 结束由 host 归档到 `$DSH_HOME/teamflow/<workspace>/logs/tf-mxwweb9c-q2m44u/scripts/`）。