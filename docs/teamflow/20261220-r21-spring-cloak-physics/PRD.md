<!-- meta: summary="r21：把 Aetheria 的斗篷弹簧物理（固定 1/120 s、key 36..40 扫描链、深度^1.6、前摆≤1.2cm）接到本客户端现有程序化骨骼槽，新增 coa 前缀默认关闭的总开关与调参命令，审计自定义种族链/几何集并保证 45 码裁剪与释放无残留。" -->
基线依赖：docs/teamflow/20261220-r20-hd-fog-sky-ab/（HEAD 304a19b2 交付态；其 HD::Stages / hdPostfxFogRef 行为与 docs/teamflow/20261219-r18-fog-sky-artifact-fix/ 的泛白修复不得回退）

# r21 · Aetheria 斗篷弹簧物理移植到自定义种族 · PRD

## 1. 背景与目标

### 已确认事实（本轮核对）

- **分支 / 基线**：`CoA64`，HEAD `304a19b2`；未提交改动只有 `?? docs/teamflow/20261220-r21-spring-cloak-physics/`。当前部署件 `D:\Game\ascension-live - 副本\CoA64.exe` 与工作区 `bin/Win/CoA64.exe` 均为 SHA256 `A69803D26AE86408F82AB3AE9E7FB783879450954C612AAA37DC10AD9E69A51C`（mtime 2026-12-20 08:23:20），本轮不得覆盖。
- **上游参考**：https://github.com/Shotboom12/aetheria-physics 的 `client/Engine/Source/Retail/CapePhysics.h`（15.8 KB，已核对全文）、`patches/client-cape-physics.patch`、`docs/HOW-IT-WORKS.md`，同 Esteria/wowdecomp x64 血统。
- **上游算法要点**：引擎动画完骨骼后，对斗篷链 5 个 key bone（key 36..40）各挂一个作用在链尖上的阻尼弹簧，固定 1/120 s 步进；按 key id 扫描找骨（不硬编码索引），5 根在、成直链、枢轴满足合理性判据才启用；几何集 1502..1510 蒙皮其上。锚点=身体动画本应带着链尖到达的位置，滞后量转为每节绕自身枢轴的小旋转，并扣除上段已产生的位移；深度 ^1.6 加权；前进速度带兜风、向前入体限 1.2 cm；转向 / 世界加速度 kick；作用域=自己 + 45 码内玩家；不可见 / 远处 / 关开关即释放（清 0x80 标志并复位状态）。自定义模型用 `customFlare`（Sylvari 0.82 rad）抬裙摆避免穿尾，Retail 体型用 `flare`=0。
- **上游默认值与可调项**：`enabled`（默认 1）、`zeta` 0.42、`gain` 2.0、`heightPower` 1.6、`maxBack` 0.30、`maxForward` 0.012、`maxSide` 0.10、`windMix` 0.045、`windMax` 0.22、`worldMix` 0.10、`turnMix` 0.6、`flare` 0.0、`customFlare` 0.82、`hz1..hz5` 3.2/2.8/2.4/2.1/1.9；上游命令 `CapeSet(name, value)`。
- **本仓库入口**：`Engine/Source/Model2/M2Model.h:281` `CM2Model::SetBoneProceduralTransformByIndex`；`Engine/Source/Model2/M2Model.cpp:2110` `m_proceduralTransform` 槽；`Engine/Source/Retail/BodyShape.h:612` 已用同一槽；`WoW/Source/Object/ObjectClient/Unit_C.cpp:1562-1682` 是引擎动画后的程序化段（脊柱 / 头部 twist、BodyShape）；`CM2Model.cpp:2281` 是该函数实现。
- **本仓库自定义种族**：`RACES.md` 登记了 Nightborne 63、Centaur 75/102、Slime Giant 104（客户端 `SlimeGiant.h` 的 SlimeSkeleton 适配器）、Ethereal 109、Sylvari 110 等数十个自定义种族；`Engine/Source/Retail/SlimeGiant.h` / `RacePolicy.h` 有相应适配。**它们是否带 36..40 链与 1502..1510 几何集尚未实测** —— 这就是总开关默认关闭的理由。
- **已确认缺口**：工作区未发现 `CapePhysics` 实现（D:\DSH-source 全盘按文件名搜索无命中）；上游 `models/` 资源（Rwise 身形、Retail 替换）不得取用。

