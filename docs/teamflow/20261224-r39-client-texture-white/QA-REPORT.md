# r39 纹理白块修复 · QA-REPORT（复验轮 / round 3）

- 阶段：QA 复验（功能 + 轻量架构核对 + 接口一致性 + 证据门禁 + 新覆盖：legacy mipSizes 边界、旧/新决策等价性）
- 结论：**验收未就绪（FAIL）** — 上轮 D1/D3/D4/D6 已关闭；**D2（P1）仍开放**（G0 自述 r39 改动对 03/04 等价、不能解释其纯白；02 未定位；无 after 截图）；**本轮新增 D8（P2）**：legacy mipSizes 容忍规则接受了 byteCount > mipBytes 的 mip，新 Lock2 会按 byteCount 读取。另 2 条 P3 观察，不阻断。
- 基线：r38；分支 `CoA64`；HEAD `6d758e88`；改动未提交（QA 不提交）。
- 环境：Windows + vcvars64；无 GPU 实机客户端（实机项一律待人工，见 §8，环境限制非交付缺陷）；QA 脚本目录 `logs/teamflow/tf-my12yctl-f2ixa3/scripts/`。
- 与上轮差异：本轮未改源码/未改 QA 门禁；dev 仅重写 `G0-ASSET-EVIDENCE.md`（§5 关键更正 + §6 计数对账 + 4 张 before 截图）。QA 新增 2 个探针（见 §4）。

## 1. 本轮交付与构建产物

改动：`Engine/Source/BLPFile/BlpMipLayout.h/.cpp`（新增）、`blp.cpp`、`Services/Texture.cpp`、`Services/Texture.h`、`Services/TextureBlob.cpp`、`Tools/comment_budget.json`、`CoA/Tests/BlpMipLayoutTest.cpp`、`Tools/__tests__/r39_texture_contract.test.mjs`、`G0-ASSET-EVIDENCE.md` + 4 张 before 截图。无资产/MPQ/M2/Lua 改动。

- 新 exe：`bin/Win/CoA64.exe`，20,674,048 B，mtime 2026-12-24 14:14:10，SHA256 `A1718FCF2F60D3FE5266D625D667E26E160C939F707EAF3000F6043E8431A011`（≠基线；本轮重构建为 no work to do，指纹未变）
- 对照基线：`4891033F496FF6ED16E23F72A7C271A42A26AF6591ADE26BD7EE6A40E4BD85FA`
- 部署件 `D:/Game/ascension-live - 副本/CoA64.exe`：SHA256 仍为基线，20,668,928 B，mtime 12:38:45，未被覆盖。

## 2. 上轮缺陷复验对比（仅对比，不是本轮开放缺陷）

| 编号 | round-2 级 | 本轮状态 | 复验命令 | 复验结果 |
| --- | --- | --- | --- | --- |
| D1 真实 BLP 3/3 UNRESOLVED | P1 | **已关闭**（但见 D8） | `python logs/teamflow/tf-my12yctl-f2ixa3/scripts/qa_r39_real_asset_probe.py --require-ok` | exit 0，`UNRESOLVED=0/3`（10 级全 ok） |
| D2 G0 证据未闭合 | P1 | **仍开放** | `node logs/teamflow/tf-my12yctl-f2ixa3/scripts/qa_r39_evidence_gate.mjs` | exit 1，`failures=2`（上一轮 5）：02 无 .blp 名；无 after 截图。03/04 已命名资产；G0 §5 自述新旧等价 |
| D3 comment_budget 松弛 | P2 | **已关闭** | `node Tools/comment_budget.mjs` | exit 0，`OK, 344 grandfathered files`；node 全量余 3 项为既有基线（SpellBookFrame:785、r22、r24） |
| D4 手写 extern + 死代码 | P3 | **已关闭** | `node logs/teamflow/tf-my12yctl-f2ixa3/scripts/qa_r39_interface_check.mjs` | exit 0，16/16；`TextureGetTextureFormats` 0 处 |
| D5 文件级越界未校验 | P3 | 仍开放（P3 观察） | - | `Open` 不把文件长度传给 `Source`，`m_mipOffsets` 无 `offset+byteCount<=fileSize` 校验（HEAD 既有） |
| D6 G0 计数差 7 条 | P3 | **已关闭** | 读 G0 §6 | 已改为 217,015 = 217,005 一致 + 10 条；10 条 QA 已逐条复测 ok（3 默认 + 7 追加） |
| D7 TextureBlob 无夹具 | P3 | 仍开放（P3 观察） | - | 唯一 .blob 为 MBVR 碰撞数据；该路径仅静态+编译验证 |

## 3. 已执行检查与结果（本轮，一条命令一项检查）

