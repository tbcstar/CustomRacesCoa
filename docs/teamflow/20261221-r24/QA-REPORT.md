# r24 · 至高岭牛头人穿模（Body Shape 蒙皮）— QA-REPORT（第 3 轮 · 返工复验）

- 阶段：qa（2026-12-21，第 3 轮返工复验）；分支 `CoA64`；HEAD `aa446694`；任务夹 `docs/teamflow/20261221-r24/`。
- **结论：不通过（阻断验收）。** 本轮 dev 在 `Engine/Source/Model2/M2Model.cpp` 为 `boneFlags & 0x100`（`BindAxisScale`）加了「关节不动点」修正（+14 行），离线门禁全绿；但 QA 复算证明修正**锚点选错**（`at = joint * boneMatrix`，应为 `at = restPivot * boneMatrix`）：13/13 对 scaled parent-child 的关节仍错位 1.0009 m（female）/ 1.1107 m（male），>5× 边仍 187/188 条（R24-QA-05，P0）；契约测试又把错误锚点写死为通过条件（R24-QA-06，P2）。实机 AC 一律未验。

## 1. 范围与环境

- 被测交付（相对 `aa446694`）：`Engine/Source/Model2/M2Model.cpp`（+14 行）；新增 `Tools/__tests__/r24_body_shape_contract.test.mjs`（7 条）、`Tools/coa/audit_skin_binding.py`、`Tools/coa/tests/test_r24_skin_binding_audit.py`；修改 `Tools/__tests__/r22_sky_contract.test.mjs`（+14/-2，把 r24 允许面收入 r22 白名单）、`docs/teamflow/memory.md`；`docs/teamflow/20261221-r24/`（TECHNICAL.md、scripts/check-r24-contract.mjs 等）。`M2Shared.cpp` 相对基线 0 diff；滑杆表 / AutoMesh 系数 / cvar 无改动（契约测试 3/7 条）。
- 环境：Windows PowerShell；Node v22.18.0；Python 3.8.6；沙盒**不能启动游戏客户端**（实机项见 §5）。QA 未改任何产品源码。
- 夹具：`C:/Users/yuan/AppData/Local/Temp/highmountaintaurenfemale.m2`、`...male.m2`、`races-extras/assets/client_root/EsteriaAppearanceGeometry.bin`。
- 探针（均在 `logs/teamflow/tf-mxw539l0-89t1h1/scripts/`）：上轮 6 个（`qa_r24_rootcause_check.py`、`check-r24-skin-semantics.py`、`qa_r24_palette_index_probe.py`、`qa_r24_index_space_probe.py`、`qa_r24_delivery_gap_probe.py`、`qa_r24_techdoc_consistency_probe.py`）；本轮新增 `qa_r24_pivot_anchor_check.py`（缺陷检测命令）、`qa_r24_stale_anchor_claims_check.py`、`qa_r24_anchor_vs_fix_probe.py`、`qa_r24_joint_continuity_probe.py`、`qa_r24_gap_impact_probe.py`、`qa_r24_seam_vertices_probe.py`；另复跑 dev 的 `r24_pivot_fix_sim.py`。

## 2. 上轮缺陷复验与上轮探针复跑

| 编号 | 原级别（round-1/2） | 复验结论 | 本轮实测证据 |
|---|---|---|---|
| QA-01 | P0 | 仍关闭：`skin->m_bones[j]` 调色板局部映射在两处保留 | `qa_r24_palette_index_probe.py` exit 0：两处 source 断言 True/True；有效索引 `effective idx >= palette: 0 in 0 sections`（female 117,240 / male 164,116）；`boneCombos[...] == dataIndex` 0 bad |
| QA-02 | P1 | 仍关闭：错误根因结论已撤回，memory 与契约测试为正确调色板契约 | `qa_r24_rootcause_check.py` exit 0：`weighted influences 281356 \| ... mismatches 0`，RESULT: PASS |
| R24-QA-03 | P0 | **关闭，由 R24-QA-05 接续**：本轮已有产品改动（`qa_r24_delivery_gap_probe.py` exit 0，`product code changed vs aa446694: 1` = M2Model.cpp），根因给出可复算归属（BindAxisScale 缩放基准）；但修正本身不成立（见 §6） | `qa_r24_delivery_gap_probe.py` exit 0；`qa_r24_anchor_vs_fix_probe.py` engine→fixed：female 45.1×→9.7×、male 171.6×→31.2× |
| R24-QA-04 | P2 | 关闭：TECHNICAL 与 §0 修订一致 | `qa_r24_techdoc_consistency_probe.py` exit 0：`stale statements outside §1-§3: 0` |

