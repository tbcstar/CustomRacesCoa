# 验收报告 · r35 天赋检视页数变化崩溃（SMSG_INSPECT_TALENT UAF）

- 任务夹 `docs/teamflow/20261222-r35-talent-inspect-uaf/` · runId `tf-mxyvtyds-2q3r8s` · 分支 `CoA64` · HEAD `8c34d354` · 改动 5 文件 +41/-4（stpl.h、SMem.cpp、TalentInfo.h、TalentInfo.cpp、memory.md）
- 交付件：`bin/Win/CoA64.exe` 20,521,984 B / 2026-12-23 00:15:25 / SHA256 `8ADE1F456D20BF9425E6FCF9738F2E8002780D4A72B4EAE02FBC28642DCF412A`；4 个被改源码 mtime 00:02:46–00:03:24，**早于** exe ⇒ 二进制即当前源码产物
- 验收基线：本单为技术驱动返工（`meta.json` mode=tech，任务夹**无 PRD.md**），验收项由用户原始诉求「按上一轮定因修复并编译验证」+ `TECH-CHANGE.md` §3/§4/§5/§9 交付口径展开为 AC-1…AC-12

## 1 验收项逐条核查

| # | 验收项（来源） | 复核判据 / 证据 | 结论 |
| --- | --- | --- | --- |
| AC-1 | §3.1 `SMEM_FLAG_NOREALLOC` 改原地 `_expand`：按 8 字节取整、`!nsize` 仍 `nullptr`、失败不 `free`/不 `FatalError`；REALLOC_NULL/`!ptr`/常规 realloc/ZEROMEMORY 三支不动 | `git diff SMem.cpp` 仅 +9/-1 落在该分支；契约门禁 anchor 1 PASS；探针 in-place 组「块地址不变、不搬块、tier 零析构」 | 通过 |
| AC-2 | §3.2 平凡类型 fallback 走 `memcpy` 且**不**析构旧元素；非平凡保持原逐元素循环；尾部先析构（:746-748）与增长段默认构造（:795-797）不变 | `stpl.h` +12/-3；`is_trivially_copyable` 仅 :760、`memcpy(this->m_data` 全仓仅 :761；anchor 2 + 探针 trivial 3→4（a0..a2 保持） | 通过 |
| AC-3 | §3.3 `TalentGroupTab_C` 拷贝=转移：三个标量值拷贝、`m_tiers` 四字段搬移后源置零；`operator=` `= delete`；禁止深拷贝 | `TalentInfo.cpp:766-781`、`TalentInfo.h:51-52`；anchor 3；`git grep` 无按值拷贝 tab 的调用点（仅声明/定义与指针用法）；QA C5 真实 `TalentInfo.cpp.obj`+`Storm.lib` 强制 fallback 0 failures | 通过（D1 见 §4） |
| AC-4 | §3.4 `SetInspectTarget` 顺序：`ResetTabInfo`→取 player→**`Reset()`**→`BuildTabInfo`→`m_inspectTarget`→`UpdateTalentGroups` | `TalentInfo.cpp:1220-1228` 逐行一致；`Reset()`（:1060-1068）归零 `m_numTalentGroups` 后 `UpdateTalentGroups` 早退（:1085）不再拿旧组 `SetCount`；anchor 4 | 通过（D2 见 §4） |
| AC-5 | §3.5 宠物换家族只 `m_tabs.Clear()`（保 `m_items` 加点）且必须在 `UpdateTabs` 之前 | `TalentInfo.cpp:1154-1159`；anchor 5；我核模型引用方向：`TalentGroupTier_C` 的 tier-items 单向指向组内 `TalentGroupItem_C*`，清 tiers 只删 tier 节点、不产生悬垂，组内 rank 保留 | 通过（实机 M4） |
| AC-6 | §4 正常路径零变化：点数统计口径不变、无 cvar/协议/资源格式/依赖变化 | `git diff --stat` 仅 4 源文件；`UpdateTabs`（:1015-1038）仍按 `m_items` 重算 `m_pointsSpent`；唯一新增依赖 `<type_traits>`；`git diff --check` exit 0 | 通过（两处可见变化为 §4 已声明修正） |
| AC-7 | §5.1/5.2 两条离线门禁可复跑且自带负例 | 我复跑：`check-r35-contract.mjs` → **PASS 5/5** exit 0；`--self-test` → **10/10**（5 锚点 + 5 负例被拒）exit 0；`r35_realloc_probe.exe` → **29 项全过** exit 0 | 通过 |
| AC-8 | §5.3/§9 构建 exit 0、产物指纹可追溯、不覆盖部署件 | QA C7 `cmake --build out/build/x64-Release --target Wow` exit 0（`883/884 Linking bin/Win/CoA64.exe`）；我核指纹与 mtime 见首部；`CoA64.map` 含 `__imp__expand`（ucrt:api-ms-win-crt-heap）与 `?$TSFixedArray@UTalentGroupTab_C` 符号 | 通过 |
| AC-9 | §5.4 回归底线：r26–r34 既有门禁 + node/python + comment_budget + diff check，不得新增红 | QA C9–C15：node 111/109（2 红=r22/r25 run-bound 白名单）、python 83 OK、CoATests 1140/4 既有四红（Dxvk:92/Streamline:111/HotPatch:216/RealmData:27）、comment_budget OK；我复核 `git diff --check`=0、r33/r34 路径工作树 0 改动（即 run-bound 红的成因，非本轮引入） | 通过（如实披露） |
| AC-10 | 架构一致性（蓝图三层、不新建模块、单点改动、无重复实现） | 见 §2 | 通过 |
| AC-11 | 提交面与文档边界：仅 5 文件、门禁在任务夹、历史夹/反编译镜像不动 | `git status --porcelain` = 4 M 源 + memory.md + 未跟踪任务夹；`races-extras`、`CoA/Source/Modules/RealId`、`WoW/Source/Ui/RealId*` 工作树均空；r33/r34 夹未改 | 通过 |
| AC-12 | §5 实机 M1–M4 用新产物验证（未回填不得写已修复） | 未回填（环境无游戏内操作能力） | 待人工，**不计入**离线通过 |

