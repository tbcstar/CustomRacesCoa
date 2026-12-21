# r26 QA 报告（第 2 轮 · 返工复验）· CharSections 空槽守卫（镜像/变形外观崩溃）

任务夹：`docs/teamflow/20261221-r26-hairtex-nullguard/`；基线：`b5f24c78`；runId：`tf-mxwz2rlz-0yz4kj`。
结论：**离线侧可交付验收** —— 上一轮 4 条（P2×3、P3×1）全部核实为真并已关闭，OPEN 缺陷只剩 2 条 P3 文档项；无 P0/P1/P2；实机 5 项仍待人工回填（未验不记已修复）。

## 1. 范围与环境

- 本轮性质：**返工后复验**。先重跑上一轮留在 `logs/teamflow/tf-mxwz2rlz-0yz4kj/scripts/` 的全部探针（本需求的回归契约），再补上一轮未覆盖的面（Retail 分支生命周期、非法索引路径、缝位接口一致性）。
- 被测交付（相对 `b5f24c78` 的 6 个已改文件 + 任务夹）：
  - `WoW/Common/ComponentCore/CharacterComponent.cpp`：三处空槽守卫改走 `this->GetSectionsRecord(...)` 缝位（:1778/:1820/:1871）+ 判空降级（:1780/:1822/:1873）+ `LoadBaseVariation` 的 destroy 下移到判空之后；`SetPrevFacialFeature` :2864 补 `keepRec &&`（P1）。
  - `Tools/coa/tests/test_character_component_null_guards.py`：8 条源扫描断言（上轮 6 → 8）。
  - `docs/teamflow/20261221-r26-hairtex-nullguard/scripts/check-r26-contract.mjs`：19 条判据（含 8 条负向 self-test）。
  - closeout 面：`Tools/__tests__/r24_body_shape_contract.test.mjs`、`docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-contract.mjs`、`.../check-r25-header-deps.mjs`、`docs/teamflow/memory.md`。
- 环境：Windows / MSVC（VS18，`vcvars64.bat` 需 pin，裸 `vswhere` 查找失败）/ CMake `out/build/x64-Release`。客户端 GUI 与 Vulkan 设备在 sandbox 内**不可启动**（既有环境限制，非交付缺陷）。
- 交付形态契约：本轮 state 切片未注入 → N/A。工艺分级（0d）：本交付无可见 UI → N/A。

## 2. 复验对照表（上一轮 → 本轮）

| 编号 | round-1 级 | round-2 状态 | 复验证据（本轮实跑） |
| --- | --- | --- | --- |
| R26-QA-01（空洞时先销毁后判空） | P2 | **已关闭** | `check-r26-degrade-fidelity.mjs` A 行 PASS（`TextureCacheDestroyTexture(texture)` 在块内位于 `if (!rec)` 之后：guard 偏移 < destroy 偏移）；源码复核 :1873 判空 → :1880-1883 destroy，Retail 分支改持自己的 `retailTexture`（:1855-1865）。 |
| R26-QA-02（raw 链绕过索引改写，可越界读相邻指针槽） | P2 | **已关闭** | 三处改走缝位：:1778/:1820/:1871 均为 `CharSectionsRec* const rec = this->GetSectionsRecord(...)`；`CharacterComponent.cpp:425-426` 委派 `ComponentGetSectionsRecord`，而 `ComponentUtils.cpp:157-164` 与 `ComponentValidateBase` 的 `:130-137` 执行同一份 `RetailRaceSectionArguments` + `Esteria::SectionArguments` 改写 → 两处索引域一致。B 行 PASS；全文件 raw 链 `s_chrVarArray[...]…m_color[...]` 直读计数 **0**（上轮 3）。 |
| R26-QA-03（历史需求面被修改未登记） | P2 | **已关闭** | `TECH-CHANGE.md:16-22` 已增 closeout 表，逐文件列改动与理由；`git diff b5f24c78` 显示 r24 测试仅追加 `PREFIXES` 项与 `ALLOWED_PATHS` 两条（+ 断言文案改名），r25 两脚本为允许面解析放宽。判据通过（剩余措辞偏差见 R26-QA-06）。 |
| R26-QA-04（文档行号漂移） | P3 | **已关闭（派生 1 条残留）** | 逐条复核：:1778/:1820/:1871（缝位）、:1780/:1822/:1873（守卫）、:2862/:2864（P1 与孪生 :2792/:2794）、:1904/:1933（validate 调用）、:1984/:2001（SetBeardStyle 与其硬编码 `ReplaceHairTexture(1)`）与 TECH §3.1/§3.3 一致；残留 §7 Q3 仍写旧锚点 → R26-QA-05。 |
| （新面）非法索引路径的行为变化 | — | **已核实并落判据** | TECH §4 承认「validate=false 时不再销毁旧贴图」（基线 destroy 曾在 validate 之前）。本轮新增 D 判据钉死：`if (!ComponentValidateBase(` 偏移 < destroy 偏移 → PASS；变异 M2（删掉 validate 调用）转红。 |

## 3. 用例与结果（本轮实跑，一条命令一个检查）

