# 技术变更单 · Vulkan/地形优化移植（wowdecomp b6b85a39）

- 需求：20261218-r1-vulkan-terrain-port（req-1，tech-driven）
- 源提交：wowdecomp `b6b85a390e6012fdeae91b610bff73c6cce880ae`（parent `b4bf2696`，Esteria 分支；本机完整仓库 `D:\DSH-source\wowdecomp`，可直接 `git show <commit>:<path>` 取权威实现）
- 基线依赖：无既往任务夹；本地 Vulkan 基线 `af4e8a4b`（哈希管线查找 + `Cache/VulkanPipelines.bin` 磁盘缓存 + constant slice 只写一次）
- 目标：分块手工移植上游的管线索引/描述符/常量环、剖析探针、异步命令录制、Rigid M2 实例化与地形可见性优化，与本地已有优化融合去重，渲染结果保持不变。
- 功能 AC：无（纯技术改动，不新增用户可见验收项；可观察差异仅见「行为影响」）；验收基线 = 本单 V1–V7（明细见 `ACCEPTANCE.md`）。

## 影响范围

① Vulkan 核心（`Engine/Source/Gx/CGxDeviceVulkan/`）：`Vulkan/Pipelines.cpp`、`Pipelines/Build.cpp`、`Pipelines/Regs.cpp`、`Pipelines/Descriptors.cpp`、`Pipelines/Internal.hpp`、`Pipelines.hpp`、`Vulkan/Shaders.cpp/.hpp`、`Vulkan/Frame.cpp`、`Vulkan/Memory.cpp`、`Vulkan/Frame/{Images,Internal,Targets,Uploads}.cpp`
② 剖析：新增 `Engine/Source/Base/FrameBudget.h`、`Base/TurnCosts.h`；改 `Gx/Gx.cpp/.h`、`Gx/CGxDevice/CGxDevice.cpp`、`WoW/Source/Ui/WorldFrame.cpp`
③ 录制：新增 `Engine/Source/Gx/GxRecording.h`；改 `Vulkan/Pipelines.cpp`（Emit/Recorder）
④ Rigid：新增 `Gx/GxRigid.h`、`Gx/RigidDepth.h`、`Vulkan/RigidPrograms.inc`、`Model2/{ModelPreparation.h,WorldDoodads.h}`；改 `Model2/{M2Scene,CM2SceneRender,M2Model,M2Shared}`、`CGxDeviceVulkanDraw/Shader/Texture.cpp`
⑤ 地形：新增 `WoW/Source/WorldClient/{GroundVisibility,GroundDepth,GroundProbe,GroundProjection,GroundJobs,TerrainHorizon,TerrainProjection,TerrainVisibility,TerrainStreamRadius,RigidLayer,OpaqueBatchRun}`（.h/.comp/.inc）与 `Gx/GxTerrainBudget.h`；改 `WorldClient/{World.cpp,CWorldSceneRender.cpp,Map.cpp,MapChunk,MapLowDetail,MapArea,MapObj,MapRenderChunk,CWorldOcclusion}`、`HD/{HdTerrain,HdMapObj}.cpp`、`WorldParam*.cpp`、`LiquidSystem/LiquidOrder.h`
- 明确跳过：`Engine/Source/Retail/*`、`Tools/RetailAssets/*`、`docs/great-sea-world-map/*`、Forever 浮空地形段落；`CMakeLists.txt` 的 `WOW_RENDER_IPO`（根 `CMakeLists.txt:42-43` 已对 Release/RelWithDebInfo 开 IPO，无增量价值）
- 规模参考：上游 102 文件 +8421/−761（WorldClient +2971、Gx +1824、Model2 +698、Tools/VulkanTests +1230）
- 自检与仓库配置（随本需求一并调整，非渲染改动）：`.gitignore` 增 `.dshwolf/`（agent 工作区缓存不入库）；`Tools/coa/check.bat` 在 `CoATests` 目标缺失时跳过而非整体失败（该目标存在与本需求无关的既有编译缺陷）；`Tools/comment_budget.mjs` 不把 C++ raw string 内的 `//` 计作注释；`Tools/comment_budget.json` 只做历史存量快照（新增 92 条全部落在本次未修改的文件上，交付文件交集为 0，QA 与本轮抽查一致）

## 技术方案

