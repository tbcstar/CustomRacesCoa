# r26 · 镜像/变形外观触发的 CharSections 空指针崩溃 — 技术变更单

基线：HEAD `b5f24c78`（含 r24/r25 蒙皮锚点修正，本单不得改动 `M2Model.cpp/.h`、`BodyShape.h`）。技术基线：`docs/teamflow/20261221-r25-r24-anchor-rework/TECH-CHANGE.md`。性质：tech 驱动返工，不新增用户可见 AC。

## 1. 背景与目标
一句话：CharSections 变体表在 DBC 稀疏时 `m_color[i]` 留空，外观合成按索引取 `CharSectionsRec*` 后直接解引用，镜像/变形外观数据（`SMSG_MIRRORIMAGE_DATA` → `CCharacterComponent::Init` → `SetBeardStyle` → `ReplaceHairTexture(1)`）在 race4/sex0/style1/color9 上崩 0xC0000005 读 0x10（RVA 0x211827，`mov rdx,[rcx+0x10]`）；本单把「索引合法」与「记录存在」分开，给出 dev/QA/验收共用契约。

## 2. 影响面
| 文件 | 改动 |
| --- | --- |
| `WoW/Common/ComponentCore/CharacterComponent.cpp` | 3 处 P0 守卫 + 1 处 P1 守卫 + 每处一行 `DebugLog`（仅命中时） |
| `Tools/coa/tests/test_character_component_null_guards.py` | 8 条静态断言（沿用既有源扫描风格：缝位 / 空洞 / 降级保真 / raw 链清扫） |
| `docs/teamflow/20261221-r26-hairtex-nullguard/scripts/check-r26-contract.mjs` | 门禁脚本（8 自检 + 3 守卫 + 形状 + 降级顺序 + raw 链 + P1 + 4 零 diff/允许面） |
| `docs/teamflow/20261221-r26-hairtex-nullguard/TECH-CHANGE.md`、`docs/teamflow/memory.md` | 本单与约定同步 |

closeout 面（为容纳 r26 改动而动的历史文件；QA R26-QA-03 要求在此登记，改动只扩面不删既有判据）：

| 文件 | 改动与理由 |
| --- | --- |
| `Tools/__tests__/r24_body_shape_contract.test.mjs` | `ALLOWED_PATHS` 追加 `WoW/Common/ComponentCore/CharacterComponent.cpp`。r26 的守卫落在此文件，后续需求再改它时必须先扩 r24 白名单，否则 r24 门禁会对任何后继需求永久报红。 |
| `docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-contract.mjs` | 允许面从「固定两条前缀」放宽为「前缀集合 + 精确集」，使 r26 任务夹与 closeout 文件不被判越界；判据本身（M2Model 锚点形状、零依赖）未变。 |
| `docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-header-deps.mjs` | face 清洗规则容忍 r26 面的注释压缩，避免把「注释改写」误当成头文件依赖变更。 |

零 diff 且由门禁钉死：`ComponentUtils.cpp/.h`、`Engine/Source/Retail/BodyShape.h`、`Model2/M2Model.cpp/.h`、所有 cvar 默认值、渲染管线与 HD 文件。

## 3. 技术方案
### 3.1 崩溃链（可复算）
1. `ComponentValidateBase`（`ComponentUtils.cpp:129`）只校验 `colorIndex < numColors`，不校验 `m_color[colorIndex]` 非空。
2. 变体表按最大 colorIndex 预先分配 `CharSectionsRec*[numColors]()`（`ComponentUtils.cpp:352-364`）再回填（`:366-390`），DBC 缺行为 nullptr。
3. `ReplaceHairTexture`（`CharacterComponent.cpp:1802`）原在 `:1813` 用 raw 链直接解引用该槽（raw 链用偏好原索引，越过 `ComponentValidateBase` 的索引改写）；`SetBeardStyle`（`:1984`）在胡须 geoset 非零且头发贴图缺失时硬编码 `ReplaceHairTexture(1)`（`:2001`），于是查到不存在的 (发型1,发色9) → rcx=0 → 读 0x10。

