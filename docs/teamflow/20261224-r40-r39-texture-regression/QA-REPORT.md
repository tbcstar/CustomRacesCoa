# r40 · r39 贴图回归定因 — QA-REPORT

**结论：验收未就绪（FAIL）。** 3 个 P1 阻断：D1（r40 定因/修复未完成）、D2（沿用 r39 的 02 证据缺口）、D9（r39 全 mip 校验误拒 1,223 个真实 BLP2 资产 → 界面回退为 #00FF00）。D8 已闭合。

交付物：本报告 + `docs/teamflow/20261224-r40-r39-texture-regression/TECHNICAL.md`（r40 只交技术文档与 r40 契约测试，修复面源码 diff 为空）。AC 沿用 r39（AC-1..AC-12），r40 未新增。

## 1. 范围与环境
- 分支 CoA64，HEAD `6d758e88`。工作树仅 r39 的 6 个已改文件：`Engine/Source/BLPFile/blp.cpp`(+276 行 diff)、`Engine/Source/Services/Texture.cpp`(261)、`Texture.h`(3)、`TextureBlob.cpp`(24)、`Tools/comment_budget.json`(2)、`docs/teamflow/memory.md`(2)；另 6 个 r39 未跟踪文件。
- r40 修复面（M2Model/CollectionFit/CharacterComponent/RetailRace/ItemCollectionsClient/DressUpModelFrame/CharacterSelectionDisplay/Unit_C/ConsoleVar）`git diff HEAD` 全为空。
- 构建：`bin/Win/CoA64.exe` 20,674,048 B，mtime 12-24 16:03:33，SHA256 `83B43CF6F43BD2006C9CB95B37CC747E4FC5DF5A95987A18950ED23C36FF1F81`；`CoATests.exe` SHA256 `2227E5B6…BFD4D`；部署件 `4891033F…85FA` 未覆盖。
- 环境：Windows / pwsh，UTF-8；客户端实机操作受 sandbox 限制（无法 CUA），实机证据沿用 dev 的 Win32 截图，本轮以脚本化资产/像素/契约检查为主；每条命令一个检查。

## 2. 用例与结果（命令单列、均本轮实跑）

| 编号 | 用例 | 命令 | 退出码 / 断言 | 结果 |
|---|---|---|---|---|
| C1 | r39 纹理契约 | `node --test Tools/__tests__/r39_texture_contract.test.mjs` | 0；9/9 pass | PASS |
| C2 | r40 回归契约 | `node --test Tools/__tests__/r40_texture_regression.test.mjs` | 0；5/5 pass | PASS |
| C3 | BlpMipLayout 单测（含 D8 新用例） | `out/build/x64-Release/bin/CoATests.exe BlpMipLayout` | 0；17 tests / 0 failed | PASS |
| C4 | Blp 单测 | `out/build/x64-Release/bin/CoATests.exe Blp` | 0；21 tests / 0 failed | PASS |
| C5 | 注释预算 | `node Tools/comment_budget.mjs` | 0；OK, 344 grandfathered files | PASS |
| C6 | 空白/冲突 | `git diff --check` | 0；无输出 | PASS |
| C7 | 蓝图接口核对 | `node C:/Users/yuan/.dsh/teamflow/ws-CustomRacesCoa-8a65672c/logs/tf-my12yctl-f2ixa3/scripts/qa_r39_interface_check.mjs` | 0；INTERFACE-CHECK PASS failures=0（16/16） | PASS |
| C8 | r40 验收闭环门 | `node logs/teamflow/tf-my18ualf-j8qc3y/scripts/qa_r40_acceptance_gate.mjs` | 1；failures=5 | FAIL → D1 |
| C9 | r39 证据门 | `node C:/Users/yuan/.dsh/teamflow/ws-CustomRacesCoa-8a65672c/logs/tf-my12yctl-f2ixa3/scripts/qa_r39_evidence_gate.mjs` | 1；failures=2 | FAIL → D2 |
| C10 | 绿 UI 像素比（after vs 4891） | `python logs/teamflow/tf-my18ualf-j8qc3y/scripts/qa_r40_green_ui.py` | 1；green_ratio 0.0003 → 0.0369 | FAIL → D9 |
| C11 | 全量资产 resolver 门 | `python logs/teamflow/tf-my18ualf-j8qc3y/scripts/qa_r40_all_asset_layout_gate.py` | 1；scanned 1,716,820 mip cases / 217,015 BLP2 / rejected_assets 1,223 | FAIL → D9 |
| C12 | D8 resolver 级扫描 | `python logs/teamflow/tf-my18ualf-j8qc3y/scripts/qa_r39_legacy_bounds_scan_after.py` | 0；accepted_overread=0、rejected=271、accepted_safe=689253 | PASS（D8 闭合）|
| C13 | r39 old/new 等价探针 | `python C:/Users/yuan/.dsh/teamflow/ws-CustomRacesCoa-8a65672c/logs/tf-my12yctl-f2ixa3/scripts/qa_r39_old_new_equiv_probe.py` | 0；EQUIV PASS（仅 4 资产） | PASS（覆盖不足）|
| C14 | D8 修复点静态核对 | grep `FinishDxtLayout` / `TextureCheckBlpLayouts` / `mipSizes[i]` | `BlpMipLayout.cpp:26-39` 在写 out 前比对 mipBytes；HEAD `blp.cpp` `LockChain2` 以 `m_mipSizes[i]` 为循环条件 | 见 §4 |
| C15 | 仓库卫生 | `git status --porcelain`；`git check-ignore logs out bin` | 仅预期 12 处；logs/out/bin 已忽略 | PASS |

