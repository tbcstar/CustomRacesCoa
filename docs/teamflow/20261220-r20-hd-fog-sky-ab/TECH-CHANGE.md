# 技术变更单 · r20 上游雾/天空判据接入（B-1）

基线依赖：`docs/teamflow/20261220-r19-hd-postfx-port`（B-0 编排层，HEAD `b953f428`，分支 `CoA64`）。本单属技术驱动返工，不开新功能 PRD。

## 0. 背景与目标

把上游 `HdVulkanFog.comp` 的三条判据（天空判据口径 `:159`、天空零雾 `:187-188`、水面切天 `:164-171`）接成走 `HD::Stages` 的默认关闭评估路径 `hdPostfxFogRef`，并用同机位量化 A/B 回答：哪条能改善 AR 幽影谷泛白、哪条会回退、是否与 R18-QA-01 碎块同源。

## 1. 影响范围

改（5 类）：
- `WoW/Source/WorldClient/HD/Shaders/Fog.comp`：三条判据各加一条**受开关约束的第二分支**，默认支路逐字保留。
- `WoW/Source/WorldClient/HD/Shaders/Spirv.inc`：`Compile.py` 生成，与 `.comp` **同 commit**。
- `WoW/Source/WorldClient/HD/HdFog.h/.cpp`：cvar 注册、`Parameters` 增一行、`BuildLayers` 填位；pass 链不动。
- `Tools/comment_budget.json`：仅当新增注释；`node --test` 把关。
- `docs/teamflow/20261220-r20-hd-fog-sky-ab/`、`docs/teamflow/memory.md`。

不动（硬边界）：`HdStages.h/.cpp`、`WorldFrame.cpp:1890` 唯一调用点、`Engine/` 专有层、`HdBloom/HdGrade/HdSky`、磁盘管线缓存 / 8192 开放寻址索引 / constant 代际 / Stall 看门狗。

## 2. 事实核对（可复查）

- 上游 `…\hd\shaders\fog\HdVulkanFog.comp`：`:159` `ray.sky = raw >= 0.99999 || ray.zv >= c_cam.w`；`:160` clamp；`:187-188` `if (ray.sky && fog.flags.w != 0u) return vec4(0,0,0,1)`；`:164-171` 水面**只切 sky**；`:125-126` PhaseFe 精确 HG（本单不接）。上游 cvar `hdRenduCielBrume`（`HdVulkanFog.cpp:1322`，默认 1）。
- 本仓 `Fog.comp:76` `raw >= 0.998046875`、`:77` clamp、`:84-87` `(ray.sky || t < ray.dist)`、`:92` BoundSun、`:166-173` C1 肩部、`:114` sky 走满雾程（D=c_range.x）。
- `HdFog.cpp:39-43` 参数块 = `r[34]+viewport+extra`；`r[0..23]` 层参数、`r[24..32]` 阴影矩阵、`r[33]` 阴影，`viewport.w`/`extra` 四通道均已占用 ⇒ 判据位必须新增一行。
- `HdFog.cpp:46` `enum Pass{Single,March,Blur,Composite}`；`:525-534` 默认走 3 pass，debug 1/2/4/5 走 Single。
- 量化装置仍在（r19 运行夹已归档、项目内已删）：`$DSH_HOME/teamflow/ws-CustomRacesCoa-8a65672c/logs/tf-mxur4w91-ev4zux/scripts/r19_metrics.py`；r18 同机位截图仍留 `logs/teamflow/tf-mxugv5xl-kectub/shots/`（`r18-baseline.json` 未留 ⇒ 基线由截图重算）。

## 3. 技术方案

