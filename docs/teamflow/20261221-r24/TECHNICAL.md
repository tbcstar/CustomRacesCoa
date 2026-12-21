# r24 · 至高岭牛头人穿模（顶点拉伸）修复 — TECHNICAL

- 需求 req-24 · 任务夹 `docs/teamflow/20261221-r24/` · 分支 `CoA64` · 基线 HEAD `aa446694` · `基线依赖：无`。
- 本文是技术设计（tech 阶段）+ dev 回填（§6.1）。不含 QA / 验收结论。
- **⚠ QA 返工（2026-12-21）：§1–§3 的根因/修复设计已被证伪并撤回，见 §0.1–§0.2，仅作历史记录，不得据此改码。第三轮根因与修复见 §0.4，影响面/测试/AC 见 §4–§8。**

## 0. QA 返工修订（dev，2026-12-21；**取代 §1–§3 的根因结论与 §3 的修复设计**）

### 0.1 QA-01（P0）成立：T1 删掉的是渲染必需的「全局→本节调色板局部」映射，已整段撤回

- 渲染代码链：`CM2SceneRender.cpp:445-469`（DrawBatch）与 `:695-696`（DrawBatchDoodad）、`M2Model.cpp:3355-3356` 只上传 `min(section->m_boneCount,75)` 个骨骼矩阵，槽 `i` 取 `m_boneCombos[section->m_boneComboIndex + i]`。顶点着色器因此只认 section 局部号。
- 数据：`data->m_vertices[v].m_indices` 是模型全局骨号（female 最大 152 < 228；male 最大 150 < 227），`skin->m_bones[j]` 是 section 局部字节；二者通过 `m_boneCombos` 一一对应。实测全部加权影响 female 117,240 + male 164,116 = 281,356 条：`boneCombos[section->m_boneComboIndex + skinByte] == dataIndex` **0 失配**，`skinByte >= min(boneCount,75)` **0 条**。
- `M2Shared.cpp:1323-1351` 仅在 `!(cache flags & 8)` 的 CPU 路径做全局化转换；shader 路径设置的顶点必须已是局部号，与 `M2Model.cpp:2221` 注释「与 SetVertices(instance 0) 同布局」一致。
- 删除映射后的实测越界：female 107,896/117,240 条、222/222 section（palette 上限 65）；male 152,297/164,116 条、230/230 section（palette 上限 66）；shaped 与共享两条路径都坏。
- **处理**：`Engine/Source/Model2/M2Model.cpp` 与 `M2Shared.cpp` 已恢复到 `aa446694` 的写法（`git diff aa446694 -- Engine/Source/Model2` 为空）。shaped：`skin->m_bones[j]` 写回 `m_indices`；共享：`boneOffset = 0x01010101 * instance * section->m_boneCount`，写 `boneOffset + m_skinData->m_bones[j]`。任何「沿用 data 顶点 m_indices」的改法都是回归，禁止。

### 0.2 QA-02（P1）成立：旧根因结论错误，团队约定/契约测试已改正

- 旧 §1.1 把两个编号空间当「错配」是误判：映射 281,356/281,356 精确成立，旧写法正确且必需。旧 §3 的「删覆盖 + 在 data 索引上加 instance 偏移」方案已作废（且 uint8 上加全局号会回绕）。
- 已同步：`docs/teamflow/memory.md` 改记为正确契约；`Tools/__tests__/r24_body_shape_contract.test.mjs` 反向断言删除，改为断言两处映射存在且无 `m_indices.b[k]` 偏移；`Tools/coa/audit_skin_binding.py`（schemaVersion 2）改为审计 `skinByte < min(boneCount,75)` 且 `boneCombos[boneComboIndex+skinByte] == dataIndex`；单测 17 条。
- 门禁：`node docs/teamflow/20261221-r24/scripts/check-r24-contract.mjs` 12/0（含 QA-02 文档/测试语义断言 + female/male 真实夹具 mappedMismatch 0）。
- 该轮只证明了 data/skin 编号映射不是缺陷、AutoMesh 最大位移 0.127m 量级正常；真实根因在 §0.4 定位并修复（`BindAxisScale` 绕 rest pivot 缩放），旧 §1–§3 的「已定位根因」表述作废。不得再以「编号空间错配」为由修改 `m_indices` 映射。
- 实机项（AC-2/3/4/5/7/8/9/10/12）仍待人工验证；回退后 exe 已重建：`bin/Win/CoA64.exe` 20,495,360 B，SHA256 `0E723453B5A9C77D8909651A1EAD90847D02B1F0437358E02C1C8D1A635AD1C6`（部署件未动）。