## 3. 缺陷表

| 编号 | 严重级 | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
|---|---|---|---|---|---|---|---|---|
| D1 | P1 | r40 定因/修复 | 读 `TECHNICAL.md` §1/§4/§8 后运行检测命令 | 根因 hunk 已定位且可证伪（revert→重现、恢复→消失）；HEAD 有最小通用修复与 after 截图 | 4891 基线也白（Case B）；只 revert M2Model::IsDrawable 纹理门（`M2Model.cpp:877-879`）重建仍白（T3 证伪）；未构建 897012d1 旧对照、未逐提交二分；修复面 diff 为空；验收门 5 项全 FAIL（TECHNICAL 自述「根因未定、未修复」） | AC-1、AC-2、AC-3、AC-5 | `node logs/teamflow/tf-my18ualf-j8qc3y/scripts/qa_r40_acceptance_gate.mjs` | exit 0，输出 `R40-ACCEPTANCE-GATE PASS failures=0` |
| D2 | P1 | 证据 · 02 白方块粒子 | 运行检测命令 | 02 有定名 .blp 与 after 截图，门禁 0 fail | failures=2：G0 未给 02 指定 .blp；任务夹无 after（修复后）截图 | AC-1、AC-5 | `node C:/Users/yuan/.dsh/teamflow/ws-CustomRacesCoa-8a65672c/logs/tf-my12yctl-f2ixa3/scripts/qa_r39_evidence_gate.mjs` | exit 0，`failures=0` |
| D9 | P1 | 架构 · BLP 布局/贴图装载 | 用 83B43C… exe 进收藏/角色选择界面（截图 `logs/…/probe/head-pet-white.png`），或运行检测命令 | 合法 BLP（hasMips=1，实际存储 mip 少于 CalcLevelCount、尾部 mipSizes=0）不被判致命；旧路径 `for (i=0; m_mipSizes[i]; i++)` 不读零长度 mip | `Texture.cpp:655` 循环到 `m_numLevels=CalcLevelCount`，`m_mipSizes[mip]==0` 使 ResolveBlpMipLayout 返回 INCONSISTENT → `PumpBlpTextureAsync:1785 return 0` → `AsyncTextureSuccessCallback:1863 FillInSolidTexture(0xFF00FF00)`。1,223 个资产被整张拒绝：character 413（orc `skinextra00_*` 等）、world 385、interface 297（worldmap 282、glues 13 含 `interface\glues\models\ui_mainmenu_midnight\splashscreen_*`、addons 2）、dungeons 85、environments 29、spells 6、tileset 5 等；截图 green_ratio 0.0003→0.0369（4891 无绿） | AC-1、AC-2、AC-7、AC-11 | `python logs/teamflow/tf-my18ualf-j8qc3y/scripts/qa_r40_all_asset_layout_gate.py` | exit 0，输出 `RESULT PASS: every real patch BLP2 resolves`；辅 `python logs/teamflow/tf-my18ualf-j8qc3y/scripts/qa_r40_green_ui.py` → exit 0 `RESULT PASS` |
| D10 | P3 | 文档/验证口径 | 运行 `python C:/Users/yuan/.dsh/teamflow/ws-CustomRacesCoa-8a65672c/logs/tf-my12yctl-f2ixa3/scripts/qa_r39_legacy_bounds_scan.py` | 契约/报告口径一致（明确静态资产扫描不因源码修复变绿） | exit 1 overread=271（资产未改）；TECH-CHANGE §7 仍写该命令「须 PASS」，TECHNICAL §9 改口为 resolver 层成立，两处不一致 | AC-8、AC-12 | - | - |

## 4. 架构与接口一致性核对
- 蓝图（r39 单一 resolver）成立：`BlpMipLayout.cpp:26-39` 的 `FinishDxtLayout` 是唯一 DXT 字节数（含 mipBytes 上限）校验点，PAL/DXT/BC5/legacy 全部经它；`blp.cpp`/`Lock2` 无第二套边界判断；`TextureChooseBlpFormats` 是唯一上传格式来源，`TextureSelectBlpUploadFormats` 仅包装。C7 校验 16 个跨模块符号真实存在、调用点签名一致；C3/C4 编译链接并执行通过。
- r40 未改任何源码，跨模块调用集合无变化；无新增重复实现、无该抽取而未抽取的抽象。
- 架构问题 1 条 = D9：r39 的「逐 mip 必须 OK」对尾部 `mipSizes==0` 的合法 BLP 没有退化路径，整张纹理被判失败并被绿色实心纹理替换。
- 回归范围提示：C13 的 old/new 等价探针只覆盖 03/04 的 4 个资产，未覆盖这 1,223 个资产，故其「无新回归」结论不成立。

