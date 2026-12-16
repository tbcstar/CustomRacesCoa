# CoA64 加载/缓存/IO 移植批次（2026-12-16）

本目录是从上游 `D:\DSH-source\wowdecomp`（完整 x64 客户端源码，HEAD `b4bf2696`，2026-12-13）到本仓 `CoA-Client`（HEAD `5b1ea15`，2026-12-15）的一批**加载/缓存/IO 正确性修复**，
共 5 笔，每笔可单独回滚。全部改动同时存在于 `src/customracescoa`（客户端源码，按本仓约定**不被跟踪**，见 `.gitignore:12 /src/`），
因此补丁以 `git diff` 形式导出到这里。

## 基线说明（重要）

客户端源码不在本仓 git 历史里，无法用 `git show` 取前态。本批基线是用改动前后的编辑记录**逐字节重建**的：

| 文件 | 基线字节数 | 基线 sha256（前态） |
|---|---|---|
| `Engine/Source/Services/Texture.cpp` | 76275 | `83f27a1cb7515de1203658127ca8804f4cb2874b803d0d999f5e06c4abe70341` |
| `Engine/Source/Model2/M2Model.cpp` | 327278 | —（见补丁 hunk 上下文） |
| `Engine/Source/Model2/M2Shared.cpp` | 84914 | — |
| `Engine/Source/Model2/M2Shared.h` | 4665 | — |
| `Engine/Source/Retail/DecodedCache.cpp` | 3041 | — |
| `Engine/Source/Retail/DecodedCache.h` | 592 | — |

重建方式：反向撤销每笔编辑、再正向重放，两个方向都要求与当前文件逐字节相等（已全部通过）。
补丁本身也做了双向 apply 校验：

- **正向**（基线 → 当前）：按 `P0-1 → P0-2 → P0-3 → P0-4 → P1-a` 顺序 `git apply`，结果与工作树逐字节一致。
- **反向**（当前 → 基线）：按 `P1-a → P0-4 → P0-3 → P0-2 → P0-1` 顺序 `git apply -R`，结果与基线逐字节一致。

## 补丁清单

