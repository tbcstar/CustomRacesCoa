# r39 · 最终验收报告（ACCEPTANCE）

- 阶段：验收（product manager / acceptance lead）；基线依赖 r38；分支 `CoA64`；HEAD `6d758e88`。
- **运行状态**：QA 修复轮次达上限后，本轮以 known-issues acceptance 模式收口；要求已标记 needs-human，本交付不提交、不合并。
- 验收方式：不重跑 QA 全套；本轮自验 D2/D8 门禁、exe 指纹、部署件与仓库卫生；其余测试与接口证据明确标注为引用 `QA-REPORT.md`。

## 1. 验收结论摘要

当前交付对「四图逐项定性、根因可证伪、03/04 预览恢复、02 白块粒子恢复」未闭环：核心修复（BlpMipLayout 单一解析器）已落地且编译通过，但 r39 改动对 03/04 的 4 张贴图新旧判定等价、不能解释其纯白；02 未定位到贴图/入口；无修复后实机截图。另有 P2 边界缺陷（legacy 规则接受 byteCount>mipBytes）。

## 2. 逐条验收标准检查表（AC-1..AC-12）

| AC | 判定 | 证据与说明 |
| --- | --- | --- |
| AC-1 四现象逐一证据化定性 | ❌ 未满足 | 03/04 资产链已命名（G0 §2/§3），01 倾向设计性发光但未定；02 无 .blp/入口（G0 §4）。本轮复跑证据门禁 exit 1：`02 no .blp` 失败 |
| AC-2 根因可证伪（红/绿/revert） | ❌ 未满足 | G0 §5 自述旧/新对 03/04 等价（QA T14 复核 4/4 SAME）；仅 `hair_08` 等 10 条属 BLP 不一致。无 after/revert 实机证据。D8 暴露 legacy 截断边界 |
| AC-3 两个收藏预览恢复 | ❌ 未满足 | 无 after 截图；r39 改动能解释 03/04 的因果链未建立（QA T14） |
| AC-4 幽灵坐骑定性并处置 | ⏳ 待人工 | G0 倾向设计性发光（半透明蓝紫、不发白）；未取得 DBC/模型级设计意图反证；待实机复核（QA-REPORT §8 第 3 步） |
| AC-5 白色方块粒子恢复 | ❌ 未满足 | 02 贴图与入口未定位（G0 §4；已排除 tokyodance），无修复后截图 |
| AC-6 通用路径、无资产特例 | ✅ 通过（引用 QA） | 蓝图落地：`BlpMipLayout.h/.cpp` 单一 resolver，`blp.cpp` 三处与 `Texture.cpp` 同源消费；QA T4 契约 8/8、T12 接口 16/16、无资产名特例 |
| AC-7 零回归（≥5 样本/帧率/无崩溃） | ⏳ 待人工 | 无 GPU 实机；见 QA-REPORT §8 第 5–6 步；离线未发现新增失败（4 项为既有） |
| AC-8 可证伪离线测试 | ⚠️ 部分 | 引用 QA：BlpMipLayout 16/16、Blp 20/20、contract 8/8（HEAD 红 2/6）、comment_budget OK；D8 所示的 legacy 截断边界未被单测覆盖；全量 node 123/126、CoATests 1165/4 既有失败 |
| AC-9 构建与指纹 | ✅ 通过 | 本轮自验：`bin/Win/CoA64.exe` 20,674,048 B，mtime 2026-12-24 14:14:10，SHA256 `A1718FCF2F60D3FE5266D625D667E26E160C939F707EAF3000F6043E8431A011` ≠ 基线 `4891033F…85FA`；部署件哈希仍为基线，未被覆盖；构建 exit0 引用 QA B1 |
| AC-10 ≤6 步人工实机清单 | ✅ 通过（清单存在，执行待人工） | QA-REPORT §8 六步覆盖：启动指纹→两收藏预览→幽灵坐骑→粒子场景→≥5 样本回归→gx.log/Errors；全部标注待人工 |
| AC-11 范围与仓库卫生 | ✅ 通过 | 本轮自验 `git diff --check` 干净；改动仅 5 M + 4 新增源码/测试 + 2 任务夹，无资产/Lua/MPQ/M2/部署件改动，无构建产物入版本面；`logs/` 被 `.gitignore` 覆盖（引用 QA T8） |
| AC-12 记录可交接 | ⚠️ 部分 | PRD/TECHNICAL/QA-REPORT/G0/TEXTURE-CACHE-LIMIT 齐备；ACCEPTANCE 本轮补写；D7（TextureBlob 仅静态/编译验证）为 P3 观察 |