**复跑全部上轮探针（逐条、原文数字，本轮实跑）**：

- `qa_r24_rootcause_check.py` → exit 0，`weighted influences 281356 \| ... mismatches 0`，RESULT: PASS。
- `check-r24-skin-semantics.py` → exit 0：female 117240 / 222 sections、male 164116 / 230 sections，`effective palette overflow 0 in 0 sections \| mapping mismatch 0`，RESULT: PASS。
- `qa_r24_palette_index_probe.py` → exit 0（source True/True；`effective idx >= palette: 0`；`boneCombos ... 0 bad`；raw data-global 计数为信息性）。
- `qa_r24_index_space_probe.py`（信息性，无退出判据）→ exit 0：old-code skin-byte slots within palette limit 51697 / 59613，outside 0。
- `qa_r24_delivery_gap_probe.py` → exit 0：`product code changed vs aa446694: 1` → `Engine/Source/Model2/M2Model.cpp`。
- `qa_r24_techdoc_consistency_probe.py` → exit 0：`stale statements ... 0`。
- `r24_pivot_fix_sim.py`（dev 探针）→ 复跑数字与 dev 宣称一致：female engine 45.1×/3221(>5×)/zmax 6.332 → fixed 9.7×/187/3.554；male 171.6×/3012/7.796 → 31.2×/188/4.960（rest pose L=I，12 项滑杆=1.0）。

**本轮门禁（逐条实跑）**：

| 门 | 命令 | 退出码 | 结果 |
|---|---|---|---|
| r24 一键门 | `node docs/teamflow/20261221-r24/scripts/check-r24-contract.mjs` | 0 | `r24 contract: 12 passed, 0 failed`；exe mtime 2026-12-21T00:44:55.563Z / 20,495,872 B / SHA256 `C2C7E619…129D`，部署件只读哈希未变 |
| r24 Node 契约 | `node --test Tools/__tests__/r24_body_shape_contract.test.mjs` | 0 | 7 pass / 0 fail；`R24_SOURCE_REV=aa446694` 下 exit 1（4 pass / 1 fail / 2 skip，`not ok 5 … bindAxisScale marker missing`），先红后绿成立 |
| r24 Python 单测 | `python -m unittest discover -s Tools/coa/tests -t Tools/coa -p "test_r24_*.py"` | 0 | Ran 17 tests OK；`r24 geometry skins=28 maxSkinByte=73` |
| 全量 Node 套件 | `node --test "Tools/__tests__/*.test.mjs"` | 0 | 61 pass / 0 fail |
| 注释棘轮 | `node Tools/comment_budget.mjs` | 0 | `comment_budget: OK, 349 grandfathered files` |
| 空白 | `git diff --check` | 0 | 干净 |
| 构建 | `cmd /c logs\teamflow\tf-mxw539l0-89t1h1\scripts\build-wow.bat` | 0 | 增量构建 exit 0，exe 未变 |
| 提交面卫生 | `git status --porcelain` | - | 仅 3 个已跟踪修改（M2Model.cpp、r22_sky_contract.test.mjs、memory.md）+ 3 个新测试/审计文件 + r24 任务夹；无 out/、node_modules/、__pycache__ 噪声 |

## 3. 用例结果

| 用例 | 结果 | 依据 |
|---|---|---|
| G1 门禁/契约/预算/diff/构建/提交面 | PASS | §2 门禁表 |
| F1 蒙皮索引语义（QA-01 回归） | PASS | 两处 source 映射保留；有效索引越界 0、`boneCombos` 失配 0（§2） |
| F2 根因归属可复算（AC-1） | **FAIL（P0，R24-QA-05）**：归属机制成立（engine→fixed 拉伸显著下降），但修正锚点错误 | `qa_r24_pivot_anchor_check.py` exit 1；`qa_r24_anchor_vs_fix_probe.py`：fixed jointGap 1.001/1.111 m，anchored 0.000 |
| F3 修正后关节连续性（AC-2 离线代理） | **FAIL（P0，R24-QA-05）** | 13/13 对 scaled parent-child 仍错位（female 最差 (8,16) 1.0009 m；male (28,38) 1.1107 m）；anchored 变体 13/13 gap 0，>5× 边 0/17、maxRatio 4.6×/15.0× |
| F4 技术记录/门禁与真相同步 | **FAIL（P2，R24-QA-06）** | 契约测试写死 `at = joint * boneMatrix;`；TECHNICAL §0.4 称「真实根因已定位并修复」并把残差归因 twist —— 但残差在 rest pose L=I、无 twist 的离线复算中已出现 |
| F5 未削减功能（滑杆表/AutoMesh/cvar/其它文件） | PASS | 契约测试 3/7 条：BodyShape 37 滑杆与 AutoMesh 系数未改；Model2 仅 M2Model.cpp 一处 |
| R1 实机 AC-2/3/4/5/7/8/9/10/12 | **BLOCKED** | 沙盒不能启动客户端，列 §5 人工补测清单 |