1. **开关**：`hdPostfxFogRef`，位掩码 `0..7`，默认 `"0"`，`CATEGORY_GRAPHICS`，与 `hdFog` 同门（AR visuals 才生效）。位 1=天空判据口径、位 2=天空零雾、位 4=水面切天；可叠加，便于单判据归因。
2. **数据通路**：`Parameters` 末尾增 `Row flags;`（std140 紧跟 `extra`），`Fog.comp` 加 `#define c_ref fog.flags`；`BuildLayers` 里 `p.flags.x = <位掩码>`。不新增 binding / 工作图 / 描述符，pass 链与调度不变。
3. **三条判据都是第二分支**（开关全零时代码路径与 `b953f428` 逐字相同）：
   - C1（位 1）：`Fog.comp:76` 换成 `c_ref.x != 0 ? (raw >= 0.99999 || zv >= c_cam.w) : (raw >= 0.998046875)`；判定必须在 `:77` clamp **之前**，与上游 `:159/:160` 同序。
   - C2（位 2）：`Scatter` 对 sky 早退 `vec4(0,0,0,1)`。**必须同时**让 `Composite` 对 sky 直通：现 `:167-172` 的 `×0.75` 与 C1 肩部作用于所有像素，只做 Scatter 早退会把天空压暗，与 AC-6「无新暗块」冲突。直通需把 sky 标记传进 `Composite`（该函数当前只吃 `sceneRGB, fogLT`）⇒ 改签名，仅开关内走新支路。
   - C3（位 4）：`Fog.comp:84-87` 条件收窄为 `t > 0.0 && ray.sky`（上游口径：只切天，不改已绘水面的雾深）。
   - `:92` BoundSun 与 `:166` C1 肩部**不得删除**，只允许在 C2 的天空直通支路内被旁路。
4. **零视觉变化的证明方式**：开关=0 ⇒ `c_ref` 全零、分支全假、算式逐字相同 ⇒ 期望逐像素一致；验收以三模式对比为准，不接受「看着一样」。
5. **A/B 结论表**（dev 填；行=位掩码 0/1/2/4/3/5/6/7，列=top35 三通道均值、≥245 占比、成片 255、bottom35、碎块 ROI 命中率、结论一句）。cvar 是运行期开关 ⇒ **同 exe、同机位、同时段**（AR 幽影谷 (45,74)，14–15 点）即可，无需重编。
6. **碎块同源判定**（沿用 r18 AC-5 口径，禁止凭观感）：同机位并列 `hdFog 0`、`hdFogDebug 5`（raw 16bit）、`hdFogDebug 2`、以及位 2/4/6 组合图；比较两处红框 ROI 的深紫/近黑掩膜命中率。位全开仍不变 ⇒ 判**不同源**，另出独立修复方案（根因 file:line / 最小改动 / 验收 / 风险 / 后续任务），不夹带进本单。

### 3.5 A/B 结论表（dev 回填状态：2026-12-20，全部「待人工实机验证」）

口径：同 exe、同机位（AR 幽影谷 (45,74)，14–15 点）、同时段；列 = `r20_metrics.py`（THUMB 240x130 BOX、top35 三通道均值、**≥245 占比 = 亮度≥245**（RGB 三通道算术平均，r18 PRD 定义；AC-2 上界 2%）、成片 255 8 连通块 ≥1%、bottom35 与 r18 同条件 90% 线）。`hi245_max`（任一通道 ≥245）只作诊断记录，不作判据（同帧虚高 3–16 倍）。

| 位掩码 | top35 (R,G,B) | ≥245 占比 | 成片 255 | bottom35 (R,G,B) | 碎块 ROI 命中率 | 结论 |
|---|---|---|---|---|---|---|
| 0（默认基线） | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 |
| 1（sky 口径） | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 |
| 2（天空零雾） | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 |
| 4（水面切天） | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 |
| 3（1+2） | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 |
| 5（1+4） | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 |
| 6（2+4） | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 |
| 7（全开） | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 | 待人工实机验证 |

未回填原因：本单执行环境无法无人值守启动客户端并取同机位截图（§5「实机分工」由用户执行），8 行 × 6 列一律记「待人工实机验证」，**不做任何推断**。碎块同源判定同样未做（需 §3.6 的并列图：`hdFog 0` / `hdFogDebug 5` / `hdFogDebug 2` / 位 2·4·6）。

量化装置可用性冒烟（不是本单结论）：对 r18 遗留同机位截图 `logs/teamflow/tf-mxugv5xl-kectub/shots/t2b-day-12.png`（2416x1389，**旧二进制**）跑 `r20_metrics.py` → top35 (195.6, 141.7, 191.2)、亮度≥245 4.68%（`hi245_max` 诊断列 33.09%）、成片 255 0.12%、bot35 (47.8, 43.1, 42.2)；AC-2 在 hi245 一项判 FAIL、AC-3 因无基线 PENDING（exit 1）。说明口径与退出码约定正常，可用于回填；该组数字属 r18 基线参照，不得当作位掩码任一格的结论。口径修正前此处记的 33.09% 是 `max(c)` 列，与 PRD 定义不符，见 §5.1 第 9 条。

