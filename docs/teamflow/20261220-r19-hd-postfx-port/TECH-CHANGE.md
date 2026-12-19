# TECH-CHANGE · r19 HD 后处理编排移植（B-0）

基线依赖：docs/teamflow/20261219-r18-fog-sky-artifact-fix（r18 路线 A 已验 AC-2；R18-QA-01 深紫碎块 P0 仍开）
取代：无。本单只新增技术路径，不改任何既有 PRD 的用户可见 AC。

## 0. 背景与目标

先 B 后 A：把上游 Mados-Azeroth-Remastered 的 HD 后处理编排（插入点 → 阶段链 → 呈现）适配到本仓库 Vulkan 后端，再用雾模块做最小打通，证明「能编译、能实机出图、不退化 r18」；算法逐模块追平（A）另开需求。

## 1. 影响范围

| 文件 | 动作 | 说明 |
| --- | --- | --- |
| WoW/Source/WorldClient/HD/HdStages.h / .cpp | 新增 | 插入点枚举 + 阶段注册表 + Run(point)，仿上游 stages/Chain 形状自写 |
| WoW/Source/WorldClient/HD/HdFog.cpp | 改 | 由「WorldFrame 直调」改为在 AfterLiquids 点注册；参数/顺序/调试视图不变 |
| WoW/Source/Ui/WorldFrame.cpp | 改 1 处 | :1889 `HD::Fog::World()` → `HD::Stages::Run(AfterLiquids)`；其余调用点不动 |
| docs/teamflow/20261220-r19-hd-postfx-port/ | 写 | 本单、QA-REPORT、ACCEPTANCE |
| docs/teamflow/memory.md | 同步 | 约定 + 待办各 1 行（幂等替换） |

