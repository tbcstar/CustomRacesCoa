# r29 · r28 之后地形/建筑不显示 — 技术变更单

基线：HEAD a2d19c79（含 r23 aa446694 / r24–r25 / r26 58d065ff / r27 ea9dd772 / r28 a2d19c79）。用户 r28 构建（CoA64.exe 20504576 B，12-21 18:03:43，SHA256 3F40843A…）能进游戏，但世界只剩地面/雾：WorldPerf 报 48fps，terrain chunks 0、doodads 0、building groups 0，而 tiles in range 12。性质：tech 驱动缺陷返修，无新增用户 AC；不改任何历史任务夹。

## 1. 背景与目标
一句话：r27 的 ADT 令牌校验把真实瓦片的四个字节反着比，合法瓦片全被判空——只修这一个比较，恢复 r21 的地形/建筑提交，其余 r26/r27/r28 修复与护栏全部保留。

## 2. 根因证据（可复算）
- 真实数据：从本机安装目录 `D:\Game\ascension-live - 副本\Data\common-2.MPQ` 解出 `World\Maps\Kalimdor\Kalimdor_19_12.adt`（460992 B；`patch.MPQ` 的 `Kalimdor_1_1.adt` 887490 B 同样），前 20 字节 = `5245564d 04000000 12000000 5244484d 40000000` → 首令牌字节 `R E V M`，`m_size=4`，版本 18；下一令牌 `RDHM`（MHDR）size 64。
- WoW ADT 的四字符 chunk id 在盘上按字节反序存放（`MVER` 落盘为 `REVM`）；小端读成 uint32 = `0x4D564552`，正好等于 MSVC 多字符常量 `'MVER'`。本仓既有写法是数值比较（`MapChunk.cpp:188` 的 `m_token` switch 全是 `0x4D43…` 这类常数）。
- r27 ea9dd772 在 `WoW/Source/WorldClient/MapArea.cpp:338`（a2d19c79 行号）新增：`if (!version || memcmp(&version->m_token, "MVER", 4) != 0 || ...)`。内存字节 `52 45 56 4d` 对字面量 `4d 56 45 52` 的 memcmp 永远 != 0 → 每个合法瓦片都走 `m_header=nullptr; m_chunkInfo=nullptr; m_doodadDefCount=0; m_mapObjDefCount=0; return;`。
- 后果链：`CMapArea::PrepareChunk/Update` 的 r27 空判（`!m_chunkInfo || !m_fileBuffer`）提前返回 → `s_chunksRendered / nDoodadsRendered / g_perfGroupsDrawn` 恒 0 → WorldPerf 的 `0 terrain chunks / 0 doodads / 0 building groups drawn`（`12 tiles in range` 是 `PreUpdateAreas:2090` 在解析前计的数）；`terrain checks 0` 因为块解析从未进场；`m_loadFailed` 没置位，故 gx.log 全净、无 `(from '` 行。
- 几何/尺寸无嫌疑：`need = 8*2 + 4 + 64 = 84 <= 460992`；`header = &version->m_data + m_size + offsetof(SIffChunk,m_data)` = buffer+20，与 r21 一致。r21 `ProcessIffChunks` 没有令牌校验（本次只把该断言换对）。
- 排除：r23 aa446694 只动 HdSky/HdFog 诊断与雾、不碰 Map/MapArea（hdSky state=failed 是已知回退路径）；r28 a2d19c79 只动 `CGxDevice::Log` 的 noinline 与 HdSky cast。