说明：引用 QA 的项来自 `QA-REPORT.md` 第 3 节（T1–T14、B1）；本轮未重复执行该套件。

## 3. 开放阻断缺陷（逐条列出）

| 编号 | 级别 | 模块 | 破坏什么 | 检查命令 |
| --- | --- | --- | --- | --- |
| D2 | P1 | 验收证据 / 根因闭环 | 02 无贴图名/入口；无 after 截图；G0 §5 自证 r39 对 03/04 无行为差异，无法解释/消除 03/04 纯白；违反 AC-1/2/3/5 | `node logs/teamflow/tf-my12yctl-f2ixa3/scripts/qa_r39_evidence_gate.mjs`（需 exit 0，`failures=0`；本轮实跑 exit 1，failures=2） |
| D8 | P2 | BLP 布局/解码边界（legacy mipSizes） | `BlpMipLayout.cpp:87-91` legacy 分支未校验 `byteCount ≤ mipBytes`，271 个真实 mip 接受 byteCount>mipBytes（3 条在链尾）；`Lock2` 按 byteCount memcpy 可读出声明切片，截短文件可越界；违反 AC-2/8/7 | `python logs/teamflow/tf-my12yctl-f2ixa3/scripts/qa_r39_legacy_bounds_scan.py`（需 exit 0，`RESULT PASS`；本轮实跑 exit 1，`overread=271`，`overread_past_eof_count 0`） |

P3 非阻断观察：D5 `Open` 未校验文件级长度（HEAD 既有）；D7 `TextureBlob.cpp` 路径仅有静态/编译验证，无夹具。

## 4. 架构一致性核对（M3）

- 蓝图落地：纯函数解析器 `Engine/Source/BLPFile/BlpMipLayout.h/.cpp`（枚举、`BlpMipLayout`、`ResolveBlpMipLayout`、`BlpLayoutStatusName`）已抽取；`blp.cpp` 的 Lock/Lock2/LockChain2 与 `Texture.cpp` 的逐 mip 校验、GX/PIXEL 格式选择统一消费布局结果；`Texture.h:172` 声明与 `TextureBlob.cpp` 接入存在。
- 未见第二份 preferredFormat 选格式或资产名特例（引用 QA T12 16/16；`TextureGetTextureFormats` 已无调用点）。
- 架构层面无「偏离蓝图 / 重复实现」阻断；唯一结构漏洞是 D8（legacy 分支缺 `byteCount ≤ mipBytes`），归为待修复项而非架构重做。

## 5. 给人工的决策请求（product-manager decision 不由本报告代替）

请人工在以下三项中择一：① 接受已知问题并仅作为离线交付（D2/D8 留待下轮）；② 打回继续修（补 02 定位与 03/04 根因、after/revert 实机、D8 的 `byteCount ≤ mipBytes` 校验）；③ 放弃/搁置本需求。本报告不代行该决定。

## 6. 待人工实机清单

直接采用 `QA-REPORT.md` §8 的 6 步（新 exe 指纹 `A1718FCF…3A011`；全部标注「待人工实机验证」），本轮无新增实机证据。

验收结论：❌ 不通过
