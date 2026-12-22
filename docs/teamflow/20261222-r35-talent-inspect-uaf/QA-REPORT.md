# r35 QA 报告：检视天赋页数变化崩溃（UAF / 元素重分配契约）

- 任务夹：docs/teamflow/20261222-r35-talent-inspect-uaf/
- 运行：runId tf-mxyvtyds-2q3r8s，分支 CoA64，HEAD 8c34d354，改动 5 文件 +41/-4（stpl.h、SMem.cpp、TalentInfo.h、TalentInfo.cpp、memory.md）
- 产物：bin/Win/CoA64.exe 20,521,984B / 2026-12-23 00:15:25 / SHA256 8ADE1F456D20BF9425E6FCF9738F2E8002780D4A72B4EAE02FBC28642DCF412A（晚于全部 4 个被改源码）
- 环境：Windows + MSVC（vcvars64）+ Ninja / RelWithDebInfo `/MD /Zi /O2 /Ob1 /DNDEBUG`；无浏览器/无图像输入，本轮全部为离线+可执行探针+既有套件

## 1. 范围

验证 §3 五处落码与两条离线门禁：NOREALLOC 原地 `_expand`、`TSFixedArray::ReallocData` 平凡类型字节搬移、`TalentGroupTab_C` 转移语义拷贝、`CGTalentInfo_Inspect::SetInspectTarget` 补 Reset、宠物组只清 `m_tabs`。不验证游戏内实机表现（见第 4 节）。

## 2. 用例与结果

| 编号 | 用例 | 命令 | 结果 |
| --- | --- | --- | --- |
| C1 | r35 契约门禁 5 锚点 | `node docs/teamflow/20261222-r35-talent-inspect-uaf/scripts/check-r35-contract.mjs` | PASS 5/5，exit 0 |
| C2 | 门禁负例自检 | 同上 `--self-test` | PASS 5/5 anchors + 5/5 负例被拒，exit 0 |
| C3 | 容器重分配行为探针 | `docs/teamflow/20261222-r35-talent-inspect-uaf/scripts/r35_realloc_probe.exe` | PASS 29 断言，exit 0（fallback 无二次释放、in-place 不搬块、4→2 只析构被丢弃项、源四字段归零） |
| C4 | 探针负控（旧语义） | 同上 `--legacy` | `legacy double deletes: 6`，证明探针对缺陷敏感 |
| C5 | **真实类型 + 真实 SMem/CRT 堆**：强制 fallback | `logs\teamflow\tf-mxyvtyds-2q3r8s\scripts\r35_tab_transfer_probe.exe`（链接真实 `TalentInfo.cpp.obj` + `Storm.lib`） | PASS 0 failures，exit 0；`3->4 path: moved (copy fallback exercised)`，`heapchk -2 -> -2`（`_HEAPOK`） |
| C6 | 平凡类型分支强制 fallback | 同 C5（`TSFixedArray<int>` 3→40 + 阻塞块） | PASS：`moved (memcpy fallback)`，100/101/102 保持，`_HEAPOK` |
| C7 | Wow 目标构建 | `cmd /c 'call vcvars64.bat && cmake --build out/build/x64-Release --target Wow'` | exit 0，`[883/884] Linking ... bin/Win/CoA64.exe`，0 failed |
| C8 | 修复进二进制 | `dumpbin /imports bin/Win/CoA64.exe`；`Select-String bin/Win/CoA64.map TSFixedArray@UTalentGroupTab_C` | `A _expand` 在导入表；map 含 `??1?$TSFixedArray@UTalentGroupTab_C@…`（Ui:TalentInfo.cpp.obj） |
| C9 | node 全量套件 | `node --test "Tools/__tests__/*.test.mjs"` | 111 tests / 109 pass / 2 fail（r22 whitelist、T2 deliverables，与 r34 基线同两枚，非本轮引入） |
| C10 | python 套件 | `python -m unittest discover -s Tools/coa/tests -t Tools/coa` | Ran 83 tests，OK，exit 0 |
| C11 | 注释预算 | `node Tools/comment_budget.mjs` | OK, 344 grandfathered files，exit 0 |
| C12 | 空白卫生 | `git diff --check` | exit 0（仅 memory.md LF→CRLF 提示） |
| C13 | CoATests 全量 | `out/build/x64-Release/bin/CoATests.exe` | 1140 tests / 4 failed = 既有四红 `DxvkTest.cpp:92`、`HotPatchTest.cpp:216`、`RealmDataTest.cpp:27`、`StreamlineTest.cpp:111`；`RealIdClient_*` 全 ok，无新增红 |
| C14 | 既有门禁 r26–r34 | 各自 `check-r*.mjs` | r27 9/9、r28 6/6 绿；r26/r29/r30/r31/r32/r33/r34 的失败**全部**是 allow-list / whitelist / history-immutability 的 run-bound 红线，内容断言 PASS（证明见 C15） |
| C15 | run-bound 证明 | `git diff --name-only b5f24c78 -- CoA/Source/Modules/RealId WoW/Source/Ui/RealId*`；`git status --porcelain -- CoA/Source/Modules/RealId` | 7 个已提交 r33/r34 路径（工作树 0 行改动）⇒ 上述门禁在干净树上也会红，非 r35 引入 |
| C16 | 架构蓝图核对 | 静态 + C1 锚点 | PASS：未新建模块，改动只落在蓝图三层（SMem 原语 / stpl.h 容器 / TalentInfo 模型）；`NOREALLOC` 调用点全仓仍唯一 `stpl.h:751`；`races-extras/` 反编译镜像 `git status`/`git diff` 均为空 |
| C17 | 接口一致性 | 编译 + grep：`#include <type_traits>` stpl.h:8、`operator=` TalentInfo.h:52 `= delete`、`CGTalentInfo_Inspect::Reset()` TalentInfo.cpp:1060、`UpdatePetTabInfo` :1152 / `m_tabs.Clear()` :1157、拷贝构造 :766 / 析构 :783、项目内无自定义 `_expand` | PASS：跨模块调用均解析，参数形状与声明一致；`_expand` 来自 CRT（`<malloc.h>`，SMem.cpp:5 已含） |
| C18 | 提交面卫生 | `git status --porcelain`；`git check-ignore -v` | 仅 5 个源/文档文件 + 任务夹；`logs/`（.gitignore:34）、`bin/Win/CoA64.exe`、`out/build/` 均被忽略，无构建产物/缓存/密钥入索引 |

