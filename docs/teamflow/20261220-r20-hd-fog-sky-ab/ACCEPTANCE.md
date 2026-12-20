# r20 验收报告 · 上游雾/天空判据接入（`hdPostfxFogRef`）

- 需求夹：`docs/teamflow/20261220-r20-hd-fog-sky-ab/`（`meta.json`：req-20 / runId `tf-mxv2rfrs-okvk6h` / mode=tech）
- 验收依据：**本需求无 PRD.md**（技术驱动返工）⇒ 契约 = 同夹 `TECH-CHANGE.md`；基线 `b953f428`，分支 `CoA64`
- 验收时间：2026-12-20 08:28–08:31。下表所有 PASS 均为验收环节**独立复跑**所得，不以 QA / DEV 自述代替证据。

## 0. 结论摘要

工程面交付完整：开关默认 `0` 在真机 Vulkan 计算上**逐通道位级等于基线**（0/3072），三条判据各自可独立归因，`Composite` 单一实现且两处调用同步，边界模块零 diff，白名单外零未声明改动，部署件 SHA 与工作区一致且二进制内确实含新 cvar。**无 P0/P1/P2 缺陷**。

但本单的**目的性问题仍未回答**：哪条判据能改善 AR 幽影谷泛白、哪条会回退、R18-QA-01 碎块是否同源 —— `TECH-CHANGE.md` §3.5 的 8×6 结论表 48 格全为「待人工实机验证」，碎块同源判定未做；契约文档 §5.1 另残留两处与现状相抵的旧结论。因此判**有条件通过**：条件满足前，任何「画面已改善」的表述都不被接受，只能表述为「判据已接入且默认零影响」。

## 1. 本轮独立复跑的验收证据

| # | 命令 | 退出码 | 结果（逐字要点） |
|---|---|---|---|
| 1 | `git diff --name-only b953f428` / `git status --porcelain` | 0 | 5 改动（`HdFog.cpp`、`Fog.comp`、`Spirv.inc`、`.gitignore`、`memory.md`）+ 1 任务夹；无构建产物/缓存 |
| 2 | 边界文件 `git diff --numstat b953f428 -- <file>` | 0 | `HdFog.h`、`HdStages.cpp/.h`、`WorldFrame.cpp`、`Effects.cpp`、`comment_budget.json`、`HdGrade/HdSky/HdBloom.*`、`HdFrame.h` 全部 **ZERO-DIFF** |
| 3 | `python …/check-r20-fogref-gpu.py` | 0 | `R20 FOGREF GPU CHECK PASS`（AMD RX 9070 XT / Vulkan 1.4.367）：`mask0 kFogSingle/kFogMarch` 与基线 **differing channels=0/3072**；bit2 天空回原色、`kFogMarch` 天空 `(0,0,0,1)`、非天空 0 差异；bit4 只动水前表面、天空 0 差异；mask5 地面 0 差异 |
| 4 | `node …/check-r20-fogref-contract.mjs` | 0 | `54 asserts; mask 0 keeps the base expression, bits 1/2/4 are one site each, Spirv.inc matches its .comp`；`Spirv.inc` 834285 B / sha256 `a2377675…` |
| 5 | `node …/check-r20-scope.mjs` | 0 | `8 paths inside the whitelist or declared as carried; 1806 added lines (7 comment-only) … no donor identifier`；70 个 donor 文件 12 词指纹 |
| 6 | `python …/check-r20-metrics-parity.py` | 0 | `RESULT: PASS (6/6)`：亮度口径 = RGB 三通道算术平均，`hi245_max` 仅诊断 |
| 7 | `node Tools/comment_budget.mjs` | 0 | `OK, 353 grandfathered files` |
| 8 | `COMMENT_DIFF_BASE=b953f428 node --test "Tools/__tests__/*.test.mjs"` | 0 | `# pass 25 # fail 0` ⇒ 本单增量注释零命中 |
| 9 | `node --test "Tools/__tests__/*.test.mjs"`（默认基） | 1 | `# pass 24 # fail 1`，红项 = 连续注释超限；`git show b953f428:<file>` 证实 offender 是 `HdStages.h:1-11` 与 `HdStages.cpp:1-5`，**均为基线内容、本单未碰**（已登记待办） |
| 10 | `Get-FileHash` 部署件 vs `bin/Win/CoA64.exe` | - | 两侧均 `A69803D26AE8…A51C`，mtime 均 08:23:20，晚于全部源码（HdFog.cpp 08:04:57 / Fog.comp 08:01:45 / Spirv.inc 08:01:52） |
| 11 | 读部署件字节查 `hdPostfxFogRef` | - | **FOUND** ⇒ 部署的确是含新 cvar 的构建，非同名旧包 |
| 12 | `git check-ignore -v Data WTF` / `git ls-files Data/ WTF/` | 0 | `.gitignore:424:/Data/`、`:425:/WTF/` 生效；根级两目录跟踪文件各 0 ⇒ 不会误伤资产 |

