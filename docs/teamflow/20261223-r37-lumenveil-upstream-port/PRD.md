<!-- meta: summary="逐项评估 Luxvelum v1.5.1/v1.5.2 六项改进在 CoA64 原生 Lumenveil 中的适用性并移植可落地项，产出可验证的新 CoA64.exe" -->
基线依赖：docs/teamflow/20261223-r36-graphics-port-merge/（其上建立的默认画面、既有 Lumenveil 行为与构建产物 F66A0904… 不得回退）

# r37 · Lumenveil 移植 Luxvelum v1.5.1 / v1.5.2 改进

## 背景与目标

D:\DSH-source\Luxvelum 已更新至 v1.5.2（本地相对 v1.5.0 的范围为 `e452be0..ff07217`，含 v1.5.1 与 v1.5.2 两个发布）。CoA64 的原生 Lumenveil（`Engine/Source/Lumenveil`，不是 Luxvelum 的直接引用：无 submodule、无构建关联、部署目录无 Luxvelum.dll）此前已从早期 CoAVolFog/Lumenveil 移植过一次。本轮目标：逐项判断 v1.5.1/v1.5.2 的六项改进在 CoA64 Lumenveil 里是否有对应载体，把**有对应语义**的项移植过来，并构建一份新的 CoA64.exe。

已知的评估起点（技术阶段须以文件+行号复核，不能只凭本节）：

- Lumenveil 是 C++ 原生实现，经 `GxEffects` 在 Vulkan 上做全屏后处理（`Lumenveil.h`：FrameBegin/OpaqueBegin/LiquidEnd/WorldDone 等）；没有 `transparent_fog` / `FitObjectFog` / M2 batch 逐物体雾接口。
- `Engine/Source/Lumenveil` 内 `Contrast`、`transparent`、`HaloShadow`、`see-through` 等关键字均无命中；只有 `Exposure/LightSaturation/HazeSaturation/Saturation` 等曝光/饱和度设置，没有 WorldContrast 这一类对比度控件。
- 有屏幕空间光阴影（`Core/shaders/vf_light_shadow.hlsl`、`Renderer.cpp` 的 `RenderLightShadow`、`kLightShadowYards=30`），但注释明确「Not in Lumenveil」的若干 shader 分支说明它与 Luxvelum 当前版本有代差。
- Luxvelum v1.5.1 的⑥项改动涉及：`shaders/vp_grade.hlsl` 与 `src/world_image.cpp`（①对比度）、`src/celestial_occlusion.*` + `shaders/vf_halo_shadow.hlsl` + `src/renderer.cpp`（②⑤屏幕空间天体光晕遮挡与时间平滑）、`src/grass_blade_survey.cpp`（③识别实体杂物并保持静止）、`Luxvelum.ini` + `data/zones.ini`（④水面/水下与区域值）、`src/transparent_fog.*` + `src/engine.cpp`/`hooks.cpp`（⑥按 M2 包围盒的中心雾化）。

**本 PRD 不预先假定六项都可移植**；可移植性由技术阶段逐项给出证据化判定（见 AC-1/AC-2）。

## 用户故事

- 作为 CoA64 玩家，我希望新 exe 里能拿到 Luxvelum v1.5.1/v1.5.2 中与 Lumenveil 同语义的视觉改进，而不是被告知「没有对应实现」后就不了了之。
- 作为维护者，我希望每一项「移植了/没移植」都有代码级证据与测试，避免把不同架构的功能生搬硬套造成回归。
- 作为发布者，我希望拿到一份可核对路径、时间与 SHA256 的新 CoA64.exe，且部署目录里的旧 exe 不被覆盖。

对应可测标准见下方 AC-1..AC-14。

## 范围与非目标

**范围**

- 评估 Luxvelum `e452be0..ff07217` 的六项改进（①对比度暗部/高光端点、②日月晕树叶遮挡、③草地风不吹杂物、④水下/水面与区域值、⑤夜雾光晕遮挡平滑、⑥大型半透明模型中心雾化）与 CoA64 Lumenveil 的对应关系。
- 移植/适配其中在 Lumenveil 有对应语义载体的项，并按仓库约定补可证伪测试与注释预算。
- 以 Ninja、`out/build/x64-Release`、目标 `Wow` 构建新 CoA64.exe，记录路径/mtime/SHA256。
- 给出实机验证清单（待人工）。