| 编号 | 用例 | 命令 | 结果 |
| --- | --- | --- | --- |
| V1 | 空槽守卫静态断言 | `python -m unittest discover -s Tools/coa/tests -t Tools/coa -p test_character_component_null_guards.py` | PASS（Ran 8 tests OK, exit 0） |
| V2 | 全量 python 单测 | `python -m unittest discover -s Tools/coa/tests -t Tools/coa` | PASS（Ran 72 tests OK, exit 0） |
| V3 | 全量 node 套件 | `node --test "Tools/__tests__/*.test.mjs"` | exit 1：62 tests / 61 pass / 1 fail，唯一红 = `not ok 26`（r22 白名单，r24 回滚设计的**预期红**），零新增失败 |
| V4 | 注释预算 | `node Tools/comment_budget.mjs` | PASS（OK, 348 grandfathered files, exit 0） |
| V5 | Wow 目标构建 | `cmd /c logs\teamflow\tf-mxwz2rlz-0yz4kj\scripts\build-wow.bat Wow` | PASS（exit 0，7 步，仅重生成 `WaystoneVersion.h`，无重编译） |
| V6 | 构建新鲜度 + 部署件隔离 | `node docs/teamflow/20261221-r24/scripts/check-r24-contract.mjs` 输出 | PASS：src 16:18:10 < obj 16:20:12（3052421 B）< `bin/Win/CoA64.exe` 16:20:45（20496384 B，sha256 `098E…C1F0`）；部署件 CoA64.exe 未动（sha256 仍 `B95EA8C2…096F`） |
| V7 | r24 契约门禁 | `node docs/teamflow/20261221-r24/scripts/check-r24-contract.mjs` | PASS（12 passed / 0 failed, exit 0） |
| V8 | r25 契约门禁 | `node docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-contract.mjs` | PASS（10 PASS / RESULT: PASS；stray 28 文件在面内 = 14 paths + 3 prefixes；header deps objects=2146 zero_deps=62 expected_zero=62 unexplained=0） |
| V9 | r26 契约门禁 | `node docs/teamflow/20261221-r26-hairtex-nullguard/scripts/check-r26-contract.mjs` | PASS（19/19：8 self-test + 3 守卫 + 形状 + 降级顺序 + raw 链 + P1 + 4 零 diff/允许面，RESULT: PASS） |
| V10 | 空白错误 | `git diff --check` | PASS（exit 0，仅 LF→CRLF 提示） |
| V11 | 断言空转负控 | `python logs/teamflow/tf-mxwz2rlz-0yz4kj/scripts/test_character_component_null_guards_negctl.py` | PASS（16/16：8 正控 + 8 变异均转红，RESULT: PASS (0)） |
| V12 | 降级保真度探针（本轮扩写 A/A2/C/D/B + 4 self-test） | `node logs/teamflow/tf-mxwz2rlz-0yz4kj/scripts/check-r26-degrade-fidelity.mjs` | PASS（10/10，RESULT: PASS）；self-test M1 把 destroy 提到判空前、M2 删 validate、M3 抽掉 Retail 的 `SetDirtySections`、M4 还原 raw 链 → 对应判据逐一转红 |
| V13 | 提交面卫生 | `git status --porcelain` + `git check-ignore -v` | PASS：仅 6 个受控改动 + 1 个未跟踪任务夹；`logs/`、`out/` 已被 `.gitignore:34/35` 覆盖；无 node_modules/构建产物/IDE/密钥 |
| V14 | raw 链清扫复算（缺陷类命中数） | `node -e` 统计 `CharacterComponent.cpp` | `characterRawChains=0 characterDeref=0`（上轮 3 → 0）；`ComponentCore` 内 `.m_color[...] ->` 仅余 `ComponentUtils.cpp:210/232/254/286` 四行，均在既定「先 `!m_color[colorIndex]` 判空」的查询函数内（TECH §3.3 列明不改） |
| V15 | 跨模块接口一致性（静态） | `Select-String` 三文件 | PASS：`CharacterComponent.h:196` 声明 `CharSectionsRec* GetSectionsRecord(CHARTEXTUREVARIATIONS, int32_t, int32_t, bool*)`；`:425-426` 实现并委派 `ComponentGetSectionsRecord(s_chrVarArray, raceID, sexID, variation, variationIndex, colorIndex, found)`（7 参匹配，`ComponentUtils.h:16` 既有）；三处调用点实参形状一致 |

## 4. 架构与接口核对（强制项）