| 编号 | 检查 | 命令 | 退出码 | 结果 |
| --- | --- | --- | --- | --- |
| B1 | 构建 CoATests / Wow | `vcvars64 && cmake --build out/build/x64-Release --target CoATests`；同法 `--target Wow` | 0 / 0 | PASS（CoATests no work to do；Wow 链接完成） |
| T1 | `CoATests BlpMipLayout` | `out/build/x64-Release/bin/CoATests.exe BlpMipLayout` | 0 | PASS，16 tests / 0 failed（含 legacy mipSizes 回归） |
| T2 | `CoATests Blp` | `out/build/x64-Release/bin/CoATests.exe Blp` | 0 | PASS，20 tests / 0 failed |
| T3 | `CoATests` 全量 | `out/build/x64-Release/bin/CoATests.exe` | 1 | BASELINE，1165 tests / 4 既有失败（DxvkTest.cpp:92、HotPatchTest.cpp:216、RealmDataTest.cpp:27、StreamlineTest.cpp:111） |
| T4 | r39 源码契约（修复后） | `node --test Tools/__tests__/r39_texture_contract.test.mjs` | 0 | PASS，8/8 |
| T5 | 旧树红基线 | `$env:R39_SOURCE_REV='HEAD'; node --test Tools/__tests__/r39_texture_contract.test.mjs` | 1 | 预期红，2 pass / 6 fail |
| T6 | 全量 node 测试 | `node --test "Tools/__tests__/*.test.mjs"` | 1 | 126 tests / 123 pass / 3 fail：comment_budget_diff（仅 `SpellBookFrame.cpp:785 3-line run`）、r22 白名单、r24 白名单，均既有 |
| T7 | 注释预算 | `node Tools/comment_budget.mjs` | 0 | PASS |
| T8 | diff/仓库卫生 | `git diff --check`；`git status --porcelain` | 0 | PASS：5 M + 4 新增源码/测试 + 2 任务夹；`logs/` 被 `.gitignore:34` 忽略；无 out/bin/.log 入版本控制面 |
| T9 | 真实资产 resolver（默认 3 条） | `python .../qa_r39_real_asset_probe.py --require-ok` | 0 | PASS，0/3 |
| T9b | 真实资产 resolver（03/04 的 4 条） | 同脚本 + 4 路径 | 0 | PASS，`UNRESOLVED=0/4`，每级 status=ok（pref 1→storage DXT3，pref 7→storage DXT5） |
| T10 | 证据闭合门禁 | `node .../qa_r39_evidence_gate.mjs` | 1 | FAIL，`failures=2`；G0 无待定标记、before 4 张、03/04 有 .blp、after 0 张、02 无 .blp |
| T11 | dev 交付自检 | `node .../check-r39-texture.mjs` | 0 | GATE PASS（PASS=9 / BASELINE=2 / EXPECTED-RED=1）；仅离线项，不含 D2 判定 |
| T12 | 跨模块接口静态核对 | `node .../qa_r39_interface_check.mjs` | 0 | PASS，16/16 |
| T13 | **NEW** legacy 规则边界全量扫描 | `python .../qa_r39_legacy_bounds_scan.py` | 1 | **FAIL：271 mip 被接受且 byteCount>mipBytes**；equal 689,231 / underread 22 / overread 271；overread 均未越过文件尾（buffer 内），其中 3 条发生在链尾 mip（两张 pandaren + hair_08） |
| T14 | **NEW** 03/04 旧/新格式决策等价探针 | `python .../qa_r39_old_new_equiv_probe.py` | 0 | 4/4 SAME：old pixels/opaque == new storage/hasAlpha（DXT3/DXT5，opaque=false）→ r39 改动对 03/04 无行为差异 |

## 4. 本轮新覆盖（上轮未覆盖面）与发现

1. **legacy 容忍规则的字节边界（新面，上轮只测了「能解析」）**：`ResolveBlpMipLayout` 在 `mipBytes == w*h` 或 `2*w*h` 且 pref 与 alpha 相容时，按几何取 byteCount，未校验它 ≤ mipBytes。全量 patch*.mpq 扫描：**271** 个 mip 出现 `byteCount > mipBytes`（多为 1x8/8x2 的 1x1/1x8 尾部 mip，声明 16B，几何 32B；两张 pandaren 的 mip8 与 hair_08 的 mip9 声明 1B、byteCount 16/8）。新 `Lock2` 压缩路径改为 `memcpy(data, image, layout.byteCount)`，会读出该 mip 的声明切片（当前 271 例都落在文件 buffer/padding 内，无一越过 EOF）。示例：`interface\worldmap\alteracvalley\dunbaldar2.blp` mip5(1x8) off 12068 size 16 → byteCount 32；`character\pandaren\female\pandarenfemale_3257583.blp` mip8(1x1) 48,884 size 1 → byteCount 16。如把这类文件截到最后一个 mip 的声明长度（少 8–15 字节），resolver 仍返回 OK → 存在潜在越界读。
2. **03/04 根因是否由本次改动解释（新面）**：G0 §5 的「旧/新对 03/04 等价」经探针复核成立（T14，4/4）。`felbatmountforsaken_*_red.blp` pref 1 → DXT3、`gnomebot2_rusty.blp` pref 7 → DXT5，alphaSize=8 → opaque=false，新旧一致；4 个资产均在 patch-CF/CG，解码为正常彩色（旧 G0 已出图）。故 **r39 代码改动不能解释 03/04 的纯白**，只有 hair_08 属真实 pref/载荷不匹配（D1 范围），且与 02 的因果仍无日志/入口证据。
3. 02 仍未定位：G0 排除 tokyodance；14:19 客户端日志（基线 exe）与截图时刻不符；无 UI 文本、无对应 .blp 名。