## 4. 行为兼容性（用户可见影响）

默认零变化：`hdPostfxFogRef=0` 时不改 `hdFog/hdFogDebug/hdGrade/LUT 8248427/strength/0.998046875 判据`，帧序不变，三模式逐像素一致。
**唯一可能的用户可见变化**（仅在开关非零时）：天空不再被 `Composite` 的 `×0.75 + 肩部` 压暗，天空色更接近原色、整体更亮——这是 C2 的必带副作用，必须在 A/B 表单独量化，防止反向过曝（≥245 回升）。若该副作用不可接受，C2 结论应记为「不可采用」。

## 5. 回归与验证计划

每步必过（regression floor）：
1. `cmake --build out/build/x64-Release --target Wow`（exit 0）
2. `node --test "Tools/__tests__/*.test.mjs"`
3. `node Tools/comment_budget.mjs`（新增注释同步基线）
4. `Tools\coa\check.bat`
5. 改 shader 时：`python WoW/Source/WorldClient/HD/Shaders/Compile.py C:\Users\yuan\AppData\Local\Temp\glslang-16.6.0\bin\glslang.exe`；确认只变 kFog* 段；**改后删 `HdFog.cpp.obj` 强制重编**（`logs/teamflow/*/…` 目录无依赖边，memory.md:12 教训）。
6. 新脚本（dev 落 `logs/teamflow/tf-mxv2rfrs-okvk6h/scripts/`，瞬态）：`check-r20-fogref-contract.mjs`（默认 0、三位独立、BoundSun/C1 肩部未被删、`.comp`↔`Spirv.inc` hash 绑定）、`check-r20-scope.mjs`（§8 白名单外零未声明改动 + 无上游源码/注释片段）、`r20_metrics.py`（从归档 r19 版本复制，不改口径）。

地板：AC-2（top35 三通道 <200、≥245 ≤2%、无成片 255）、AC-3（bottom35 ≥ r18 同条件 90%）、AC-9（Lumenveil 与原本 `[Vulkan]` 逐像素一致，AR 不过曝、三模式不全黑无新报错）。
实机分工（沿用 r19）：用户跑 `D:\Game\ascension-live - 副本\CoA64.exe`（SHA256 应等于 `bin/Win/CoA64.exe`）取同机位截图，≤6 步、每步一条聊天栏命令 + 一张截图，结束时恢复默认。**未回填则结论记「待人工实机验证」，不得声称视觉已改善**。

### 5.1 本单实跑结果（2026-12-20，CoA64 @ b953f428 + 本单改动）