**验收未复跑**（以产物互证代替）：`cmake --build`、`Tools\coa\check.bat`（构建由 dev 报告 exit 0，产物时间戳/内容/SHA 三者互证；`check.bat` 两次连跑计数不稳，属环境 flake）。

## 2. 契约项逐项验收（依据 `TECH-CHANGE.md`）

| 契约项 | 判据 | 结果 |
|---|---|---|
| §3.1 开关 | `hdPostfxFogRef` 默认 `"0"`、`Int(cvar,0,7,0)` 钳位、与 `hdFog` 同门 | 通过（`HdFog.cpp:470`、`:514`） |
| §3.2 数据通路 | `Parameters` 尾部 `Row flags` + `static_assert == 37*16`；**不新增 binding/工作图/pass** | 通过（`HdFog.cpp:43`、`:45`；`Fog.comp` 的 `binding=16` 仅结构体加 `vec4 flags`，无新 binding） |
| §3.3 C1 | 位 1 为第二分支，判定在 clamp 之前，默认支路 `raw>=0.998046875` 原样 | 通过（`Fog.comp:80`；GPU mask0 位级相等） |
| §3.3 C2 | `Scatter` 早退 **且** `Composite` 天空直通（签名 `(sceneRGB,fogLT,sky)`），`c_vp.z<=2.5` 保住 debug 3 | 通过（`Fog.comp:105`、`:171`、`:173`；两处调用 `:203`/`:278` 已同步；`Composite` 全文仅 1 处定义） |
| §3.3 C3 | 水面只切天，默认口径 `(ray.sky || t < ray.dist)` 原样 | 通过（`Fog.comp:91`；GPU bit4 天空 0 差异） |
| §3.3 保底 | `BoundSun` 与 C1 肩部未删除 | 通过（`Fog.comp:97` 仍有定义，三处调用；契约闸逐条断言） |
| §3.4 默认等价 | 开关全零 ⇒ 逐像素一致 | 通过（GPU 0/3072，两个 pass 全texel） |
| §3.5 A/B 结论表 | 8 组位掩码 × 6 列实测回填，不得推断 | **未完成（0/48 格）** |
| §3.6 碎块同源判定 | 四图并列 + 两红框 ROI 掩膜命中率 | **未做** |
| §5 回归地板 | 构建 / 单测 / comment_budget / check.bat / 重编 Spirv | 通过（增量面全绿；默认基红项已归因基线并登记） |
| §8 提交面 | 白名单外零未声明改动 | 通过（范围闸 exit 0；`.gitignore` 为已声明 carried fix） |
| §6 回滚 | 默认 0 即等价于无该路径，无迁移/无配置变更 | 通过（默认值与 `hdFog` 同走 `OptionCVars`，均在 Config.wtf） |

## 3. 继承的 r18 验收项（本单可触及面）

| AC | 本轮结论 |
|---|---|
| AC-2 白天 AR 幽影谷同机位 top35<200 / ≥245 ≤2% / 无成片 255 | **未验**（无同机位新截图；量化装置可用，`qa2-user-before.png` 同帧 hi245 0.77% 复现 0.75±0.2） |
| AC-3 不整体压暗 | **未验**（历史复算：以 r18 白天图为基线该分支判 FAIL，说明不是橡皮章；但不能代替 r20 结论） |
| AC-5 碎块同源判定 | **未做** |
| AC-6/AC-7 同源处理 / 不同源独立方案 | **未验**（依赖 AC-5） |
| AC-8 不关效果/不降参/不改阈值 | 通过（静态）：`HdGrade/HdSky/HdBloom` 零 diff；`hdFog=1`、`hdFogDensity=3`、`hdFogSun=1`、`hdFogAmbient=4.75`、`hdFogShadow=1` 默认未动；`0.998046875` 判据仍在默认支路 |
| AC-9 三模式回归 | 部分：shader 层默认支路与基线位级相等（强证据）；**Lumenveil / 原本[Vulkan] 逐像素一致与 AR 不过曝未实机验** |
| AC-10 多时段/场景 | 未验（夜晚 / r6 沙漠 / 转向 / 21:40 (44,72)） |
| AC-11 性能 p50 ≤5% 劣化 | 未验（无采样）；结构上未新增 binding/工作图/pass，无新增 GPU 资源 |
| AC-12 部署可核 | 通过（SHA 一致、mtime 晚于源码、二进制含 `hdPostfxFogRef`）；**截图须出自该 exe 仍无留证** |
| AC-13 用户 ≤6 步流程 | 未验（契约已定义分工与逐步命令，待执行） |