## 5. 架构核对（轻量）

- 蓝图落地：`BlpMipLayout.h/.cpp` 纯函数单一 resolver；`blp.cpp` Lock/Lock2/LockChain2 三处消费；`Texture.cpp` `TextureCheckBlpLayouts` 逐 mip + `TextureChooseBlpFormats` 仅由 `layout.storage/hasAlpha` 选格式；`TextureBlob.cpp` 亦已接入（`Texture.h:172` 公开声明）。
- 无第二份 preferredFormat 选格式（grep + T12）；无资产名特例；`BlpMipLayout.cpp:87-91` legacy 规则按几何与 pref/alpha 相容性分支（见 D8：需补 byteCount≤mipBytes 的判定）。
- 接口：蓝图 5 参 `ResolveBlpMipLayout`、`BlpLayoutStatusName`、`TextureSelectBlpUploadFormats(layout, PIXEL_FORMAT&, EGxTexFormat&)` 声明/定义/调用形状一致（T12 16/16），Build 链接通过。
- 结论：无 P1 架构/接口问题；D8 是蓝图「mip 字节数校验」在 legacy 分支的漏洞。

## 6. 开放缺陷表（仅本轮仍 OPEN）

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| D2 | P1 | 验收证据 / 根因闭环 | 运行证据门禁读 G0 与任务夹；并对照 G0 §5、T14 | G0 四图逐一有 .blp 与已证根因，任务夹有修复后 after 截图，r39 改动能解释并消除对应现象 | 门禁 exit 1 failures=2：02 未命名 .blp；无 after 截图。G0 §5 + T14 自证 03/04 四张 BLP 的 pref 与载荷一致、新旧决策相同（DXT3/DXT5，opaque=false），r39 改动不能解释 03/04 纯白；02 入口/贴图名仍缺 | AC-1, AC-2, AC-3, AC-5 | `node logs/teamflow/tf-my12yctl-f2ixa3/scripts/qa_r39_evidence_gate.mjs` | exit 0，`EVIDENCE-GATE PASS failures=0` |
| D8 | P2 | BLP 布局/解码边界（legacy mipSizes） | 运行边界扫描；对照 `BlpMipLayout.cpp:87-91`、`blp.cpp` Lock2 压缩路径 memcpy(byteCount) | 被 resolver 接受的每个 mip 满足 layout.byteCount ≤ mipBytes；不足即 `BLP_LAYOUT_INCONSISTENT` | 271 个 mip 在 legacy 分支下 byteCount>mipBytes（如 dunbaldar2.blp mip5 1x8 声明 16B→32B；pandarenfemale_3257583.blp mip8 1x1 声明 1B→16B）；Lock2 按 byteCount 读出声明切片（271 例均在文件 buffer 内，未越 EOF；截短文件可达越界） | AC-2, AC-8, AC-7 | `python logs/teamflow/tf-my12yctl-f2ixa3/scripts/qa_r39_legacy_bounds_scan.py` | exit 0，`RESULT PASS no legacy byteCount>mipBytes` |
| D5 | P3 | 架构观察（既有，不阻断） | 读 `blp.cpp` Open/Source 与 Lock2 | 头声明长度与真实文件长度不符时不得越界 | Open 未把文件长度传给 Source；m_mipOffsets 无 offset+byteCount<=fileSize 校验（HEAD 既有） | AC-2, AC-6 | - | - |
| D7 | P3 | 验证覆盖面 | 在 listfile 中找 CTextureBlob 夹具 | 新增 resolver 接入的 blob 路径有可运行夹具 | 唯一 .blob 为 world\model.blob（MBVR 碰撞）；该路径仅静态/编译 | AC-12 | - | - |

## 7. AC 核对

