<!-- meta: summary="r16：在 r15 诊断层之上，用同帧 depth 取证分辨探针扰动(P)与真实 depth 写者(D)，再只修被证据指认的一处，使 AR 幽影谷天空不再泛白。" -->
基线依赖：docs/teamflow/20261219-r15-shadowglen-fog-depth/（r15 诊断层：hdFogDebug 5 raw16、hdDepthProbe 五阶段 depth 快照）；验收依据沿用 docs/teamflow/20261219-r10/PRD.md 的 AC-1..AC-11（r16 不改 AC）

# r16 · 幽影谷天空仍泛白：depth 写者与取证口径的矛盾 · PRD

## 1. 背景与已确认事实

- 输入：用户回传 r15 exe（SHA256 69e2f157…080f）默认画面截图（19:45）、`/console hdFogDebug 5` 截图（19:46）与 `D:\Game\ascension-live - 副本\Logs\gx.log`。
- 默认图（2402×1382，游戏区 2400×1350）：top35% 均值 (132.2,143.0,197.0)，max 通道≥245 占 38.5%；bottom35% (37.7,37.6,37.9)。AR 幽影谷天空仍泛白。
- `hdFogDebug 5` 图按 Fog.comp:169 解码 raw=R/255+G/65025：top band 90.1% raw≥0.998（≈1.0 的 sky），默认图 ≥245 亮像素 98.9% 正落在这批 sky 像素上。
- `gx.log`：50 帧内 afterWorld p50 .939920 / skyFrac .426 → afterOpaque p50 .938076 / skyFrac .011 → afterHdOpaque/afterTransparent/afterFog 恒定 .011。
- **矛盾**：探针日志说 afterOpaque 后 sky 仅 1.1%，同 exe 的 debug5 帧却说 sky=90%。候选：(P) hdDepthProbe=1 的 5 次 CopyDepth 自身扰动帧；(D) debug5 帧与日志帧状态不同，或被别的 pass 写坏 depth。

## 2. 目标

按「先分辨、后修复」推进：先让探针零副作用并取得同帧 P/D 证据；只有证据分辨后才改被指认的一处；若确认 raw≥0.998 的 sky 仍白，走 T4 另查 Scatter 天空分支。不得在门禁未过时改渲染公式、阈值或默认值。

## 3. 验收口径

r10 的 AC-1..AC-11 原样沿用（见 docs/teamflow/20261219-r10/PRD.md），r16 不改 AC、不新增用户可见验收项。tech 迭代的额外门禁：

- **G1（T1 证据）**：`/console hdDepthProbe 1` 与 `/console hdFogDebug 5` 同帧打开；depth 日志行与 fog rawInfo 行带同一 `frame=` 与 `passResumes=`，与 debug5 图可对号；据此判定 P 或 D。判读：`passResumes=` 是累计计数——`hdDepthProbe <tag>` 行记 ProbeRestore 前（ProbeStamp 时）的值，`fog … raw` 行记 mode5 ProbeStamp 后的值，两行数值本来不相等；同帧配对的键只有 `frame=`。
- **G2（T2 门禁）**：T1 同帧证据已分辨 P/D；只改被指认的一处（≤2 文件）；不改 0.998046875 / 0.999 阈值，不改 hdGrade/hdFog 默认值与 LUT。
- **G3（T4 门禁）**：T1 证实 raw≥0.998 的 sky 仍白，才查 Scatter 天空分支；不与 T1/T2 混修。
- **G4（回归底线）**：AR 修后同机位 top35 三通道 <200、亮度≥245 ≤2%、bottom35 ≥ 修前 90%；Lumenveil / 原本[Vulkan] 逐像素一致；性能 p50 劣化 ≤5%；`hdDepthProbe`/`hdFogDebug` 默认 0。

## 4. 非目标 / 反面目标

- 不关效果、不降 hdGradeStrength、不改 LUT、不整体压暗、不改 Config.wtf。
- 不把探针扰动当渲染真因去改渲染；未分辨前不按「M2PASS_0 写坏 depth」改渲染。
- 不新增模块、公共层或第三套 depth 采样器。
- 不以调阈值/默认值掩盖（修后 top35 仍 ≥200 或 ≥245 占比 >2% 须上报未解决）。