### 3.2 P0 守卫写法（三处同构）
```cpp
if (!ComponentValidateBase(s_chrVarArray, race, sex, variation, variationIndex, colorIndex)) {
    return;
}

CharSectionsRec* const rec = this->GetSectionsRecord(variation, variationIndex, colorIndex, nullptr);

if (!rec) {  // DBC 空洞：保留当前贴图，不崩
    DebugLog("**** CharSections hole: race %d sex %d var %d color %d\n", ...);
    return;
}

// 只有确认记录存在后才动贴图槽（LoadBaseVariation 的 destroy 就在这里，见 §3.3）
const char* textureName = rec->m_textureName[textureIndex];
```
要点：① 记录必须经 `GetSectionsRecord`（`CharacterComponent.cpp:426`）读，不用 raw `s_chrVarArray[...].m_color[...]` 链——raw 链索引的是偏好原值，而 `ComponentValidateBase`（`ComponentUtils.cpp:129`）与 `GetSectionsRecord`（`:156`）都会先按 `RetailRaceSectionArguments` / `Esteria::SectionArguments` 改写索引再取址，raw 链跨过改写后可能读到相邻指针槽（非 nullptr，判空兜不住，QA R26-QA-02）；② 守卫必须在 validate 之后、任何 `rec->` 之前；③ `return` 前不改贴图、不改偏好、不 `SetDirtySections`；④ `LoadBaseVariation` 的 `TextureCacheDestroyTexture` 已在判空之后（`:1880-1883`），空洞时旧贴图原地保留。

### 3.3 审计清单（逐处判定）
| 位置 | 现状 | 动作 |
| --- | --- | --- |
| `CharacterComponent.cpp:1820` ReplaceHairTexture | raw `m_color[hairColorId]->m_textureName[0]`，既未判空也未走索引改写缝位 | P0 改走 `GetSectionsRecord` + 判空 + 日志（`:1820/:1822`） |
| `:1778` ReplaceExtraSkinTexture | raw `m_color[skinID]->m_textureName[1]`，同上 | P0 改走 `GetSectionsRecord` + 判空 + 日志（`:1778/:1780`） |
| `:1871` LoadBaseVariation | raw `m_color[colorIndex]->m_textureName[textureIndex]`；且 `TextureCacheDestroyTexture`（原 `:1856-1859`）早于判空，空洞时把旧贴图置空还不标脏 | P0 改走 `GetSectionsRecord` + 判空（`:1871/:1873`），destroy 移到判空之后（`:1880-1883`） |
| `:2862-2864` SetPrevFacialFeature | `keepRec` 未判空即 `ComponentFlagsMatch(keepRec->m_flags,…)`；孪生 `SetNextFacialFeature:2792-2794` 有判空 | P1 补 `keepRec &&`（同类 0x10 崩溃面） |
| `:1904` SetHairColor | validate 后只委派 ReplaceHairTexture/LoadBaseVariation | 不改（守卫归一） |
| `:2511/:2554` 循环取 `rec` | break 条件含 `rec &&`，退出后必非空 | 不改 |
| `:2385/:2430/:2617/:2681` 皮肤/脸/内衣记录 | 判空后才 deref | 不改 |
| `ComponentUtils.cpp:156` ComponentGetSectionsRecord | 返回 nullptr + `found` 标志，语义正确 | 不改（判空责任在调用方） |
| `ComponentUtils.cpp:206/228/250/282` | 颜色/标志查询已含 `!m_color[colorIndex]` | 不改（既有正例，守卫与之同构） |

### 3.4 日志
`DebugLog("**** CharSections hole: race %d sex %d variation %d style %d color %d\n", ...)`，一行一条、仅命中时；触发点是镜像数据与外观变更，非每帧，无刷屏风险。

