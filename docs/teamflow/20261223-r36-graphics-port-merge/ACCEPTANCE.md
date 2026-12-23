# r36 验收报告 — upstream/graphics-port 合并 + 汉化盘点

> 需求原文：64 客户端拉取上游分支合并，有合并冲突，进行修复和必要的汉化翻译处理。
> 验收基线：分支 CoA64；HEAD `c26a7d98`（Merge `upstream/graphics-port`，双亲 `743eebe0` + `3ebf63b1`）；被并入分支 `3ebf63b1`；基线依赖 `docs/teamflow/20261222-r35-talent-inspect-uaf/TECH-CHANGE.md`。
> 验收角色：产品经理（验收负责人）。本报告为独立复核，不只采信 QA/DEV 结论。

## 1. 环境与依据

| 项 | 值 |
| --- | --- |
| 合并状态 | 无 `.git/MERGE_HEAD`；`git ls-files -u` = 0；提交 `c26a7d98` 双亲 `743eebe0` `3ebf63b1` |
| 工作树 | 仅 `?? docs/teamflow/20261223-r36-graphics-port-merge/QA-REPORT.md`（合并后产物；本报告写入后同列），无源码未提交改动 |
| 构建件 | `bin/Win/CoA64.exe` 20666368 B，mtime `2026-12-23 08:28:37`（晚于提交 `08:25:08`），SHA256 `F66A0904100A6C6AF050A469D2CCCAE3743DE4E06CC8CDA1ADC8EFEB0606A2B3`；验收期增量构建后指纹不变 |
| 工具链 | MSVC 14.52.37025 x64；cmake/ninja `out/build/x64-Release`；Node `node --test`；Python `Tools/coa/tests` |
| 依据缺口 | 任务夹缺 `PRD.md`（仅 `meta.json`/`TECH-CHANGE.md`/`LOCALIZE-LIST.md`/`scripts/`）。验收按「需求原文 + TECH-CHANGE §2 裁决表/§5 验证计划 + QA-REPORT」重建 AC 集并逐项核对；该缺口记为观察 O1，不影响本轮功能裁决。 |
| 环境限制 | 真实浏览器/实机画面不可用（本模型无图像输入）；画面观感与实机稳定性一律转「待人工实机验证」，不冒充已验。 |

## 2. 逐项验收（判据 → 独立实测）

| AC | 验收标准 | 独立复核证据 | 结论 |
| --- | --- | --- | --- |
| AC-1 | 保留双 parent 合并结构、无未合并项 | `git log -1 --format=%p` → `743eebe0 3ebf63b1`；`MERGE_HEAD` 无；未合并 0 | ✅ |
| AC-2 | 8 文件 11 处冲突裁决完成，冲突标记 0，补丁卫生 | `node docs/teamflow/20261223-r36-graphics-port-merge/scripts/check-r36-merge.mjs` → 14 passed / 0 failed；`git diff --check` exit 0；全树 `<<<<<<<`/`>>>>>>>` 0 命中（9 文件扫描） | ✅ |
| AC-3 | 收藏件落位唯一裁决点在 M2Model draw-time；RetailRace 只留 7/8/9/10 Socket 吸附 | `M2Model.cpp` 22 处 `CollectionFit::`；`RetailRace.cpp:1201` 明确 `id != 7 && id != 8 && id != 9 && id != 10` 跳过，:1206 仅无 socket 时 Detach；75 行手工移除块已删；`IsLegCollectionPiece` 全仓仅剩定义、零调用 | ✅ |
| AC-4 | 上游血统表/决策层原样接收，不重排 | `git diff --name-only 3ebf63b1 HEAD -- CollectionFit.h + 4 个 .inc` 为空；执行级探针 `qa-r36-collectionfit-probe.exe` → `47 checks, 0 failed`（QA 已证探针可红） | ✅ |
| AC-5 | 组件校验补齐双校验（RawIndexValid 超集） | `CharacterComponent.cpp:1827/:1870/:1922` 三处均为 `ComponentValidateBase(...) || !ComponentRawIndexValid(...)` | ✅ |
| AC-6 | r32 显示策略保契约；upstream 第二份兜底不叠加 | `ConsoleDetect.cpp:170` `PickFallbackRecord` 定义、`:415` 唯一使用；upstream `{1,168,169,170}` 循环未复现；`r32_display_fallback_contract.test.mjs` 11/11 + `CoATests DisplayFallback` 9/9 | ✅ |
| AC-7 | 预览缩放接住 2 参签名，双胞胎 Kul Tiran 保 0.8 | `CharacterSelectionDisplay.cpp:512` 单行混合解 `brotherKulTiran ? KulTiranPreviewScale() : RetailRacePreviewScale(race, sex)`；`kKulTiranRace`/`kKulTiranTwinRace` 仅存于该文件局部域 | ✅ |
| AC-8 | CoA 三文件：中文注释取 ours、VanityCollection 登录首帧守卫取 theirs | 合并契约门禁 4 项 PASS；`VanityCollection.cpp:761 if (previous.empty())` 守卫在位；声音重启 500 ms 防抖保留（`ClientDbcPatchClient.cpp`） | ✅ |
| AC-9 | 注释预算/门禁归零 | `node Tools/comment_budget.mjs` → `OK, 344 grandfathered files`，exit 0；`CharacterCreation_Scripts.cpp` 超限注释已压至 ≤2 行（门禁 PASS）；`comment_budget_diff` 4/4（负控 `COMMENT_DIFF_BASE=743eebe0` 仍 exit 1） | ✅ |
| AC-10 | 构建 exit 0，产物可追溯，不覆盖部署件 | `cmake --build out/build/x64-Release --target Wow` exit 0；exe 指纹见 §1；部署目录 `D:\Game\ascension-live-64` 未动 | ✅ |
| AC-11 | 回归测试无新增红 | CoATests `1141 tests, 4 failed`：`Dxvk_UnusableVulkanSkipsTheLoadAndLeavesHdOff`、`HotPatch_CapabilityAfterWorldEntry`、`RealmData_BuildInfoDefault12340`、`Streamline_LoadsTheInterposerBesideDxvkAndWaitsForTheDevice`——四者源文件均不在合并面 40 文件内，属既有环境红；node 112 tests / 110 pass（2 红为 r22/r24 历史 BASE 硬编码白名单）；python 83 tests OK exit 0；r35 5/5；r32 行为面 11/11 + 9/9 | ✅ |
| AC-12 | 汉化处理 | `LOCALIZE-LIST.md` 37/37 校验通过、行号已随删块校正（`RetailRace.cpp:1248` 等）；但新增 4 条界面文案仍英文（`Hair Style` `CreatureAppearance.h:458`、`Glow Color` `:462`、`Satyr`/`Murloc` `EsteriaAppearance.cpp:1561/:1563`），本轮**未翻译、未动 MPQ/DBC**，`git diff` 无新增中文界面串 | ⚠️ 仅完成盘点 |
| AC-13 | 范围受控、无副作用落盘 | 合并净差 40 文件 / +3055 −178；`.mpq/.m2/.blp/.dbc/.xml/.lua/.toc` 变更 0；无新依赖、无 shader 改动 | ✅ |
| AC-14 | 架构一致性（M3 质量门） | 决策层 header-only 纯函数、5 张表原样、装配层单点收口、无第二份落位实现；`RetailRace` 手工 Detach 判定路径已删，仅留 Socket 吸附；未发现重复实现/适配漂移 | ✅ |
| AC-15 | 实机项 | Kul Tiran 收藏件由「隐藏」改「骨架吸附」后无漂浮、双胞胎预览 0.8 不被裁切、登录/副本无新崩溃 | ⏳ 待人工实机 |