### 目标

1. 用算法重写的方式，把斗篷弹簧挂进现有骨骼程序化槽，不改引擎动画流程。
2. 默认数值与上游逐项一致；新增 `coa` 前缀的控制台变量 / 命令；总开关默认关闭，docs 写明理由与开启方式。
3. 离线审计本仓库已注册自定义种族的 36..40 链与 1502..1510 几何集；没有链的种族安全跳过，不崩、不误动其他骨骼。
4. 45 码裁剪、不可见 / 远处释放、开关切换无残留位移。
5. 流水线交付离线验证与 ≤6 步人工取证指引；未回填记「待人工实机验证」。

## 2. 用户故事与验收标准

> 本文件夹 AC 从 AC-1 起独立编号。每条 AC 的「离线已验」与「待人工实机验证」在 QA-REPORT / ACCEPTANCE 分开记录。

### US-1 · 打开开关后，自定义种族的斗篷随跑动、起停、转向摆动

作为自定义种族玩家，我要在开启一个开关后看到斗篷跑动时向后飘、急停时回摆且不入体、转身时侧摆后收敛；关掉开关，角色立刻回到完全正常的引擎动画状态。

- **AC-1（P0）程序化槽接入，不改动画流程。** 斗篷只通过 `CM2Model::SetBoneProceduralTransformByIndex`（`Engine/Source/Model2/M2Model.h:281`）与 `0x80` 程序化骨骼标记生效，在引擎动画完成后每帧更新一次（挂在 `WoW/Source/Object/ObjectClient/Unit_C.cpp` 的程序化段）。不改引擎动画顺序 / 流程，不新增或修改 Retail 模型 / 骨骼数据文件；源码 diff 只含新增斗篷模块、`Unit_C` 最小挂钩、cvar / 命令注册、测试与任务夹文档。`git diff --name-only` 不含 `HD/` 着色器、Vulkan 后端、r19 `HdStages`、r20 `hdPostfxFogRef` 相关文件，r18 修复零改动。
- **AC-2（P0）算法与默认数值逐项同上游。** 默认值：`hz1..hz5` 3.2/2.8/2.4/2.1/1.9、`zeta` 0.42、`gain` 2.0、`heightPower` 1.6、`maxBack` 0.30、`maxForward` 0.012（1.2 cm）、`maxSide` 0.10、`windMix` 0.045、`windMax` 0.22、`worldMix` 0.10、`turnMix` 0.6、`flare` 0.0、`customFlare` 0.82、`enabled` 1。固定 1/120 s 步进；按 key id 扫描 36..40（不硬编码索引），5 根齐、成直链且枢轴满足上游合理性判据才启用；链尖取下一根枢轴、末节为枢轴 z−0.27；深度 ^1.6 加权；扣除上段已产生的位移；每节旋转 ≤0.7 rad；局部位移 clamp 到 [−maxBack, +maxForward] 与 ±maxSide；含前进风、世界加速度 kick 与转向 kick。TECH-CHANGE 给上游 file:line 对照表。
- **AC-3（P0）控制面（coa 前缀）。** 总开关 cvar `coaCapePhysics` 默认 `"0"`（0 关 / 1 开）；调参命令 `coaCapeSet <name> [value]`，`name` 恰为上游 17 项（`enabled,zeta,gain,heightPower,maxBack,maxForward,maxSide,windMix,windMax,worldMix,turnMix,flare,customFlare,hz1..hz5`），无 `value` 回显当前值；未知名 / 缺参 / 越界值给可读提示、不崩溃、不改任何状态。docs 写明为什么默认关（自定义种族链齐备性未实测）与开启方式（`coaCapePhysics 1`；结束设回 0 恢复），不要求手改 `Config.wtf`。
- **AC-4（P0）默认关闭零副作用。** `coaCapePhysics 0` 时不写任何骨骼程序化变换、不设 `0x80` 标记、不产生运动状态副作用；角色骨骼 / 几何与未安装本功能时一致（默认路径零行为差异）。总开关为 0 时每帧只做廉价的早退检查。