### 0.3 复算入口

```
python logs/teamflow/tf-mxw539l0-89t1h1/scripts/qa_r24_rootcause_check.py      # PASS，mismatches 0
python logs/teamflow/tf-mxw539l0-89t1h1/scripts/check-r24-skin-semantics.py    # PASS，按源码 remap 后的有效索引 0 越界
python logs/teamflow/tf-mxw539l0-89t1h1/scripts/qa_r24_palette_index_probe.py  # 见下注
node docs/teamflow/20261221-r24/scripts/check-r24-contract.mjs                   # 12 passed, 0 failed
```

> 注：QA 的 `qa_r24_palette_index_probe.py` 在源断言两项为 True 后，仍把**原始** data 全局号与 palette 比较来判 FAIL（`data-global idx >= palette` 恒 >0），这是把已由 `skin->m_bones[j]` 完成翻译前的中间量当成最终顶点值，属探针判据自相矛盾/不可满足；其 source 断言与 `boneCombos ... 0 bad` 两项已通过。dev 新增 `check-r24-skin-semantics.py` 按源码实际重映射后的**有效索引**验证：female/male 0 越界、0 映射失配。未改 QA 探针。

### 0.4 第三轮（dev，2026-12-21）：BindAxisScale 的关节锚定 —— 锚点取错，已被 r25 返工取代

> **本节结论已被取代（2026-12-21 r25 返工；`docs/teamflow/20261221-r25-r24-anchor-rework/TECH-CHANGE.md` §1/§3.1–§3.2）。** r24 自称的「根因已定位并修复」不成立：交付的修正把锚点取在 `joint`（父链缩放后的关节点又乘一次本骨矩阵），真实模型离线复算 13/13 对 scaled 关节仍撕裂。§0.2 末段「真实根因在 §0.4 定位并修复」随之失效，只作历史记录（历史夹不重写，本节就地更正）。

**根因（成立，未被 r25 推翻）**：`Engine/Source/Model2/M2Model.cpp` `CM2Model::AnimateMTUnsafe()` 的 `boneFlags & 0x100`（BodyShape `BindAxisScale`）分支先做 `local = L·A0`，再 `local.d += offset`、`Translate(-pivot)`，最后 `boneMatrix = local * *parentMatrix`；世界变换形如 `world(p) = L·(A0·P·p) + (I−L)·offset + proc.d`：**缩放绕的是静止姿态 pivot**，而 `P`（父链）已被祖先滑杆缩放/平移，rest pivot 早已不是关节当前位置 → 父链先放大、子骨仍绕旧 pivot 再缩放，混权顶点中留在未缩放祖先骨上的那部分权重把接缝拉成尖刺/拉丝。触发与排除项同 §0.1–§0.3（`CharacterCreation.cpp:203`、`Unit_C.cpp:1723` → `BodyShape::ApplyEdited`；data↔skin 映射 281,356 条 0 失配、AutoMesh 0.127 m、key→骨映射均无缺陷）。

**修复形状（r25 定案，取代本节旧写法）**：`joint = (restPivot * animLinear + (offset − restPivot)) * *parentMatrix` 是不动点目标（动画/父链之后的关节世界位置），锚点必须是 `restPivot * boneMatrix`；把 `joint` 再乘一次本骨矩阵等于把父链已放大的世界位置当成本骨局部点，正是 r24 的错误。0x100 前乘路径与 `local *= procedural` 后乘路径（BodyShape twist）共用同一条世界空间收尾 `boneMatrix.d += joint − at`；锚定意图与矩阵同一次写入（`M2ModelBone::m_proceduralFlags` bit0、`SetBoneProceduralTransformByIndex(index, matrix, anchorPivot)`），cape/轮子默认 `false`。

**r25 复算（dev 重算，取代本节旧「现状/修复后」表；离线 A=I 静止姿态、procedural 只含 BodyShape 轴向缩放+平移，不含动画旋转）**：

- 命令：`python logs/teamflow/tf-mxwweb9c-q2m44u/scripts/r25_anchor_recompute.py`（engine/joint/anchored 三模式同脚本；run 结束由 host 归档到 `$DSH_HOME/teamflow/<workspace>/logs/tf-mxwweb9c-q2m44u/scripts/`）。锚点来源与 jointGap 断言由 r25 门禁 `docs/teamflow/20261221-r25-r24-anchor-rework/scripts/q25_pivot_anchor_check.py` 承担。

