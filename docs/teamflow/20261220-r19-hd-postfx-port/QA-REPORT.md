# QA-REPORT · r19 HD 后处理编排接缝（B-0）

- 任务夹：`docs/teamflow/20261220-r19-hd-postfx-port/`｜runId `tf-mxur4w91-ev4zux`｜轮次：**复验（round 2）**
- 分支 `CoA64`｜HEAD `c7e3f27b`｜基线依赖 `docs/teamflow/20261219-r18-fog-sky-artifact-fix`
- 结论：**代码维度可验收**（4 条上轮缺陷机械关闭、无 P0/P1/P2 开口缺陷）；**像素/实机维度未验**（AC-2/3/9/10/11/12/13 缺同机位素材与新鲜部署件），不得以「已验收」收口。

## 1. 范围与环境

| 项 | 实测值 |
| --- | --- |
| 交付面 | `HD/HdStages.h`、`HD/HdStages.cpp`（新增）、`HD/HdFog.cpp`（+10 行）、`Ui/WorldFrame.cpp`（include + 1 行调用）；另 3 处 c7e3f27b 遗留红项的携带修复（TECH-CHANGE §12 声明制） |
| 构建 | `cmd /c logs/teamflow/tf-mxur4w91-ev4zux/scripts/build-wow.bat Wow` → exit 0（no work to do）；`HdStages.cpp.obj` 12242B @03:12:32，`bin/Win/CoA64.exe` 20468224B @**03:13:04** → 产物晚于全部源改动（最新源 03:11:42） |
| 工作区 exe SHA256 | `9D43971F4077FB4589E76D45E93A4AB7D29E2C6627CC8C1D70699846F3C1A2C8` |
| 部署件 `D:/Game/ascension-live - 副本/CoA64.exe` | 20467712B @**02:21:04**、SHA256 `B2A41937…` → **旧构建，AC-12 未达成**（需人工覆盖部署） |
| 环境限制 | 沙箱内浏览器不可启动、本会话无图像判读能力；AC-2/3 的像素判据只能由 `r19_metrics.py` 在用户回填的同机位图上机械执行 |
| 同机位素材 | 仓库与部署目录均无 r19 素材；`logs/teamflow/tf-mxugv5xl-kectub/shots/*`、`tf-mxu2gcnb-hv2jjz/user-ab/*` 属 r18/更早机位，**不得**作为 r19 证据 |

## 2. 架构符合性（mandatory gate）

| 蓝图条目 | 实测 | 判定 |
| --- | --- | --- |
| 只加一层「插入点 + 阶段注册表」接缝，不重建编排 | `HdStages.h/.cpp` 为唯一新文件；`Engine/`、`Vulkan/`、`Shaders/` 相对基线 **零改动**（`git diff --name-only c7e3f27b -- WoW/Source/WorldClient/HD/Shaders Engine` 为空） | 符合 |
| 点值沿用上游（0/4/3/2/5/7/6）+ `Count=8` | `HdStages.h:21` 逐值对齐；`HdStages.cpp` 8 条 `static_assert` 钉死 | 符合 |
| 16 槽定长表、零分配、无锁 | `HdStages.cpp:21-22` 匿名命名空间 `s_stages[16] + s_count`；`Run` 只用栈上指针数组 | 符合 |
| 依赖方向 module→Stages，Stages 不认识模块 | `HdStages.cpp` 全文无 `HD::Fog/AO/Bloom/Grade` 字样（`check-r19-stages.mjs` 断言）；头文件只 `include <cstdint>` | 符合 |
| 雾自注册、`World()` 实现一字不动 | `HdFog.cpp:470` 注册 `{AfterLiquids,100,"HD.Fog",nullptr,&StageRun,nullptr}`；`World()`(:479)/`DebugView` 与 HEAD 逐字节一致（`check-r19-fog-registration.mjs`） | 符合 |
| 调用点由帧的所有者触发，只换一处 | `WorldFrame.cpp:1890` 全仓**唯一**生产 `Run()` 点；`HD::Fog::World()` 直调 0 处（全仓 grep 仅定义体 :479 与 thunk :455） | 符合 |
| 不打 stall tag（`Stall.hpp` 需 Vk.hpp，WoW 目标无包含路径） | `serial` 走 `frame::ProbeStamp`（`FrameProbe.h:10`），无 `stall::Scope` | 符合（偏离蓝图 §5 初版，TECH-CHANGE §4 已改口径） |
| 不做 pass break、不搬帧纹理所有权 | `HdFrame.cpp` 未改；各模块仍自持 Open/Close | 符合 |