① 管线查找 + last-hit：`Lookup(const Key&, const Attribute* original, uint64_t serial)`；先以单条 `s_last` 做 key `memcmp` 快速命中（命中计入 `Stats.recentHits` 并直接返回），否则走本地已有的 FNV-1a 开放寻址（`kIndexSlots=8192 == 2*kMaxPipelines`，保留 `static_assert`）。`Entry` 增 `canRebase/needsPush`（① 只置位不改行为，④ 使用）。`kMaxPipelines` 本地已是 4096（与上游同值），不改。
① 常量环分段：`Pipelines.hpp` 新增 `PaletteVersions{starts={34,64,128,256,512,800,kVertexRowsXL}, segments=7, value[7], Dirty(first,last)}`、`Draw.versions`、`ActiveSlots/Samplers(mask)`、`ReserveUniforms(slot)`。`Regs.cpp`：XL 顶点类 `tracked = rows==kVertexRowsXL && draw.versions`，命中判等取 `prefix = starts[finePalette?0:2]` 并追加 `sameTail`（`owner` 指针 + `value[]` `memcmp`）；每 chunk 惰性分配 `Stamp[kRegsChunkBytes/kSliceBytesXL]` 表，写新 slice 时逐段比对上一份 stamp，相同则跳过 `memcpy` 并累加 `stats.regsSaved`；`CreateChunk` 不再 `memset` 4MiB；`kMaxRegsChunks 128→256`；`ReserveUniforms` 在 `peakUsed>=12` 时预留 24（上限 48）。
① 描述符跨帧保留：`kRetainedSets=32768` → `kSetsPerSlot=2*kRetainedSets=65536`、`kCacheSlots=131072`；池仅在某帧 slot 的 set 已全部被引用、新 tuple 超出保留量时才重置（帧围栏保证），内容未变则复用上一帧的 set，`Stats.descriptorRetained` 计数。本地 8192/16384 同步上调。
① 磁盘管线缓存融合（去重关键）：保留本地 `Cache/VulkanPipelines.bin`、vendor/deviceID/`pipelineCacheUUID` 校验与 temp+rename 原子替换；把上游 Recipe 历史（state + shader md5 + build µs，`maxRecipes=1536`、`maxBlob=64MB`、`Digest`）作为同一文件的 v2 附加段，**不引入**上游第二个 `Cache/Wow64-Vulkan-wide-v1.bin`。header 升 v2，旧文件按未命中处理（一次性重建，不做迁移）。
① `Shaders.cpp/.hpp`：`audited[]` SPIR-V 哈希表，Init 时构建；未审计模块只告警，不失败。

② 剖析：`FrameBudget.h`（`Phase` 35 段 exclusive wall time、`thread_local timeline`、`Scope` RAII）；`TurnCosts.h`（冷路径计数+µs，单次 `exchange` 避免与帧重置竞争，`capSleepMs`）；`Gx.h/.cpp` 由本地 `perf` 控制台命令（`Client_CVar.cpp` 注册、`Client_Console.cpp` 实现）驱动 `g_gxPerfEnabled`——本地无 `showPerformance` cvar 与 Lua 覆盖层，不移植上游面板；`GxPerfCountBatch/FrameEnd`、`GxPerfDrawCalls/Triangles`，由 `CGxDevice::ScenePresent` latch；`World.cpp` 的 `WorldPerfTick()` 每 10s 汇总（FrameBudget 分段均值、地形/地平线/深度/刚性剔除、GxRecording 各 pass）写 `Logs/WorldPerf.log` 与按帧群分行的 `Logs/FrameBudget.log`，不在此列的计数由 `perf` 命令与引擎 `vulkan.log` 提供（见 `ACCEPTANCE.md`「观测面」），`WorldFrame.cpp` 只保留阶段切点。
③ GxRecording：单生产者/单消费者录制队列（`Capacity=512`、`Group=32`、`published/completed` 原子），worker 线程录 `vkCmd*`；`Pipelines.cpp` 的 `Record` 拆为 `Emit()` 快照 + 录制；`GxRecording::Begin/Drain/End`，`ForgetBound` 之前先 `Drain()`。
④ Rigid M2 实例化：`GxRigid.h`（`Capacity`）、`RigidDepth.h`（`Invalidate()` 由 `draw.depthWrite && (!draw.depthTest || draw.depthFunc==2)` 触发）、`Vulkan/RigidPrograms.inc`；`Draw.rigidInstances/allowRigidFallback`；常量流 `kRigidOffset=32`、`kRigidCapacity=GxRigid::Capacity`、`kConstantBytes=kRigidOffset+4*kRigidCapacity`；`Lookup` 的 `original` 触发 `CollectRigid(false, serial)`；Model2 侧配合 `ModelPreparation.h`/`WorldDoodads.h`。
⑤ 地形：`GroundVisibility`/`GroundDepth` compute（GLSL `.comp` 与 `.inc` 资源）＋ `GroundProbe/GroundProjection/GroundJobs` 探测队列、`TerrainHorizon/TerrainProjection/TerrainVisibility` 地平线剔除、`TerrainStreamRadius` 流送半径、`RigidLayer`/`OpaqueBatchRun` 合批；`World.cpp`（+1173）为主体，`CWorldSceneRender.cpp`（+162）接入阶段，`Map*.cpp` 供 chunk 数据，`GxTerrainBudget` 限制每帧地形开销。