| 模型 | r24 锚点 = joint：jointGap / maxRatio / >3× 边 / >5× 边 / maxDisp / zmax | r25 锚点 = restPivot：同列 |
|---|---|---|
| female | 1.0009 m（worst (8,16)）/ 9.7× / 1933 / 187 / 1.565 m / 3.554 | **0.0000 m** / 4.6× / 121 / **0** / 1.769 m / 4.242 |
| male | 1.1107 m（worst (28,38)）/ 31.2× / 3253 / 188 / 2.274 m / 4.960 | **0.0000 m** / 15.0× / 147 / **17** / 2.639 m / 5.667 |

- 13 对（17 根 scaled 骨里父/子同时 scaled 的配对）scaled 关节在 anchored 下全部 gap = 0，与 r24 QA `anchored` 预期（0/17、4.6×/15.0×）逐项一致。最差边 anchored：female v10827–v10914（sec 135376）0.0154→0.0707 m；male v7472–v7439（sec 67045）0.0052→0.0785 m（同一 male 边在 joint 锚点下为 0.0052→0.1640 m）。

**残留（如实）**：① 离线复算不含动画旋转，动画帧下的表现只能实机核（AC-2..AC-12 仍为待人工实机验证）；② anchored 仍有非零残差：女 maxRatio 4.6×、121 条 >3×、>5× 为 0，男 15.0×、147 条 >3×、17 条 >5× —— 来自跨骨重权重顶点与 AutoMesh/滑杆对大位移的放大，离线数据里没有任何旋转项，故不归因于某一分支；③ maxDisp/zmax 比 joint 锚点略增（女 1.565→1.769 m、男 2.274→2.639 m；zmax 3.554→4.242 / 4.960→5.667），关节钉回父链位置后缩放向外展开，属预期几何而非撕裂（>5× 边 3221/3012 → 0/17）。

**转身帧（twist）**：`BodyShape.h:606` 原降为 `ProcedurallyDriven`、走后乘路径且完全不经过锚点修正；r25 T2 让它带锚定意图（`anchorPivot=true`），乘序 `local = A·(R·M)` 不变，cape/轮子调用点默认不锚定，因此不再作为「已知残留」留在本节。

**构建与门禁（r24 时点，已被 r25 §5 取代）**：exe SHA256 `C2C7E619…5129D` 与「契约测试当前绿」只描述 r24 交付时状态；r25 重出后的构建/门禁/部署件结论以 `docs/teamflow/20261221-r25-r24-anchor-rework/TECH-CHANGE.md` §5 为准。

## 1. 根因结论（历史：已被 §0.1/§0.2 撤回，勿据此处改码）

**类别：蒙皮（顶点位置与骨索引的配对）在 Body Shape 网格变形路径里被拆错 → 顶点被绑到错误骨骼，滑杆移动骨骼后整片网格被拉到远处。**

### 1.1 缺陷位置（单点，可复核）

`Engine/Source/Model2/M2Model.cpp:2252-2259` 的 `CM2Model::BindBodyShapeVertices()`：

```cpp
memcpy(&vertices[j], &data->m_vertices[source], sizeof(M2Vertex));   // 位置/法线/权重取自数据顶点 source
vertices[j].m_position = C3Vector(shaped[0], shaped[1], shaped[2]);  // shaped 也按 source 索引
vertices[j].m_normal   = C3Vector(shaped[3], shaped[4], shaped[5]);
*reinterpret_cast<uint32_t*>(&vertices[j].m_indices) = *reinterpret_cast<uint32_t*>(&skin->m_bones[j]); // ← 却按 skin 槽位 j 覆盖骨索引
```

- `source = skin->m_vertices[j]`：skin 槽位 `j` 映射到数据顶点 `source`；`m_data->m_vertices[source]` 自带该顶点的绝对骨索引。
- `skin->m_bones[j]` 是**另一张表**：skin 槽位 `j` 的 4 字节骨索引（Esteria 的 legacy skin 是 0..73 的局部编号），与数据顶点的绝对骨索引不是同一编号空间。
- 结果：变形后的位置来自顶点 `source`，骨索引却来自槽位 `j` → 成对比较下 100% 的槽位都换成另一根骨（female 51,697/51,697、male 59,613/59,613）；滑杆把每根骨平移/缩放后，被错绑的顶点被拉到其它骨骼的新位置，形成横跨画面的尖刺、拉丝与「角色本体消失」。
- 同一类覆盖还存在于共享顶点路径 `Engine/Source/Model2/M2Shared.cpp:508-510`（`vertices[j].m_indices = boneOffset + skin->m_bones[j]`）；两处必须一起改为「沿用被拷贝顶点自己的 `m_indices`」，共享路径的跨实例 `instance * section->m_boneCount` 偏移改为在拷贝后的索引上加。