### 3.5 为什么不把空判并入 ComponentValidateBase（取舍）
1. 语义分离：8 个调用点用 validate 回答「索引在界内」；`SetHairColor:1904`/`SetHairStyle:1933` 用它决定是否改写偏好。并入空判会让被点选的颜色/发型「下拉无反应」（偏好不落库），比「贴图保留旧值」更差。
2. 上游形状：`0x4F3B50` 只比 `numColors`，且 `Esteria::SectionArguments` 在函数内改写索引，空判插在这里会与外观上下文改写顺序纠缠。
3. 层次：空洞是 DBC 数据问题，不是非法输入包；应在使用点降级并留证，不该拒绝整次外观合成。
4. 覆盖面：自定义种族走 `Esteria::DirectSection` 早退（`:1766/:1807/:1849`），不经 validate——并入对它零收益、对既有路径非零风险。
5. 缝位选择：为什么不直接换 `GetSectionsRecord` 之外的写法？因为 `ComponentGetSectionsRecord`（`ComponentUtils.cpp:156`）本来就会重放 `RetailRaceSectionArguments` 的索引改写，是唯一与 validate 语义一致的取址点；raw 链才是「同一件事的第二套实现」。r26 返工即把三处并回该缝位（QA R26-QA-02），空洞判定与索引改写因此共享同一份逻辑。

## 4. 行为兼容性影响
- 正常数据：零变化（守卫不命中）。
- 非法索引（`ComponentValidateBase` 返回 false）：槽位与脏区都保持不变——不再先销毁旧贴图。此前该错误路径会清空槽位但不标脏；返工把 destroy 收敛到「记录已确认存在」之后，使所有提前 return 的路径统一为「不动贴图」。正常数据不进入此分支。
- 空洞组合：不崩溃；该槽贴图维持旧状态（头发/extra skin/base variation 均不替换，且旧贴图不被销毁、不标脏——由门禁 degrade 判据钉死），胡须 geoset 仍按 SetBeardStyle 生效；每次命中一行日志。
- 不改 cvar 默认值、不加开关、不禁用/隐藏/钳制滑杆与装备、不动渲染管线与 r24/r25 蒙皮。
- 本单不新增用户可见 AC；若把「贴图不替换」视为可见降级，按 §7 Q1 由用户裁决是否回退到 color0。

## 5. 回归与验证计划
门禁（逐条记录结果，不得只写「通过」）：
- `cmd /c Tools\coa\check.bat`（先载 vcvars64：`C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat`）
- `python -m unittest discover -s Tools/coa/tests -t Tools/coa -p "test_character_component_null_guards.py"`
- `node --test "Tools/__tests__/*.test.mjs"`；`node Tools/comment_budget.mjs`（新增注释须同步 `Tools/comment_budget.json` 基线）
- `cmake --build out/build/x64-Release --target Wow`
- `node docs/teamflow/20261221-r24/scripts/check-r24-contract.mjs`、`node docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-contract.mjs`（锚点零 diff）
- `git diff --check`
- `node docs/teamflow/20261221-r26-hairtex-nullguard/scripts/check-r26-contract.mjs`（新增：记录经缝位、守卫先于 deref、空洞保贴图且 destroy 在后、raw 链零命中、P1 keepRec、ComponentUtils/M2Model/BodyShape/渲染零 diff、改动文件不超出 §2；自带 8 条负向自检）
- `node logs/teamflow/tf-mxwz2rlz-0yz4kj/scripts/check-r26-degrade-fidelity.mjs`（QA 探针：A 降级保贴图 / A2 孪生同形 / B raw 链与缝位一致性）
回归地板：既有红 = 4 条（`DxvkTest.cpp:92`、`StreamlineTest.cpp:111`、`HotPatchTest.cpp:216`、`RealmDataTest.cpp:27`）+ r22 白名单唯一预期红（`r22_sky_contract.test.mjs`，r24 回滚所致）；本单不得新增失败，既有红不得计为修复。
新增断言（`test_character_component_null_guards.py`，沿用源扫描风格）：
1. 三个函数体内，记录必须经 `this->GetSectionsRecord(...)` 绑定为 `CharSectionsRec* const rec`，判空与 `return` 在 `->m_textureName` 之前；
2. 负向扫描：任何 `s_chrVarArray[...]…m_color[...]` 着色行直读（绕过缝位）即失败；`LoadBaseVariation` 内 `TextureCacheDestroyTexture` 必须晚于判空；
3. 复刻建表稀疏逻辑（先按 numColors 分配、只填实有记录）断言 (race4,sex0,style1,color9) 查找为 None，证明该组合在守卫前即空槽；
4. `SetPrevFacialFeature` 的 `keepRec` 判空断言（P1 回归）；
5. 降级保真：`LoadBaseVariation` 的空洞分支不得销毁贴图（QA R26-QA-01 回归）。
**待人工实机验证**（本环境无法启动客户端，未验不得写已修复）：镜像/变形外观到达不崩且出现 hole 日志；正常外观零差异；机器人排本复现路径；重登/切模型后外观一致。