| 补丁 | 影子提交 | 子系统 | 修的问题 | 触发条件 |
|---|---|---|---|---|
| `P0-1-texture-budget.patch` | `d3276a9` | 纹理流式加载 | 流式预算只认 `available >= m_size`，超过 4 MiB 常驻预算的纹理永远等不到足够预算 → 异步纹理服务线程串行死干、后续请求全排队（模型永不绘制） | 加载 >4 MiB 的 BLP（2048×2048 无压缩约 16.8 MB） |
| `P0-2-texture-mipbits.patch` | `ad3180b` | 纹理解码/mipmap | `s_mipBits` 固定 1024×1024×4 B，mipchain 工作尺寸按「待解码」尺寸算；2048 级 BLP 解锁后按 4 字节/像素写 20 MB 进 4 MB 缓冲（堆溢出） | 同上（2048 级 BLP 真正开始解码时） |
| `P0-3-m2-probe.patch` | `c47a2fc` | 模型加载 | 序列 id 探测是无界 for 循环（0..N）；`M2Sequence.duration == 0` 时指纹为空，等于任意输入 → 扫描散落内存，失败回落也是同样死循环 → 生成单位时卡死 | 带 `duration == 0` 序列/自定义 id 的 M2 |
| `P0-4-decodedcache-longpath.patch` | `5c0f5ed` | 零售资产解码缓存 | 缓存文件路径未走 `\\?\` 长路径：≥260 字符时 `FileCreate` 返回 INVALID_HANDLE，读永远 miss、写永远失败 → 每个文件每进程重解压一遍 | 游戏目录较深（本机 `- 副本` 路径已很长） |
| `P1-a-m2-alias-chain.patch` | `6319132` | 模型加载健壮性 | 别名链不闭合时把错 `.anim` 喂给 `FindKey` → 越界 `tickCount` → `GetTrackCount` 断言崩溃；现在改为拒绝加载 + 记一次 `Logs/M2Alias.log` | 自定义/导入模型的 `.anim` 别名不成链 |

## 验证方式

1. **编译**（RelWithDebInfo，Ninja）：
   ```
   cmd /c "vcvars64 && cd /d D:\DSH-source\CoA-Client\src\customracescoa\out\build\x64-Release && ninja CoA64.exe"
   ```
2. **冻结产物**：`bin\Win\CoA64.exe` 20083712 B，sha256 `1ccec3128c3533d30d69f096a6039d0d2f6007a5e96eed659f321f7fe9e942d8`
   （本批 5 笔 + 同批 ping 线的自检降噪改动叠加；二进制里可 `strings` 到 `broken alias chain:` 与 `Logs/M2Alias.log`）。
3. **可观测验收**：
   - P0-1/P0-2：进图后观察 `Logs/*.log` 中纹理流式告警是否消失；2048 级 BLP 场景模型正常绘制、不再有「永不绘制」的物体。
   - P0-3：`formation create` 后服务器不再出现单位不生成；客户端不再卡在 100%/World 载入。
   - P0-4：注入后**第二次**启动进图明显更快，`Logs` 里不再有针对同一资产的重复解码活动（可用 `ProcMon` 过滤 `DecodedCache` 目录确认只读一次）。
   - P1-a：坏 `.anim` 模型被拒，日志里只出现一次 `broken alias chain:`，不再崩溃。

## 回滚

在客户端源码根执行（补丁内路径是 `a/Engine/...`，相对该根；`git apply` 不需要仓库）：

```bat
cd /d D:\DSH-source\CoA-Client\src\customracescoa
set P=D:\DSH-source\CoA-Client\docs\cacheport-20261216
git apply -R "%P%\P1-a-m2-alias-chain.patch"
git apply -R "%P%\P0-4-decodedcache-longpath.patch"
git apply -R "%P%\P0-3-m2-probe.patch"
git apply -R "%P%\P0-2-texture-mipbits.patch"
git apply -R "%P%\P0-1-texture-budget.patch"
```

只想回滚一笔：`git apply -R <对应补丁>`，其余不受影响（各补丁 hunk 互不重叠，已双向校验）。

## 与上游、与我们既有改动的关系

- **谁更新**：上游 `wowdecomp` 在 CASC/零售资产层更先进（`PackedArchives`、原生零售地形/WMO、CDN range 拉取），我方在 MPQ 层更安全（`IOMpqUnit.cpp` 整段重写：扇区拷贝窗口 bounds check、per-sector 暂存、去掉未用校验）。
  两侧纹理缓存算法完全一致（都没有 LRU，都是 `s_mipBitsCache[6][6][2]` 固定分格 + `TextureGxCacheClear` 全清），异步线程模型也同构。
- 本批 5 笔都取自上游**已有**、我方缺失的修复（P0-1/P0-2 为上游 `Texture.cpp` 的 `AsyncTextureOversizedReady` / 动态 `s_mipBits`；P0-3 为上游 `ProbeSequenceIndex` 有界搜索；P0-4 为上游 `DecodedCache.h` 的 `AssetDiskPath`；P1-a 为上游 `M2Shared::LowPrioritySequenceChainValid`）。
- **没有回退任何既有改动**：HWID 上报（`WowServices/HwidTrailer.*` + `Grunt.cpp`）、ping（`CoA/Source/Modules/Ping.*`）、图标（`scripts/make_waystone_icon.py` + `waystone.rc`）、预览缩放、`CreatureType.dbc` 修正、`CreateCharacter` 默认职业、Atlas 兜底、`g_textureCreateHook` 均未触碰；本批只改了纹理/模型/零售缓存三处实现细节。

## 不在本批做

| 项 | 原因 |
|---|---|
| 零售资产层（`PackedArchives`/原生零售地形/WMO/CDN range） | 上游新、我方旧；但会改变资产来源路径，风险高，且当前根因在纹理/模型层，收益需先测 |
| `vmap/M2Shared` 大面积换上游（`RetailWmo`、`RetailVmap` 新文件） | 无业务线索、纯性能/无差别项缺基线，按「无基线不做性能整改」拒 |
| 纹理 LRU / 异步线程数 / 队列深度调整 | 两侧同构，无基线，收益不明 |
| `IOMpqUnit.cpp` 安全重写回退成上游原版 | 明确不可回退（我方更安全） |