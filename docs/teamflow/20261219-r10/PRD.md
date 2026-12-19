<!-- meta: summary="定位并修复「艾泽拉斯重置版」(AR) 在 r6 环境光修复与 r8 Grade LUT 线性化之后仍存在的严重过曝：先用单变量 A/B 定案根因，再只修被指到的 pass，并以同机位实机截图与三模式回归验收。" -->
基线依赖：docs/teamflow/20261219-r8-exposure-residual-fix、docs/teamflow/20261219-r6-azeroth-exposure-hang（r8 的 Grade LUT 线性化与 r6 的 ambient band 修复均已交付、其既定正确行为不得回退；本需求只处理两者仍未解决的 AR 过曝）

# 艾泽拉斯重置版剩余过曝根因修复 · PRD

## 1. 背景与目标

### 1.1 已确认事实（2026-12-19 14:56–14:59）

- 环境：`D:\Game\ascension-live - 副本\CoA64.exe` 14:46:53，SHA256 `5A43281987321B901F84A081D251D41D668FD6AFB0D1DA3BFCBCE465B3C967A8`（本轮核对：与工作区 `bin/Win/CoA64.exe` 同哈希），含 r8 `38534ab1` 的 Grade LUT 线性化修复，已部署。
- 复现：AR 模式（visuals=2），幽影谷 (45,74)，14:56 截图 `C:\Users\yuan\.dsh\attachments\v1\objects\8d\8d814dd18dade698b3bc87d0fc4aa847f9c4bc0dada00bde88019742d43780eb`，HUD 正常、171 fps。对截图副本（2402×1382）按「整幅全宽顶部/底部 35% 行」统计：顶部平均 RGB **(210,175,209)**、亮度≥245 像素 **26.5%**；底部平均 RGB **(44,40,39)**。与 r8 报的「上半均 214/183/212、下半 46/42/40」同一量级——r8 修改未改变观感。
- 配置：`WTF/Config.wtf` 无 `hd*` 开关覆盖（只有 `*Info` 只读回显）；`hdGradeInfo = "grade: LUT 8248427 (100%) + LUT 8286665 (0%), strength 1.00"`、`hdSkyInfo = "on, glow 0.35 / 0.80 (horizon) …"`、`hdForeverInfo = "… 85 ambient settings"`、`hdBloomInfo` / `hdFogInfo` 均在。r6 ambient 修复与 r8 LUT 线性化确实生效中；不是用户改了参数，也不是「修复没部署」。
- 对照：同机同设置的「Lumenveil」「原本[Vulkan]」正常；r6（`f38cb64d`）与 r8（`38534ab1`）两次修复均未解决。
- 上游：用户对比 STRHercules/wowdecomp Esteria 最新 `b395bdc0` 只加 lockpicking 插件与 `Unit_C.cpp`，之前 `0344a904`(ocean) / `4c1ca4db` / `308edbca`(skate) 也没有 Vulkan/HD/光照改动——上游没有可直接参照的修复。
- 未定：r8 `TECH-CHANGE.md` §4.0 的逐项 A/B 尚未做；根因未知，候选包括 HdSky glow、HdFog 天空散射、HdBloom 阈值/合成、Grade 仍有问题，或 `Frame::Close` 之后 / visuals 专属的其它 pass。本轮先取证再改。

### 1.2 目标

在 AR 模式下把幽影谷 (45,74) 这一实测机位的整片泛白/泛粉过曝真正修掉：同地点、同时段（14:00–15:00）、同机位修后截图达到 AC-2 的量化阈值，且不靠关闭效果或压暗整屏。交付根因证据（哪个 pass、哪一行、什么机制、为何 r6/r8 没解决），Lumenveil / 原本[Vulkan] / 性能 / 稳定性不回归。

## 2. 用户故事与验收标准

### US-1 修好我这一张画面，而不是把它压暗

作为 AR 玩家，回到幽影谷 (45,74) 白天，我希望天空、远树、角色都回到正常亮度与颜色，不要整片泛白泛粉。