**非目标**

- 不把 Luxvelum 仓库整体引入 CoA64，不新增 submodule 或构建依赖，不引入 Luxvelum.dll。
- 不在 Lumenveil 中新建一套草地风系统、M2 逐物体雾系统或对比度 UI 来「补齐」Luxvelum 的功能。
- 不覆盖部署目录里的旧 exe，不打包 MPQ/模型/贴图资产。
- 不做与本次六项无关的 Lumenveil 重构、汉化或设置界面改版。
- 不把 Luxvelum 的数值默认值直接当作 CoA64 的默认值（除非用户另行确认，见「假设与待澄清」）。

## anti-goals / 反面目标

以下任一情况即使构建全绿也应被人工拒绝：

- 报告只写「已移植」却说不出六项中的每一项在 Lumenveil 里对应的函数、设置或渲染阶段；把不适用项写成已移植。
- 把 Luxvelum 的数值（例如 WaterClarity 0.65、WorldContrast 0.6）直接抄进 Lumenveil 语义不同的参数，导致默认画面变暗/过曝或水面/雾观感明显走样。
- 为了「六项全上」新增无实际效果的开关/死代码：设置面板里切换后画面没有任何可观察变化。
- 构建成功但交付的 exe 是旧的、或覆盖了部署目录里的 CoA64.exe，使用者拿到的不是本轮产物。
- 移植后 Lumenveil 关闭（`lumenveil=0`）或未涉及的场景出现可观察变化（原有光照、水面、天空被带偏）。

## 交互流程概述

本轮没有新增交互界面。玩家侧行为仍是：启动新 CoA64.exe → Lumenveil 按其既有 ini/cvar 配置生效；若有移植项，只在对应场景呈现（如月光穿过树叶、夜间森林雾气、指定区域水体）。设置仍从既有 Lumenveil 设置页/配置文件读取，不新增按键或流程。

## 优先级

- **P0**：六项逐项证据化评估；不适用项如实标注；构建出新 CoA64.exe 且不回退基线（AC-1、AC-2、AC-9、AC-10、AC-11、AC-12、AC-14）。
- **P1**：对判定为适用/可适配的项完成移植并有可证伪测试（AC-3..AC-8 中命中的项）。
- **P2**：④中可迁移的具体数值/区域值调优（AC-6），以及与 Lumenveil 语义一致的其它 v1.5.2 细节。

## 依赖与风险

- 依赖：r36 合并后的 CoA64 基线；Luxvelum 本地仓库固定在 `ff07217`；构建环境（Ninja、`out/build/x64-Release`、目标 `Wow`）。
- 风险：Lumenveil 与 Luxvelum 已分叉，部分能力（M2 逐物体雾、草地风、对比度）在 Lumenveil 中根本不存在，强行移植会造成大范围架构改动；应接受「不适用」判定。
- 风险：Lumenveil 是 Vulkan 专属路径，实机受 GPU/驱动影响，离线测试不能证明画面正确；实机项必须留待人工。
- 风险：注入式 shader/渲染改动可能触发既有门禁（comment_budget、x64 cast 检查等），需在提交前跑全量。
- 风险：Luxvelum `data/zones.ini` 的区域 ID 与 Lumenveil 的区域配置语义/格式可能不同，需逐一核对而非批量照搬。

## 里程碑建议

1. 技术评估：产出六项矩阵（判定+证据+对应文件/行号）与拟移植清单。
2. 实现与单测：完成命中项移植，补测试，跑相关门禁。
3. 构建：Ninja 目标 Wow 出 exe，记录 SHA256。
4. QA：离线复验 + 实机清单交人工；出 QA-REPORT / ACCEPTANCE。

## 验收标准