## 2 架构一致性核查（M3）

| 项 | 蓝图要求 | 实测 | 判定 |
| --- | --- | --- | --- |
| 模块与层 | 不新建模块，只沿 SMem 原语 → stpl.h 容器 → TalentInfo 模型三条边修 | 改动恰为 `SMem.cpp` / `stpl.h` / `TalentInfo.{h,cpp}`；门禁、探针落任务夹 `scripts/`，未动工程结构 | 符合 |
| 单点纪律 | 全仓唯一 NOREALLOC 调用点；`_expand` 为 CRT 函数不得自造 | `SMEM_FLAG_NOREALLOC` 调用点仅 `stpl.h:751`（另有定义 storm.h:58 与分支 SMem.cpp:85）；`_expand` 仅 `SMem.cpp:93` | 符合 |
| 无重复实现 / 适配漂移 | 一处 copy-then-destroy fallback；`CGTalentInfo` 与 `_Inspect` 不合并 | `olddata[i].~T()` 仅 :747（尾部）与 :765（非平凡循环）；两模型类未合并（OFFSET 契约不动）；`races-extras/sources/esteria/wowdecomp/` 镜像零改动 | 符合 |
| 装配顺序 | `SMSG_INSPECT_TALENT` 全链修复点落在 `SetInspectTarget` 内部，而非某个 UI 回调 | 修复确在 `TalentInfo.cpp:1225`，四个 UI 入口（PaperDollInfoFrame 等）共用同链 | 符合 |

**文字级偏差（不返工，任务夹不可变只在此记录）**：`TECH-CHANGE.md:50` 仍写产物在 `out/build/x64-Release/bin/Win/CoA64.exe`，实测落 `bin/Win/CoA64.exe`（`WoW/Source/CMakeLists.txt:19` RUNTIME_OUTPUT_DIRECTORY）；蓝图已勘误并按实测验收。

## 3 QA 缺陷复核

- D1（P3，转移拷贝用 `const_cast` 搬移并清空源）：**维持 P3** —— 唯一动态调用者是 `stpl.h:764` 的 copy-then-destroy fallback，`operator=` 已 delete；风险面是「未来有人按值拷贝 tab 会拿到空源」，`TalentInfo.h:51` 行注释已标注。
- D2（P3，补 `Reset()` 后检视页在 `SMSG_INSPECT_TALENT` 到达前为空）：**维持 P3，属 §4 已声明修正**（此前显示上一目标残留页=脏数据），与 `UpdateTalentData`(:1239-1240) 原版先 Reset 再读的口径一致。
- D3（P3，`_expand` 成功后丢弃返回值，依赖 CRT「不移动」契约）：**维持 P3** —— 正确但耦合 CRT；若将来换 `HeapAlloc` 须同步改 `HeapReAlloc(..., HEAP_REALLOC_IN_PLACE_ONLY)`。

## 4 遗留与后续（不阻断本单）

- **残留面**：stpl.h fallback 对「非平凡且浅拷贝」类型仍依赖类型自带转移语义；本轮只补了 `TalentGroupTab_C`，`CHARACTER_INFO`/`REALM_INFO`/`MacroSubstring` 等同类容器重分配路径未逐一推翻——下一轮若出现同类 UAF 另立单，不在本单盲改。
- **实机待验（M1–M4，用首部产物）**：M1 副本内连续检视 ≥3 名天赋页数不同队友（3↔4 页）不崩、内容与目标一致；M2 同目标重复触发检视不崩、点数正确；M3 切目标/离开副本/LOS 丢失后再检视不崩、无残留；M4 猎人/术士换宠物家族后宠物页重建、点数保留、不重复列。取证：`Logs/` 无新 `0xC0000005` + `gx.log` 一次；回填前状态一律「待人工实机验证」。
- 全量地板 2 红属 r22/r25 run-bound 白名单；若要全绿应单列「白名单随 r35 扩展」，不在本单改历史断言。

## 5 结论

离线交付面 **AC-1…AC-11 全过**：门禁 5/5 与负例 5/5、行为探针 29/29、真实类型+真实堆强制 fallback 0 failures、产物指纹与 `_expand` 导入一致、无 P0/P1/P2、无新增红、提交面干净；五处改动与架构蓝图逐条同构。仅 **AC-12 实机 M1–M4** 待人工回填（人工步骤，非代码缺陷）——本报告只主张「根因已按契约修复、离线可证」，不代判「进副本已不崩」。

验收结论：✅ 通过