## 3. 架构一致性结论（M3）

实现与架构蓝图一致：`CollectionFit.h` 仍是 header-only、不持有模型状态、不 include Model2 头（探针在 Model2 之外可独立编译运行）；4 张血统表与 upstream `3ebf63b1` 逐字相同（禁改约束被遵守）；收藏件裁决只存在于 `M2Model` draw-time，组件层只做校验与 7/8/9/10 Socket；显示兜底只保留 `PickFallbackRecord` 一份；预览缩放未新增第三条分支。未发现「应抽未抽/重复实现/结构破坏」，无需架构返工。

## 4. 条件、遗留与观察

- **条件 C1（唯一需决策项，汉化）**：本轮只交付英文化清单，未做翻译/打包。若要落地中文：由用户先确认 4 条新增界面文案及 ChrRaces 种族名的中文名，再开 MPQ 单落位（`LOCALIZE-LIST.md` §5 已写明：Murloc 男性 `Hair Style` 实为 `whim_armor` 头件、`Glow Color` 仅 Satyr，盲译会串槽）。若用户接受「只登记清单、翻译另开单」，则 C1 关闭，本交付即为完整通过。
- **待人工实机（不阻塞代码验收）**：①Kul Tiran 收藏件吸附后无漂浮/穿插；②双胞胎 Kul Tiran 预览仍 0.8（未放大裁切）；③登录、进副本无新崩溃（延续 r35 回归）。
- **观察 O1**：任务夹缺 `PRD.md`（tech 阶段已记录）。本轮按需求原文 + TECH-CHANGE 重建 AC 集验收；建议后续产物夹补齐 PRD，避免验收口径依赖上下文。
- **观察 O2（存量，非本轮引入）**：`WoW/Source/Ui/BodyShapeScripts.h:151` 的 `static_cast<int32_t>(lua_tonumber(L, 1))` 属同类 x64 转换隐患，但文件在合并面之外且门禁只扫 `.cpp/.c`；建议单开需求（扩门禁或注明豁免）。
- **观察 O3**：`LOCALIZE-LIST.md` §3 的净差文件计数（39 文件 / 1 `.mjs`）与现 HEAD 实测（40 文件 / 2 `.mjs`）差一——收尾 amend 把 `comment_budget_diff.test.mjs` 加入提交所致；清单主体与行号不受影响，建议下次同步。
- **观察 O4**：验收独立复核未重跑 r26/r29/r30/r31 单跑门禁，采信 QA-REPORT §3 C15 的单跑结果（行为面全绿、allow-face 为历史 BASE 限制）；本轮独立复跑覆盖合并契约、CollectionFit 探针、构建、CoATests、node/python、r32、r35。

## 5. 结论

合并冲突修复与架构收口全部通过：冲突标记 0、双 parent 合并保留、决策层单一且原样、构建 exit 0、回归无新增红、门禁 14/14。唯一未完全达成的是需求原文中的「汉化翻译处理」——本轮只产出英文化清单（37/37 校验），翻译与 MPQ 打包待用户确认中文名后另开单。故结论为**有条件通过**：条件 C1 关闭（用户确认译名并完成翻译，或明示接受只登记）后即为完整通过；实机三项待人工确认。

验收结论：⚠️ 有条件通过