**重复实现/抽象检查**：Registry 是唯一插入点实现，无第二份编排副本；`Visuals::Current()==AzerothRemastered && cvar` 判定仍在 4 个模块各写一份（蓝图列为已知重复、明确本轮不动），未新增第 5 份；设备代际重置样板未扩散到 HdStages。

## 3. 接口一致性（静态，逐符号核对）

| 调用点 | 目标符号 | 静态证据 | 一致 |
| --- | --- | --- | --- |
| `HdStages.cpp:43` `GxEffects::Device* device = GxEffects::Get()` | `GxEffects::Device` / `Device* Get()` | `Engine/Source/Gx/GxEffects.h:85`（`class Device`）、`:147`（`Device* Get()`） | 是 |
| `:43` `device->TargetSize(context.width, context.height)` | `virtual bool TargetSize(uint32_t&, uint32_t&)` | `GxEffects.h:117`；`Context::width/height` 为 `uint32_t`（`HdStages.h:34`） | 是 |
| `:45` `gxvk::vk::frame::ProbeStamp(context.serial, resumes)` | `void ProbeStamp(uint64_t&, uint32_t&)` | `CGxDeviceVulkan/Vulkan/FrameProbe.h:10`；`serial` 为 `uint64_t`、`resumes` 为 `uint32_t` | 是 |
| `HdFog.cpp:470` 聚合初始化 | `Stage{Point, int32_t, const char*, bool(*)(void*), void(*)(void*,const Context&), void*}` | `HdStages.h:42` 成员序与实参序逐位一致 | 是 |
| `WorldFrame.cpp:1890` `HD::Stages::Run(HD::Stages::Point::AfterLiquids)` | `void Run(Point)` | `HdStages.h:58`；`AfterLiquids = 3`（`:24`） | 是 |
| `HdFog.cpp:471` `Register(stage)` 返回值判断 | `bool Register(const Stage&)` | `HdStages.h:55`；失败仅 `Info` 上报，不阻断 | 是 |

（以上均非「文件存在」式检查：全部符号都在编译期落地——`WorldClient` 全量重编零告警、`Wow` 链接进 `CoA64.exe`。）

## 4. 用例与结果

### 4.1 上轮回归合同复跑（scripts/ 内既有 checker，逐个原样）

| # | 命令 | 结果 |
| --- | --- | --- |
| C1 | `node .../check-r19-stages.mjs` | exit 0（点值 8/8、`kMaxStages=16`、无 Vulkan 头、仅按 order 排序、无 wanted 时不碰 device） |
| C2 | `node .../check-r19-fog-registration.mjs` | exit 0，全断言通过（唯一注册点 / AfterLiquids / 100 / 门内注册 / `World()`、`DebugView()` 与 HEAD 逐字节一致 / `HdFog.h` 未改） |
| C3 | `node .../check-r19-worldframe-callsite.mjs` | exit 0，8/8（include 位置、唯一 `Run(AfterLiquids)`、`afterFog` 探针保留、无雾直调、无运行期开关） |
| C4 | `node .../check-r19-scope.mjs --base c7e3f27b` | exit 0，11 路径（8 owned + 3 declared），138 新增行 0 donor 指纹命中 |
| C5 | `node .../check-r19-scope.mjs --self-test` | exit 0，21/21 |
| C6 | `node .../check-r19-techdoc.mjs` | exit 0 |
| C7 | `node .../check-r19-context-doc.mjs` | exit 0 |
| C8 | `node .../check-r19-memory-sync.mjs` | exit 0 |
| C9 | `PYTHONIOENCODING=utf-8 python .../check-r19-metrics.py` | exit 0，39/39（Console 默认 GBK 会把输出变乱码，断言不受影响） |
| C10 | `.../stages-probe/stages_probe.exe`（源改动后重建，`BUILD_EXIT=0`） | exit 0，`PROBE PASS 0 checks failed` |