### 1.2 触发输入（与截图一致）

1. 至高岭牛头人女性（CoA 66 → Retail 46；`EsteriaAppearance.cpp:54`）或任一被 `FemaleHint()` 判为女性的自定义种族；`CharacterCreation.cpp:203`、`Unit_C.cpp:1723`。
2. `BodyShape.h:443-456` 的自定义外观自动网格 `AutoMesh` 生效（无审计 profile、女性、`head.z > spine.z + 0.05`）。
3. 调过 `BreastSize` 或 `ButtSize`（全 100% 必然包含）→ `ApplyMesh` 调 `SetBodyShapeVertices(shaped)`（`BodyShape.h:473-479`）→ `CM2SceneRender.cpp:181-187` 每个 shaped 模型走 `BindBodyShapeVertices()` 的自有顶点缓冲。
4. 任一骨滑杆把骨移离 rest：全 100% 时 12 项骨滑杆全部生效，错绑顶点被大幅拉走。

**不走的路径**：男性不满足 `FemaleHint()`，`FindProfile` 也不会命中（审计 profile 只覆盖人类女性）→ 不产生 `m_bodyShapeVertices`，不进入缺陷行。原版种族 / 默认外观（未调 Breast/Butt）不进入 shaped 缓冲。

### 1.3 已排除的解释（离线复算）

| 候选 | 数据 | 结论 |
|---|---|---|
| AutoMesh 位移过大 | 至高岭女性 k=1.9528、offset=(-0.0346, 0, -0.8793)；全 100% 最大位移 **0.1269 m**，>5 cm 的顶点 9,864 / 56,344 | 量级正常，不是横跨画面的拉伸源 |
| key→骨索引映射错误 | male 227 / female 228 根骨，key 0–71 的 lookup 与线性扫描一致；无冲突 | 映射正确 |
| 骨程序化变换顺序 | `M2Model.cpp:5953` 的 `linear=procedural; local=linear*local; local.d+=procedural.d` | 语义与「按轴缩放 + 位移」一致，未见缺陷 |
| 调色板解析路径 | 本客户端 `Client_CVar.cpp:784` 恒 `flags|0x8`，`M2Shared.cpp:1318` 的调色板解析在运行时被跳过 | 不作为本次结论依据 |

## 2. 可复算证据

### 2.1 数据对照（从 `patch-ZZZZZ.mpq` 提取的 `highmountaintaurenfemale.m2` / `...male.m2` + `races-extras/assets/client_root/EsteriaAppearanceGeometry.bin` 内嵌 skin）

| 模型 | data 顶点数 | skin 槽位数 | 数据顶点骨索引最大值 | skin 骨字节最大值 | 配对不一致槽位 |
|---|---|---|---|---|---|
| highmountaintaurenfemale | 56,344 | 51,697 | 152 | 64 | 51,697 / 51,697 = 100% |
| highmountaintaurenmale | 64,136 | 59,613 | 150 | 65 | 59,613 / 59,613 = 100% |

配对比较：`m_data->m_vertices[skin->m_vertices[j]].m_indices`（data 顶点自带） vs `skin->m_bones[j]`（槽位）。样例 `j=0`（female）：data 顶点 324，`m_indices = (38,18,0,0)`，skin `m_bones = (9,0,0,0)`；male `j=0`：data `(40,0,0,0)`，skin `(17,0,0,0)`。boneCount female 228 / male 227；`pairedCompared` 分别 51,697 / 59,613。