- **AC-1（P0）修前基线已记录且可复现。** 用当前部署 exe（SHA256 `5A432819…C967A8`）在 AR、幽影谷 (45,74)、14:00–15:00 同机位整屏截图：顶部 35% 三通道均值 ≥ (190,160,190)、亮度≥245 像素 ≥10%（14:56 实测 (210,175,209)、26.5%），底部 35% 均值约 (44,40,39)，HUD 正常、帧率约 171。同法测量数值、截图路径与 exe 哈希记入 QA-REPORT / ACCEPTANCE。
- **AC-2（P0）修后主判据。** 新 exe 在 AR、同地点、14:00–15:00、同机位整屏截图，按 AC-1 同法统计：顶部 35% 三通道均值 **均 <200**；顶部 35% 亮度≥245 像素占比 **≤2%**（HUD 区域与太阳盘本体及其紧邻光晕不计；若太阳盘不可见则不扣）；全图无成片 255 白块；天空与远树恢复可辨的本色与层次，不再整片泛粉白。
- **AC-3（P0）不是把整屏压暗换来的。** 修后底部 35% 三通道均值各不低于修前 90%（约 ≥(39,36,35)），中暗部纹理、角色与草丛仍可辨；不得用整体降曝光/亮度来换掉白块。

> 统计口径（AC-1/2/3 同法）：截图全宽、顶部与底部各 35% 像素行（含 HUD）；亮度 = RGB 三通道算术平均；AC-2 的「≥245 占比」剔除 HUD 与太阳盘本体/紧邻光晕。基线数值取 14:56 截图 2402×1382 副本。

### US-2 修的是真因，不是把效果关掉

作为产品负责人，我要看到证据链，而不是又一轮「试试关这个」。

- **AC-4（P0）根因证据链入 TECH-CHANGE。** 写明根因所在 pass/阶段（文件:行 + 机制 + 数值/截图证据），附修前单变量 A/B 表（至少覆盖 r8 §4.1 的 `hdGradeDebug 1`、`hdGrade 0`、`hdBloom 0`、`hdFog 0`、`hdSky 0`、`hdTerrainLight 0` 中足以定位的项；每次只改一项、同机位截图、记「恢复/无变化/部分恢复」），并解释为何 r6 ambient band 与 r8 Grade 线性化没解决。最终 diff 只改被证据指到的 pass（若确有两项各贡献一部分，须逐项有截图证据并各自独立 commit；含必需的 shader 重生/驱动/默认值），不得多 pass 叠加盲试。
- **AC-5（P0）不以关效果/降参数掩盖。** 交付后 AR 的 HD 后处理仍在工作：`hdGrade` 默认 1、`hdGradeInfo` 仍见 `LUT 8248427 (100%)` 且 `strength 1.00`，`hdSky` / `hdFog` / `hdBloom` 默认值不因本修变 0（除非 TECH 用数值证据证明该默认值本身错误，并在给用户的回复中明示观感变化）。不得用调低 `hdGradeStrength`、降低曝光/亮度类 cvar、改 LUT 数据来代替根因修复。

### US-3 其它模式与场景不被拖下水

- **AC-6（P0）三模式回归。** 同一地点同时段同机位，Lumenveil 与原本[Vulkan] 修复前后场景画面逐像素一致（仅 HUD 文字/时钟/帧率等动态像素除外），且两者始终正常；AR 修后不再过曝，三模式均不出现全黑或新报错。
- **AC-7（P1）多时段/多场景。** AR 夜晚同机位截图不过曝、不全黑且有可辨细节；r6 用过的 AR 沙漠场景（同机位）不因本修变差；从幽影谷原地转向或移动到相邻场景不复发成片泛白。
- **AC-8（P1）性能与稳定。** 同机位同场景帧率 p50 劣化 ≤5%（取 `WorldPerf.log` 或多次采样；修前 14:56 约 171 fps 仅作参考）；无新增卡顿；`Error.txt` / `gx.log` / `vulkan.log` 无新增崩溃或启动错误。

### US-4 用户能照着取证、照着验收