## 6. 风险与回滚
- 风险：守卫位置错（落在 deref 或状态写入之后）→ 契约脚本 + 断言双保险；日志刷屏 → 仅命中时一行；把「贴图保留旧值」误判为新缺陷 → §4 与日志可证。
- 回滚：单 commit `git revert`（仅 `CharacterComponent.cpp` + 测试 + 契约脚本），无配置/数据/缓存/资产变更，无需重编 HD 资产。

## 7. 假设与待澄清
- Q1（已裁决并落地）：口径 A「保留旧贴图 + 一行日志」。返工把 `LoadBaseVariation` 的 destroy 移到判空之后，空洞时旧贴图不再被销毁（此前实现与该口径不符，见 §8 / R26-QA-01）。B（回退该 variation 的 color0）未采用。
- Q2（已裁决并落地）：三处取址统一走 `ComponentGetSectionsRecord`，与 `ComponentValidateBase` 共用同一份 `RetailRaceSectionArguments` / `Esteria::SectionArguments` 索引改写，raw 链跨改写越界读的路径消失（见 §8 / R26-QA-02）。日志仍按偏好原值输出 race/sex/var/color（不含改写后的索引），实机对表时按此理解。
- Q3：`SetBeardStyle:1972-1973` 的 `ReplaceHairTexture(1)` 硬编码是上游形状，本单只兜底不改语义；若要求「沿用当前发型」，需另立需求（发型/胡须联动面扩大）。
- Q4：日志通道沿用 `DebugLog`（`:1864` 先例）；若要求写 `Logs/gx.log` 专用通道，需另加 hook。
- Q5：`SetPrevFacialFeature` 的 keepRec 加固是否算越界——本单纳入，因同属「按索引取记录后解引用」崩溃面；若用户只批 P0，则本条单列下轮。

## 8. 返工记录 · QA 缺陷逐条处置（dev 第二轮）
| QA 编号 | 核实结论 | 处置 |
| --- | --- | --- |
| R26-QA-01（P2） | **属实**。`LoadBaseVariation` 的 `TextureCacheDestroyTexture(texture)` 在判空之前执行，且 `return` 早于 `SetDirtySections` → 空洞时旧贴图被置空且不重建，是「丢弃旧贴图」而非 §3.2 承诺的「保留」。 | destroy 下移到判空之后（`:1880-1883`）；Retail 分支改用自带 `retailTexture` 局部，保留其清理 + 标脏语义；门禁新增 degrade 判据，QA 探针 A 行转 PASS。 |
| R26-QA-02（P2） | **属实**。raw `s_chrVarArray[...].m_color[...]` 链用偏好原索引，绕过 `ComponentValidateBase`（`ComponentUtils.cpp:129`）经 `RetailRaceSectionArguments` 做的索引改写；Retail 映射但模型未激活时可越过行宽读到相邻指针槽——那不是 nullptr，判空兜不住。 | 三处统一改走 `this->GetSectionsRecord(...)`（`CharacterComponent.cpp:426` → `ComponentUtils.cpp:156`），与 validate 共用同一份改写；raw 着色行直读 3 → 0，门禁与单测各加一条零命中断言。 |
| R26-QA-03（P2） | **属实**。closeout 三文件（r24 白名单、r25 两个门禁脚本）的改动只在脚本文档内注释，本文未登记。 | §2 增补 closeout 表：三文件 + 各自理由；改动只扩面/放宽，未删任何既有判据。 |
| R26-QA-04（P3） | **属实**。§3.1/§3.3/§3.5 与 `memory.md` 的行号相对源码漂移。 | 按改后源码重记：ReplaceExtraSkinTexture `:1778`、ReplaceHairTexture `:1820`、LoadBaseVariation `:1871`、SetPrevFacialFeature `:2862`、SetHairColor `:1904`、SetHairStyle `:1933`、循环 `:2511/:2554`。 |
