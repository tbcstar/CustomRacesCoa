# r25 · r24 验收阻断项返工（BindAxisScale 锚点）— 技术变更单

- 阶段：tech ｜ 日期：2026-12-21 ｜ 分支 `CoA64` ｜ 返工基线 `af294381`（r24 交付前 `aa446694`）
- 任务夹：`docs/teamflow/20261221-r25-r24-anchor-rework/`（不新增功能 PRD，功能 AC 沿用 r24 PRD 的 AC-1..AC-13）
- 基线依赖：`docs/teamflow/20261221-r24/`（ACCEPTANCE §0/§4 列 R24-QA-05/06/07/08）
- 取代：`docs/teamflow/20261221-r24/TECHNICAL.md` §0.4 的「真实根因已定位并修复」与「残留只归 twist」两处声明；以及 r24 对 `Tools/__tests__/r22_sky_contract.test.mjs` 的白名单扩面（+14/-2）。历史夹不重写，§0.4 就地更正。

## 1. 背景与目标

r24 的 `bindAxisScale` 修正锚点取错（`C3Vector at = joint * boneMatrix;`），真实模型离线复算 13/13 对 scaled parent-child 关节仍撕裂（女 1.0009 m，worst (8,16)；男 1.1107 m，(28,38)；>5× 边 187/188）→ 本单把锚点改为 `restPivot`、把 twist 帧纳入同一修正、同步门禁与文档后重出验收。

## 2. 影响面

| 文件 | 改动 | 任务 |
|---|---|---|
| `Engine/Source/Model2/M2Model.cpp:5996-6005` | ① 锚点 `joint`→`restPivot`；③ 后乘路径同收尾 | T1/T2 |
| `Engine/Source/Retail/BodyShape.h:601-606` | ③ twist 帧不再丢掉锚点标记（1–2 行） | T2 |
| `Tools/__tests__/r24_body_shape_contract.test.mjs` | ② 断言改 restPivot；白名单扩 r25；BodyShape.h 禁区收窄 | T3 |
| `Tools/__tests__/r22_sky_contract.test.mjs` | ④ 回滚到 `aa446694` 字节（+14/-2 全撤） | T3 |
| `Tools/coa/check.bat` | ⑤ 构建前头依赖守卫（+5 行：`chcp 65001` + 探测 cl 的 `/showIncludes` 前缀与 `rules.ninja` `msvc_deps_prefix` 是否一致，不一致则重配；修复 showIncludes 前缀失配导致全树 `#deps 0`）；返工：构建结果判定改为 `if not "!ERRORLEVEL!"=="0"`（链接失败可返回负数，`errorlevel 1` 会漏判成 BUILD OK） | T5/dev |
| `Tools/comment_budget.json` | `BodyShape.h` 注释削减后移除其祖父条目（348 项） | T5 |
| `Tools/WowClient/CMakeLists.txt` | 补 `Lumenveil` 链接（`WoW` 已链接、`WowClient` 缺 → 全量重编后 10 个 LNK2001/LNK1120，既有潜伏断链）；R25-QA-02 一次性全量重编的连带修复 | dev 返工 |
| `docs/teamflow/20261221-r24/TECHNICAL.md` §0.4 | ② 撤回不实声明、补 r25 复算表 | T3 |
| `docs/teamflow/20261221-r25-…/scripts/` | 新契约与探针（`check-r25-contract.mjs`、`q25_pivot_anchor_check.py`、`q25_stale_anchor_claims.py`、`r24_pivot_fix_sim.py` 副本）+ `check-r25-header-deps.mjs`（R25-QA-02 头依赖分类门禁，check-r25-contract 调用） | T3/dev |
| `docs/teamflow/memory.md` | 约定行替换（不改 AGENTS.md） | T3 |

不改：滑杆表与 AutoMesh 系数、任何 cvar、调色板局部索引映射（`M2Model.cpp:2258`、`M2Shared.cpp:510` 现状保留）、`CapePhysics*` 文件。