- **AC-9（P0）部署与证据可核。** 验收用 exe 为 `D:\Game\ascension-live - 副本\CoA64.exe`，其 SHA256 与工作区 `bin/Win/CoA64.exe` 一致，mtime 晚于最后一笔源码/shader 改动；修后截图出自该 exe。QA / ACCEPTANCE 记录路径、mtime、SHA256（本轮基线 14:46:53 / `5A432819…C967A8`）。
- **AC-10（P1）用户配合取证步骤可执行。** 若需用户配合：给出 ≤6 步清单，每步一条聊天栏可直接输入的命令（如 `/console cvar hdSky 0`）、该步要截的图、看到什么算哪种判读；说明结束恢复默认的命令（`hdGrade 1`、`hdGradeDebug 0`、`hdBloom 1`、`hdFog 1`、`hdSky 1`、`hdTerrainLight 1`），不要求用户手工改 Config.wtf；全部步骤可逆、每步只改一项。
- **AC-11（P1）给用户的话说清楚。** 最终回复用一段中文说明：根因是什么（哪个 pass 做了什么）、改了什么、为何 r6/r8 没修好、修前/修后同机位对比图、哪些已实机验证、哪些还没。不得用「已修复」掩盖未做的实机验证。

## 3. 范围与非目标

**范围**：AR（visuals=2）严重过曝的根因定位与修复；AR-only HD 链（HdGrade、HdSky、HdFog、HdBloom、地形光等）及其与 `Frame::Close` 输出相关的排查；shader 修改后的 `Spirv.inc` 重生、构建、部署核对；实机 A/B 取证清单与回归。

**非目标**：不改 Lumenveil / 原本[Vulkan] 的画面；不改服务端；不新增画质选项/界面/开关，不重写 HD 管线；不顺手做性能或画质优化；不重开 r6 ambient band 与 r8 Grade 线性化（已被证明不是充分原因，其正确行为仍为基线）；不处理 r9 崩溃等无关问题；不修改历史任务夹；不以「给用户一个可调曝光滑杆」代替修复。

## 4. anti-goals / 反面目标

以下结果即使测试全绿也算本需求失败：

1. **不白了，但 AR 的正常观感也没了**：交付称「已修」，实际做法是把 `hdGrade` / `hdSky` / `hdBloom` / `hdFog` 默认值改成 0 或调低 `hdGradeStrength`；用户在 AR 看到的是一套被降级的画面（没有颜色分级/天空/雾），只是没那么刺眼。
2. **白屏换成黑屏**：为压掉上半的 255 白块而整体压暗，下半 35% 明显比修前更黑（低于修前均值 90%），角色与纹理细节消失；到夜晚整屏看不清。同机位修前/修后截图与均值可直接量出。
3. **只修好这一张截图**：只在幽影谷 14:56 这一机位/时段看起来正常，转身、换朝向、换地图（沙漠）或到夜晚立刻又过曝；或只给某个画面打特例补丁（写死该地图/时刻），根因 pass 未变。
4. **根因仍是一句猜测**：TECH 里没有「哪个 pass、哪一行、什么机制」的证据链，也没有改前单变量 A/B 截图表；最终只是让用户「把 hdGrade/hdSky 关掉试试」或归因为「预设/用户调参」。
5. **修 AR 改坏正常模式或性能**：Lumenveil 或原本[Vulkan] 同地点画面出现任何可见变化（不再逐像素一致），或帧率 p50 劣化 >5%，或新增崩溃/启动报错。

## 5. 交互流程摘要

1. **复现**：AR → 幽影谷 (45,74) → 14:00–15:00 → 同机位整屏截图；记录 exe 哈希与 `hdGradeInfo` / `hdForeverInfo` / `hdSkyInfo` 等 info 回显。
2. **取证（改代码前）**：同一机位逐项单变量 A/B，每次只改一项并截图，判读后还原：
   - `hdGradeDebug 1`：左半=未分级、右半=分级。左正常右白 ⇒ Grade 是推手；左也白 ⇒ 上溯。
   - `hdGrade 0`：恢复 ⇒ Grade 链有问题；`hdBloom 0`：恢复 ⇒ Bloom；`hdFog 0`：恢复 ⇒ Fog；`hdSky 0`：恢复 ⇒ HdSky（与 `debug 0` 逐像素一致 ⇒ HdSky 未参与）。
   - `hdTerrainLight 0`：对照（不应变好；变好则另认）。
   每步后恢复为 1/0，结束后确认全部默认。若全部不恢复，转向 `Frame::Close` 之后的输出 / visuals 专属其它 pass，不写死结论。