1. 构建：删 `out/build/x64-Release/WoW/Source/WorldClient/CMakeFiles/WorldClient.dir/HD/HdFog.cpp.obj` 后 `cmake --build out/build/x64-Release --target Wow` → exit 0（重编 HdFog.cpp 通过 `37*16` static_assert，link WorldClient.lib 与 `bin/Win/CoA64.exe`）。本机 pwsh 的 PATH 无 cmake/ninja，须先套 `vcvars64.bat` 并用 CMakeCache 记录的绝对路径（`C:/Program Files/Microsoft Visual Studio/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe`，生成器 Ninja）。
2. `node --test "Tools/__tests__/*.test.mjs"` → 默认基（`HEAD~1`）24/25；唯一红项 `no commit adds a comment run longer than the limit` 指向 `HdStages.cpp:1` 的 5 行头注释（`b953f428` 已提交内容、白名单外，未改，见 §8）。同命令加 `COMMENT_DIFF_BASE=b953f428` 重跑 → 25/25（证明本单增量注释合规）。
2. `node --test "Tools/__tests__/*.test.mjs"` → 默认基（`HEAD~1`）24/25；红项 `no commit adds a comment run longer than the limit` 实测两个既有 offender（均由 `b953f428` 引入、本单未碰）：`HdStages.cpp:1` 5 行、`HdStages.h:1` 11 行。`HdStages.h` 被契约闸「相对 BASE 零 diff」+ §1 硬边界锁死，本单不得改，故按 QA-05 备选登记独立任务（`docs/teamflow/memory.md` 待办）并修正归因（§8.1）；本单增量命中数为 0。同命令加 `COMMENT_DIFF_BASE=b953f428` 重跑 → 25/25。
3. `node Tools/comment_budget.mjs` → exit 0（353 grandfathered files）。首轮曾红：`OVER WoW/Source/WorldClient/HD/HdFog.cpp:37 3 > 2`（新注释误写成 3 行），已压回 2 行。
4. `Tools\coa\check.bat`（需 `$env:VCVARS` 指向 `vcvars64.bat`）→ 1100 tests，两次连跑分别 2 / 4 failed checks。失败项固定在环境相关套件：`CoA/Tests/DxvkTest.cpp:92`、`CoA/Tests/StreamlineTest.cpp:111`、`CoA/Tests/RealmDataTest.cpp:27`、`CoA/Tests/HotPatchTest.cpp:216`（DLL/Data 路径与环境状态依赖，两次计数不同），均不触及本单改动的 HD 雾/天空路径与其常量块 ⇒ 判既有环境 flake，非本单引入。该套件会留下未跟踪产物 `Data/area-52*`、`WTF/{Custom,Escaped.json,HotPatch.txt}`（仓库未 ignore 此二者），交付/验收跑完须删除，否则混入提交面。
5. `python WoW/Source/WorldClient/HD/Shaders/Compile.py C:\Users\yuan\AppData\Local\Temp\glslang-16.6.0\bin\glslang.exe` → exit 0；`Spirv.inc` 834285 B、sha256 `a2377675903d441686dc75b8d7ae58ce1e56654b32b6c6244d3a657d2a998425`；仅 kFogSingle/kFogMarch/kFogBlur/kFogComposite 段变化，kFogProbe 与其余 shader 数组零变化。
6. `node logs/teamflow/tf-mxv2rfrs-okvk6h/scripts/check-r20-fogref-contract.mjs` → exit 0，54 asserts（含「临时目录重跑 Compile.py 与 committed `Spirv.inc` 逐字节相等」）。
7. `node logs/teamflow/tf-mxv2rfrs-okvk6h/scripts/check-r20-scope.mjs --self-test` → exit 0（22/22）；`…/check-r20-scope.mjs` → exit 0（相对 `b953f428` 6 路径全在白名单，1806 added lines 无 donor 标识，70 个 donor 文件 12 词指纹）。
8. 未验证（明确留空，不得推断）：8 组位掩码同机位 A/B、碎块同源判定、AC-2/AC-3/AC-6/AC-9 的实机像素结论 —— 本单执行环境无法启动客户端取同机位截图，见 §3.5。
9. （QA 修复轮）`r20_metrics.py` 的 `hi245` 由 `max(c)>=245` 改回 r18 PRD 定义「亮度 = RGB 三通道算术平均 >= 245」：同帧 `qa2-user-before.png` 由 12.23% → 0.77%（AC-1 记录 0.75%±0.2 复现；原 16 倍差是口径错用，不是画面差，AC-1 记录值未改）。`hi245_max` 保留为诊断列（12.23%，证明历史数字来源）。新增 `--exclude-hud` / `--sun cx,cy,r` / `--exclude x0,y0,x1,y1` 满足 AC-2 括注「剔除 HUD 与太阳盘本体/紧邻光晕」：忽略区在缩略前涂黑、仅作用于 top35，为 0 时判定与旧版逐字相同。门禁 `scripts/check-r20-metrics-parity.py`（6/6，exit 0）。
10. （QA 修复轮）QA-01：`HdStages.cpp` 头注释回滚为 `b953f428` 原文，`check-r20-scope.mjs` 与 `check-r20-fogref-contract.mjs` 恢复 exit 0。QA-03：`.gitignore` 补根级 `/Data/`、`/WTF/`（客户端与 `check.bat` 副产物），按 §8 carried-fix 声明。QA-05：既有红项改为「两个 offender + 已登记独立任务 + 修正归因」，门禁 `scripts/check-r20-comment-floor.mjs`。

## 6. 风险与回滚