### 4.2 运行时语义（`stages_probe.exe` 实跑，非断言式存在检查）

表容量 16；拒绝无 `run` 与越界点值（8）；同点按 `order` 升序执行 `F,B,D,C,A`（同 `order` 保持注册序）；`wanted` 每阶段每帧只问一次且 `false` 者不执行；`Context` 携带 `TargetSize` + 帧戳；**无设备时仍执行**且 `size=0`、`serial` 照取帧戳；第 17 槽被拒且表不变；`BeforeUi` 填满 10 个后 overflow 阶段不执行。本次仅修我自己的探针文案（原断言「header comment says both are zero」已被上轮 QA-03 的头注释修正推翻），重建后 0 失败。

### 4.3 本轮新增探针（上轮未覆盖的面：**帧序序列**而非「调用存在」）

| # | 命令 | 结果 |
| --- | --- | --- |
| C11 | `node .../check-r19-frame-order.mjs`（本轮新增） | exit 0，11/11：`afterSceneDraw/afterOpaque < AO(1840) < Frame::Close(1854) < afterHdOpaque < afterTransparent(1882) < Run(1890) < afterFog(1891) < Bloom(1904) < Grade(1905) < FFX(1934)`，`afterFog` 紧邻调用点下移一行，无 `Fog::World` 直调、无 `hdPostfxStages` 开关 |
| C12 | 声明漂移探针（临时改 `CoA/Tests/ClientDoubles.cpp` 首行 + 还原） | 改动时 scope 闸 **exit 1**：`CoA/Tests/ClientDoubles.cpp: OUT-OF-WHITELIST — declared as de976018… but the diff is now 4a4df8f6…`；字节还原后 exit 0、11 路径、sha256 回到 `8B0BC21B…` |
| C13 | `node Tools/comment_budget.mjs --tighten`（先备份基线） | exit 0，基线 SHA256 前后同为 `0EC0DB6B…`、`git status` 无改动 → 「默认只读 / 仅 --tighten 写」的新契约两侧都成立；`node Tools/comment_budget.mjs` 默认运行后 `comment_budget.json` 仍干净（上轮静默写回副作用已消除） |

### 4.4 构建与既有测试

| # | 命令 | 结果 |
| --- | --- | --- |
| T1 | `build-wow.bat Wow` | exit 0，无待编（`HdStages.cpp` 已由 `GLOB_RECURSE CONFIGURE_DEPENDS` 自动纳入） |
| T2 | `out/build/x64-Release/bin/CoATests.exe`（先清 `Data/`、`WTF/`） | 1100 tests、2 failed、exit 2 —— `Dxvk_UnusableVulkanSkipsTheLoadAndLeavesHdOff`(`CoA/Tests/DxvkTest.cpp:92`)、Streamline 同类，**既有环境失败**（本机无 Vulkan 驱动） |
| T3 | 紧接着**不清理**再跑同一命令 | 4 failed、exit 4（多出 `HotPatch_CapabilityAfterWorldEntry` @`CoA/Tests/HotPatchTest.cpp:216`）→ 证实 QA-05 的非幂等仍在 |
| T4 | `node --test "Tools/__tests__/*.test.mjs"` | exit 0，**25/25**（上轮 23/25 的三条已随携带修复转绿） |
| T5 | `python -m unittest discover -s Tools/coa/tests -t Tools/coa` | exit 0，`Ran 32 tests … OK` |
| T6 | `node Tools/comment_budget.mjs` | exit 0，`353 grandfathered files`，工作树无写回 |

### 4.5 AC-8「不关效果不改阈值」静态核对