3. **定案 → 修复 → 复测**：只改被指到的 pass（shader 必重生 `Spirv.inc`，每 pass 独立 commit）→ 构建 `Wow` → 部署 → 用户同机位修前/修后复测与三模式回归。

## 6. 优先级

- **P0（阻断验收）**：AC-1、AC-2、AC-3、AC-4、AC-5、AC-6、AC-9。
- **P1（同批应做，缺其一不能称全面通过）**：AC-7、AC-8、AC-10、AC-11。
- **P2**：无。

## 7. 依赖与风险

**依赖**
- 实机证据来自用户：本机没有可用的登录窗口/账号，修后截图与 A/B 截图需用户在 `D:\Game\ascension-live - 副本` 提供。
- 工具链：CMake/MSVC `out/build/x64-Release`（`--target Wow`）；改 shader 用 `python WoW/Source/WorldClient/HD/Shaders/Compile.py <glslang.exe>`（glslang 16.6.0）；可复用 r8 QA 的真实 Vulkan compute harness 做数值验证（AMD RX 9070 XT）。
- 基线：r8 `TECH-CHANGE.md` §4.0/§4.1/§4.3；r6 `TECH-CHANGE.md`；`WTF/Config.wtf` info 回显；14:56 截图。

**风险与对策**
- **R1 A/B 全部无变化**：根因可能在 `Frame::Close` 之后输出截断或 visuals 专属 pass。保留日志/截图，沿单变量路线扩大排查，不写死「已定位」。
- **R2 A/B 判读主观**：只看亮度/255 白块/与基线逐像素 diff，不靠「感觉暗了一点」；每步同机位同时间段。
- **R3 修复改变 AR 观感**：见 Q1；同机位对比图先行，明显变化要用户点头。
- **R4 改到公共 shader/pass 影响 Lumenveil/stock**：改动隔离在 AR 路径；三模式逐像素对比。
- **R5 只改源码忘重生 `Spirv.inc` 或未重编 exe**：编译流程 + 嵌入检查 + exe 哈希。
- **R6 用户测到旧 exe/旧配置**：AC-9 核对 SHA256；提醒用户重启客户端后再测。
- **R7 只修好一个机位**：夜晚 + 沙漠 + 原地转向覆盖。

## 8. 里程碑建议

- **M1 取证定案**：完成单变量 A/B 表，写出根因（文件:行 + 机制）与「为何 r6/r8 没解决」。
- **M2 单点修复 + 自检**：只改被指到的 pass；shader 重生 / GPU 数值验证（如适用）；`Wow` 构建 exit 0。
- **M3 部署 + 用户复测**：新 exe 与其 SHA256；同一机位修前/修后、`hdGradeDebug 1`、`hdGrade 0`、AR 夜晚、沙漠截图。
- **M4 回归与验收**：三模式像素对比、p50、日志无新错；QA-REPORT + ACCEPTANCE 判过。

## 9. 工程约束

**原始工程指令（逐字保留）**

> 修复「艾泽拉斯重置版」仍然严重过曝的问题。用户实测：在 D:\Game\ascension-live - 副本 进入游戏（14:56 截图 C:\Users\yuan\.dsh\attachments\v1\objects\8d\8d814dd18dade698b3bc87d0fc4aa847f9c4bc0dada00bde88019742d43780eb —— 幽影谷 (45,74) 依然整片泛白/泛粉严重过曝，HUD 正常，171 fps），用的最新 exe 是 bin/Win/CoA64.exe 14:46:53 SHA256 前缀 5A43281987321B90，含 r8 38534ab1 的 Grade LUT 线性化修复，已部署到 D:\Game\ascension-live - 副本，但还是如此。上一轮 r8 修复没有解决，更早 r6 f38cb64d 的环境光 band 修复也没解决。「Lumenveil」正常，「原本[Vulkan]」正常。请继续定位真正原因并修正，可参考 docs/teamflow/20261219-r8-exposure-residual-fix/TECH-CHANGE.md §4.1 的逐项 A/B（hdGradeDebug 1 / hdGrade 0 / hdBloom 0 / hdFog 0 / hdSky 0 / hdTerrainLight 0），必要时给出让用户配合的取证步骤。补充：上游对比结果 STRHercules/wowdecomp Esteria 最新 b395bdc0 仅加 lockpicking 插件和 Unit_C.cpp，之前 0344a904(ocean)/4c1ca4db/308edbca(skate) 也没有 Vulkan/HD/光照改动。