## 3. 缺陷表

| 编号 | 严重级 | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| D1 | P3 | 架构（TalentInfo 模型所有权） | 阅读 TalentInfo.cpp:766-782 | 转移语义只在容器 fallback 内发生 | 拷贝构造以 `const_cast` 搬移 `m_tiers` 四字段并清零源；当前全仓唯一调用点是 stpl.h:759 fallback，未来若有人按值拷贝 tab 会拿到空源 | §3.3 | `git grep -n "TalentGroupTab_C(" -- WoW Engine` | 只输出 5 行声明/定义（TalentInfo.cpp:762/766/783、TalentInfo.h:49/50/51），无按值拷贝调用点 |
| D2 | P3 | 检视流程可观测性 | 检视某玩家且服务器不发 SMSG_INSPECT_TALENT | 页面 tab 与点数含义可区分 | 补 Reset 后 `m_numTalentGroups=0` → `UpdateTalentGroups` 早退（:1084），tab 列表来自 BuildTabInfo、天赋内容完全依赖随后的包（与 `UpdateTalentData` 原版一致） | AC-4/§3.4 | `-`（需实机，见第 4 节 M2） | 实机检视页正常显示目标天赋 |
| D3 | P3 | Storm 内存原语 | 阅读 SMem.cpp:85-93 | NOREALLOC 成功后块地址不变 | `return _expand(ptr, nsize) ? ptr : nullptr` 丢弃 `_expand` 返回值（CRT 语义保证不移动，正确但耦合 CRT 契约） | §3.1 | `-` | 若换用可移动的堆 API 需同步改为使用返回值 |

未发现 P0/P1/P2 缺陷；C9/C13/C14 的红均为既有 run-bound 或基线四红，不属本轮。

## 4. 人工补测清单（环境限制，非交付缺陷）

用新产物 `bin/Win/CoA64.exe`（SHA256 `8ADE1F45…DCF412A`）实机验证：

1. **M1** 进入副本，连续检视 ≥3 名天赋页数不同的队友（3 页↔4 页来回切），不崩溃、各页内容与目标一致；判据：无崩溃、无 UAF 弹窗、切回同一目标内容不变。
2. **M2** 对同一目标重复触发检视（重开检视框 / 再次收到 SMSG_INSPECT_TALENT），页数不变时不崩溃且点数正确。
3. **M3** 检视中切目标、离开副本/LOS 丢失后再次检视，不崩溃、不残留上一目标的天赋。
4. **M4** 猎人/术士切换宠物家族，宠物天赋页重建且已投入点数保留（不因只清 `m_tabs` 而丢加点、也不重复插入同一列 tier）。

工具：客户端 + 副本场景 + 两名不同天赋页数的队友；观察 `Logs/` 崩溃转储与游戏内检视框。

## 5. 结论

**可验收（离线部分）**：五处落码与蓝图一致，契约门禁 5/5（含负例）、行为探针 29/29、真实类型+真实堆强制 fallback 探针 0 failures（无二次释放、源清零、tier 指针与内容保持、堆完整），产物指纹与 `_expand` 导入表证据齐全，无新增红、提交面干净。实机四项（M1–M4）待人工回填，未验证前不得宣称已修复。