### US-2 · 自定义种族逐族核对；没链的不会出事

作为维护者，我要一张可复算的审计表，知道哪些自定义种族能开启、哪些必须安全跳过，而不是靠猜或按索引硬套。

- **AC-5（P0）自定义种族链与几何集审计（离线只读）。** 对 `RACES.md` 登记的全部自定义种族（至少 Ethereal 109、Centaur 75/102、Slime Giant 104 / SlimeSkeleton、Nightborne 63、Sylvari 110；有模型的性别都列）出表：模型路径、key 36..40 是否存在及其父子链 / 枢轴合理性、1502..1510 几何集是否出现、是否命中「附加链」判据（customFlare 归属）、裁决（eligible / skip + 原因）。复算命令 / 脚本记录在任务夹。没有完整链的种族必须全数进 skip 清单。
- **AC-6（P0）无链 / 坏链安全跳过。** 对审计判 skip 的种族（≥1 个真实模型）以及合成坏链布局（缺一根 / 父子不成链 / 枢轴不合理）：开启总开关后仍不设 `0x80`、不写变换、不崩、日志无新错，其他部位骨骼（头发 / 尾巴 / 挂点）不动。模型在帧间切换、骨骼数变化时重新检测并释放旧状态。
- **AC-7（P1）有链种族实机表现。** 对审计判 eligible 的自定义种族实机开启后：跑动时斗篷向后拖曳并带风感；急停有回摆但前摆 ≤1.2 cm 不入体；原地转向有侧摆并收敛；站定回到静止姿态；无尖刺 / 撕裂 / 穿尾（命中 customFlare 判据的模型以 0.82 起始）。**未回填前记「待人工实机验证」**。

### US-3 · 走远、不可见或关掉后不留残影

作为玩家和 QA，我要斗篷只在自己和 45 码内的玩家身上做功；离开范围、不可见或关开关后不留偏移、不残留速度。

- **AC-8（P0）45 码作用域。** 自己始终参与；其他玩家仅当与本地玩家的世界距离 ≤45 码时参与（同帧单位位置欧氏距离，含边界）。>45 码：不步进、不写变换并释放（清标志、清状态）。回到 45 码内从静止重新开始，不继承旧速度。范围判定有单测 / 探针证据。
- **AC-9（P0）释放无残留。** 释放路径（总开关 1→0、出 45 码、不可见 / 卸载 / 换模型）只清本功能亲自设置的 `0x80` 位（不得清掉别人设的标志），并复位弹簧 / 平滑速度 / 朝向历史。下一帧骨骼姿态等于引擎动画（无残留位移）；1→0 后 ≤1 帧回位，0→1 从静止起步无突跳。有状态断言测试或探针记录；实机以开关前后同机位对比为证。
- **AC-10（P0）不可见释放。** 按本仓库可判定的不可见谓词（如模型未加载 / 隐藏 / 不参与渲染 / fadeAlpha=0，具体谓词由 TECH 写明）停止步进并释放：不可见期间无更新，重新可见从静止开始。不得用「屏幕外」代替不可见。
- **AC-11（P1）帧率无关与数值稳定。** 固定 1/120 s 步进累加器（不按帧 dt 直接积分）：30 / 60 / 144 fps（含抖动帧时长）下同一时长状态一致（容差写明）；帧间隔 ≥0.25 s 不施加 kick；全零输入保持静止；任何输入无 NaN / Inf。以离线模拟单测覆盖。

### US-4 · 回归没被拖下水，证据能复核，未验不冒充

作为项目负责人，我要改动面可核、门禁全过、部署与哈希有记录、用户照着 ≤6 步就能取证；没回填的就说没验。