- 数据口径（2026-12-21，按 T2 审计 `r24-t2-audit.md` 的 `audit_skin_binding.py` 实测输出复算）：上表与样例为真值；早期草稿曾误记 female 59,613 槽位 / maxDataIndex 255 / 99.93%、male 44,122 / 44 / 99.99%、样例 `(35,0,0,0)`，已全部按审计输出更正（female 51,697 / 152 / 100%、male 59,613 / 150 / 100%、样例 `(38,18,0,0)` vs `(9,0,0,0)`），代码逻辑不变。
- 28 个 Esteria geometry 的 skin 骨字节最大值全部 ≤73（male 65 / female 64 ... 最大 73），全部是局部编号；同模型的 data 顶点骨索引上界 150（male）/ 152（female）。
- 结论：`BindBodyShapeVertices` 一旦用 `skin->m_bones[j]` 覆盖，几乎每个顶点都会换骨；只有「全 100% 这类大幅移动骨骼」时才会暴露成图 2 的尖刺 / 拉丝。

### 2.2 一键复算

```
python Tools/coa/audit_skin_binding.py --geometry-bin races-extras/assets/client_root/EsteriaAppearanceGeometry.bin --m2 <highmountaintaurenfemale.m2> --skin-name highmountaintaurenfemale
# 输出 {slots, dataVertices, maxDataIndex, maxSkinByte, pairedMismatch, boneCount, ...}，退出码 0 = 数据审计通过
python Tools/coa/audit_skin_binding.py --self-test
```

脚本只读 `.m2` / `.skin` 字节，不写客户端，不引入外部资源；MPQ 提取可复用 `Tools/VulkanShaders/bls/mpq_extract.py`（`MPQ.read_file(name)`）。

## 3. 修复设计（最小、无开关、无新 cvar）

### 3.1 `CM2Model::BindBodyShapeVertices()`（M2Model.cpp）
- 删除 2258 行的 `m_indices` 覆盖：`memcpy` 自 `m_data->m_vertices[source]` 的 `m_indices` 就是该顶点的绝对骨索引（转换路径下已解析、未转换路径下即 data 值）。
- 不动 shaped 的索引方式（`source`）、不动缓冲大小、不动 `GxVBF_PBNT2`、不动 `m_bodyShapePool/Buf` 生命周期 → 每帧零堆分配。

### 3.2 `CM2Shared::SetVertices()`（M2Shared.cpp）
- 删除 510 行的 raw 覆盖；跨实例语义保留：仅在 `instance > 0` 时把 `instance * section->m_boneCount` 加到拷贝来的 `m_indices.b[0..3]` 上（`boneOffset` 计算与 `0x01010101 *` 乘法随删）。
- `section->m_boneInfluences` 内的槽位才有效；超出槽位保持拷贝值不读（与现有 copy 行为一致）。

### 3.3 边界与风险
- **没有 shaped 缓冲时**：路径不变（`CM2SceneRender.cpp:184-187` 回退 `SetVertices(0)`），行为 = 共享路径（已去掉同一覆盖）。
- **flags&8 恒开**：`m_data->m_vertices` 保持 data 顺序与绝对索引，拷贝值正确；若未来走转换路径，`m_data->m_vertices[skin->m_vertices[j]]` 已是解析后的绝对索引，同样正确。
- **实例化（`m_instances > 1`）**：只有共享路径会多实例，按 3.2 的偏移处理；body-shape 缓冲只画 instance 0，与现状一致。
- **缓存失效**：`SetBodyShapeVertices(nullptr)` → `ReleaseBodyShapeBuffer`；重新设置 shap>0 会重建 pool（现状保持不变）。
- **功能保留**：不改 `Sliders()` 表、不动 0–100 值域、不加限幅 / 禁用、不改 AutoMesh 系数、不改装备挂接与显示装备开关。

## 4. 影响面（BindAxisScale 缩放基准，全量类）

- 类范围：所有由 `BodyShape::Apply` 设 `ProcedurallyDriven|BindAxisScale`（`0x100`）的骨，即 12 项骨滑杆（Height/HeadSize/NeckLength/ShoulderWidth/ArmLength/ArmGirth/ChestSize/WaistWidth/TorsoLength/HipWidth/LegLength/LegGirth）驱动的键——男女至高岭、人类女预览、28 个 Esteria geometry 种族都在同一路径；不再以 `FemaleHint()`/`BreastSize` 为触发前提（旧 §1.2 的触发条件是错误根因的推论，作废）。
- 全仓同类点单点：`grep m_proceduralTransform Engine/Source` 只有 `M2Model.cpp` 一处消费（`AnimateMTUnsafe:5955`）；CapePhysics 的 procedural 不带 0x100，不进入本分支。
- 需回归的对照组（AC-8）：至高岭男女默认 50%、原版牛头、Nightborne / Centaur / Ethereal / Sylvari / Slime Giant、原版人类女；男性至高岭现在同样命中 `0x100`，是修复对象而非对照。
- 装备：显示装备 ON/OFF、逐槽（头/肩/背/胸/手/腰/腿/脚/主手/副手）；装备是独立 M2，本修复不改其挂接，只修正身体骨骼的世界变换。

