# TECHNICAL — 艾泽拉斯重置版切换后 0xC0000005 崩溃修复

- 需求：req-7 / runId `tf-mxu06n8m-1eu7ck`
- 基线依赖：r1 `db737fc6`（Vulkan/PCT 地形移植）、r6 `f38cb64d`（HD 曝光 + Stall）
- 结论：单点修复，r1 迁移 low-detail 顶点格式 `CGxVertexPC`(16B) → `CGxVertexPCT`(24B) 时漏改静态顶点池的 itemSize，Vulkan 动态池 shadow 堆越界写踩坏 M2Model 资源块。

## 1. 崩溃现场（2026-12-19 13.52.26 Crash.dmp）

- RIP `0x7FF64D122CBD` = `CM2Model::~CM2Model+1869`（`M2Model.cpp:7241` 的 `FreeExternalResources()`），`SIMD::FreeA16(m_bones[0].m_proceduralTransform)` 读到非法值 `0x3EB000003D000000`（两个 float `0.28125`/`0.5`）。
- `this`(0x1D4A5869688)→`m_bones`=0x1D502E111A0（有效），`m_shared->m_data->m_bones.m_count`=238；`m_bones + 238*0xB8 = 0x1D502E1BCB0 = this+0xc8`（m_loops），其后 m_loops/m_texture/m_particle 等指针都指向同一块内的后续区域 ⇒ 指针本身没错位，是整块内容被改写。
- 把 0x1D502E111A0 处内存按 24B `CGxVertexPCT`(p C3Vector, c CImVector, tc C2Vector) 解码：顶点 (383.3339, -5183.335, -8)，色 0xFF62655A，uv (0.7188, 0.28125)；y 每步 -33.333，同 x 连续 5 个后换行 x=350.0006，再从 y=-4816.6665 起 17 个满行。正是 `CMap::BuildLowDetailGridVertices` 的 17×17 外圈 + 16×16 裙边 545 顶点数组的 index 300（裙边第 0 行 col 11）。
- `0x1D502E111A0` 在 r1 的顶点写入序列里 = 某块 buffer 起点 + 300*24。块起点 = 0x1D502E0F580；按 `Map.cpp` 的 24 块池 `blockSize=16*545=8720`，池总 0x33180，块起点 = 池起点+23*8720 → 池起点 0x1D502ADDE610，池终点 0x1D502E11790。该终点位于顶点 363（offset 8712）中间：从 8712 起写满 13080B 会越过终点恰好 `13080-8720=4360B`；dump 区域正好显示越界写入后的形态。

## 2. 根因

- r1 `db737fc6` 把 `MapLowDetail.cpp` 的 low-detail 顶点从 `CGxVertexPC`（16B）换成带 UV 的 `CGxVertexPCT`（24B），并改了流式路径 `BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPCT), 545)` 与两处 `GxPrimVertexPtr(..., GxVBF_PCT)`，但 `Map.cpp:793` 的静态块列表 `CMap::s_vbbList.Initialize(GxPoolTarget_Vertex, GxPoolUsage_Dynamic, 16, 0x221, 24)` 仍用旧 itemSize=16。
- `FVBBList::Initialize`（FVBBList.cpp:21）按 `itemSize*itemCount` 建 `m_blockSize`/`CGxBuf.m_size`（CGxBuf 构造 `m_size=itemSize*itemCount`）：每块 8720B ≠ 顶点实际写入 545*24=13080B；24 块池共 24*8720=209280B。
- D3D 下这些只是 GPU VB 的步长/区段，CPU 侧越界不致命（旧代码 16B 与 CGxVertexPC 恰好吻合）；Vulkan 的 `CGxDeviceVulkanPool.cpp:227` 为动态池 `calloc(r.size,1)` 建 CPU shadow，`BufLock` 写的就是这块 shadow ⇒ 第 24 块从 0x1D502E11790 起 4360B 写进 CRT 堆相邻块，把刚分配的 M2Model 资源块（m_bones 所在 0x1D502E111A0 起）改写成地形顶点。退出/切换画质销毁模型时 `FreeExternalResources` 逐个 FreeA16 读 m_bones[i] 垃圾指针 → 0xC0000005（referenced 0xFFFFFFFFFFFFFFFF）。
- 与 r6 `f38cb64d` 无关：该提交只改 HD 光照/Stall/Recording，无分配逻辑；r4/r3 也不涉足该内存。触发条件是 Vulkan + 进入远景低细节地形（艾泽拉斯重置版会走 horizon 低细节路径；原版 Vulkan 理论上亦会命中，只是重置版必经）。

## 3. 修复

文件：`WoW/Source/WorldClient/Map.cpp`
- `#include "Engine/Source/Gx/CGxVertexPCT.h"`（在 CGxVertexPC.h 之后）。
- `Map.cpp:794`：`CMap::s_vbbList.Initialize(GxPoolTarget_Vertex, GxPoolUsage_Dynamic, sizeof(CGxVertexPCT), 0x221, 24);`（16 → 24）。池总 24*13080=313920B，每块 `CGxBuf.m_size=13080B`，与 545 个 24B 顶点一一对应。
- 全仓 `s_vbbList.Initialize` 仅此一处；流式兜底路径原本已是 `sizeof(CGxVertexPCT)`，`GxPrimVertexPtr` 已用 `GxVBF_PCT`。未新增注释（comment budget 不变）。

## 4. 验证

- 静态回归 checker：`logs/teamflow/tf-mxu06n8m-1eu7ck/scripts/check-lowdetail-vertex-stride.mjs`（断言 itemSize 为 sizeof(CGxVertexPCT)、545 顶点可容纳、writer 使用 CGxVertexPCT 与 17×17+16×16 布局、流式路径一致）。
- 构建：`logs/teamflow/tf-mxu06n8m-1eu7ck/scripts/build-wow.bat`（vcvars64 + `cmake --build out/build/x64-Release --target Wow`）。
- 运行验证边界：该崩溃需要真实游戏进程进入地图并切换画质，沙箱内无法启动客户端复现；修复正确性以 dump 内存/反汇编证据 + 构建 + 静态断言为准。建议用户用艾泽拉斯重置版 + Vulkan 实机验证一次（切换画质→退出登录→销毁模型不再崩）。

## 5. 证据脚本（logs/teamflow/tf-mxu06n8m-1eu7ck/scripts/）

- `inspect_bones_vertices.py`：从 minidump 解 24B 顶点，证明 m_bones 块 = 低细节地形顶点 index 300 起。
- `disasm_crash.py`：确认崩溃指令 `movzx eax, byte ptr [rbx-1]`（FreeA16 读对齐头）与字段偏移 `[rsi+0x100]`=m_bones。
- `check-lowdetail-vertex-stride.mjs`、`build-wow.bat`。

## 6. 遗留 / 后续建议

- 建议 QA/用户在实机用「艾泽拉斯重置版 + Vulkan」切换画质、进图、退登验证不再 0xC0000005；同时可关注 low-detail 远景是否出现纹理/顶点显示异常。
- 未发现其它 `BufCreate` 字面量步长与写入类型不匹配（FFXEffects 32×1089=34848 ✓、MapChunkLiquid/MapRenderChunk 用运行期 stride ✓、DetailDoodad 用 sizeof ✓）。
- 可选加固（未做，避免扩大改动面）：可让 `CGxDevice::BufLock` 校验 `buf->m_size`，或让 low-detail 写入循环检查容量。