## 3. 影响面
| 文件 | 改动 |
| --- | --- |
| `WoW/Source/WorldClient/MapArea.cpp:338` | 仅此一行判断：`memcmp(&version->m_token, "MVER", 4)` → `version->m_token != 0x4D564552u`；空指针/`m_fileSize < need`/清空字段的失败分支原样 |
| `Tools/__tests__/r29_terrain_mver_contract.test.mjs`（新） | 离线回归：真实 ADT 头字节（fixture 十六进制内嵌）、令牌数值=0x4D564552、新判通过/旧 memcmp 必败/全零缓冲拒绝/截断拒绝、源码断言与三修复保留断言 |
| `docs/teamflow/20261221-r29-r28-terrain-missing-fix/scripts/check-r29-contract.mjs`（新） | 离线门禁：MapArea 令牌比较+边界顺序、改动白名单、r26/r27/r28 护栏仍在；`--self-test` 含正反例 |
| `docs/teamflow/20261221-r27-mpq-read-nonfatal/scripts/check-r27-contract.mjs` | 仅把 `checkMapArea` 的 magic 断言改为接受 `m_token != 0x4D564552u`（仍须在 `m_chunkInfo` 使用之前）；其余 r27 断言不动 |
| `Tools/__tests__/r24_body_shape_contract.test.mjs` | `PREFIXES` 加 r29 任务夹，`ALLOWED_PATHS` 加 r29 源测试与门禁路径（白名单精确追加） |
| `docs/teamflow/20261221-r26-hairtex-nullguard/scripts/check-r26-contract.mjs` | `ALLOW_PREFIX` / `R29_FACE` 精确追加 r29 新路径（否则旧门禁报 stray） |
| `docs/teamflow/20261221-r29-r28-terrain-missing-fix/{TECH-CHANGE,QA-REPORT,ACCEPTANCE}.md`、`docs/teamflow/memory.md` | 交付文档与记忆同步（同主题行替换） |

零 diff 面：`Map.cpp`、`MapArea.h`、`MapLowDetail.cpp`、`SFile2-Core.*`、`AsyncFile.cpp`、`blp.cpp`、`Logger.cpp`、`AttachFixes*`、`HdSky/HdFog`、`CGxDevice.*`、cvar 默认、`Config.wtf`、任何数据/MPQ。

## 4. 技术方案
1. **P0（唯一根因）**：`MapArea.cpp:338` 令牌改数值比较：`if (!version || version->m_token != 0x4D564552u || static_cast<int64_t>(this->m_fileSize) < need) { ...原失败体... }`；可命名 `constexpr` 常量并留一行注释说明「盘上反序 REVM」，但不得增注释超预算。
2. **不动其它校验**：`!version`、`m_fileSize < need`、失败时 `m_header=nullptr; m_chunkInfo=nullptr; m_doodadDefCount=0; m_mapObjDefCount=0; return;` 全保留。不得改 `m_loadFailed`、`PrepareChunk`/`Update` 空判、`PreUpdateAreas` 门、`Load` 的 `SafeOpen→GetFileSize→Alloc` 顺序。
3. **r26/r27/r28 原样保留**：`CharacterComponent.cpp` 四处判空、`SFileReadFile` 去致命+`g_sfileReadFailedHook` 日志、`AsyncFile` 重试耗尽 memset、`blp` 返回 0、`CGxDevice::Log` 两个 `__declspec(noinline)` + HdSky cast 一律零改动（各既有测试为证）。
4. **为何不回退 r27 其余范围**：根因只有这个反着比的 memcmp；`m_loadFailed` 等护栏的早退在正常 ADT 上不触发（失败路径与合法路径已分流）。不做“先回退 r27 再补回”的大改，避免连带丢掉 r27 用户裁决的降级。
5. **可观测性**：修后合法瓦片照 r21 原路径解析（m_header→m_chunkInfo/doodad/WMO 计数）；读失败/全零缓冲（token=0）仍被同一数值断言拒绝 → 空瓦片、不崩、r27 日志照旧。不新增日志/cvar。

## 5. 行为兼容性影响
- 用户可见：恢复 r21 已显示的地形、doodads、WMO 建筑（力量谷有建筑、幽影谷有地形/树）；无新设置/界面/API，无默认 cvar 或数据改动。
- 「读不到就跳过并记日志、不弹致命框」（r27 用户裁决）不变：读失败仍进 `m_loadFailed`/零缓冲→空瓦片；合法瓦片不再被误判为失败。
- 性能/内存：恢复被漏掉的 chunk 提交后回到 r21 水平；无新增每帧分配/日志。