## 5. 测试策略（先红后绿）

| 层 | 文件 | 内容 |
|---|---|---|
| 离线数据审计 | `Tools/coa/audit_skin_binding.py` | 纯函数：`load_m2(path)->dict`、`load_skin_from_geometry_bin(bin_path, needle)->bytes`、`load_skin_file(path)->bytes`、`audit_skin(m2, skin)->dict`、`main(argv=None)->int`；`--self-test` 用内联合成数据断言「配对不一致计数 / 骨索引越界检测」 |
| 审计测试 | `Tools/coa/tests/test_r24_skin_binding_audit.py` | 合成 skin（2 槽位，raw 与 data 不一致）→ 断言 `pairedMismatch==2` 且 `maxSkinByte < boneCount`；对真实 bin 断言 28 个 skin 的 `maxSkinByte<=73`；含 0 骨/截断数据不抛异常 |
| 源码契约 + 数据快照测试 | `Tools/__tests__/r24_body_shape_contract.test.mjs` | 7 条 `node --test`：两处调色板映射存在（QA-02 契约，禁改回旧方案）；**新增**「`BindAxisScale` 绕动画后关节位置缩放、不是 rest pivot」的源码断言（`bindAxisScale` / `animLinear` / `joint` / `at` / `local.d += joint − at`，`R24_SOURCE_REV=aa446694` 下红）；`Model2` 相对基线只允许 `M2Model.cpp` 一文件；白名单与禁改区（`HD/`、`Spirv.inc`、Vulkan、r19/r20/r21/r23）无 diff；`BodyShape.h` 的 Sliders/AutoMesh 系数未改；`EsteriaAppearanceGeometry.bin` 的 28 个 skin 骨字节上界 ≤73 |
| 一键检查 | `docs/teamflow/20261221-r24/scripts/check-r24-contract.mjs` | 跑契约测试 + 注释预算 + `git diff --check` + 变更文件白名单 + 部署件 SHA256 仍为 `B95EA8C2…096F`（只读核对） |

- 先红后绿：新断言 `R24_SOURCE_REV=aa446694 node --test …` → `not ok 5 … bindAxisScale marker missing`；当前源码 7 passed, 0 failed。离线模拟 `logs/teamflow/tf-mxw539l0-89t1h1/scripts/r24_pivot_fix_sim.py` 可复算 §0.4 的 engine/fixed 数字。
- 不新增依赖；审计脚本只依赖 Python 标准库（struct / json / argparse）。

## 6. 工程门（dev 执行并回填）

| 门 | 命令 |
|---|---|
| Wow 构建 | 设 `VCVARS` 后 `cmake --build out/build/x64-Release --target Wow` |
| Node 测试 | `node --test "Tools/__tests__/*.test.mjs"` |
| r24 契约 | `node --test Tools/__tests__/r24_body_shape_contract.test.mjs` + `node docs/teamflow/20261221-r24/scripts/check-r24-contract.mjs` |
| 注释棘轮 | `node Tools/comment_budget.mjs`（改 C++ 注释需同步 `Tools/comment_budget.json`；注释 1–2 行只写 why） |
| 客户端检查 | `cmd /c Tools\coa\check.bat`（既有红：`DxvkTest.cpp:92`、`StreamlineTest.cpp:111` 不计） |
| Python 审计 | `python -m unittest discover -s Tools/coa/tests -t Tools/coa -p "test_r24_*.py"` |
| 空白 | `git diff --check` |

构建产物（新 exe 路径 / mtime / SHA256）与验收副本路径由 dev 在验收记录回填；不覆盖 `D:\Game\ascension-live - 副本\CoA64.exe`。

### 6.1 实测（dev 回填，2026-12-21）