## 5. AC 核对
| AC | 结果 | 说明 |
|---|---|---|
| AC-1 四现象逐一证据化定性 | FAIL | 02 无定名 .blp/after；03/04 根因未定 |
| AC-2 根因可证伪 | FAIL | T3 已证伪且未找到新根因；D9 为独立新发现 |
| AC-3 两收藏预览恢复 | FAIL | 仍白（`head-pet-white.png`） |
| AC-4 幽灵坐骑定性 | 未验证 | 需要实机，本轮无新增证据 |
| AC-5 白方块粒子恢复且不关特效 | FAIL | 02 未复现/未取证 |
| AC-6 通用路径修复、非资产特例 | PASS | 新代码无资产名特例（C7） |
| AC-7 零回归 | FAIL | D9 新增 1,223 资产被拒 + 绿色 UI 回归；未做 ≥5 样本 |
| AC-8 可证伪离线测试先红后绿 | 部分 | r40 测试 5/5 只钉证据/未回退；无修复红→绿 |
| AC-9 构建 exit0、新 exe 指纹≠基线 | PASS | 83B43C… ≠ 4891（但 exe 只含 r39，不含 r40 修复） |
| AC-10 ≤6 步人工清单 | 部分 | 见 §6，本报告补齐 |
| AC-11 范围与仓库卫生 | PASS | git status 仅预期文件；logs/out/bin ignored |
| AC-12 记录可交接 | 部分 | TECHNICAL 如实写「未修复」；QA 交接见本报告 |

## 6. 人工补测清单（环境限制，非交付缺陷）
1. 用 `83B43C…` exe 实机复查 03 嗜血装甲恐蝠 / 04 修理工 5000 型收藏预览：当前仍白；同时看收藏列表底/角色选择/加载条是否 #00FF00（D9）。工具：客户端 + 截图。
2. 02 白方块粒子：按 r39 QA 的场景实机截 before/after 并给 .blp 定名（r39 D2 未闭合）。
3. 若继续 Case B 路线：构建 `897012d1` 旧对照并实机对照（dev 未做）。
4. D9 修复后复验：收藏列表、角色选择名册、加载条恢复 4891 观感；worldmap 282 张与 413 张 character skin 抽检。
5. 修复后 ≥5 个场景零回归：无崩溃、帧率降幅 ≤10%。
6. 新 exe 启动≤6 步：备份部署件 → 替换 → 启动 → 进收藏/宠物预览并截图 → 退出 → 取 gx.log 并记录 exe SHA256。

## 7. 回归契约（verifyScripts）
- `node --test Tools/__tests__/r39_texture_contract.test.mjs`；`node --test Tools/__tests__/r40_texture_regression.test.mjs`
- `out/build/x64-Release/bin/CoATests.exe BlpMipLayout`；`out/build/x64-Release/bin/CoATests.exe Blp`；`node Tools/comment_budget.mjs`
- `node logs/teamflow/tf-my18ualf-j8qc3y/scripts/qa_r40_acceptance_gate.mjs`；`python logs/teamflow/tf-my18ualf-j8qc3y/scripts/qa_r40_green_ui.py`
- `python logs/teamflow/tf-my18ualf-j8qc3y/scripts/qa_r40_all_asset_layout_gate.py`；`python logs/teamflow/tf-my18ualf-j8qc3y/scripts/qa_r39_legacy_bounds_scan_after.py`
- 归档：`C:/Users/yuan/.dsh/teamflow/ws-CustomRacesCoa-8a65672c/logs/tf-my12yctl-f2ixa3/scripts/qa_r39_evidence_gate.mjs`、`qa_r39_interface_check.mjs`、`qa_r39_old_new_equiv_probe.py`、`qa_r39_legacy_bounds_scan.py`

## 8. 结论
验收未就绪。D8 闭合（BlpMipLayout 17/17、r39 契约 9/9；resolver 拒绝 271 个 legacy overread、接受侧 0 越界、689,253 个合法 legacy 未误伤，未发现 D8 误伤）。但 r40 没有完成定因闭环也没有源码修复（D1），r39 D2 仍开放（D2），且本轮全量扫描实证 r39 新校验误拒 1,223 个真实 BLP2 资产（含 413 张 character skin 与 13 张 glues 贴图），造成 #00FF00 UI 回退（D9，P1）。下一轮必须先在 r39 的 `TextureCheckBlpLayouts` / `m_numLevels` 口径上收敛（尾部零 mipSize 的合法多 mip 资产），再定 03/04。