- **AC-1 六项评估矩阵**：技术文档含一张覆盖①–⑥全部六项的矩阵，每项给出判定（`适用`/`可适配`/`不适用`/`已具备`）、Luxvelum 侧证据（文件@提交或 diff 行）、CoA64/Lumenveil 侧对应位置或「无对应」的 grep 证据（文件:行号）、结论理由。六项不得遗漏。
- **AC-2 移植准入**：仅当 Lumenveil 中存在对应语义载体（同一设置、同一渲染阶段或同一输入数据）才移植；判定不适用/无载体的项必须写明原因，且不得为凑数新增空壳开关、死代码或平行系统。
- **AC-3 ①对比度端点**：若 Lumenveil 无 Contrast/WorldContrast 设置（当前 grep 为 0 命中），判定不适用并给出证据；若技术阶段发现等价参数，则移植「端点固定、中间调单调」的对比映射，并单测断言 0/1 端点不溢出、中间调单调、极端对比度下不产生 NaN/超范围值。
- **AC-4 ②日月晕树叶遮挡**：若判定适用/可适配，则屏幕空间遮挡只影响日月晕（被树叶等前景遮挡时降低光晕），天体移出屏幕、切换日/月或切换地图时历史正确失效；不改变既有 `lightShadow` 地表阴影语义，不影响天空本体；若不适用，给出 Lumenveil 无对应 halo 输入/阶段的证据。
- **AC-5 ③草地风杂物**：若 Lumenveil 无草地风系统（仅 `reliefGrass` 地形分类），判定不适用并给证据；不得在 Lumenveil 中新增草地风系统或修改 M2/草模型渲染钩子。
- **AC-6 ④水面/水下与区域值**：逐条列出 `Luxvelum.ini` 与 `data/zones.ini` 在 `e452be0..ff07217` 的数值改动（如 WaterClarity/WaterZoneColors/WaterRipples/UnderwaterLight/LocalLightPhase 与 Winterspring/Barrens/Westfall 等区域）；仅当 Lumenveil 有同名或语义等价参数时才迁移，并给出前后值对照与作用范围；无等价语义的参数不得生搬，须记录原因。若判定无任何可迁移数值，给出证据并说明结论。
- **AC-7 ⑤夜雾闪烁平滑**：若 Lumenveil 有等价的天体遮挡光晕影响雾的路径，则移植屏幕空间遮挡的时间平滑（按帧/秒淡入、遮挡消失后衰减、跨地图/日月切换复位），并单测/数值探针可证伪地验证无逐帧跳变；若无等价路径，判定不适用并给出证据。
- **AC-8 ⑥大半透明模型中心雾化**：Lumenveil 为全屏后处理雾、无 `transparent_fog`/`FitObjectFog`/M2 batch 钩子时，判定不适用并给证据；不得为此引入新的 M2 二进制钩子或修改上游对象渲染。
- **AC-9 出处与署名**：移植/适配的代码保留来源注释（Luxvelum 仓库、v1.5.1/v1.5.2、对应提交）；新增/修改注释不使 `comment_budget` 超限；不新增 mpq/m2/blp 等资产。
- **AC-10 默认行为不回退**：`lumenveil=0` 关闭时与 r36 基线一致；未判定适用或未涉及的路径零改动；不擅自修改 Lumenveil 默认可调参数（除非「假设与待澄清」中的默认项被用户改选）。
- **AC-11 新 exe 构建**：Ninja、`out/build/x64-Release`、目标 `Wow` 构建 exit 0；记录新 CoA64.exe 的绝对路径、mtime、大小与 SHA256；不改写部署目录中的 CoA64.exe；若发生过代码改动，SHA256 必须不同于 r36 基线 F66A0904…。
- **AC-12 测试与门禁**：运行并报告既有相关门禁与套件结果（含 `comment_budget`、`Tools/__tests__` node 套件、python 套件、x64 cast 检查、diff 检查等；具体命令由技术阶段按仓库现状列出）；对每个实际移植的逻辑，新增可证伪的离线测试（在未修复/未移植前会失败），报告总数/通过/失败。
- **AC-13 实机验证清单**：对每个适用/可适配项给出 ≤6 步的人工实机验证步骤（含场景/时间/观察点），并明确标注「待人工实机验证」；不适用项不编造实机步骤；离线结果与待实机项分列。
- **AC-14 范围受控**：改动限定在 `Engine/Source/Lumenveil` 及其测试/文档；不引入 Luxvelum 源码、模型、MPQ、DLL 或 submodule；工作区除任务夹与预期源文件外无多余改动；`.gitignore` 对本仓库栈（`out/`、`logs/`、`*.log`、`/Data/`、`/WTF/`、`*.obj` 等）已覆盖，若新增测试产物/工具缓存则补全。