- **AC-12（P0）每步可编译、门禁全过。** `cmake --build out/build/x64-Release --target Wow` exit 0；`node --test "Tools/__tests__/*.test.mjs"` 无新增失败（本轮既有红项须记名）；`node Tools/comment_budget.mjs` 过；`Tools\coa\check.bat` exit 0；`git diff --check` 干净。新增注释 1–2 行只写 why，并同步 `Tools/comment_budget.json` 基线。
- **AC-13（P0）零回归面。** `HD/` 着色器（含 `Spirv.inc`）、Vulkan 后端、r19 `HdStages`、r20 `hdPostfxFogRef`、r18 泛白修复零 diff。三模式（Lumenveil / 原本[Vulkan] / AR）在默认总开关 0 下同机位画面与修前一致（HUD / 时钟 / 帧率除外）；开总开关也不影响 HD 管线（仅斗篷骨骼姿态变化）。无全黑、无新报错。
- **AC-14（P1）性能与稳定。** 同一场景同机位开 / 关总开关帧率 p50 劣化 ≤5%（多次采样或 WorldPerf.log）；范围外玩家零步进；无新卡顿、崩溃；`Error.txt` / `gx.log` / `vulkan.log` 无新增错误。
- **AC-15（P0）部署与构建 SHA256。** 不覆盖当前部署件 `D:\Game\ascension-live - 副本\CoA64.exe`（SHA256 `A69803D2…A51C`）；工作区 `bin/Win/CoA64.exe` 新构建与任何验收用副本的路径、mtime、SHA256 都记入 QA-REPORT / ACCEPTANCE，并对照记基线与部署件哈希（部署件仍为 `A69803D2…A51C`）。
- **AC-16（P0）用户配合 ≤6 步。** 实机取证指引 ≤6 步：每步一条聊天栏可直接输入的命令 + 要拍的截图 / 连续帧 + 判读要点；每步只改一项、可逆；结束恢复默认（总开关 0）；不要求手改 `Config.wtf`。步骤覆盖默认关基线、开启后跑 / 停 / 转向、关闭后回位。用户未回填的逐项记「待人工实机验证」。
- **AC-17（P0）如实报告与中文回复。** QA-REPORT / ACCEPTANCE 分列「已离线验证」与「待人工实机验证」；未回填项目不得写作通过。最终中文回复说清：实现了什么 / 挂在哪、新增控制面与默认值、为什么默认关与怎么开、审计结论（哪些自定义种族有链、无链如何跳过）、已验与未验。
- **AC-18（P0）出处、署名与无上游资产。** docs 写明参考出处（Aetheria 仓库 URL + 所引文件 / 提交）与作者署名（Rwise 参数、Kalibros 框架、Shotboom12 的 aetheria-physics、Esteria/wowdecomp x64 血统），说明代码按算法自行重写；未取上游 `models/` 下 MPQ / 模型，`git diff` 无新增 `.mpq` / `.m2` / `.blp` 或大体积二进制资产。

## 3. 范围与非目标

**范围**：新增运行期斗篷弹簧模块（链检测、5 节弹簧、固定 1/120 s 步进、深度加权、风 / kick、rest flare）；`Unit_C` 动画后程序化段的每帧挂钩；`coaCapePhysics` / `coaCapeSet` 控制面；45 码裁剪与不可见 / 远处 / 开关释放；全部自定义种族的离线只读审计；离线测试、门禁、构建与 SHA256 记档；≤6 步人工取证指引。

**非目标**：不做头发、jiggle（本轮明确不含）；不改引擎动画流程 / 顺序；不改 Retail 骨骼 / 模型数据或任何 MPQ，不新增模型资产，不取上游 `models/`；不改 `HD/` 着色器、Vulkan 后端、r19 `HdStages`、r20 `hdPostfxFogRef`，不回退 r18 修复；不做界面 / 设置面板，不做 Config.wtf 持久化；不逐种族手写明预设；不引入 `capeStrength` 四档倍率（需求未列，超出本轮）；不把总开关默认值改成 1。

## anti-goals / 反面目标

以下结果即使测试数字全绿，也会被用户一眼判失败：