## 3. 技术方案

### 3.1 ① 把修正锚点改为 restPivot
- 保留不动点目标 `joint = (restPivot * animLinear + (offset − restPivot)) * *parentMatrix`（计算式不变，这是动画后的关节世界位置）。
- `at` 改为 `restPivot * boneMatrix`：`restPivot` 是关节在本骨局部空间的坐标，其最终矩阵下的像就是「子骨自己的关节副本」；修正 `boneMatrix.d += joint − at` 后 `w'(restPivot) = joint`。静止姿态（A=I、offset=pivot）下 `joint = restPivot * *parentMatrix`，即与父链在 pivot 处重合 —— 焊接条件成立。
- 现锚点的错误：把已被父链放大的世界位置又当成本骨局部点再乘一次 `boneMatrix`，rest pose 即偏离 1.0009/1.1107 m。
- 预期（QA `anchored` 模式）：jointGap = 0.0000 m（女/男）、>5× 边 0/17、maxRatio 4.6×/15.0×；dev 用 sim 的 anchored 模式复算填表，与 QA 数字不符时以复算为准并在 §0.4 写差异。

### 3.2 ③ twist 帧套用同一修正
- 现状：`BodyShape.h:601` 置 `ProcedurallyDriven|BindAxisScale`，但 `twistSet` 分支（:606）降为 `ProcedurallyDriven`，引擎走 `local *= procedural` 后乘路径，**完全不经过锚点修正**。
- 要求：twist 帧同样满足 `w'(restPivot)=joint`，且「twist 旋转在动画之后」的乘序（`local = A·(R·M)`）与现在一致；cape/其它 `0x80` procedural 使用者零回归。
- 做法：给后乘路径加同一平移收尾，用 BodyShape 侧显式标记区分「BodyShape twist」与 cape（不得靠「procedural 是否含缩放」猜）。优先复用 bone flags 的空闲位；若 `0x200/0x400` 与 M2 骨 flags 冲突，则新增专用 setter（如 `SetBoneAnchorFlagByIndex`），不改 `SetBoneFlagsByIndex` 既有语义（cape 有调用点）。
- 门禁：twist 探针（12 滑杆 + twistSet，spine 键 4 / head 键 6）jointGap ≤1e-4 m；`CapePhysics.h`/`CapePhysicsRig.h` 零 diff。

### 3.3 ② 门禁与文档更正
- `r24_body_shape_contract.test.mjs:158`：断言改为 `C3Vector at = restPivot * boneMatrix;`，测试名/注释同步（pin 的是 restPivot 的像，目标是不动点 joint）；`R24_SOURCE_REV=aa446694` 下先红。
- 同文件白名单扩 `docs/teamflow/20261221-r25-r24-anchor-rework/`；`BodyShape.h` 从 `FORBIDDEN` 收窄为「只允许 §3.2 的 flags 行 diff」，滑杆表/AutoMesh 系数继续逐项 pin、其余文件仍禁止。
- `20261221-r24/TECHNICAL.md` §0.4：标题删「真实根因已定位并修复」；`残留（如实）` 段不得把 rest-pose 残差只归 twist；补 r25 复算表。以 `q25_stale_anchor_claims.py` exit 0 为准。
- r24 夹其余文件一字不动。

### 3.4 ④ 回滚 r22 白名单
- `git checkout aa446694 -- Tools/__tests__/r22_sky_contract.test.mjs`。
- 回滚后该条在累积分支上不可满足（它把 `git diff e2572e40` 全树限定为 r22/r23 面）；判读口径：全量 node 套件只允许这一条预期红，且失败输出的 stray 必须全部落在 r24/r25 允许面内 —— 由 `check-r25-contract.mjs` 断言该形状，防止它掩盖别的越界。
- 保留调色板局部索引映射这处刻意偏离（r24 契约第 1/2 条继续 pin）。