`git diff --name-only c7e3f27b -- WoW/Source/WorldClient/HD/Shaders Engine` 为空；`Fog.comp:76` `ray.sky = ray.raw >= 0.998046875` 原样、`:92` `BoundSun` 保留；`hdGradeStrength` 默认 `"1"`（`HdGrade.cpp:270`）、`hdBloomStrength`/`hdRaysStrength` 默认 `"1"`（`HdBloom.cpp:227/:230`）、LUT 与 strength 仍走 `OptionCVars`；`hdSky/hdFog/hdBloom` 的注册与默认值未被本单触碰。**通过（静态面）**。

## 5. 缺陷复验对照（round-1 → round-2）

| 编号 | round-1 级 | 复跑命令 | 本轮状态 | 判定依据 |
| --- | --- | --- | --- | --- |
| R19-QA-01 | P2 | `check-r19-scope.mjs --base c7e3f27b` | **已关闭** | exit 0、无 OUT-OF-WHITELIST；3 条 note 是 TECH-CHANGE §12 声明制下的携带修复（路径 + diff sha1 + 理由齐全）；C12 证明声明被漂移即拦，非免死金牌 |
| R19-QA-02 | P2 | `check-r19-techdoc.mjs` | **已关闭** | exit 0；6 处失真（:41 别名 / :59 `stall::Scope` / :108 `hdPostfxStages` 与 Register 形状 / frameSlot / 「3 个点」）已按实现改写，抽查与源码逐条一致 |
| R19-QA-03 | P3 | `check-r19-context-doc.mjs` | **已关闭** | exit 0；头注释改为「width/height 无目标为 0，serial 无论有无设备都取帧戳」，与 C10 探针实跑一致（`serial=777`、`size=0`） |
| R19-QA-04 | P3 | `check-r19-memory-sync.mjs` | **已关闭** | exit 0；memory 约定/待办各 1 行，重复条目已去重 |
| R19-QA-05 | P3 | `out/build/x64-Release/bin/CoATests.exe`（连续两次） | **仍开**（既有、非本单引入） | 见 §6 缺陷表；第二次多出 1 条失败，`Data/`、`WTF/` 未被 `.gitignore` 覆盖 |

**缺陷类命中数对比**：注释预算类（T4）从 2 命中 → 0；提交面越界（C4）从 3 越界 → 0 越界/3 声明；文档失真类（C6/C7）从 6 处 → 0 处；测试卫生类（T2/T3）命中数不变（1 例新增失败），与修复轮声明「不在范围」一致，真实无分歧。

## 6. 缺陷表（仅未关闭项）

| 编号 | 严重级 | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| R19-QA-05 | P3 | 测试卫生（既有，非本单） | 连续两次运行 `out/build/x64-Release/bin/CoATests.exe` | 两次结果一致（幂等） | 首次 2 failed/exit 2，紧接再跑 4 failed/exit 4（多 `HotPatch_CapabilityAfterWorldEntry` @`CoA/Tests/HotPatchTest.cpp:216`）；`Data/`、`WTF/` 在仓库根生成且未被 `.gitignore` 覆盖 | 回归基线可用性（非 AC 项） | `git check-ignore -q Data WTF`（当前无输出=未被忽略，exit 1） | exit 0 且 `.gitignore` 命中 `Data/`、`WTF/`；随后连续两次 `CoATests.exe` 失败集合相同 |
| R19-QA-06 | P3 | 架构（观察，非阻断） | 阅读 `HdStages.cpp:25-30` | 重复注册可被识别（如按 `name` 去重或返回 false） | `Register` 只判空指针/点值/满表，同一模块注册两次会让该阶段一帧执行两次；当前仅靠各模块 `RegisterCVars()` 的 `if (s_enabled) return;` 幂等门兜住 | AC-9/AC-11（一帧跑两遍会翻倍开销） | `Select-String -Path WoW/Source/WorldClient/HD/HdStages.cpp -Pattern 'name'`（当前无任何按 name 的判定） | 出现按 `name` 的去重/拒绝逻辑或文档明确「注册者自负」约束 + 一条 checker 断言 |
| R19-QA-07 | P3 | 性能（观察，未实测） | 阅读 `HdStages.cpp:42-46` | 非 AR 模式零额外开销 | 任一点有阶段命中即填 `Context`，故非 AR 模式每帧仍多两次 getter（`TargetSize` + `ProbeStamp`）；纯 getter 无 GPU 副作用，量级可忽略但无实测 | AC-11（帧率 p50 劣化 ≤5%） | `-`（需实机帧率采样） | 实机 p50 与 r18 基线差 ≤5% |