- **蓝图符合性：PASS**。改动收敛在 `CharacterComponent.cpp` 一个源码文件；三处守卫在消费端判空、`return` 早于贴图销毁与 `SetDirtySections`；`ComponentValidateBase` 与 `Esteria::DirectSection` 早退次序原样；`ComponentUtils.cpp/.h`、`M2Model.cpp/.h`、`BodyShape.h`、cvar 默认值、渲染/HD 全部零 diff（V9 判据）。
- **接口一致性（0a）：PASS**。缝位是被调方既有成员（`CharacterComponent.h:196` 声明 / `:425` 定义），参数个数、顺序、类型与调用点完全一致；`found` 出参传 `nullptr`，`ComponentUtils.cpp:173/182` 均 `if (found)` 保护，空指针安全。上轮 P2 的根因（raw 链用偏好原索引、绕过改写）在换成缝位后消失，因为 `ComponentUtils.cpp:157-164` 与 `ComponentValidateBase` 的 `:130-137` 共用同一份改写。
- **重复实现 / 抽象**：三处守卫现在共享唯一缝位（不再各自拼索引链），但「取记录 → 判空 → 降级」在文件内仍有 20+ 处手写副本，未抽 helper —— 与蓝图「只补洞、不抽取以免全调用点回归」一致，记为观察项，不计缺陷。`SetPrevFacialFeature` 与孪生 `SetNextFacialFeature` 已同形（`:2864` / `:2794`）。
- **控制流安全性补充**：`SetPrevFacialFeature` 循环内 `rec` 初始为 `nullptr`（:2835），外层 `while` 唯一 `break`（:2849）要求内层因 `rec && flags match` 提前中断，绕回时 :2857 `return false`；故 else 分支 :2867 的 `rec->` 不可空 —— 无需额外守卫。
- **架构结论**：无 P1 架构问题；契约缝隙由消费端兜底，未把空判并入 validate（并入会让 `SetHairColor`/`SetHairStyle` 的下拉静默失效，TECH §3.4 已论证）。

## 5. 缺陷表（仅列本轮仍 OPEN）

| 编号 | 严重级 | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| R26-QA-05 | P3 | 文档（TECH-CHANGE §7 Q3） | 打开 `docs/teamflow/20261221-r26-hairtex-nullguard/TECH-CHANGE.md:106` | 待澄清项的源码锚点与当前源码一致（§3.1 已写 `:1984` / `:2001`） | Q3 仍写 `SetBeardStyle:1972-1973`，那是基线 `b5f24c78` 的位置（基线实测 `SetBeardStyle` 在 :1956、硬编码 `ReplaceHairTexture(1)` 在 :1973），返工后为 :1984 / :2001 | 文档可追溯性 | `Select-String -Path docs/teamflow/20261221-r26-hairtex-nullguard/TECH-CHANGE.md -Pattern "SetBeardStyle:19"` | 输出仅 `:1984`（无 `1972/1973` 残留） |
| R26-QA-06 | P3 | 文档 / 流程（TECH-CHANGE §2 closeout 措辞） | 对照 `docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-contract.mjs` 的 diff 与 TECH-CHANGE:21 | 文档如实描述「允许面重划」而非「只扩面」 | `assertStrayShape` 的 `clean` 判据由「paths 只能是 Model2/Retail/Tools/memory」改为「不得触及 render face（引擎 Gx/WorldClient 前缀、客户端 Ui/WorldClient 前缀）」，属于限制条件重划（放宽了可覆盖的目录，保留并细化了渲染面无回归这条真判据）；TECH 同段写「判据本身未变」，措辞宽于事实 | 文档可追溯性 | `git diff b5f24c78 -- docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-contract.mjs` | 文档明确写出「clean 判据由 Model2/Retail/Tools 白名单改为 render-face 黑名单」，或恢复旧限制并另设扩展位 |

## 6. 人工补测清单（环境限制，非交付缺陷）

| 项 | 验收判据 | 方法 / 工具 |
| --- | --- | --- |
| 镜像 / 变形外观到达 | 不崩，且日志出现一条 `**** CharSections hole: race … sex … var … color …` | 实机复现机器人排本镜像路径，读 Error.txt / gx.log |
| 正常外观零差异 | 非空洞角色外观与改前逐项一致（发/肤/胡须/贴图） | 创建预览 + 游戏内截图对照 |
| 空洞槽降级观感 | 命中空洞的角色不出现白/空贴图，且旧贴图未被销毁（A 判据的运行期对应项） | 实机观察对应部位渲染 |
| 重登 / 切模型一致 | 重登 5 次、切换模型往返后外观无残留与崩溃 | 实机操作 + 日志无新错 |
| Retail 映射非 Retail 模型场景（Q2） | 不崩、无越界读后遗症 | 实机构造 race 有 Retail 映射但 `RetailRaceActive` 为 false 的场景 |

## 7. 结论

- 离线侧全部判据通过，且**双向自证**：19 条 r26 门禁含 8 条负向 self-test，降级探针含 4 条变异自检，py 断言有 16 例变异负控 —— 未发现「只绿不红」的空转门禁。
- 上一轮 R26-QA-01/02/03/04 均**已关闭**（QA-04 派生 1 条 P3）。OPEN 仅 2 条 P3 文档项（锚点残留、措辞宽于事实），不影响交付判定，也无需返工源码。
- 构建产物为本次源码（obj 晚于源码、exe 晚于 obj），部署件 `B95EA8C2…096F` 未被覆盖；提交面干净。
- **验收-ready（离线）**：实机 5 项未验，按团队规范**不得写「已修复」**，须在验收阶段按 §6 回填。