不动：Engine/Source/Gx/CGxDeviceVulkan/Vulkan/*（专有层零新增文件）、Fog.comp/Grade.comp/Bloom.comp、Spirv.inc、CoA 侧（Real ID / Extensions / CASC）。新 .cpp 由 WoW/Source/WorldClient/CMakeLists.txt:1 的 GLOB_RECURSE CONFIGURE_DEPENDS 自动纳入，无需改构建清单。

## 2. 事实核对（可复查）

- 上游 HEAD `bbda193`；`hd/` 在 `Engine/Source/Gx/CGxDeviceVulkan/hd/`，`wxl/` 同级。
- 实测 `hd/` 顶层 33 个文件（不递归）；`hd/shaders` 75 个；递归全量 3844，其中 `optim/` 3553；除 optim 外 291（需求写的「顶层 77」见 §10-1）。
- `hd/*.{cpp,h}` 对 wxl 的直接 include 只有 2 个头：`wxl/VkRenderApi.h`（16 处）、`wxl/Script.hpp`（15 处）；`native/Present.hpp`、`native/Slots.hpp`、`stages/Chain.hpp` 是 wxl 内部头，hd/ 不直接引用（见 §10-1）。
- 许可：`wxl/` 全部文件 GPL-3（`compat/wxl/Script.hpp` 文件头自述 x64 替换件，WarcraftXL）；本仓库 LICENSE 为 proprietary（Sven Bledt）。⇒ 只对齐接口形状，**不复制上游源码、注释、常量表**。
- 本仓库 HD 现状：`WorldFrame.cpp` 硬编码顺序调用 AO(:1839) → Fog(:1889) → Bloom(:1903) → Grade(:1904) → `FFX::Finish()`(:1933)；每模块自持 `HD::Frame::Open/Close`（HdFrame.cpp:21/:44）。

## 3. 目标架构（B-0 落法）

上游：`WXL_VkRenderPoint`（VkRenderApi.h:108）→ `RegisterStage(点, order, Wanted/Run)`（:468）→ `stages::chain::Run(点)` 做 pass break + 颜色 copy-in/out → 消费者只读 ctx 资源。
本仓库 B-0：新增 `HD::Stages`（`Register(const Stage&)`，Stage = {point, order, name, wanted, run, user}；`Run(point)`），默认只注册 fog；8 个点值照抄上游、点内按 order 升序执行，未注册点零开销。不实现 pass break，仍用现有 `HD::Frame` 的整帧 copy + 回写（每点多 1 次全屏 copy）。

| 上游点 | 值 | 本仓库现调用点 | B-0 处理 |
| --- | --- | --- | --- |
| AFTER_OPAQUE_WORLD | 0 | WorldFrame.cpp:1839 | 点表登记，AO 仍直调（未移植） |
| BEFORE_LIQUIDS | 4 | — | 不登记 |
| AFTER_LIQUIDS | 3 | WorldFrame.cpp:1889 | **迁移**到 `Run(AfterLiquids)` |
| BEFORE_UI | 2 | :1933 之前 | 不登记 |
| AFTER_WORLD_BEFORE_SPELLS | 5 | — | 不登记：点 5 无触发者，雾只在点 3 注册一次（两点同跑＝雾跑两遍） |
| AFTER_WORLD_BLOOM / _GRADE | 7 / 6 | :1903 / :1904 | 保留点值、不注册阶段；Bloom/Grade 仍直调（7 先于 6，禁止按数值排序） |

## 4. 接口映射表

| 上游接口 | 本仓库对应 | 适配方式 |
| --- | --- | --- |
| `VkRenderApi.h` v1（注册/上下文/资源） | 无（HD 直调） | 新增 HD 自有 C++ 注册表；不导出 C ABI，不做插件边界 |
| `WXL_VkStageDesc`（order/Wanted/Run，:468） | — | 同形结构（函数指针 + user），仅 HD 内可见 |
| `WXL_VkStageContext.colorImage`（RGBA8 GENERAL + swapRB） | `HD::Frame::Open`（RGBA16F storage，HdFrame.cpp:35） | B-0 用现有帧纹理；RGBA8 仅在将来移植 replay/FSR 时评估 |
| `depthView` / `depthLayout` | `GxEffects::Device::CopyDepth`（GxEffects.h:119） | 保持副本路线；直读深度留待 MidPass 移植 |
| Chain 的 pass break + copy-in/out | 现有 CopyColor/Draw 回写（HdFrame.cpp:39/:44） | 不实现；点 ≤2 时无实质损失，≥3 点必须补 |
| `native/Present`（swapchain/frames/gamma） | `Vulkan/Present.hpp`（Rebuild/Record/SetGamma）+ `Context` Bring/Rebind | 已等价，不复用上游 |
| `native/Slots`（描述符槽） | `Effects.cpp` 常量环 + 描述符池（Effects.hpp:9-11） | 已等价；不加新槽 |
| 帧号 / slot / completedSerial | Frame.hpp:198 `Slot()`、:201 `Serial()`、:204 `Completed()` | Context 只有 width/height/serial；serial 取 `frame::ProbeStamp`（FrameProbe.h:10），slot/completed 留给将来的阶段 |
| `GetPreviousDepth`（上一帧深度） | 无 | B-0 不需要（AO 用自有历史） |
| 磁盘管线缓存 | `Cache/VulkanPipelines.bin`（memory.md:7） | **保留**，不引入上游第二个缓存文件 |
| 8192 开放寻址索引 | Manifest.cpp:23 `kMaxNames = 8192` | **保留** |
| Stall 看门狗 | Vulkan/Stall.hpp:14 `kStallMs = 5000` | **保留**；新阶段入口不打 stall 标签——WorldClient 无 Vulkan 包含路径（Stall.hpp 经 Vk.hpp 要 vulkan.h），serial 走 `frame::ProbeStamp` |
| shader 生成 | `Compile.py` → `Spirv.inc` 单一清单 | B-0 不改；不采用上游 `.spv.h` 内嵌 |

## 5. 缺口清单

- G1 无插入点/注册表（硬编码顺序）→ B-0 补最小层（本单唯一新代码）。
- G2 无 pass break 与工作图像（上游 Chain 的 copy-in/out）→ 用逐点全屏 copy 代替。
- G3 无 depthView 直读、无上一帧深度 → MidPass 类用法（当前帧遮挡测试）暂不支持。
- G4 上游 `hd/lumen`(121)、`optim`(3553)、`dlss/fsr` 依赖的 G-buffer/Replay 全局本仓库没有 → 不移植，反射/GI/FSR 另开需求。
- G5 上游 75 个 shader + `.spv.h` vs 本仓库 12 个 + Spirv.inc → 只按模块增量加清单项。
- G6 上游天空判据 `raw >= 0.99999 || zv >= c_cam.w`、`flags.w` 天空零雾（HdVulkanFog.comp:159/:187-188）、水面切天（:164-171）与本仓库 `raw >= 0.998046875`（Fog.comp:76）口径不同 → 只作算法参考；改判据会复发 r15/r16 过曝，**本单不改**。

## 6. 移植顺序与工作量

| 步骤 | 内容 | 工作量 | 提交 |
| --- | --- | --- | --- |
| M0 | 编排层 HdStages.h/.cpp + WorldFrame 1 处改调 | 1.5 人日 | 独立 commit，行为零变化 |
| M1 | Fog 注册到 AfterLiquids，参数/绑定/调试视图不变 | 0.5 人日 | 独立 commit |
| M2 | 上游雾算法逐点评估（sky/水面/phase，默认关，cvar `hdPostfxFogRef`） | 1 人日 | 独立 commit，结论进 r20 |
| M3 | 后续模块逐模块追平（AO → Bloom → Grade → 天空/水体 → 阴影/本地阴影） | 每模块 1 个需求 | 各独立 commit |

B-0 合计 ≈3 人日（不含实机取证往返）。

## 7. 行为兼容性（用户可见影响）

- 默认 cvar 下**零用户可见变化**：点表与 r18 调用顺序等价，Fog 常量/绑定/uint 参数不变；B-0 不新增 cvar（M2 的 `hdPostfxFogRef` 未实现）。
- 必须保持：Fog.comp:76 `raw >= 0.998046875`、:92 `BoundSun`、:166 r18b C1 肩部；`hdGrade=1`、LUT 8248427、strength 1.00、hdSky/hdFog/hdBloom 默认值。
- 不接 stock 路径：Lumenveil / [Vulkan] / AR 三模式帧序不变；stages 未注册时零开销。

## 8. 回归与验证计划

现存命令（每步必须过）：
1. `cmake --build out/build/x64-Release --target Wow`（exit 0）
2. `node --test "Tools/__tests__/*.test.mjs"`
3. `node Tools/comment_budget.mjs`（新增注释同步基线 `Tools/comment_budget.json`）
4. `Tools\coa\check.bat`
5. 仅改 shader 时：`python WoW/Source/WorldClient/HD/Shaders/Compile.py C:\Users\yuan\AppData\Local\Temp\glslang-16.6.0\bin\glslang.exe`；`.comp` 与 `Spirv.inc` 必须同 commit，改后删 `HdFog.cpp.obj` 强制重编（memory.md:12）

本轮待建（dev 放 `logs/teamflow/tf-mxur4w91-ev4zux/scripts/`，瞬态）：
6. `check-r19-scope`：白名单外零**未声明**改动（声明块见 §12）；无上游 wxl 源码/注释片段（GPL 边界）
7. `r19_metrics.py`：top35 三通道均值、≥245 占比、bottom35，与 r18 基准同条件对比

回归地板：AC-2（top35 三通道 <200、≥245 ≤2%、无成片 255）；AC-3（bottom35 ≥ r18 同条件 90%）；AC-9（Lumenveil 与原本三模式逐像素一致）。
实机分工：用户跑部署 exe（`D:\Game\ascension-live - 副本\CoA64.exe`，SHA256 应等于 `bin/Win/CoA64.exe`）取 14–15 点 AR 幽影谷 (45,74) 同机位截图回填；未回填 → 结论记「待人工实机验证」，不得判过。

## 9. 风险与回滚

- R1 过度设计（G2/G3）：M0 只落点表 + 1 个阶段（仅 AfterLiquids 有触发者），pass break/工作图留 M3。
- R2 shader/obj 重编不同步（r16 教训）：`.comp` 与 `Spirv.inc` 同 commit，脚本校验两者 hash 绑定。
- R3 迁移改变执行序：5 个点值 `static_assert` 钉死、同点按 order 升序；回滚只靠 commit（无运行期开关），`git revert` C1+C2 即回到 C0 帧序。
- R4 GPL 污染：Engine/ 专有目录零新增文件；HD/ 新文件沿用目录既有 SPDX 头，实现自写。
- 回滚点：C0 = r18 基线（HEAD c7e3f27b），C1 = 编排层（行为不变），C2 = 雾接入。任一步失败 `git revert` 单 commit 即回 C0；无数据迁移、无配置变更。

## 10. 假设与待澄清

1. **上游计数口径**：需求写「hd/ 顶层 77 文件 / 5 个头」，实测 33 个顶层文件、2 个直接 include。方案不依赖该数，只影响排期；若 77 指含 `shaders/`、5 指 wxl 内部头链，请确认口径（否则按实测为准）。
2. **「最小打通」口径**：本单取「默认零视觉变化」（只对齐编排层，算法不动）。若要求直接换上游 `raw >= 0.99999` 等判据，等于改口径并复发 r15/r16 过曝，需单独 A/B 与用户裁决。
3. **插入点归属**：选 HD 层自实现（专有层不引入 GPL）。若下沉到 `Engine/…/Vulkan` 公开 API，三模式回归面扩到整个后端。
4. **目录**：新文件平铺现有 `WoW/Source/WorldClient/HD/`；若建 `HD/PostFx/` 子目录，include 路径与 GLOB 深度需同步确认。
5. **许可口径**：仓库 LICENSE 为 proprietary，而 HD/ 现有文件已带 `SPDX GPL-3.0-or-later`；新文件沿用目录既有头。若法务另有要求，需统一后再落码。
6. **算法吸收节奏**：B-0 只评估不启用；启用需单独需求 + 实机 A/B。

## 11. 交付物

- 本单：docs/teamflow/20261220-r19-hd-postfx-port/TECH-CHANGE.md
- dev：代码 + 构建摘要（命令输出不入库，长输出用宿主 spill 路径）
- QA：QA-REPORT（含 r19_metrics 结果与 r18 对比）；ACCEPTANCE 由验收阶段写
- 不在范围：M3 逐模块算法追平、G-buffer/Replay/FSR、CoA 侧功能

## 12. 提交面（白名单外的声明）

范围闸 `check-r19-scope.mjs` 对白名单外的路径只认本节声明：声明 = 路径 + 该路径相对基线 c7e3f27b 的 diff sha1（`--declare` 生成），该路径再被改动一次即判越界并要求重新声明。以下 3 处是 c7e3f27b 遗留的注释预算回归与工具默认行为——不修则 `node --test "Tools/__tests__/*.test.mjs"` 三例红，属本单必须吸收的既有红项；它们不在 r19 的渲染面，提交时单独 commit，不与 HD 改动混在一起。

<!-- r19:carried-fixes -->
| 路径 | diff sha1 | 理由 |
| --- | --- | --- |
| `CoA/Source/Modules/RealId/RealIdState.h` | 8f5326e47b763513380309c3b828422ac10b6584 | c7e3f27b 的 :36 注释 3 行超 2 行预算 → 2 行（指向 r5 TECHNICAL §3.5），注释预算/触碰文件两条 node 测试转绿 |
| `CoA/Tests/ClientDoubles.cpp` | de976018966e9dcdb3b89e79e012056c08e1077d | 文件头 4 行超预算 → 2 行（diff 守卫比 longestRun 更严，首行豁免不生效） |
| `Tools/comment_budget.mjs` | 8ccb66e9407b03450aac15e9f8c003c187eebd04 | 默认改为只读检查、仅 `--tighten` 写基线，不再静默 grandfather；`comment_budget.json` 未改 |
<!-- r19:carried-fixes end -->