1. **斗篷动是动了，但一看就坏**：穿进身体 / 尾巴，或像硬板、尖刺、撕裂，或摆动夸张到一抖停不下来（即使默认数值与单测全绿）。对「穿尾」与「摆幅够不够」的取舍见 Q1 / Q2。
2. **关了还歪着**：总开关置 0、走出 45 码或角色不可见之后，斗篷停在斜着 / 抖动的位置，或重开时从旧速度突跳；或 `0x80` 位没清，角色其他动画被永久改写。
3. **没链的中招**：审计判 skip 的种族被索引误套，尾巴 / 头发 / 武器挂点乱转，或崩溃、日志报错。
4. **越线换效果**：为让它动而动引擎动画流程、改 Retail 模型数据 / HD shader / Vulkan / r19 / r20，或默认关闭态也能看出差别（r18 泛白回归）。
5. **开启方式像内部实验**：只有源码注释知道怎么开；要改 Config.wtf 或重编译；或总开关偷偷默认 1，把未实测种族直接推给玩家。

## 5. 交互流程摘要

1. **只读审计（先于实现）**：离线扫描自定义种族模型的 key 36..40 链与 1502..1510 几何集，得 AC-5 表与 eligible / skip 清单；不改任何模型文件。
2. **实现**：独立斗篷模块（链检测 + Spring 状态机 + 固定 1/120 s 步进）→ `Unit_C` 动画后挂钩 → `coaCapePhysics` / `coaCapeSet` → 离线模拟单测 → 编译。
3. **离线验证**：模拟单测（帧率无关、限位、释放）、门禁（node tests / comment budget / check.bat / diff check）、diff 面检查（不碰 HD / Vulkan / r19 / r20）。
4. **构建交付**：记 SHA256；不覆盖部署件；写 ≤6 步取证指引与开启 / 恢复方式。
5. **用户实机**：在自选副本 exe 上按指引开 / 关并回填截图或连续帧；未回填 = 待人工实机验证。
6. **QA / 验收**：复核离线证据与实机回填结果后判过；未验项逐条列出。

## 6. 优先级

- **P0（阻断验收）**：AC-1、AC-2、AC-3、AC-4、AC-5、AC-6、AC-8、AC-9、AC-10、AC-12、AC-13、AC-15、AC-16、AC-17、AC-18。
- **P1（同批应做，缺其一不能称全面通过）**：AC-7、AC-11、AC-14。
- **P2**：无。

## 7. 依赖与风险

**依赖**
- 构建工具链：CMake / MSVC，`out/build/x64-Release`，目标 `Wow`；Node 跑 `Tools/__tests__`；`Tools\coa\check.bat`（CoATests + Tools/coa unittest）。
- 审计数据：本机安装的模型 / MPQ（只读）与 `races-extras/`；审计脚本 / 命令须可复算。
- 实机：需用户在 `D:\Game\ascension-live - 副本` 一侧用自选副本 exe 回填（流水线不登录、不覆盖部署件）。
- 基线：HEAD `304a19b2`；部署与工作区 exe SHA256 `A69803D2…A51C`；r18 / r19 / r20 的既有行为不得回退。

**风险与对策**
- **R1 自定义种族大多没有链 / 有链的极少** → 不假设齐备；先审计（AC-5），有链进可测清单，其余 skip；默认关（AC-4）。
- **R2 `customFlare` 归属判错（附加链启发式不成立）** → 审计表逐模型记 appended 判定；判定失败按 flare 0 记；实机再调（Q4）。
- **R3 释放时清 0x80 误伤别的程序化用途** → 只清自己设的位、记录原值；释放断言测试（AC-9）。脊柱 twist 用骨 4 / 6，不与 36..40 冲突。
- **R4 自定义模型枢轴合理性判据（z 递减 >0.05、|y|≤0.1 等）过严把有链种族判 skip** → 审计记原始数值，按证据决定是否放宽，不凭愿改合理性判据。
- **R5 45 码距离 / 不可见谓词取错** → TECH 写明用的单位位置、距离与可见性谓词；对应单测（AC-8 / AC-10）。
- **R6 帧率抖动 / 长暂停引爆炸力** → 1/120 s 固定步进，≥0.25 s 间隔不 kick，无 NaN（AC-11）。
- **R7 注释预算 / 门禁 / 文档契约** → 注释 1–2 行只写 why、同步 comment_budget.json；每步过门禁（AC-12）。
- **R8 出处 / 许可 / 上游资产** → 按算法重写不抄源码，注明署名；无 `.mpq` / `.m2` / `.blp`（AC-18）。