**AC 对照**：AC-1 部分（归属可复算，判据未闭合）；AC-2/3/4/5/7/9/10/12 待人工实机；AC-6 PASS；AC-8 离线仅证无关文件零 diff（其余种族实机未验）；AC-11 离线门禁全绿（build exit 0、contract 7/7、node 61/61、py 17、comment_budget OK、diff --check 干净），但契约测试固化了错误锚点（R24-QA-06）；AC-13 新构建路径/mtime/SHA256 已记录，部署件 `B95EA8C2…096F` 未覆盖。

## 4. 架构 / 接口一致性

- **蓝图符合性**：注入蓝图的 T1「删除 `skin->m_bones[j]` 覆盖」已在第 2 轮证伪（调色板**局部**索引才是引擎契约）；本轮保留该映射，属正确偏离，有 0 越界 / 0 失配证据。T2 已交付：`audit_skin_binding.py` 复用 `audit_cape_chains.parse_m2`（无第二套 M2 解析器），5 个公开函数签名与蓝图一致，`--self-test` exit 0。T3 门禁 12 项通过。
- **接口存在性**：`CM2Model::BindBodyShapeVertices()`（`Engine/Source/Model2/M2Model.cpp:2222`）、`CM2Shared::SetVertices(uint32_t, bool)`（`Engine/Source/Model2/M2Shared.cpp:451`）、`CM2Model::SetVertices(int32_t, M2SkinSection*, int32_t)`（`M2Model.cpp:3094`）均在位；新增修正使用 `boneData->m_pivot`、`C3Vector`/`C44Matrix` 运算，已通过编译链接（build exit 0）。未发现重复实现或被破坏的既有结构。
- 架构结论：无独立 P1 架构缺陷；R24-QA-05 是算法正确性缺陷（锚点取错），非结构问题。

## 5. 人工补测清单（环境限制，非交付缺陷）

| 验收项 | 方法 | 工具 | 判据 |
|---|---|---|---|
| AC-2/AC-5 | 按 TECHNICAL §9 ≤6 步：至高岭 female 创建预览 12 项滑杆 100% + 装备 ON，截图与用户原图同条件对照；游戏内、重登各一次；male 同矩阵 | 实机客户端 + 截图 | 肩/颈/头接缝无尖刺/拉丝/拉伸；三处一致 |
| AC-3 | 滑杆全 0 / 全 50 / 全 100 / 单项极值 / 5 组混合（含 BreastSize/ButtSize 回 50 对照） | 实机 | 无缺陷且仍实际改变体型 |
| AC-4 | 装备开/关、逐槽 10 类、切换 ≥3 次 | 实机 | 无缺陷并稳定 |
| AC-7 | 跑动/急停/转向/跳跃/坐下/攻击 ≥5 动作 + 切模型往返 | 实机（含 twist 转身帧） | 蒙皮正常、无残留；twist 分支未套用修正（P3），请重点观察转身 |
| AC-8 | 原版牛头 / 默认外观 / 5 个自定义种族 / 原版人形 | 实机 | 无新增穿模 |
| AC-9/AC-10 | NaN/Inf 与离群顶点；切换 100 次、重登 5 次、5 分钟；帧时间 p50 劣化 ≤2%、无 >50ms 卡顿、内存不涨 | 实机 + 性能工具 | 稳定、无新错、无回归 |
| AC-12 | TECHNICAL §9 的 ≤6 步取证指引 | 人工 | 未回填前只能记「待人工实机验证」 |