- R1 C2 引入新过曝或新暗块：唯一入口是开关位 2；表里必须给出 sky 区与两个碎块 ROI 的前后数，不能只看 top35。
- R2 位掩码语义被误用（7 连开被当成「就是上游」）：文档与 `check-r20-fogref-contract` 钉死单判据归因；结论表逐位可读。
- R3 `.comp` 与 `Spirv.inc` 不同步 / obj 未重编（r16 教训）：同 commit + 删 obj + 脚本 hash 校验。
- R4 GPL：`Engine/` 零新增文件；`HD/` 沿用目录既有 SPDX 头，只按算法含义自写，不复制上游源码/注释/常量表。
- R5 结论被当验收：本单只产评估路径与结论表，默认值不动；R18-QA-01 是否关闭由用户按同源结论裁决。
- 回滚：`hdPostfxFogRef` 默认 0（等价于不存在该路径）+ 单 commit `git revert`；无数据迁移、无配置变更。

## 7. 假设与待澄清

1. **C2 是否允许改 `Composite` 签名（需要用户裁决）**：只做 `Scatter` 早退会压暗天空，与上游「天空保留自身色彩」不同义。若用户要求 C2 严格只碰 Scatter，则 C2 结论应记为「口径不可移植」，天空亮度交给路线 A。
2. **判据范围**：需求只点名三条；上游 `:125-126` PhaseFe 精确 HG 不纳入。若要求一起 A/B，需另开位（本单已占用 3 位，剩 1 位可扩）。
3. **基线口径**：`r18-baseline.json` 随 r18 运行夹清理未留，本单基线用 `logs/teamflow/tf-mxugv5xl-kectub/shots/` 的 r18 同机位截图重算；若要求与 R18-ACCEPTANCE 数字逐位一致，需先补回该 json。
4. **结论的用途**：默认一律保持 0。即使某位显著改善泛白，也不在本单改默认值——是否转正为默认路径属用户裁决（可为下一需求）。

## 8. 提交面（白名单之外的声明）

白名单：`WoW/Source/WorldClient/HD/Shaders/Fog.comp`、`…/Shaders/Spirv.inc`、`…/HD/HdFog.h`、`…/HD/HdFog.cpp`、`Tools/comment_budget.json`、`docs/teamflow/20261220-r20-hd-fog-sky-ab/`、`docs/teamflow/memory.md`。白名单外任何路径须在本节追加「路径 + 相对 `b953f428` 的 diff sha1」声明，再改一次即判越界。

### 8.1 本单落定（dev 回填，2026-12-20）

- 实际改动面（相对 `b953f428`，6 路径）：`WoW/Source/WorldClient/HD/HdFog.cpp`、`…/HD/Shaders/Fog.comp`、`…/HD/Shaders/Spirv.inc`、本任务夹 `TECH-CHANGE.md` 与 `meta.json`、`docs/teamflow/memory.md`。
- 白名单内但零改动：`…/HD/HdFog.h`（cvar 属 .cpp 内文件级细节，公共 API 不扩）、`Tools/comment_budget.json`（新注释压到 2 行后无需同步基线）。§1 把 `HdFog.h/.cpp` 写成一体，实际只 `.cpp` 有 diff。
- 白名单外未声明改动：无（`check-r20-scope.mjs` exit 0，6/6 路径命中白名单）。

<!-- r20:carried-fixes -->
| 路径 | diff sha1 | 理由 |
| --- | --- | --- |
| `.gitignore` | a1ff7f19f9921baf22466852cf3e68e6f3a58804 | QA-03：`Tools\coa\check.bat` 落 `Data/`、`WTF/` 副产物未 ignore，收尾提交会误入库；仅两行根级 ignore，不属 r20 本体逻辑 |
<!-- r20:carried-fixes end -->
- 白名单外已知缺陷（两个，均按边界上报、本单未修，已登记独立任务）：`WoW/Source/WorldClient/HD/HdStages.cpp:1`（5 行连续 `//`）与 `WoW/Source/WorldClient/HD/HdStages.h:1`（11 行连续 `//`），来自 `b953f428`（r19 运行遗留），使 `node --test` 默认基 `HEAD~1` 判红。二者同时被 §1 硬边界与契约闸「相对 BASE 零 diff」锁死，本单内可证的只有「本单增量 0 命中」，故按 QA-05 备选登记 `docs/teamflow/memory.md` 待办（拆至 ≤2 行 + 视需要同步 `Tools/comment_budget.json`），门禁 `scripts/check-r20-comment-floor.mjs` 钉死「增量 0 命中 + 既有红项已登记归因」。