（无 P0/P1/P2 开口缺陷；上表 P3 均不阻断，R19-QA-05/07 需人工或另单处理。）

## 7. 人工补测清单（环境限制，非交付缺陷）

| 验收项 | 方法 | 工具 |
| --- | --- | --- |
| AC-2 / AC-3 | 用户回填 r19 与 r18 **同机位**（白天 AR 幽影谷 45,74 的 14–15 点）截图；先对 r18 图 `--json` 冻结基线，再判 r19 图 | `python logs/teamflow/tf-mxur4w91-ev4zux/scripts/r19_metrics.py <r19.png> --baseline <r18.png>`（exit 0 = 双 AC 通过；2 = 待人工） |
| AC-9 三模式回归 | Lumenveil / [Vulkan] / AR 修前后逐像素对比 + 三模式不全黑 + `Error.txt`/`gx.log`/`vulkan.log` 无新错 | 实机 + 像素 diff |
| AC-10 多时段/场景 | AR 夜晚、r6 沙漠、原地转向、21:40 [44,72] 机位不复发泛白/碎块 | 实机截图 + `r19_metrics.py` |
| AC-11 性能 | 同机位 60s 采样 p50 帧率，与 r18 基线比 ≤5% | CapFrameX / PresentMon |
| AC-12 部署可核 | 用工作区 `bin/Win/CoA64.exe`（SHA `9D43971F…`、@03:13:04）覆盖 `D:/Game/ascension-live - 副本/CoA64.exe`，重算 SHA256 应一致且 mtime 晚于最后源改动 | `Get-FileHash` |
| AC-13 用户配合 | ≤6 步聊天栏命令，每步一图，结束恢复默认 | 人工 |
| 视觉判断项 | 雾浓度/天空色是否与 r18 观感一致（本单语义为「零视觉变化」） | 人工目视 |
| craft 维度（0d） | **N/A**：本交付无新增/改动 UI 元素（纯渲染编排接缝），无 hover/empty/loading 等可评面 | - |

## 8. 提交面卫生

`git status --porcelain` 仅 9 项：6 `M`（`CoA/Source/Modules/RealId/RealIdState.h`、`CoA/Tests/ClientDoubles.cpp`、`Tools/comment_budget.mjs`、`WoW/Source/Ui/WorldFrame.cpp`、`WoW/Source/WorldClient/HD/HdFog.cpp`、`docs/teamflow/memory.md`）、2 `??`（`HdStages.h/.cpp`）、1 `??` 任务夹；`git ls-files --others --exclude-standard` 无依赖目录/构建产物/IDE 文件/密钥（`logs/`、`*.obj`、`__pycache__/` 已被 `.gitignore:34/:79/:332` 覆盖）。3 条携带修复按 TECH-CHANGE §12 单独 commit，不与 HD 改动混提。**通过**。

## 9. 结论

1. **可验收（代码/契约维度）**：蓝图 4 文件与 3 处接入点逐条对齐；接口 6 处调用逐一静态核对一致且经全量编译链接；C1–C11 全部 exit 0（含 11/11 帧序序列、0 漂移探针声明）；T4 25/25、T5 32/32 转绿；AC-8 静态面通过。
2. **不可验收（实机/像素维度）**：AC-2/3/9/10/11/12/13 缺同机位素材与新鲜部署件（部署件仍 02:21:04 旧构建），已全部进入 §7 人工补测清单，**不得以「已修复」表述收口**。
3. **回滚点**：单 commit 回退 r19 代码即回到 r18 基线（`Run()` 换回 `HD::Fog::World()`），无运行期开关。