| AC | 状态 | 依据 |
| --- | --- | --- |
| AC-1 四图逐一证据化定性 | FAIL | D2：02 无 .blp/入口；03/04 已命名且内容正常但旧/新等价，纯白根因未定 |
| AC-2 根因可证伪 | FAIL | D2 + D8：只有 hair_08 属真实 pref/载荷不匹配；03/04 无因果、无 after/revert；legacy 已接受不足字节 mip |
| AC-3 两个收藏预览恢复 | 未具备 | 无 after 截图；改动对 03/04 等价（T14） |
| AC-4 幽灵坐骑定性 | 待人工 | G0 倾向设计性发光；见 §8 第 3 步 |
| AC-5 白方块粒子恢复 | 未具备 | 02 贴图/入口未定位；无 after |
| AC-6 通用路径非资产特例 | PASS | 单一 resolver；T4 契约；T12 接口 16/16 |
| AC-7 零回归（≥5 样本/无崩溃/帧率） | 待人工 | 无 GPU 客户端；见 §8 |
| AC-8 离线先红后绿 | 部分 | T1/T2/T4/T5/T7 全绿；T6 余 3 项既有；D8 暴露 legacy 截断边界单测缺失 |
| AC-9 Ninja Wow exit0 + 新指纹 | PASS | B1；exe SHA256 ≠ 基线且部署件未覆盖 |
| AC-10 ≤6 步人工清单 | PASS（待人工执行） | §8 |
| AC-11 范围与仓库卫生 | PASS | T8 |
| AC-12 记录可交接 | 部分 | D2/D7；ACCEPTANCE 待验收阶段 |

## 8. 人工补测清单（全部「待人工实机验证」；环境限制，非交付缺陷）

工具：新 exe `bin/Win/CoA64.exe`（SHA256 `A1718FCF…3A011`）；记录 `gx.log`、`Errors/` 与截图；每项标注「基线复现 / 修复后消失 / revert 重现」。

1. 用新 exe 启动客户端，核对 SHA256 为 `A1718FCF2F60D3FE5266D625D667E26E160C939F707EAF3000F6043E8431A011`，进角色；通过：正常进游戏、无崩溃。
2. 收藏（坐骑）预览「嗜血装甲恐蝠」、小伙伴预览「修理工 5000 型」；通过：颜色/细节正常、无纯白；留存 after 截图（文件名含 after-）。若仍纯白，抄下 `gx.log` 中相关 .blp / `BLP layout` 诊断（本轮等价性说明需查其他成因，如 `FillInSolidTexture` 白回落 / 预览贴图槽）。
3. 世界内看幽灵坐骑并对照普通坐骑；通过：深蓝紫高光/冰白装甲层次正常；若为设计性发光记「设计性」，不改 shader。
4. 到截图 02 的白方块粒子场景，抽样 ≥3 个同类粒子；通过：颜色与透明度正常、无白方块且未关特效；同时从 `gx.log` 抄下相关 .blp 名回填 G0。
5. 再抽样 ≥5 个普通坐骑/角色/法术（含 1 件世界地图/图标类 UI）作回归；通过：正常、无新增崩溃，帧率相对基线降幅 ≤10%。
6. 查 `gx.log`/`Errors` 无新增纹理加载错误（关注 `BLP layout` 诊断）；若有异常，用上一版基线 exe 复现并记 revert 重现。

## 9. 结论与回归契约

- **验收未就绪**：阻断项 D2（P1，四图根因/资产证据与 after 未闭合；G0 §5 自证 r39 对 03/04 无行为差异）；新增 D8（P2，legacy 规则接受 byteCount>mipBytes，271 个真实 mip）；D5/D7 为 P3 观察。
- 代码层仍由执行证据验证：3+7+4 条已知真实 BLP 全 ok；`BlpMipLayout` 16/16、`Blp` 20/20、contract 8/8（HEAD 红 2/6）、build exit0、comment_budget OK、接口 16/16、exe 指纹记录且未覆盖部署件。
- 回归契约（后续轮必跑）：`qa_r39_real_asset_probe.py --require-ok`、`qa_r39_evidence_gate.mjs`、`qa_r39_interface_check.mjs`、`qa_r39_payload_probe.py`、`qa_r39_legacy_bounds_scan.py`（新）、`qa_r39_old_new_equiv_probe.py`（新）、`check-r39-texture.mjs`、`node Tools/comment_budget.mjs`、`CoATests BlpMipLayout`/`Blp`、`node --test Tools/__tests__/r39_texture_contract.test.mjs`、`node --test "Tools/__tests__/*.test.mjs"`。
- D2 关闭后按 §8 完成实机取证再进入验收；D8 需在 resolver legacy 分支补 `byteCount <= mipBytes` 校验（或交 dev 确认）；D5/D7 建议另立任务。