## 8. 里程碑建议

- **M1 只读审计 + 上游对照**：AC-5 审计表、eligible / skip 清单、上游 file:line 对照机制。门禁：无链种族不得进入 eligible。
- **M2 核心实现 + 控制面**：弹簧模块、`Unit_C` 挂钩、`coaCapePhysics` / `coaCapeSet`、45 码 / 释放 / 固定步进：AC-1..4、AC-8..11。
- **M3 离线测试 + 门禁 + 回归面**：模拟单测、安全跳过、门禁、diff 面（AC-6、AC-12、AC-13、AC-14、AC-18）。
- **M4 构建交付 + 取证指引**：SHA256 记档、不覆盖部署件、≤6 步指引（AC-15、AC-16、AC-17）；AC-7 待用户回填。
- **M5 QA 复验 / 验收**：离线证据复核 + 实机回填判过；未验项逐条列清单。

## 工程约束

**原始要求（工程约束原文，逐字保留）**

> 本轮范围：只做斗篷，不含头发与 jiggle。交付以下四项：
> 1. 在本仓库实现斗篷弹簧，挂进现有骨骼程序化槽，不改引擎动画流程。
> 2. 默认数值与上游一致；新增本仓库前缀的控制台变量/命令；总开关默认关闭（自定义种族骨骼链齐备性未实测），docs 里写明理由与开启方式。
> 3. 覆盖自定义种族：核对 Ethereal、Centaur、SlimeSkeleton、Nightborne 等本仓库已注册自定义种族的 36..40 链与 1502..1510 几何集；没有链的种族安全跳过，不得崩、不得出力错乱。
> 4. 距离裁剪（45 码内）、不可见/远处释放、开关切换无残留位移。
>
> 约束：
> - 不取上游 models/ 下的 MPQ（Rwise 身形、Retail 替换，作者要求不得转发）；代码按算法自行重写，docs 注明参考出处与作者署名（Rwise 参数、Kalibros 框架）。
> - 不改 HD/ 着色器、Vulkan 后端、r19 HD::Stages、r20 hdPostfxFogRef 路径；不回退 r18 泛白修复。
> - 不改 Retail 骨骼/模型数据文件，只做运行期程序化变换。
> - 每步可编译；Tools/__tests__、Tools/comment_budget.mjs、Tools\coa\check.bat 必须过；新增注释受注释预算约束。
> - 实机验收由用户本机执行回填（沿用 r19/r20 分工）：流水线负责离线验证 + ≤6 步取证指引；未回填记「待人工实机验证」。不要覆盖当前部署件（SHA256 A69803D26AE86408F82AB3AE9E7FB783879450954C612AAA37DC10AD9E69A51C），docs 里写明各构建的 SHA256。