## 4. 架构一致性（强制检查）

- **按蓝图落地**：三条判据同处 `Fog.comp` 单编译单元，解码点唯一（`:39` `#define c_ref` + `:42` `RefBit()`），使用点仅 `:80/:105/:173`；`Composite` 未复制第二份；C++ 侧 `flags` 行唯一写入（`HdFog.cpp:283`），注册/钳位/`hdFogInfo` 文本（仅非 0 追加 ` ref=%d`，`:558`）均按契约。
- **零改动边界**：`HdFog.h`、`HdStages.cpp/.h`、`WorldFrame.cpp`、`Engine/`（含 `Effects.cpp` 的 4096B 常量区）相对基线零 diff ⇒ 公共 API、帧序、调度层未被触碰；第 37 行常量确为零成本。
- **重复实现检查**：diff 新增行内 `Visuals::Current()==AzerothRemastered` 判断 **0 处**（未新增第 5 份 AR 门副本）；未拆第二个 `.comp`；未新增 binding/工作图。
- **接口一致性**：`OptionCVars::Register/Int` 签名与调用处一致，链接产物存在（exe 08:23:20）⇒ 无未解析符号。
- **判定：符合蓝图，无架构级返工项。**

## 5. 缺陷与开放项（本轮复核后）

| 编号 | 级 | 内容 | 处置 |
|---|---|---|---|
| ACC-01 | P3 | `TECH-CHANGE.md` §5.1 残留两处与现状相抵的旧结论：第 81 行与第 82 行重复的「2.」条目（一旧一新，旧句仍写「唯一红项…`HdStages.cpp:1` 5 行」）；第 84 行仍写 `Data/`、`WTF/`「仓库未 ignore 此二者」，而 `.gitignore:424-425` 已 ignore | 契约文档订正（条件 2）；不影响代码结论 |
| ACC-02 | P3 | 位 1 的语义方向：单独开 bit1 会把 `0.998..0.99999` 带**踢出**天空类（1152 通道变化）⇒ 该带被雾压暗，方向与 AC-2「恢复本色」相反；`bit2` 救不回该带 | 回填结论表时**不得把 bit1 记作修复项**（QA-06 口径，已复证） |
| ACC-03 | P3 | r18/r19/r20 各留一份 scope/metrics 脚本副本，口径靠「复制不改常量」纪律维持 | 接受；后续如需单一来源，另开重构需求 |
| ACC-04 | P3 | 既有基线红项（`HdStages.h:1-11`、`HdStages.cpp:1-5` 连续注释）使默认基 24/25 | 已登记 `docs/teamflow/memory.md` 待办，需独立需求清理；本单受边界约束不得改 |

P0/P1/P2：**未发现**。

## 6. 验收条件（满足前不得对外称「已修复」）

1. **人工实机回填（阻断性）**：按 `TECH-CHANGE.md` §5「实机分工」用 `D:\Game\ascension-live - 副本\CoA64.exe`（SHA `A69803D2…`）在 AR 幽影谷 (45,74)、14–15 点同机位取图，回填 §3.5 的 8 组位掩码 × 6 列；并完成碎块同源判定（`hdFog 0` / `hdFogDebug 5` / `hdFogDebug 2` / 位 2·4·6 并列 + 两红框 ROI 掩膜）。回填前全表保持「待人工实机验证」，AC-2/3/5/6/9/10/11/13 不得判通过。
2. **契约文档订正**：删除 `TECH-CHANGE.md` §5.1 第 81 行被第 82 行取代的旧「2.」条目，并把第 84 行的 `Data/`、`WTF/` 表述改为「已由 `.gitignore:424-425` 根级 ignore」。
3. **口径纪律**：回填时 bit1 不得记为修复项（见 ACC-02）；`hi245` 一律用亮度（RGB 均值），`hi245_max` 只作诊断。

## 7. 意见与遗留

- 本单是**评估路径**，不是视觉修复交付：默认值一律保持 `0`，是否把某位转正为默认属用户裁决（`TECH-CHANGE.md` §7.4）。
- 部署件当前 SHA 与工作区一致且含新 cvar，可直接用于人工补测；补测结束请把 `hdPostfxFogRef` 恢复 `0`（不改 Config.wtf 手工编辑，走聊天栏命令）。
- 回滚成本极低：`hdPostfxFogRef=0` 即等价于该路径不存在（GPU 已证 0/3072），或单 commit `git revert`；无数据迁移。
- 遗留待办已在 `docs/teamflow/memory.md` 登记（8 组 A/B + 碎块同源；基线连续注释清理）；本次验收另需补记 ACC-01 文档订正与 ACC-02 口径纪律。

验收结论：⚠️ 有条件通过