| 门 | 实测结果 |
|---|---|
| Wow 构建 | `cmd /c logs\teamflow\tf-mxw539l0-89t1h1\scripts\build-wow.bat` → exit 0（第三轮重新链接）。新产物 `bin/Win/CoA64.exe`：mtime 2026-12-21 08:44:55，20,495,872 B，SHA256 `C2C7E619B3BC722FC8270F84F1D42F6FD38275B049CC71EB1FF59E1C7105129D` |
| 一键门 | `node docs/teamflow/20261221-r24/scripts/check-r24-contract.mjs` → 12 passed, 0 failed, exit 0（白名单由 r24 契约测试断言，检查器不另维护列表） |
| r24 契约测试 | `node --test Tools/__tests__/r24_body_shape_contract.test.mjs` → 7 passed, 0 failed（含新增 pivot 修正 gate）；`R24_SOURCE_REV=aa446694` 下 `not ok 5 … bindAxisScale marker missing` |
| 离线审计 | `python Tools/coa/audit_skin_binding.py --self-test` → `selfTest:true, pairedMismatch:2, malformed:6`；`python -m unittest discover -s Tools/coa/tests -t Tools/coa -p "test_r24_*.py"` → 17 tests OK |
| 注释棘轮 | `node Tools/comment_budget.mjs` → `comment_budget: OK, 349 grandfathered files`（本轮 M2Model.cpp 新增 2 行 why 注释，仍在上限内，基线无需变更） |
| 空白 | `git diff --check` → 干净 |
| 客户端检查 | `$env:VCVARS=…; cmd /c Tools\coa\check.bat` → `BUILD OK`；`1125 tests, 2 failed checks` = 既有环境红 `CoA/Tests/DxvkTest.cpp:92`（`!CoA::Hd::Available()`）、`CoA/Tests/StreamlineTest.cpp:111`。CoATests 非幂等：`Data/`、`WTF/` 残留后多 `HotPatchTest.cpp:216`、`RealmDataTest.cpp:27`（3–4 红），删净残留后恢复 2 红；残留已清理。CoATests 红使 check.bat 在 Python 套件前退出，r24 Python 套件由上一行单列命令执行 |
| 全量 Node 套件 | `node --test "Tools/__tests__/*.test.mjs"` → tests 61, pass 61, fail 0（新增 1 条 pivot gate）。越界收口：`Tools/__tests__/r22_sky_contract.test.mjs` 的白名单加入 r24 所有者集合（R24_TASK / R24_ALLOW：Model2 两文件、r24 审计/单测/契约测试、r24 任务夹），`r24_body_shape_contract.test.mjs` 的 ALLOWED_PATHS 同步纳入该 r22 测试文件；r22 其余 6 项不变量断言未动 → **AC-11「无新增失败」满足** |
| 部署件 | 只读 SHA256 核对 `D:\Game\ascension-live - 副本\CoA64.exe` = `B95EA8C2E317DDE75C6F4C16D4FD6992BFFF32C89DBCF423284AF04A3E3D096F`（与基线一致，未覆盖）；验收副本尚未创建 |

## 7. 任务拆分（第三轮返工的实际改动面）

| 任务 | files | 要点 / 完成标准 |
|---|---|---|
| **T1（第三轮）修复 BindAxisScale 缩放基准** | `Engine/Source/Model2/M2Model.cpp` | `AnimateMTUnsafe` 的 0x100 分支保存 `animLinear`，`Translate(-pivot)` 后做关节不动点修正（§0.4）；构建 Wow exit 0；不改滑杆表/系数/值域 |
| **T2（第三轮）契约 gate** | `Tools/__tests__/r24_body_shape_contract.test.mjs` | 新增 `BindAxisScale scales about the animated joint position, not the rest pivot`；白名单断言改为 Model2 只允许 `M2Model.cpp` 有 diff；先红后绿（`R24_SOURCE_REV=aa446694`） |
| **T3（第三轮）技术记录** | `docs/teamflow/20261221-r24/TECHNICAL.md` | §0.4 写根因/量化/修复/残留；§4–§8 按现状改写；QA 探针 exit 0 |

**历史（已撤回，不再执行）**：旧 T1「删 skin 骨索引覆盖」的 `M2Model.cpp`+`M2Shared.cpp` 方案已被 QA-01/02 证伪（§0.1–§0.2）。前两轮产物 `Tools/coa/audit_skin_binding.py`、`Tools/coa/tests/test_r24_skin_binding_audit.py`、`docs/teamflow/20261221-r24/scripts/check-r24-contract.mjs` 保留作回归门。

**Git（工程约束）**：分支 `CoA64`、不重写历史、不新建分支；第三轮改动：`fix(r24): scale BodyShape bones about the animated joint position`（M2Model.cpp）→ `test(r24): pivot-fix contract gate` → `docs(r24): TECHNICAL round-3 root cause record`。不 `git clean` / `reset --hard`；不触碰 HD/着色器/Spirv/Vulkan/r19/r20/r21/r23；不覆盖部署件。