## 工程约束

- 分支：用户选择沿用当前分支 `CoA64`（`branchPolicy=keep`）；不新建分支、不切换分支。
- 参考构建方式：Ninja，构建目录 `out/build/x64-Release`，目标 `Wow`；需编译一份新的 CoA64.exe。
- 交付 exe 不得覆盖部署目录中的旧 CoA64.exe；只记录新产物路径/mtime/SHA256，实际替换由用户/发布环节人工执行。
- 版本控制卫生：开发阶段审计现有 `.gitignore`（当前已覆盖 `out/`、`logs/`、`*.log`、`*.obj`、`/Data/`、`/WTF/`、`logs/teamflow/` 等）；若本轮新增测试输出、缓存或临时代码产物，按本仓库实际工具链（CMake/Ninja/C++、node、python）补充忽略项，避免收尾提交混入噪声。
- 不得修改 `AGENTS.md` 的托管区以外内容；产品约定与待办只写 `docs/teamflow/memory.md`；本需求产物只写 `docs/teamflow/20261223-r37-lumenveil-upstream-port/`。
- 任务夹在本需求内不可变/不升版；重试写回同一文件夹。
- 当前工作区未提交改动只有任务夹 `docs/teamflow/20261223-r37-lumenveil-upstream-port/`；实现改动前确认基线干净，不夹带 r36 之外的无关改动。
- 既有约定：内联注释保持 1–2 行、只讲「为什么」，由 `Tools/comment_budget.mjs` 把关。

## 假设与待澄清

- **未定事实**：实际部署目录（用户提到其中有 `WTF\LuxVelum.ini`）不在本工作区可定位范围内；本 PRD 假定只构建到 `out/build/x64-Release` 且不接触部署目录。若用户给出部署路径，验收时可增加「SHA256 对照确认旧部署件未被改动」。
- **用户口味**：对于判定为「不适用」的条目（如 Lumenveil 没有 Contrast、草地风、M2 物体雾），是接受「只出评估报告、不改代码」，还是希望另起需求仿制一套同效果？推荐默认：不仿制，只如实评估并在报告中解释。若用户改选仿制，范围与工期显著扩大。
- **用户口味**：可迁移的算法/数值落地时，Lumenveil 的默认可视参数保持现状，还是把 Luxvelum 1.5.1 的数值当作新默认？推荐默认：保持 Lumenveil 现有默认，仅移植算法/结构；数值变化作为单独可回退的选项，避免默认画面走样。若用户改选跟随 Luxvelum，需要额外实机观感验收。
- **用户口味**：④中的区域值（Winterspring / The Barrens / Westfall 等）若 Lumenveil 没有同名区域参数，是否希望人工调参去对齐 Luxvelum 的观感？推荐默认：无等价参数则不动，不靠凭空调参「看起来差不多」。
- **用户口味**：新 exe 是只留在 `out/build/x64-Release`，还是希望放入某个指定交付目录？推荐默认：留在构建目录并在报告记录绝对路径与 SHA256；用户若指定目录再复制（仍不覆盖部署件）。

## openQuestions（供状态块同源）

1. 不适用项是否接受只评估不改代码？（kind=taste，default=接受，不仿制）
2. 移植后默认可视参数保持 Lumenveil 现状还是跟随 Luxvelum 1.5.1 数值？（kind=taste，default=保持现状，仅移植算法/结构）
3. 无等价区域参数时是否人工调参对齐 Luxvelum 观感？（kind=taste，default=不调）
4. 新 exe 交付位置？（kind=fact，default=仅 `out/build/x64-Release`，不覆盖部署目录）