## 6. 仍开放缺陷

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
|---|---|---|---|---|---|---|---|---|
| R24-QA-05 | P0 | 引擎/蒙皮 · BodyShape `BindAxisScale`（`Engine/Source/Model2/M2Model.cpp`） | 读 `if (bindAxisScale)` 块：`joint = (restPivot*animLinear+(offset-restPivot))*parentMatrix; at = joint * boneMatrix;`；运行检测命令（真实 m2+skin，12 项滑杆=1.0，rest pose L=I），比较 13 对 scaled parent-child 关节映射 | 修正以 rest pivot 的世界像为不动点：`at = restPivot * boneMatrix`，子骨与父链在 pivot 处重合，jointGap ≤ 1e-4 m | 锚点取 `joint`（已被父链放大后的位置），`at = joint * boneMatrix`；13/13 对仍错位：female 1.0009 m（(8,16)）、male 1.1107 m（(28,38)）；>5× 边仍 187 / 188 条，maxRatio 9.7× / 31.2×（anchored 应为 jointGap 0、>5× 0/17、maxRatio 4.6×/15.0×）；3,936 / 4,734 个接缝顶点坐落在这些 scaled parent-child 对上 | AC-1, AC-2, AC-7 | `python logs/teamflow/tf-mxw539l0-89t1h1/scripts/qa_r24_pivot_anchor_check.py` | exit 0，输出 `source anchor: anchored`，两模型 `jointGap=0.0000 m`、`RESULT: PASS - scaled joints stay welded (gap <= 1e-4 m)` |
| R24-QA-06 | P2 | 技术记录/门禁 · TECHNICAL §0.4 与 r24 契约测试 | 运行检测命令；并对照 `qa_r24_anchor_vs_fix_probe.py` 的 fixed 行（rest pose L=I，无 twist 介入） | 契约测试断言正确的 restPivot 锚点；TECHNICAL §0.4 的修复声明与残差归因与离线证据一致 | 契约测试第 5 条以 `C3Vector at = joint * boneMatrix;` 为通过条件，把错误锚点写死（正确修复会先让自己的门禁判红）；TECHNICAL §0.4 称「真实根因已定位并修复」并把残留只归于 twist 分支，但残差出现在 L=I、无 twist 的离线复算中 | AC-1, AC-11, AC-12 | `python logs/teamflow/tf-mxw539l0-89t1h1/scripts/qa_r24_stale_anchor_claims_check.py` | exit 0：契约测试不再含 `at = joint * boneMatrix` 断言（改为 restPivot 锚点）；TECHNICAL §0.4 不再写「真实根因已定位并修复」、不再把 rest-pose 残差只归因 twist |
| R24-QA-07 | P3 | 蒙皮 · twist 分支（`Engine/Source/Retail/BodyShape.h:606`） | 查看 `Apply()`：twistSet 时 flags 降为 `ProcedurallyDriven`（无 `BindAxisScale`） | 转身 twist 帧的缩放语义同样正确 | 该分支未套用本轮修正，仅存在于转身帧；离线不可判定，已列人工补测（AC-7 转身重点观察） | AC-7 | - | - |
| R24-QA-08 | P3 | 门禁 · r22 白名单 | 查看 `git diff aa446694 -- Tools/__tests__/r22_sky_contract.test.mjs` | r22 约束不被后续需求改动削弱 | 为过全量 Node 套件，r22 的 whitelist 被扩入 r24 文件（+14/-2）；已记录，建议后序共享允许面而非在旧测试里追加 | AC-11 | - | - |

## 7. 结论

- **不通过（阻断验收）**：R24-QA-05（P0）未闭合——主缺陷的修复未成立（关节仍撕裂 1.0–1.11 m、>5× 边 187/188 条），AC-1/AC-2 不能算通过；R24-QA-06（P2）技术记录与契约测试固化了错误锚点。
- 离线门禁（构建 exit 0、contract 7/7、py 17、全量 node 61/61、comment_budget、diff --check、部署件未覆盖）均通过，但门禁断言的是错误公式，不能替代正确性。
- 实机 AC-2/3/4/5/7/8/9/10/12 全部待人工验证（环境限制）。修复 R24-QA-05 后需重跑 `qa_r24_pivot_anchor_check.py` 与 `qa_r24_anchor_vs_fix_probe.py`，并同步改契约测试与 TECHNICAL §0.4 的数字表。