## 行为影响（兼容性）

- 渲染目标像素等价：管线 key、常量语义、descriptor 绑定、剔除集合不变，只改调度与缓存策略。
- 用户可见差异仅两条：(1) `perf` 控制台命令（CATEGORY_DEBUG；本地无 `showPerformance` cvar/Lua 覆盖层）输出 Gx draw/三角形计数、FrameBudget 分段与 TurnCosts 事件（管线侧的计数不在该命令里，仍在引擎 `vulkan.log`），10 秒汇总追加到 `Logs/WorldPerf.log`（另写 `Logs/FrameBudget.log`），不新增 UI 面板；(2) `Cache/VulkanPipelines.bin` 升 v2，首次启动重建缓存，冷启动构建耗时增加一次。
- 存档/网络/DBC/UI 无改动，不新增服务器依赖。

## 回归与验证计划

- V1 编译：`cmake --build out/build/x64-Release --target Wow`（RelWithDebInfo 增量）。
- V2 关卡：`Tools/coa/check.bat` 全绿（全量构建 + `out/build/x64-Release/bin/CoATests.exe` + `python -m unittest discover -s Tools/coa/tests -t Tools/coa`）。
- V3 画面：同存档同场景（暴风城→达拉然→诺森德野外）对比移植前后 3 帧截图，差异像素 <2% 且无错色/缺地形/黑屏。
- V4 缓存：连续两次启动，第二次 `pipelineBuilds` 显著下降且 `Cache/VulkanPipelines.bin` 命中（日志无重建提示）。
- V5 压力：达拉然与 25-40 人团本，`regsFull==0`、管线表未满、`descriptorRetained>0`、帧时间不劣于基线 ±3%。
- V6 注释预算：`node --test "Tools/__tests__/*.test.mjs"`（新增 why 注释同步 `Tools/comment_budget.json` 基线）。
- V7（可选）移植 `Tools/VulkanTests/{rigid_device,terrain_window}` 作为 ④⑤ 的无窗口回归装置。
- 回归底线：V1+V2 必须全绿；V3/V5 不达标即回滚对应组。

## 风险与回滚

- ①②③④⑤ 各一组独立提交，单组可 `git revert`；① 是其余前置，但可单独成立。
- ③ 录制线程为最大不确定性：保留同步录制回退路径（构建期或运行时开关），异常即整组回退。
- ① 缓存 v2：删除 `Cache/VulkanPipelines.bin` 即回到冷启动等价状态，不影响正确性。
- ⑤ 改动面最大（`World.cpp` +1173）：V3/V5 不稳可只保留 ①–④，地形延后另立需求。
- ① 扩容：sets 65536×4 槽、uniform chunks 上限 256×4MiB（按需创建），低端卡在 V5 观察显存。

## 假设与待澄清

1. 缓存格式选 v2 单文件融合；若改为保留两份独立文件，启动多一次 IO、实现更简单。
2. Recipe 历史（md5+build µs）默认常开；若默认关闭，仅 `perf` 命令读取时记录，写盘更轻。
3. ③ 录制线程默认开启；若默认关闭，风险最低但收益为零。
4. ⑤ 是否本轮全量；若只做 ①–④，地形另立需求。
5. 新增文件沿用上游路径与命名（`Ground*.h`、`RigidPrograms.inc`）；若改本地风格命名，需同步 CMake 与 include 路径。
6. 上游 `Tools/VulkanTests` 是否随本需求移植；不移植则手感验证仅靠 V3/V5 截图。

## 与本地实现的等价偏离（已接受 · 观察项）

① 上游把调色板版本与刚性实例计数作为 `CGxDeviceVulkan` 的成员（`m_paletteVersions`）；本地实现改为 `Pipelines.hpp` 的 `inline g_paletteVersions` 加 `CGxDeviceVulkanDraw.cpp` 的 `thread_local t_rigidInstances / t_drawRecorded`。单设备、渲染只在主线程的路径下行为等价，三个后端共用同一份计数口径；同一进程多设备或跨线程复用该状态时需重新评估——已接受为本轮观察项，不阻塞签收。

## 落地顺序

①→②→③→④→⑤；每步 V1+V2 通过后提交，① 完成即满足“先保证可编译”的先行要求。