**落实约束**
- **分支与基线**：`CoA64`，HEAD `304a19b2`。未提交改动只有 `?? docs/teamflow/20261220-r21-spring-cloak-physics/`（本任务夹）；保留不动，不 `git clean`、不 `reset --hard`、不新建分支、不改写历史。按逻辑项拆独立可 revert 的 commit（如：斗篷模块 + 钩子 / 控制面 / 测试 / 文档）。不修改历史任务夹（r1..r20）。
- **允许的修改面**：新增斗篷模块与最小挂钩（`Unit_C.cpp` 程序化段、cvar / 命令注册）、Tools 下测试与审计脚本、`Tools/comment_budget.json`、任务夹文档。不得改 `HD/` 着色器与 `Spirv.inc`、Vulkan 后端、r19 `HdStages`、r20 `hdPostfxFogRef`、r18 修复点；不改 Retail 骨骼 / 模型数据与任何 MPQ；不引入上游 `models/` 资源。
- **默认与命名**：总开关默认 0；所有新增 cvar / 命令用 `coa` 前缀（`coaCapePhysics` / `coaCapeSet`）；`enabled` 等可调项默认数值与上游一致；开启方式写进 docs。
- **验证**：`cmake --build out/build/x64-Release --target Wow`；`node --test "Tools/__tests__/*.test.mjs"`；`node Tools/comment_budget.mjs`；`Tools\coa\check.bat`；`git diff --check`。注释纪律：行内注释 1–2 行只写 why，新增注释同步 `Tools/comment_budget.json`。
- **版本控制卫生（dev 阶段动作）**：本仓库为 C++（MSVC / CMake / Ninja）+ Python + Node 测试。现有 `.gitignore` 已覆盖 `out/`、`bin/`、`logs/`、`.vs/`、`*.obj`、`*.log`、`__pycache__/`、`/Data/`、`/WTF/`、`logs/teamflow/`。实施中新增的审计临时产物 / 截图 / 探针如未被覆盖，就地补 `.gitignore`（勿重复）；提交前 `git status --porcelain` 只应有本需求的源码 / 测试 / 任务夹文档，`bin/Win/CoA64.exe`、`out/`、截图与日志不进版本控制。
- **部署**：不覆盖当前部署件；新构建 SHA256 记档；实机在自选副本路径进行（用户自行复制或放工作区 `bin/Win/CoA64.exe`），docs 写清路径 / 哈希。
- **文档边界**：只写 `docs/teamflow/20261220-r21-spring-cloak-physics/`；不改 `AGENTS.md`；`docs/teamflow/memory.md` 仅在本轮引入新团队约定时按同主题替换（默认不改）。
- **用户配合与回复**：≤6 步取证指引、恢复默认、不手改 Config.wtf；最终回复中文（AC-17）。

## 假设与待澄清

- **Q1（taste，对应反面目标 #1）穿尾 / 贴体的取舍：统一 `customFlare 0.82`，还是逐种族预设？** 未决：上游的 0.82 是 Sylvari 尾巴在手调出来的值，本仓库自定义种族（Centaur、Sylvari 等）体型 / 尾巴不同，统一值可能仍穿尾或外翻太开。默认（推荐）：保留上游默认（`customFlare` 0.82、`flare` 0），不写死逐种族预设；实机发现穿尾时先用 `coaCapeSet customFlare <v>` 现场调，确认后再另立需求做预设。若选逐种族预设：需追加按模型的预设表与更多实机对照，默认数值仍需用户明示授权才改。
- **Q2（taste，对应反面目标 #1）默认手感的严格度：逐项等于上游默认，还是允许为自定义种族重调 gain / zeta / hz？** 未决：上游的 gain 2.0 / zeta 0.42 / hz 3.2..1.9 是作者取向，对「摆得够不够明显 / 稳不稳」不同人有不同偏好。默认（推荐）：逐项与上游默认一致（原约束），默认不动；手感不满意只用 `coaCapeSet` 现场调，不预置新默认。若选重调：需用户明示授权改「默认数值与上游一致」这条约束，并补多档实机对比。
- **Q3（fact）自定义种族的链 / 几何集齐备性未知：Ethereal、Centaur、SlimeSkeleton（Slime Giant 104）、Nightborne 及 RACES.md 其余种族，哪些男女模型真带 36..40 链与 1502..1510 几何集？** 未决：需求明言「未实测」，答案由本轮离线审计（AC-5）给出。默认（假设）：不假设任何自定义种族齐备；先审计，有链者进可测清单、缺链 / 不成链者进 skip 清单，总开关默认 0 不变。若用户已知某族有链：可指明优先作实机步骤对象；若一个都没有：实机表现项全部记待人工实机验证，并评估该功能还需要什么前置。
- **Q4（fact）「附加链」判据是否适用于本仓库：哪些自定义种族的 36..40 链是附加在骨骼列表末尾（应吃 `customFlare` 0.82），哪些是 Retail 式骨链（吃 `flare` 0）？** 未决：上游用「末尾 5 根连续骨骼、其后至多 2 根」的启发式区分 Sylvari 型与 Retail 型；本仓库模型构造方式不同，误判会给错 rest flare。默认（假设）：沿用上游启发式并在审计表逐模型记 appended 判定；证据不足 / 判定失败时按 `flare` 0 记并注明，实机再调。若启发式不成立：需改判定依据（如显式模型表）并在 TECH-CHANGE 记录。