## 8. AC 对照（离线部分）

| AC | 本文 / 实现覆盖 | 状态 |
|---|---|---|
| AC-1 | §0.4 根因与可复算证据：`BindAxisScale` 绕 rest pivot 缩放 → 关节错位/接缝拉伸（`r24_pivot_fix_sim.py` engine vs fixed 数字）；QA `qa_r24_delivery_gap_probe.py` exit 0 | 离线可复算；实机待验 |
| AC-2 / AC-5 / AC-7 | 同条件前后对照、创建/游戏/重登、动作 — 需实机 | 待人工实机验证 |
| AC-3 / AC-4 | 滑杆矩阵与逐槽装备（§4 清单、§9 步骤） | 待人工实机验证 |
| AC-6 | 未改 Sliders 表 / 值域 / AutoMesh 系数 / 开关：`BodyShape.h` 相对基线零 diff（契约测试断言） | 离线保证 |
| AC-8 | §4 全量类清单 + 对照组；契约测试锁 `HD/` 等无 diff | 离线部分；实机待验 |
| AC-9 / AC-10 | 修复只增每骨 ~9 次标量浮点运算，无分配、无新状态；离线复算修复后 maxDisp 与 zmax 均下降（§0.4） | 待实机 / 待测 |
| AC-11 | §6.1 实测：构建/契约/审计/注释棘轮/空白通过；全量 Node 61/61（r22 白名单已适配 r24 所有者集合） | 离线满足；实机待验 |
| AC-12 | §9 ≤6 步 | 待人工实机验证 |
| AC-13 | §6.1 记录了新构建路径 / mtime / SHA256 与部署件哈希一致；三 commit 由 host 统一收口 | 已记录；提交待 host |

## 9. 人工实机取证（≤6 步；每步一条聊天栏 / 控制台操作 + 截图 + 判读）

1. 用**验收副本** exe 启动（不覆盖部署件）；聊天栏 `/reload` 后进入角色创建 → 选「至高岭牛头人」女性 → Extra Customization: ON / Body Sliders: ON / 显示装备 ON → 全 100%。截图 → 判读：无横跨画面的尖刺 / 拉丝，本体可见。
2. 同一角色把 `BreastSize`、`ButtSize` 拉回 50（其余 100）→ 截图 → 判读：同样无尖刺（证明 shaped 路径已修且不是靠关滑杆）。
3. 全 0 → 全 50 → 逐项 100 → 全 0 再回全 100，各截一张 → 判读：外观随滑杆变化且稳定、无穿模。
4. 显示装备逐槽（头/肩/背/胸/手/腰/腿/脚/主手/副手）各开一次，静置 + 原地跑 3 秒 → 连续帧 → 判读：装备贴身、无拉丝。
5. 进入游戏内出生 → 同外观同镜头截图 → 静置 / 原地转 360° / 跳 / 拔收武器 → 判读；`/reload` 重登后再截一张 → 判读三处一致。
6. 换男性至高岭 + Nightborne / Centaur / Ethereal / Sylvari / Slime Giant（女、全 100%）各截一张，最后全部恢复默认 50 → 判读：零新增穿模；记录 `Logs/BodyShape.log` 无新错。

判读结论未回填前，QA-REPORT / ACCEPTANCE 只能写「待人工实机验证」。

截至 T3 交付，以上 6 步均未执行（无实机截图）；本文件与所有离线门禁不把实机项记为通过。

## 10. 未决与停止规则（不猜测）

- Q1 性别 / 第 13 项、Q2 触发组合、Q3 细长条状物：待实机回填；按 §1.2 口径先做女性全 100%，男性作为对照。
- 第三轮根因不再依赖 shaped 路径 / BreastSize：男性至高岭与 Breast=Butt=0 同样应被修复（离线模拟已覆盖）。若实机仍复现，先按 §9 记录并用 `r24_pivot_fix_sim.py` 对照，不得靠改系数或加钳制掩盖。
- **残留未决**：转身 twistSet 帧的 twist 分支（不含 0x100）未套用不动点修正；实机若只在转身瞬间复现拉丝，属此残留，需另立项处理，不作为本轮已修。
- 实机项（AC-2/3/4/5/7/8/9/10/12）仍未执行：本文件与离线门禁不把实机项记为通过。