## 4. 行为兼容性影响
- 用户可见：缩放/滑杆下网格位置改变（尖刺与拉丝消失，即修复本体）；无新 UI、无新 cvar、无开关，滑杆值域与显示装备能力不变。
- 非目标：twist 旋转乘序、cape 物理、其它种族/默认外观既有行为；调色板映射偏离保留。
- 功能 AC：不新增、不改 r24 PRD AC-1..AC-13 文本；r25 只重列状态（ACCEPTANCE 分列已离线/待人工实机）。

## 5. 回归与验证计划
1. `cmake --build out/build/x64-Release --target Wow` → exit 0。
2. `python docs/teamflow/20261221-r25-…/scripts/q25_pivot_anchor_check.py` → exit 0：`source anchor: anchored`、两模型 `jointGap=0.0000 m`、`RESULT: PASS`。
3. `python …/scripts/q25_stale_anchor_claims.py` → exit 0。
4. `node --test Tools/__tests__/r24_body_shape_contract.test.mjs` → 全绿（先做 `R24_SOURCE_REV=aa446694` 的红证明）。
5. `node --test "Tools/__tests__/*.test.mjs"` → 仅 r22 whitelist 一条预期红（stray ⊆ 允许面）。
6. `node docs/teamflow/20261221-r25-…/scripts/check-r25-contract.mjs` → exit 0。
7. `node Tools/comment_budget.mjs` → OK；`python -m unittest discover -s Tools/coa/tests -t Tools/coa -p "test_r24_*.py"` → 全过。
8. `cmd /c Tools\coa\check.bat`（需 VCVARS）→ 仅既有红 `DxvkTest.cpp:92`、`StreamlineTest.cpp:111`。
9. `git diff --check` 干净；`git diff aa446694 -- Engine/Source/Model2 Engine/Source/Retail/BodyShape.h` 只出现 §3 的 hunk。
10. 部署件 `D:/Game/ascension-live - 副本/CoA64.exe` 哈希仍 `B95EA8C2…096F`；新构建 `bin/Win/CoA64.exe` 记 mtime/SHA256。
11. 实机 AC-2/3/4/5/7/8/9/10/12 全部记「待人工实机验证」，未回填不得写通过。

回归下限：13/13 对 jointGap = 0；女/男 >5× 边 = 0/17、maxRatio ≤4.6×/15.0×（或复算值 + 说明）；无新增红。

## 6. 风险与回滚
- 风险：① 影响所有 BindAxisScale 骨（非至高岭也走该路径）→ 其它种族实机矩阵兜底；③ 新标记位可能与 M2 骨 flags 冲突 → 先查 `boneFlags & 0x…` 全表；④ 预期红可能被误读为新增失败。
- 回滚：①与②必须同批回滚（只回滚一边会让门禁自相矛盾）；③独立 commit 可单独 revert；④是测试文件单行回滚。
- 提交拆分：C1 ①锚点；C2 ③twist；C3 ②+④门禁/文档 + memory。每 commit 独立可回滚。

## 7. 假设与待澄清
- Q1（门禁口径，用户拍板）：r22 白名单回滚后全量 node 必出一条预期红。A（默认，本单采用）记为既有/预期红、允许面由 r25 契约接管；B 把 r22 测试改为「字节 pin 自己的文件」以恢复全绿 —— 但这又改动了 r22 测试，与 ④ 冲突，影响面 +1 文件。
- Q2（twist 标记实现）：flags 空闲位 vs 新增专用 setter。判据相同（gap ≤1e-4 + 乘序不变 + cape 零回归）；要最小 diff 选位，要不碰 flags 语义选 setter（+1 处调用点）。
- Q3：本环境不能启动客户端，实机矩阵仍为「待人工实机验证」，除非人工提供可运行客户端。
- 其它：若 `0x400` 等位已被 M2 骨 flags 占用，按 Q2 的 setter 分支处理，不改验收判据。