**落实约束**
- 分支与基线：`CoA64`，HEAD `38534ab1`（r8）。当前唯一未提交改动是 `?? docs/teamflow/20261219-r10/`（本轮任务夹），保留不动；不新建分支、不改写历史、不修改 r6/r8/r9 等历史任务夹。修复改动另起 commit（每个被证据指到的 pass 一个 commit，便于 revert）。
- 诊断先行：任何修改前先完成（或引用已完成的）单变量 A/B；不改代码盲试。若需用户配合，按 AC-10 给 ≤6 步。
- 改 shader 必须用 `python WoW/Source/WorldClient/HD/Shaders/Compile.py <glslang.exe>`（glslang 16.6.0）重生 `Shaders/Spirv.inc` 并一同提交，不得手改 inc。构建 `cmake --build out/build/x64-Release --target Wow`；不得只改源码不重编 exe 就称修好。
- 验证：`node --test "Tools/__tests__/*.test.mjs"`（已有历史缺件红灯不属本轮引入，但不得新增失败）；改动后跑 `git diff --check`。
- `.gitignore` 审计（dev 阶段动作）：本仓库为 C++/MSVC + Python 工具链。现有 `.gitignore` 已覆盖 `out/`、`bin/`、`logs/`、`*.log`、`.vs/`、`__pycache__/`、`*.pyc` 等；实施中若新增构建/临时/截图/调试脚本产物且未被覆盖，就地补 `.gitignore`（勿重复）。提交前 `git status --porcelain` 只应有本需求的源码/shader/任务夹文档；`bin/Win/CoA64.exe`、`out/`、`logs/teamflow/`、截图不进版本控制。
- 注释约定（根 `CLAUDE.md`）：行内注释 1–2 行只写 why；新增注释同步 `Tools/comment_budget.json` 基线并跑 `Tools/__tests__`。
- 文档边界：本需求文档只写 `docs/teamflow/20261219-r10/`；不改 `AGENTS.md`、不改 `docs/teamflow/memory.md`（本轮不引入新团队约定）；不改服务端，不改 `D:\Game\ascension-live - 副本` 的配置作为交付物（仅部署 exe 与复测）。

## 10. 假设与待澄清

- **Q1（taste）根因修复若改变了 AR 的观感，以哪个为先。** 假设：不过曝优先，允许为正确曝光出现轻微变暗/调色；若同机位修前/修后对比变化明显（大范围色调或明暗风格改变），先给对比图请用户定，不直接交付。理由：r8 已把「轻微变暗」列为可接受方向，用户核心诉求是别泛白。若用户选择「必须保留 AR 原始 Forever 观感」：可接受方案缩小到不改变最终调色的修法，验收需追加同机位主观对比，可能需要回到设计稿重校。
- **Q2（taste）是否接受「临时关掉某项 AR HD 效果」作为止血。** 假设：不接受把止血当修复结论，本轮必须交付根因修复（AC-4/AC-5）；若根因定位耗时，可在征得用户同意后先单独交一个「默认关该项」的止血 commit，并在 memory 留待办、明确不关闭其它效果。理由：关效果会降低 AR 原本观感，r8 也已写明「默认关掉效果不算根因修复」。若用户愿接受止血即结束：AC-5 放宽为「经用户同意后可把被指向项默认 0」，但 AC-4 根因说明仍必须给出。
- **Q3（fact）用户能否配合一轮实机 A/B 取证。** 未决：本机没有可用的游戏登录窗口/账号，实机截图只能由用户在 `D:\Game\ascension-live - 副本` 提供。假设：能按 AC-10 的 ≤6 步、同一机位逐项 cvar + 整屏截图回传；若不能：本轮只能交付代码级/离线数值证据并明确标「待实机验证」，AC-2/AC-6/AC-7 不能判过。理由：r8 的实机项至今未做，是这次主修落空未能及时纠正的原因之一。