## 6. 回归与验证计划
离线门禁（逐条记录真实退出码/摘要，不得只写通过）：
- `cmake --build out/build/x64-Release --target Wow`（exit 0，记录新 CoA64.exe 路径/mtime/SHA256）
- `node --test Tools/__tests__/r29_terrain_mver_contract.test.mjs`
- `node docs/teamflow/20261221-r29-r28-terrain-missing-fix/scripts/check-r29-contract.mjs --self-test`
- `node docs/teamflow/20261221-r29-r28-terrain-missing-fix/scripts/check-r29-contract.mjs`
- `node docs/teamflow/20261221-r27-mpq-read-nonfatal/scripts/check-r27-contract.mjs`、`node docs/teamflow/20261221-r28-r27-login-av-regression/scripts/check-r28-contract.mjs`、`node docs/teamflow/20261221-r26-hairtex-nullguard/scripts/check-r26-contract.mjs`、`node docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-contract.mjs`
- `node --test Tools/__tests__/r28_gxlog_noinline.test.mjs Tools/__tests__/r24_body_shape_contract.test.mjs`
- `python -m unittest discover -s Tools/coa/tests -t Tools/coa`（含 r26 判空、r27 降级）
- `node --test "Tools/__tests__/*.test.mjs"`；`node Tools/comment_budget.mjs`；`git diff --check`
回归地板：既有红不得新增——CoATests 的 DxvkTest.cpp:92、StreamlineTest.cpp:111、HotPatchTest.cpp:216、RealmDataTest.cpp:27；`r22_sky_contract.test.mjs` 为唯一预期红。

离线回归（新增，须含真实字节的反例）：
- 夹具：`common-2.MPQ` → `Kalimdor_19_12.adt` 前 148 字节（MVER+MHDR+MCIN 头）以 hex 字符串内嵌在测试，标来源/文件名/长度/偏移。读出的 `uint32LE(0) === 0x4D564552`，size=4，version=18，`need=84 <= 460992`。
- 新门禁须有：① 真实头→新判真、旧 `memcmp(token,"MVER",4)` 假（负例）；② 全零缓冲（异步失败清零）→拒绝；③ `m_fileSize=83`→拒绝；④ 扫描源码确认 `MapArea.cpp` 不存在对 `m_token` 的字符串 memcmp、且 `m_chunkInfo` 使用在断言之后；⑤ 断言 `m_loadFailed`、`PrepareChunk/Update` 空判、`__declspec(noinline)`、判空仍存在。

实机验证（本阶段不能实跑，一律「待人工实机验证」）：
1. 备份 `D:\Game\ascension-live - 副本\CoA64.exe`，只替换新构建并记录路径/mtime/SHA256；不覆盖已验收部署件。
2. 进游戏看力量谷/幽影谷：应出现建筑、地形与树（同 r21 基线）；截屏。
3. 查 `Logs/WorldPerf.log` 的 10s 行：`terrain chunks`、`doodads`、`building groups drawn` 应 >0，`terrain checks` >0；`gx.log` 无新 [warn]/[error]、`Error.txt` 0 B。
4. 回归 r26（外观切换）、r27（已知缺资源路径不弹致命框，`MissingFiles.txt` 出现资源名+`(from '`）、r28（进游戏无 Fatal）；无新 crash。
5. 退出后把日志与截图路径回填 QA-REPORT/ACCEPTANCE；未回填不得写「已修复」。

## 7. 风险与回滚
- 风险 1：若存在非标准/覆盖 ADT（`TakeAdtOverride`）不带 `MVER` 四字符头，该数值断言仍会判空。上线前用覆盖图块抽验，若发现这类文件需另立需求放宽解析，不得回退到 memcmp。
- 风险 2：`need` 只看最小 84 字节；若后续 r27 护栏扩大校验需另验。本次不改，保持与 r21 相同的假设。
- 回滚：单行改动可独立 revert；revert 即恢复「地形不显示」的已知缺陷，不可作为交付候选。旧构建保留在 `.prev-*`。

## 8. 假设与待澄清
- 技术取舍（非用户可见）：用数值常量 `0x4D564552u` 而非 `memcmp(...,"REVM",4)`；两者等价，取数值以同 `MapChunk.cpp` 惯例。若选 `"REVM"`，测试只改源码断言、行为不变。
- 假设：所有受支持图块（base/patch/override）均以标准反序 fourcc `MVER` 开头（已抽 common-2 与 patch 两个档案验证）；若 override 例外见风险 1。
- 无待用户裁决的产品选项；实机回填必须由用户/QA 完成。

## 9. 交付与状态
- 交付：`MapArea.cpp` 单行、新源测试/门禁、`check-r27-contract` 的 magic 断言同步、r24/r26 精确白名单、`docs/teamflow/memory.md`（新增 r29 约定与待办，同主题替换）。按逻辑项拆 commit。
- 未验证：实机地形/建筑显示、WorldPerf 计数器、r26/r27/r28 实机回归——全部「待人工实机验证」。
- 状态：phase=tech；dev 按本单落码后转 QA。
