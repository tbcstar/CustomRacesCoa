# r21 技术设计 · Aetheria 斗篷弹簧物理移植

> 任务夹：`docs/teamflow/20261220-r21-spring-cloak-physics/`（本阶段只写文档，不写源码）
> 阶段：TECH · 基线：分支 `CoA64`，HEAD `304a19b2`，基线依赖 `docs/teamflow/20261220-r20-hd-fog-sky-ab`
> 上游：Shotboom12/aetheria-physics @ `81d7cd05e23a5eb87b37fd72a625bf7a872bca95`（`client/Engine/Source/Retail/CapePhysics.h` 384 行 / `JigglePhysics.h` 443 行 / `patches/client-cape-physics.patch`）
> 需求：`PRD.md`（AC-1..AC-18）。编号 `[U]` 指上游 `CapePhysics.h` 行号，`[J]` 指 `JigglePhysics.h` 行号。

## 0. 一页结论

| 决策 | 内容 |
| --- | --- |
| 形态 | 新增纯算法头 `Engine/Source/Retail/CapePhysics.h`（模板，无引擎链接依赖）+ 接线/控制面头 `Engine/Source/Retail/CapePhysicsRig.h`；零 CMake 改动（`RetailAssets` 是头文件目录，`CoA/Tests` GLOB 自动收新 `.cpp`）。 |
| 不变量 | 只写两类调用：`SetBoneFlagsByIndex(i,0x80,0x80)`、`SetBoneProceduralTransformByIndex(i, RotationMatrix(w))`；**不用 0x100**（那是 BodyShape 的线性轴缩放位，乘法顺序不同）。不碰动画流程、顺序、模型数据、shader/HD/Vulkan。 |
| 挂钩点 | `WoW/Source/Object/ObjectClient/Unit_C.cpp` `CGUnit_C::PreAnimate`，在局部玩家 `if` 块（1678–1682，含 `BodyShape::ApplyEdited`）**之外**、`RotateWheels()`（1684）之前，对**所有 unit** 调一次 `CapePhysics::OnUnitPreAnimate(this)`。 |
| 时间 | `Update(..., double nowSeconds)` 显式注入时钟（生产 `steady_clock` 秒，与 `[U] Now()` 一致），单测直接喂 30/60/144fps 时间表。子步 `simDt=min(dt,0.05)`、`steps=ceil(simDt*120)`、`h=simDt/steps`（≤1/120 s），与上游逐字一致。 |
| 状态 | `std::map<CM2Model*, State> CapePhysics::States()`（Rig 头内 inline 单例）；`State` 增加 `const void* model` 归属键（地址复用检测）。释放只清 0x80 位，复位弹簧/速度/朝向，保留链缓存。 |
| 控制面 | CVar `coaCapePhysics`（`CVar::Register(..., flags=0, "0", ...)` → 不写 Config.wtf，默认关）；命令 `coaCapeSet`（聊天栏 `/console coaCapeSet <name> [value]`）。**不新增 Web 路由、页面、前端组件**（C++ 游戏客户端无 Web 层）。 |
| 安全门 | 「参与」= 总开关 && `Config().enabled` && 可见谓词（不含 `m_culled`/屏幕外） && （自己 或 其他玩家且距离 ≤45 码）；任一不满足 → `Release()` 全复位，下一帧从静止（`primed=false`）重新起步。 |
| 离线审计 | 新只读脚本 `Tools/coa/audit_cape_chains.py`（标准库 + 复用 `bls/mpq_extract.py`）扫全部自定义种族的 `36..40` 链 / `1502..1510` geoset / appended / eligible，产出 `CAPE-AUDIT.md` + `cape-audit.json`。 |
| 交付安全 | 不覆盖基线 `A69803D2…A69A51C`；新构建输出另记路径 + mtime + SHA256；实机项（AC-7/16 等）一律写「待人工实机验证」。 |

### 0.1 PRD AC-3 数字裁定（需回告 PRD 作者）

PRD AC-3 原文写「`name` 恰为上游 17 项（`enabled,zeta,gain,heightPower,maxBack,maxForward,maxSide,windMix,windMax,worldMix,turnMix,flare,customFlare,hz1..hz5`）」；括号内实为 **18 个名字**（`enabled` + 12 标量 + `hz1..hz5`）。上游 `Settings`（`[U]33-59`）字段全集正是这 18 个可调名。**裁定：以枚举集合为准，`coaCapeSet` 接受且仅接受这 18 名；QA 断言按名字集合，不按数字 17。** 源码与文档不得出现「17 项」的计数表述。

## 1. 分层与文件面

```
CGUnit_C::PreAnimate (Unit_C.cpp:1682 后)                  ← 唯一调用点
        │  this, twistSet[0] ? &twistBase[0] : nullptr
        ▼
CapePhysicsRig.h  OnUnitPreAnimate / States / MasterEnabled
        │            CommandCapeSet / RegisterCVar / RegisterCommands / SecondsNow
        ▼
CapePhysics.h     Settings+Config / State / Spring / Detect / Release / Update (template<Model>)
        │
        ▼  Model concept: IsLoaded/GetBoneCount/GetBoneInfoByIndex/FindBoneIndexByKey/
           GetBoneAnimatedMatrix(new)/SetBoneFlagsByIndex/SetBoneProceduralTransformByIndex
CM2Model (M2Model.h)   ·   C44Matrix (Tempest)   ·   CM2Model::m_boneMatrices (Animate 产出)
```

| 路径 | 动作 | 职责 |
| --- | --- | --- |
| `Engine/Source/Retail/CapePhysics.h` | 新增 | 纯算法（Constants、Settings、Config()、State、Motion、Spring、数学助手、Detect/Release/Update 模板） |
| `Engine/Source/Retail/CapePhysicsRig.h` | 新增 | 控制面与引擎粘合：CVar 注册、`coaCapeSet`、`States()`、`Forget`、`MasterEnabled`、`OnUnitPreAnimate` 声明 |
| `Engine/Source/Model2/M2Model.h` | 改（加 1 个 inline 读访问器） | `bool GetBoneAnimatedMatrix(uint32_t index, C44Matrix& out)`；仓库没有现成「已动画骨骼矩阵」getter |
| `WoW/Source/Object/ObjectClient/Unit_C.cpp` | 改（+1 行调用 + 约 70 行 `OnUnitPreAnimate` 定义） | 门控、可见性、45 码、motion、时钟；所有 `CGUnit_C` 字段访问集中于此 |
| `WoW/Source/Client_CVar.cpp` | 改（+1 行） | 711 `HD::Fog::RegisterCVars()` 之后 `CapePhysics::RegisterCVar();`（在 `ClientRegisterConsoleCommands` 内） |
| `WoW/Source/Client.cpp` | 改（+1 行） | 1822 `ConsoleCommandRegister("timingInfo", …)` 之后 `CapePhysics::RegisterCommands();`（在 `ConsoleInitializeClientCommand` 内、`BaseInitializeGlobal` 之后） |
| `CoA/Tests/CapePhysicsTests.cpp` | 新增 | 纯算法 + 控制面单测（假 Model，无引擎链接依赖） |
| `Tools/coa/audit_cape_chains.py` | 新增 | 只读审计 CLI |
| `Tools/coa/tests/test_cape_audit.py` | 新增 | 审计解析/判定 unittest（合成 M2/skin 字节） |
| `Tools/__tests__/cape_r21_contract.test.mjs` | 新增 | 源码契约 + diff 面守门（Node test） |
| `Tools/comment_budget.json` | 视门禁结果（只可收紧，见 §9） | 注释预算；新文件注释写进预算内，不靠放宽基线 |
| `docs/teamflow/20261220-r21-spring-cloak-physics/CAPE-AUDIT.md` + `cape-audit.json` | 新增（T1） | AC-5 审计结论（含复算命令） |
| `docs/teamflow/20261220-r21-spring-cloak-physics/VERIFY-GUIDE.md` | 新增（T4） | AC-16 ≤6 步取证指引 |

**禁止改动的路径（AC-1/13）**：`WoW/Source/WorldClient/HD/**`、`Engine/Source/Gx/**`、`WoW/Source/WorldClient/HD/Shaders/**`、`WoW/Source/WorldClient/HD/HdStages*`（r19）、`HD/HdFog.*`（r20 `hdPostfxFogRef`）、`WoW/Source/Ui/WorldFrame.cpp`、r18 修复文件；不得新增 `*.mpq/*.m2/*.blp`。`git diff --name-only 304a19b2` 只应出现上表路径。

## 2. 数据模型与状态

### 2.1 `CapePhysics::Settings`（`[U]33-59` 逐项同值同序）

```cpp
struct Settings {
    bool  enabled = true;                              // §2.3 软开关，与 coaCapePhysics 取与
    float hz[5] = {3.2f, 2.8f, 2.4f, 2.1f, 1.9f};      // [U]36-38
    float zeta = 0.42f;  float gain = 2.0f;  float heightPower = 1.6f;
    float maxBack = 0.30f; float maxForward = 0.012f; float maxSide = 0.10f;
    float windMix = 0.045f; float windMax = 0.22f;
    float worldMix = 0.10f; float turnMix = 0.6f;
    float flare = 0.0f;  float customFlare = 0.82f;
};
Settings& Config();          // 函数内 static，全程序一份；进程启动默认值 = 上表（AC-2）
```

`Config()` 的消费者：`CapePhysics::Update`（每一帧）、`CommandCapeSet`（读写）。上游的 `StrengthScale`/`capeStrength` 四档倍率**不移植**（PRD 非目标）；`strength` 恒为 `1.0f`，仍调用 `StrengthFlare(strength)=0.75f+0.25f*strength`（=1.0）以保持式子可追溯。

| `coaCapeSet` 名 | 默认 | 合法区间 | 说明 |
| --- | --- | --- | --- |
| `enabled` | 1 | 仅 `0`/`1` | 每模型配置级软开关；0 = `run=false` → 逐帧 Release 并归零（不回写 CVar） |
| `hz1..hz5` | 3.2 / 2.8 / 2.4 / 2.1 / 1.9 | [0.5, 10] | 第 1..5 节角频率（Hz） |
| `zeta` | 0.42 | [0.05, 2] | 阻尼比 |
| `gain` | 2.0 | [0, 8] | 权重倍率 |
| `heightPower` | 1.6 | [0.1, 4] | 深度权重指数 |
| `maxBack` | 0.30 | [0, 1.5] | 向后硬夹上限（rad） |
| `maxForward` | 0.012 | [0, 0.5] | 向前硬夹上限（rad） |
| `maxSide` | 0.10 | [0, 0.5] | 侧向 tanh 软上限（rad） |
| `windMix` | 0.045 | [0, 1] | 平滑速度 → 风 |
| `windMax` | 0.22 | [0, 2] | 风幅上限 |
| `worldMix` | 0.10 | [0, 2] | 世界速度差 → kick |
| `turnMix` | 0.6 | [0, 4] | 偏航速率变化 → 侧摆 |
| `flare` | 0 | [0, 1] | 非 appended 链的静止外翻（rad） |
| `customFlare` | 0.82 | [0, 1] | appended 链的静止外翻（rad） |

区间是控制面的输入卫生（防 `NaN`/离谱值）；合法区间内逐项等价于上游默认域，不改上游公式。`enabled` 是真 `bool` 字段（`Config().enabled`），与 CVar 总开关 `coaCapePhysics` 是两道门：CVar 关掉=完全零副作用（连 State 都不留），`enabled=0`=只为调试手感、保留 State 但输出 Release。

### 2.2 运行时状态（`State` / `Spring` / `Motion`）

```cpp
struct Spring {                     // [J]104-174 逐行移植
    bool primed = false;
    float q[3] = {}, v[3] = {}, last[3] = {};
    void Reset();                                   // primed=false
    void Kick(const float dv[3]);                   // if (primed) v -= dv
    void Step(const float anchor[3], float dt, float hz, float zeta, float out[3]);
};

struct Motion { bool valid = false; float pos[3] = {}; float facing = 0.0f; };

struct State {
    const void* model = nullptr;    // 归属模型；与传入 model 不符 → s = State()（不写陌生索引）
    bool searched = false, found = false, applied = false;
    uint32_t boneCount = 0;
    uint32_t bone[5] = {};          // 链在骨骼数组中的 index（按 key 36..40 扫得）
    int32_t  parent[5] = {};        // 各节 parentIndex（parent[0]=链根父骨）
    float pivot[5][3] = {}, tip[5][3] = {};
    Spring spring[5];
    double lastTime = 0.0;          // 秒；0=首帧（dt=0）
    bool worldPrimed = false, hasLastVel = false;
    float lastPos[3] = {}, lastWorldVel[3] = {}, smoothVel[3] = {};
    bool hasFacing = false, hasYawRate = false;
    float lastFacing = 0.0f, lastYawRate = 0.0f;
    bool hasSpine = false; float spinePivot[3] = {};
    uint32_t spineBone = 0;         // 仅记录；不写脊柱骨
};
```

唯一存储：`inline std::map<CM2Model*, State>& States()`（`CapePhysicsRig.h`，函数内 static）。没有文件/数据库/网络存储；无 UI。

### 2.3 状态机（每个模型一份）

```
(总开关 0)  ── States() 空 → 立即 return（不查模型、不写任何东西）
               非空且本 frame 该 model 仍被 PreAnimate → Release(model,s) + States().erase → 无状态

hook(master=1) → model = unit->m_worldModel; 若 !model return
   model->IsLoaded()==false → States().erase(model)（不写：未加载不能触骨）并 return
   State& s = States().try_emplace(model).first->second
   Update(model, s, run, &motion, twistPtr, now):
     !model->IsLoaded()                    → return
     s.model != model                      → s = State()           // 地址复用
     !s.searched || s.boneCount != GetBoneCount() → Release(model,s); Detect(model,s)
     !s.found                               → return                 // 不写
     !run                                   → Release(model,s); return // 链缓存保留，弹簧归零
     ── 参与：算 kick/turn/wind → 每节 Step → 逐节解残差角 → 写 5 节 → s.applied = true
```

`Release(model, s)`（`[U]202-214`）：`if (s.applied && model && model->IsLoaded() && s.found && model->GetBoneCount()==s.boneCount)` 对 5 节 `SetBoneFlagsByIndex(s.bone[k], 0, 0x80)`（**只清 0x80 这一位**，不动 procedural 矩阵，不动别的位）；`applied=false`；每个 `spring[k].Reset()`；`worldPrimed=hasLastVel=hasFacing=hasYawRate=false`；`smoothVel` 清 0；`lastTime=0`（下一帧 dt=0）。**保留** `searched/found/bone/parent/pivot/tip/spine`（不重扫，不重建 `State`）。

释放的三条路径（AC-9/10）：`run=false`（总开关关/`enabled=0`/不可见/超 45 码/非玩家类型）→ 当帧 `Release`；骨数/模型变了 → 先 `Release` 再 `Detect`；未加载 → 丢弃 State。任何一条之后重新进入参与态，第一帧 `spring.primed=false` → `Step` 把 `q=last=anchor, v=0, out=0`，只剩静态 rest flare，**没有突跳**。

## 3. 接口设计（C++ API 契约，下游逐字使用）

> 本项目无 HTTP 路由 / JSON 参数 / 前端组件 / 页面。对外「API」= ① C++ 头文件契约（dev 之间）② 控制台 CVar + 命令（用户/QA/实机取证）。

### 3.1 `Engine/Source/Retail/CapePhysics.h`（namespace `CapePhysics`，仅 include `<cmath>`、`<cstdint>`、`Tempest/C44Matrix.h`、`Tempest/C3Vector.h`）

```cpp
inline constexpr uint32_t Links = 5;
inline constexpr uint32_t FirstKey = 36;
inline constexpr uint32_t ProcedurallyDriven = 0x80;   // 只用 0x80；不得带 0x100
inline constexpr float RangeYards = 45.0f;

Settings& Config();

inline float StrengthFlare(float strength);            // 0.75f + 0.25f * strength
inline float Clamp(float value, float limit);          // limit>0 ? limit*tanh(value/limit) : 0
inline void  Cross(const float a[3], const float b[3], float out[3]);
inline C44Matrix RotationMatrix(const float w[3]);     // Rodrigues, w=转轴*角；写行主序 a0..c2
inline void  Anchor(const float pivot[3], const C44Matrix& m, float out[3]);
inline void  ToBoneFrame(const C44Matrix& m, const float v[3], float out[3]);
inline void  Untwist(const C44Matrix& r, const float pivot[3], float inout[3]);
inline void  Kick(const float dv[3]);                  // Spring::Kick 同名方法，非自由函数
inline bool  WithinRange(const float a[3], const float b[3]);   // |a-b|^2 <= 45^2（含边界）
inline bool  VisibleForPhysics(bool loaded, bool hidden, bool disablePending,
                               float alpha, float alphaScale, float fadeAlpha);

struct Spring { … };
struct State { … };
struct Motion { … };

template <class Model> void Detect(Model* model, State& s);
template <class Model> void Release(Model* model, State& s);
template <class Model> void Update(Model* model, State& s, bool run,
        const Motion* motion, const C44Matrix* spineTwist, double nowSeconds);
```

`Model` concept（`CM2Model` 已满足，除新加的 `GetBoneAnimatedMatrix`）：`bool IsLoaded()`、`uint32_t GetBoneCount()`、`void GetBoneInfoByIndex(uint32_t, int32_t&, int32_t&, C3Vector&)`、`uint32_t FindBoneIndexByKey(uint32_t)`、`bool GetBoneAnimatedMatrix(uint32_t, C44Matrix&)`、`void SetBoneFlagsByIndex(uint32_t, uint32_t, uint32_t)`、`void SetBoneProceduralTransformByIndex(uint32_t, const C44Matrix&)`。单测用一个同签名 `FakeModel`（记录调用序列与矩阵，不链接 Model2）。

相对上游的**签名改动**（有意，不是漂移）：
- `Update(model, s, run, motion, spineTwist, nowSeconds)`：`run` 由调用方按门控算好（上游的 `Active()` / `capePhysics` CVar 与 `strength` 不进此处）；时钟注入（可测）。
- `StrengthScale()`/`StrengthFlare` 的 `strength` 恒 1.0；不实现四档倍率。
- `State` 增 `const void* model`（地址复用防护，`[U]223` 的注释意图）。
- `Detect` 第一行写 `s.model = model`；`Update` 里 `s.model != model → s = State()` 后照常走 `!searched` 分支。
- 数值安全：`Update` 进入时若 `dt` 非有限或 `<0` → `Release` 后 return；`motion` 任一分量非有限 → 当无 motion；循环后任一 `w[k]` 非有限 → `Release(model,s)` 并 return（不写半套矩阵）；`r2<=1e-6` 的节 `w=0`。

### 3.2 `Engine/Source/Model2/M2Model.h`（在 `GetBoneInfoByIndex` 附近加 inline）

```cpp
bool GetBoneAnimatedMatrix(uint32_t index, C44Matrix& out) {
    if (index >= GetBoneCount() || m_boneMatrices == nullptr) return false;
    out = m_boneMatrices[index];
    return true;
}
```

语义（`M2Model.cpp:5902/5991`）：`m_boneMatrices[i]` 是含父链的**模型空间**动画矩阵（`boneMatrix = local * *parentMatrix`，其中 `local` 已乘 procedural 的 0x80）。成员是 public（`M2Model.h:176`）。**时序**：`WorldFrame.cpp:1670 PreAnimate` 在 `1672 Animate` 之前 → PreAnimate 里读到的是**上一帧** Animate 的矩阵（`BodyShape` 也如此）；本轮不改帧序（AC-1/非目标），记录为上游同一前提。

### 3.3 `Engine/Source/Retail/CapePhysicsRig.h`（namespace `CapePhysics`；include `CapePhysics.h`、`ConsoleBase/ConsoleVar.h`、`ConsoleBase/ConsoleCommand.h`、`<map>`；`class CGUnit_C;` 前置声明）

```cpp
std::map<CM2Model*, State>& States();                 // inline，函数内 static
inline void Forget(CM2Model* model);                  // States().erase(model)；供未来模型卸载/删除点调用（本轮无调用者也必须提供）
inline void RegisterCVar();                           // 幂等：仅首次 CVar::Register("coaCapePhysics", …)
inline bool MasterEnabled();                          // 缓存 CVar*；未注册或 nullptr → false；否则 m_intValue != 0
inline void RegisterCommands();                       // ConsoleCommandRegister("coaCapeSet", &CommandCapeSet, CATEGORY_DEBUG, help)
int32_t CommandCapeSet(const char* command, const char* arguments);   // 返回 1
void OnUnitPreAnimate(CGUnit_C* unit, const C44Matrix* spineTwist);   // 声明；定义在 Unit_C.cpp（唯一能看见 CGUnit_C 全定义处）
double SecondsNow();                                  // steady_clock 秒（double）
```

`RegisterCVar` 的确切调用：`CVar::Register("coaCapePhysics", "Aetheria spring cape physics on custom-race models (0 off, 1 on)", 0, "0", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);`
  `flags=0`：不 `CVAR_ARCHIVE` → 不写 Config.wtf（AC-3/非目标：不做持久化）；默认字符串 `"0"`（AC-3/4）；`setCommand=false` 以避免与 `coaCapeSet` 混淆，但 CVar 机制自身注册的 `<name>` 命令（ConsoleVar.cpp:883）仍让 `/console coaCapePhysics 1` 生效；`m_intValue` 是真值源。
`RegisterCVar` 放 `Client_CVar.cpp:711` 之后（`ClientRegisterConsoleCommands` 内，`HD::Fog::RegisterCVars()` 之后）；`RegisterCommands` 放 `Client.cpp:1822` 之后（`ConsoleInitializeClientCommand` 内、`BaseInitializeGlobal()` 已跑 → Console 命令表已就绪）。

### 3.4 控制面规格 `coaCapeSet`

语法：`/console coaCapeSet <name> [value]`（或控制台直接 `coaCapeSet <name> [value]`）。`arguments` 是命令后整串；用 `isspace` 切 token（最多 2 个，多出来报错）。

| 输入 | 输出（`ConsoleWrite(..., DEFAULT_COLOR)`） | 状态 |
| --- | --- | --- |
| `coaCapeSet`（无参） | 一行 `<name>=<value>` 全表（18 个，空格分隔，按固定顺序）；`%.6g` 数字 | 不变 |
| `coaCapeSet zeta` | `coaCapeSet: zeta=0.42`（当前值回显） | 不变 |
| `coaCapeSet zeta 0.5` | `coaCapeSet: zeta=0.5` | 只写 `Config().zeta` |
| `coaCapeSet zeta 9` | `coaCapeSet: zeta=9 out of range [0.05, 2] (unchanged)` | 不变（零字段改动） |
| `coaCapeSet zeta abc` / `NaN` / `inf` / `0.5x` | `coaCapeSet: invalid number '…' (unchanged)` | 不变 |
| `coaCapeSet foo 1` | `coaCapeSet: unknown setting 'foo'; known: enabled hz1..hz5 zeta gain heightPower maxBack maxForward maxSide windMix windMax worldMix turnMix flare customFlare` | 不变 |
| `coaCapeSet zeta 0.5 7`（多余 token） | `coaCapeSet: too many arguments (unchanged)` | 不变 |
| `coaCapeSet enabled 0` / `1` | 仅接受 `0`/`1`（等价数字 0.0/1.0 也接受并归一到 bool） | 只写 `Config().enabled` |

实现要点：解析用 `strtod` + 检查 `end==end_of_token` 且 `std::isfinite(v)`；**先全部校验后单点赋值**；值按 `float` 存储但用 `double` 比较区间（`v < lo || v > hi` 越界）。打印 `%.6g`（`0.012`、`0.42` 可读）。回显永远读 `Config()` 当前值而不是默认表。绝不调用 `CVar::Set`/不写 `Config.wtf`/不改 `coaCapePhysics` CVar 本身（那是 CVar 的事）。

### 3.5 门控（`OnUnitPreAnimate` 定义在 Unit_C.cpp，约 70 行）

```cpp
void CapePhysics::OnUnitPreAnimate(CGUnit_C* unit, const C44Matrix* spineTwist) {
    if (!MasterEnabled() && States().empty()) return;        // AC-4：默认关时全进程唯一成本
    CM2Model* model = unit ? unit->m_worldModel : nullptr;   // 不是 GetObjectModel()（挂载模型）
    if (!model) return;
    if (!MasterEnabled()) {                                  // 关掉的那一帧：释放本模型并丢弃状态
        auto it = States().find(model);
        if (it != States().end()) { Release(model, it->second); States().erase(it); }
        return;
    }
    if (!model->IsLoaded()) { States().erase(model); return; }
    auto [it, inserted] = States().try_emplace(model);
    State& s = it->second;
    const bool mine = unit->m_obj && unit->m_obj->m_guid == ClntObjMgrGetActivePlayer();
    bool run = mine;
    if (!mine) {
        if (!unit->m_obj || !(unit->m_obj->m_type & TYPE_PLAYER)) return;  // 只看玩家（自己/其他玩家）
        CGObject_C* me = ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__);
        if (!me) return;
        const C3Vector a = unit->GetPosition(), b = me->GetPosition();
        const float af[3] = {a.x, a.y, a.z}, bf[3] = {b.x, b.y, b.z};
        if (!WithinRange(af, bf)) run = false;
    }
    const bool hidden = unit->m_worldObject && (unit->m_worldObject->m_staticFlags & 0x4);
    const bool disablePending = (unit->m_modelFlags & 0x100000) != 0;
    const bool visible = VisibleForPhysics(model->IsLoaded(), hidden, disablePending,
        (float)unit->m_alpha, (float)unit->m_alphaScale, model->m_fadeAlpha);
    run = run && visible && Config().enabled;
    Motion motion; motion.valid = false;
    if (run) {
        const C3Vector p = unit->GetPosition();
        motion.valid = true; motion.pos[0]=p.x; motion.pos[1]=p.y; motion.pos[2]=p.z;
        motion.facing = unit->GetRenderFacing();
    }
    Update(model, s, run, run ? &motion : nullptr, spineTwist, SecondsNow());
}
```

**调用点**：`Unit_C.cpp` 第 1682 行 `}` 之后、1684 `this->RotateWheels();` 之前插入一行 `CapePhysics::OnUnitPreAnimate(this, twistSet[0] ? &twistBase[0] : nullptr);`（`twistSet/twistBase` 在 1562–1566 声明、1676 的 if 块外仍可见）。**不要**放进 1678 的局部玩家 if 里（那样其他玩家永远不参与）。

可见性谓词（`VisibleForPhysics`，AC-10；全部取自本仓库已有字段，不用 `m_culled` / `QueryObjectVisible` / `m_fFlags` 0x8 的帧可见位——它们含视锥剔除=屏幕外）：
`loaded && !hidden && !disablePending && alpha != 0 && alphaScale != 0 && fadeAlpha > 0`
其中 `hidden = m_worldObject->m_staticFlags & 0x4`（`World::ObjectSetHidden`，World.cpp:5314）、`disablePending = m_modelFlags & 0x100000`（SetDisablePending，Object_C.cpp:1113-1119，WorldFrame 因此不进 modelList）、`alpha/alphaScale` 是 `CGObject_C` 的 uint8（Object_C.h:108/111）、`fadeAlpha` 是 `model->m_fadeAlpha`（`ApplyAlpha`，Unit_C.cpp:7142-7163，可由淡出置 0）。**不用** `m_culled`、`IsReadyToDraw`（它含 drawable 纹理状态且可能逐帧变）、`GetObjectModel()`（返回挂载模型）。

## 4. 算法对照（重写，不拷贝上游源码/资产）

| 步骤 | 上游 | 本设计 |
| --- | --- | --- |
| 常量 | `[U]29-31` Links=5, FirstKey=36, 0x80 | 同名 `inline constexpr`，`using` 同一数值 |
| 发现 | `[U]140-200` | `Detect` 同判据：按**骨骼数组下标**遍历 `GetBoneInfoByIndex(i,key,parent,pivot)`，`key-FirstKey` 在 0..4 且该槽未取 → 取首次出现；5 根缺一 → 返；`parent[k]==index[k-1]`（k>0）；`parent[0]` 在 [0,boneCount)；k=1..4 `pivot[k].z < pivot[k-1].z-0.05f && fabs(pivot[k].y) <= 0.1f`；`tip[k]=pivot[k+1]`，`tip[4].z = pivot[4].z-0.27f`；`spineBone=FindBoneIndexByKey(4)` 成功则 `hasSpine/spinePivot`；全过 `found=true`。 |
| 释放 | `[U]202-214` | §2.3；多出的 `s.model` 归属检查只在 Update 入口 |
| 时间 | `[U]231-233` | `now=nowSeconds`，`dt = lastTime>0 ? now-lastTime : 0`，`lastTime=now`（调用前判定有限） |
| 门控 | `[U]235-238` | 由调用方 `run`；`!run` 时 `Release` |
| 速度/kick | `[U]246-307` | `dt<0.25` 才更新：`dp=pos-lastPos`，`|dp|²<9` 才算有速度；世界速度→面向局部（`cf=cos(facing)`, `sf=sin(facing)`；`local={cf*vx+sf*vy, -sf*vx+cf*vy, vz}`）；平滑 `a=min(1,dt/0.15)`；`dvw=…`，`kick=worldMix*dvw` 每轴 `Clamp(±0.8)`；偏航 `dyaw` 归一到 ±π，`rate=dyaw/dt`，`turn=Clamp(rate-lastYawRate,±30)`（仅 `hasFacing && 0<dt<0.25`，否则清 `worldPrimed/hasLastVel/hasFacing/hasYawRate`） |
| 风 | `[U]315-316` | `windX=-max(0,min(windMax,windMix*smoothVel[0]))`；`windY=-max(-windMax*0.5,min(windMax*0.5,windMix*0.5*smoothVel[1]))` |
| 每节 | `[U]319-364` | `height=(k+1)/5`；`anchor=Anchor(tip[k], parentAnimatedMatrix)`；有 `spineTwist && hasSpine` → `Untwist(*spineTwist, spinePivot, anchor)`；`tk={kick.x-turnMix*turn*anchor.y, kick.y+turnMix*turn*anchor.x, kick.z}`；`spring[k].Kick(tk)`；`spring[k].Step(anchor,dt,hz[k],zeta,d)`；`d.x+=windX*height; d.y+=windY*height`；`ToBoneFrame(parent,d,local)` |
| 权重/夹 | `[U]334-338` | `depth=max(0.05,(pivot[0].z-tip[k].z)/max(0.1,pivot[0].z-tip[4].z))`；`weight=pow(depth,heightPower)*gain*strength(1.0f)`；`local.x = max(-maxBack, min(maxForward, local.x*weight))`；`local.y = Clamp(local.y*weight, maxSide)`；`local.z=0` |
| 残差 | `[U]341-356` | `residual = local - Σ_{j<k} Cross(w[j], tip[k]-pivot[j])`；`r = tip[k]-pivot[k]`；`w[k] = (|r|²>1e-6) ? Cross(r,residual)/|r|² : 0` |
| 限角 | `[U]358-363` | `|w[k]| > 0.7` → 等比缩到 0.7 rad |
| appended | `[U]368-371` | `appended = (bone[0]+5<=boneCount && bone[0]+5+2>=boneCount) && ∀k bone[k]==bone[0]+k` |
| rest | `[U]372-374` | `restFlare=(appended?customFlare:flare)*StrengthFlare(1.0f)`；`w[k].y += restFlare*(k+1)/15` |
| 写 | `[U]375-378` | 5 节 `SetBoneProceduralTransformByIndex(bone[k], RotationMatrix(w[k]))`；`SetBoneFlagsByIndex(bone[k], 0x80, 0x80)`；`s.applied=true` |
| 子步 | `[J]124-173` | `Step`：未 primed / `dt<=0` / `dt>0.25` / `|anchor-last|²>0.36` → `q=last=anchor, v=0, out=0, primed=true`；否则 `w=2π*max(0.5,hz)`，`k=w²`，`c=2*max(0.05,zeta)*w`，`va=(anchor-last)/dt`，`simDt=min(dt,0.05)`，`steps=max(1,ceil(simDt*120))`，`h=simDt/steps`；`n=0..steps-1`: `t=(n+1)/steps`, `pa=last+(anchor-last)t`, `acc=-k(q-pa)-c(v-va)`, `v+=acc*h`, `q+=v*h`；`last=anchor; out=q-anchor`；`|out|>0.3` → `q=anchor, v=0, out=0` |
| 矩阵助手 | `[J]269-294` | `Anchor`：`out.x=pivot.x*m.a0+pivot.y*m.b0+pivot.z*m.c0+m.d0`（y 用 a1/b1/c1/d1，z 用 a2/b2/c2/d2）；`ToBoneFrame`：按 a/b/c 行点乘 `/len²`（len²<=1e-6→0）；`Untwist`：`a.x=pivot.x+x*r.a0+y*r.a1+z*r.a2` 等；`RotationMatrix`：Rodrigues → 按列写 `a0..c2`（转置约定，逐项照上游 133-135） |

**固定步长表述的诚实化**：上游并非「永远 h=1/120」；它是「子步上限 1/120 s」。60fps 时 2×1/120；30fps 时 4×1/120；144fps 时 1×dt（<1/120）。AC-11 的「帧率无关」由 `steps=ceil(simDt*120)` 保证，验收用采样轨迹容差（见 §9）而不是逐位相等。

## 5. 关键边界与失败处理

| 场景 | 行为 | 关联 AC |
| --- | --- | --- |
| 默认 `coaCapePhysics=0` | hook 第 1 行 `!MasterEnabled() && States().empty()` → return；无 `Set*`、无矩阵读、无 map 分配；与未安装等价 | AC-4 |
| mock/未注册 CVar（单测、未初始化） | `MasterEnabled()` 的缓存指针 null → false（fail-closed） | AC-4 |
| 模型无 36..40 | `Detect` 后 `found=false`；此后每帧只比较 `boneCount`；零写入 | AC-6 |
| 坏链：父子断/根无效/枢轴不降/枢轴 y 超 0.1/仅 4 根/重复 key | 同 `found=false`；重复 key 取**首次**出现（上游同） | AC-6 |
| 换模型后同地址 | `s.model != model` → `s = State()`，不 Release 陌生下标 | AC-6 |
| `boneCount` 变化 | 先 `Release`（仅当仍 loaded 且 found 且 count 相同——变了就不清旧下标），再 `Detect` | AC-6 |
| 模型卸载 | `States().erase(model)`，不写；重新加载从 `State()` 起（搜索→从静止） | AC-10 |
| 隐藏（`m_staticFlags&4`）/ 不准绘制（`m_modelFlags&0x100000`）/ `alpha==0` / `alphaScale==0` / `fadeAlpha<=0` | `run=false` → `Release` → 再从静止 | AC-10 |
| 屏幕外但未隐藏 | **仍参与**（不看 `m_culled`）；静态裁剪只靠 45 码 | AC-10 |
| 距离 >45（自己不受限） | `run=false` → `Release`；≤45（含 45.0）才参与；回范围从 primed=false 重新起步 | AC-8/9 |
| 非玩家 unit（NPC/宠物/坐骑） | `!(m_obj->m_type & TYPE_PLAYER)` → return（本帧不建 State） | AC-8 |
| 总开关 1→0 | 该 unit 下一次 PreAnimate：`Release` + erase；当帧 Animate 已无 0x80 → 引擎动画（≤1 帧）；再开 → 新 `State()`，Detect，primed=false | AC-9 |
| `coaCapeSet enabled 0` | `run=false` → 每帧 `Release`（幂等：applied=false 后不再写 flags）；State 保留 | AC-3 |
| 帧间隔 dt≥0.25s | motion/turn 块不进；`Step` 走 snap（primed=true, q=last=anchor, v=0）→ 不 kick | AC-11 |
| 首帧 dt=0 | 同 snap；`lastTime=0 → now` | AC-11 |
| 全零输入（静止站立） | `smoothVel=0`、kick=0、turn=0 → 仅 restFlare（appended 链 0.82 的静止姿态；非 appended=0）→ `w[k].y=restFlare*(k+1)/15` 常数 → 静定 | AC-11 |
| 极端输入/NaN/Inf | 入口/出口 `isfinite` 防护（§3.1）→ 任一非有限：Release（不写半套） | AC-11 |
| `|r|²<=1e-6` | 该节 `w=0`（不除零） | AC-11 |
| 每节角 >0.7 rad | 等比缩到 0.7 | AC-2 |
| 45 码边界 | `WithinRange` 用 `<= RangeYards*RangeYards`（float）；单测 45.0 含、45.0001 不含 | AC-8 |
| 玩家在自己背后/转向 | `GetRenderFacing()`（渲染朝向，已平滑）作为 facing；与 `GetPosition()` 同一来源 | AC-7 |

## 6. 性能（AC-14）

- 总开关 0：每 unit 每帧 = 一次静态指针判空 + `States().empty()` 判空 → `O(1)`；无 map 查找、无模型字段读。
- 总开关 1：参与单位 `O(5 × steps)`，`steps ≤ ceil(0.05×120)=6`（dt<0.25 上限，dt 被 clamp 到 0.05 再切）；每节 2 次 3 维插值/叉积，无堆分配（`map` 只 `try_emplace` 一次；后续 `find`）、无日志、无 I/O。
- 范围外/不可见：每帧 `Release`（applied=false 之后只剩 `applied &&` 短路 + `GetBoneCount` 比较）→ 零步进；非玩家直接 return。
- 设计上界：≤8 个参与单位时每帧 < 4µs 量级（纯浮点，无分支预测灾难）；`State` 约 500B/模型。
- 验收：实机 开/关 p50 劣化 ≤5%，由 QA 用现有 `perf` 控制台命令或外部计时采样（待人工实机验证，不在离线阶段声称）。`Error.txt`/`gx.log`/`vulkan.log` 无新错同样实机项。

## 7. 离线审计（AC-5）`Tools/coa/audit_cape_chains.py`

- 入口：`python Tools/coa/audit_cape_chains.py [--root <dir|mpq> ...] [--json <out>] [--md <out>]`；默认 roots = 仓库可见 MPQ/散目录候选；最终执行过的确切命令写进 `CAPE-AUDIT.md` 顶部「复算命令」。**只读**（`open('rb')`/只用 `MPQ.find/read_file`），不写 MPQ，不写游戏目录。
- 模型名单来源：`RACES.md` 的 Id 表 + `Engine/Source/Retail/{Ethereal,Centaur,SlimeGiant,RacePolicy}.h` 的 `Path(id)` 约定（如 `retail/ethereal/109.m2`、`retail/centaur/75.m2`、`retail/slimegiant/104.m2`…）；`--loose`/`--root` 下发现的 `*.m2` 也纳入（标注来源）。找不到文件的行记 `skip:missing-model`，不猜判。
- 解析（M2Data.h 实测布局）：`MD20` magic@0x00、version@0x04、bones `M2Array` count@0x2C / offset@0x30、numSkinProfiles@0x44、`M2CompBone` 88B：boneId@0x00、flags@0x04、parentIndex u16@0x08（0xFFFF=无父）、pivot `C3Vector`@0x4C。skin：`<stem><NN>.skin`（NN=00..numSkinProfiles-1，补零两位），`M2SkinProfile.skinSections` M2Array count@0x1C/offset@0x20，`M2SkinSection` 48B：`skinSectionId`@0x00，按引擎读法 `id & 0xFFFF`（`M2Model.cpp:4528`，Esteria 高位宽索引）。
- 判定（必须与 `Detect` 逐条一致，纯 Python 重写一份）：链存在性（36..40 各取首次）、父子顺序、根父合法性、pivot 递减 `>0.05`、`|pivot.y|<=0.1`、`tip` 推导、`appended` 规则；`eligible = 全部通过`。
- 每模型行输出：race id / 模型虚拟路径 / 所在包 / boneCount / 8 键（index、parent、pivot） / `1502..1510` geoset 命中集合 / `appended` / `eligible` / skip 原因 / rest 来源（`customFlare` 或 `flare`）。`1502..1510` 只记录，**不参与** eligible（PRD AC-5 要求审计两者）。
- 输出：`docs/teamflow/20261220-r21-spring-cloak-physics/CAPE-AUDIT.md`（结论摘要 + 全表 + 跳因统计 + 复算命令 + 数据来源/缺失免责）+ 同目录 `cape-audit.json`（机器可读）。结论必须在 T1 实跑后写（不得由设计臆测 Q3：链是否齐备）。
- 单测：`test_cape_audit.py` 用 `struct.pack` 合成最小字节（正常链 / 缺 key / 父断 / pivot z 差恰好 0.05 / |y|=0.1 / 重复 key 取首次 / geoset id 高位宽 / appended / MD20 错/截断不崩）→ 断言 verdict；`python -m unittest discover -s Tools/coa/tests -t Tools/coa -p test_cape_audit.py`。

## 8. 测试策略与门禁（AC-12/13/17）

### 8.1 离线测试文件

| 文件 | 断言（名称即用例名） |
| --- | --- |
| `CoA/Tests/CapePhysicsTests.cpp` | `CapePhysicsDefaultsMatchUpstream`（§2.1 默认表）；`CapePhysicsDetectChainOk`；`CapePhysicsDetectRequiresFiveKeys`；`CapePhysicsDetectRejectsBrokenParent`；`CapePhysicsDetectRejectsPivotGeometry`（z/ y/ 根）；`CapePhysicsDetectFirstDuplicateKeyWins`；`CapePhysicsNoChainNoWrites`（FakeModel 调用序列为空）；`CapePhysicsReleaseClearsOnly0x80`（`SetBoneFlagsByIndex(idx,0,0x80)`，不调 SetBoneProceduralTransform）；`CapePhysicsReleaseResetsSprings`；`CapePhysicsBoneCountChangeReDetects`；`CapePhysicsModelSwapResetsState`；`CapePhysicsHardLimitsForwardBack`；`CapePhysicsPerLinkAngleAtMost07`；`CapePhysicsFramerateIndependence`（30/60/144 同输入采样差 ≤0.02 rad、有限）；`CapePhysicsLongFrameNoKick`；`CapePhysicsZeroInputStatic`；`CapePhysicsNoNanOnExtremeInput`；`CapePhysicsAppendedGetsCustomFlare` / `CapePhysicsPlainChainFlareZero`；`CapePhysicsDepthWeighting`；`CapePhysicsWindSignAndTurnKick`；`CapePhysicsWithinRangeBoundary`；`CapePhysicsVisiblePredicateTable`；`CapePhysicsSetCommandBadInputKeepsState` / `CapePhysicsSetCommandApplies`（`CommandCapeSet`，含回显字符串） |
| `Tools/coa/tests/test_cape_audit.py` | 见 §7 |
| `Tools/__tests__/cape_r21_contract.test.mjs` | 源码契约：`coaCapePhysics` 以 flags=0 默认 "0" 注册；18 个名字都在 `coaCapeSet` 表；默认数字串出现在 `CapePhysics.h`；`CapePhysics*` 不含 `m_culled` / `QueryObjectVisible` / `0x100`；`git diff --name-only 304a19b2` 不含 HD/Gx/WorldFrame/Shaders；无新增 `*.mpq|*.m2|*.blp`；`Modify` 仅允许文件集合（白名单）。 |

`FakeModel`（测试内）：固定 骨数/`GetBoneInfoByIndex` 表/可配 `m_boneMatrices` 数组（默认单位阵），记录 `std::vector<...>` 写调用。`COA_TEST` 宏来自 `CoA/Tests/TestMain.h`；`out/build/x64-Release/bin/CoATests.exe CapePhysics` 过滤运行。时钟直接传 `nowSeconds`（0,1/30,2/30,…）。

### 8.2 门禁命令（交付时逐条跑并记入结论）

```powershell
cmake --build out/build/x64-Release --target Wow
out/build/x64-Release/bin/CoATests.exe CapePhysics
node --test "Tools/__tests__/*.test.mjs"
node Tools/comment_budget.mjs
python -m unittest discover -s Tools/coa/tests -t Tools/coa -p test_cape_audit.py
Tools\coa\check.bat
git diff --check
git diff --name-only 304a19b2
```

注意：`node Tools/comment_budget.mjs` 默认只读；`--tighten` 是唯一会改写 `Tools/comment_budget.json` 的模式且**只会收紧**基线——不得用它放宽。新头文件/测试的行内注释按「1-2 行只写 why」写，超预算就删注释而不是改基线。`Tools/coa/check.bat` 走 vcvars → 全 target 构建 → `CoATests.exe`（如存在）→ python unittest；新测试文件不会凭空多跑，需上面的显式命令留证。

### 8.3 离线可证 vs 待人工实机验证（AC-17，交付文档必须分列）

- **离线可证**：AC-1（diff 面）、AC-2（默认/公式单测）、AC-3/4（契约 + `CommandCapeSet` 单测 + grep）、AC-5（审计）、AC-6/8/9/10/11 的逻辑半部（假模型/谓词/边界表）、AC-12/13（门禁 + diff）、AC-15（哈希记录）。
- **待人工实机验证**（不得写已修复）：AC-7（跑动拖带/急停≤1.2cm 不入体/转向/站定回位/无穿尾尖刺）、AC-16（六步实机取证）、AC-14 的运行期 p50 与日志；AC-11 的 30/60/144 真实帧率仅离线模拟已证。

## 9. 构建交付与实机指引（AC-15 / AC-16）

- 构建产物 `out/build/x64-Release/bin/CoA64.exe`（CMake `RUNTIME_OUTPUT_DIRECTORY bin/Win` 视配置而定；以实际路径记）。**不得覆盖** `bin/Win/CoA64.exe` 与副本 `D:\Game\ascension-live - 副本\CoA64.exe`（基线 SHA256 `A69803D26AE86408F82AB3AE9E7FB783879450954C612AAA37DC10AD9E69A51C`，mtime 2026-12-20 08:23:20）。新构建复制到**另一个**验收路径后记 `path / size / mtime / SHA256`，并复核基线两件哈希未变。
- `VERIFY-GUIDE.md`（T4 写，≤6 步）：每步 = 一条聊天栏命令 + 该拍什么（截图/连续帧）+ 判读标准 + 如何撤销。结束统一 `/console coaCapePhysics 0` 回到默认；不要求手改 `Config.wtf`。步骤骨架：① 换验收副本（SHA256 核对，不动部署件）② 登录审计 `eligible` 的种族，`/console coaCapePhysics 1`，跑动 → 拖带 ③ 急停/转向/站定 → 回位、不入体 ④ 走远 >45 码再回来 / 隐身或遮罩（不渲染）→ 释放与从静止重启 ⑤ `/console coaCapeSet customFlare <值>` 微调后恢复 0.82 ⑥ `/console coaCapePhysics 0` 确认回引擎动画并记录。
- 未回填的实机项一律「待人工实机验证」。

## 10. 任务拆分（与 blueprint 一致；无预派 pipeline task）

| # | 任务 | 写文件（ownership） | 读 | 依赖 |
| --- | --- | --- | --- | --- |
| T1 | 链审计工具 + 实跑报告 | `Tools/coa/audit_cape_chains.py`、`Tools/coa/tests/test_cape_audit.py`、`docs/…/CAPE-AUDIT.md`、`docs/…/cape-audit.json` | `Tools/VulkanShaders/bls/mpq_extract.py`、`Engine/Source/Model2/M2Data.h`、`RACES.md`、`Engine/Source/Retail/Ethereal.h` | 无（与 T2 可并行） |
| T2 | 纯算法头 + 单测 | `Engine/Source/Retail/CapePhysics.h`、`CoA/Tests/CapePhysicsTests.cpp` | `Engine/Source/Model2/M2Model.h`、`Tempest/C44Matrix.h`、`CoA/Tests/TestMain.h`、`CoA/Tests/CMakeLists.txt` | 无（FakeModel 自给） |
| T3 | 接线 + 控制面 | `Engine/Source/Retail/CapePhysicsRig.h`、`Engine/Source/Model2/M2Model.h`、`WoW/Source/Object/ObjectClient/Unit_C.cpp`、`WoW/Source/Client_CVar.cpp`、`WoW/Source/Client.cpp` | `CapePhysics.h`（**必须等 T2 落盘**）、`BodyShape.h`、`ConsoleVar.h`、`ConsoleCommand.h`、`IConsole.h` | 读 T2 的 `CapePhysics.h` → 顺序在后 |
| T4 | 交付自检（非 QA） | `Tools/__tests__/cape_r21_contract.test.mjs`、`Tools/comment_budget.json`、`docs/…/VERIFY-GUIDE.md` | T1/T2/T3 全部产出 + `CapePhysics.h`、`CapePhysicsRig.h`、`M2Model.h`、`Unit_C.cpp`、`Client_CVar.cpp`、`Client.cpp`、`CoA/Tests/CapePhysicsTests.cpp`、`CAPE-AUDIT.md` | 读全部上游产出 → 最后 |

T4 只做**交付自检**：跑 §8.2 门禁、修当场发现的小问题、记录结论；**不写** `QA-REPORT.md` / `ACCEPTANCE.md`，不做实机/全矩阵（那是 QA 与验收阶段）。`logs/teamflow/tf-mxv4jcu1-3asfo3/scripts/` 是本轮共享区：没有现成 checker，不要新建重复的；契约检查写进 `Tools/__tests__/cape_r21_contract.test.mjs`（纳入 node --test 门禁）。

### 10.1 Git 约束（来自 PRD 工程约束，必须带入每个任务）

- 分支保持 `CoA64`；**不新建分支、不改写历史、不 `git clean`/`reset --hard`**；任务夹以外不删任何未跟踪文件。
- 按逻辑项拆**独立可 revert** 的提交（建议 3 个）：
  1. `feat(r21): Aetheria 斗篷弹簧核心 + PreAnimate 接线 + coaCapePhysics/coaCapeSet` → T2（`CapePhysics.h`）+ T3 五个文件；
  2. `test(r21): 斗篷弹簧单测、链审计工具与 r21 契约检查` → `CapePhysicsTests.cpp`、`audit_cape_chains.py`、`test_cape_audit.py`、`cape_r21_contract.test.mjs`、`Tools/comment_budget.json`；
  3. `docs(r21): 技术设计、链审计与取证指引` → 本任务夹本次新增文档（PRD.md 已在夹内未跟踪，随本次纳入；不要改历史 r1..r20 任务夹）。
- `git add` 只用显式路径，绝不 `git add -A`；**不提交** `out/`、`logs/teamflow/**`、`*.log`、临时脚本。

## 11. 未决取舍与风险

- Q1/Q2：采用 PRD 推荐——上游默认值原样（`customFlare=0.82`、`flare=0`，不写逐种族预设）；实机若穿尾用 `coaCapeSet customFlare <值>` 现场调，结束后恢复 `0.82`。
- Q3（自定义种族链是否齐备）：**由 T1 的 `CAPE-AUDIT.md` 实测回答**，本设计不预设；`eligible` 名单进 `VERIFY-GUIDE.md`。
- Q4（appended 判据是否适用本仓库）：沿用上游启发式并在审计表逐模型记录 `appended` 与 rest 来源；若审计证据表明判据不成立（如自定义骨架 bone 下标不连续），那些模型自然落 `flare=0`，报告中注明。
- R：① 链不存在 → 全量 `skip`，实机取证需选 `eligible` 种族；② 144fps 子步 <1/120 导致的数值差 → 容差断言；③ 读取 `m_boneMatrices` 是上一帧 → 与 BodyShape 同前提，不改帧序；④ 模型地址复用 → `State.model`；⑤ `coaCapeSet enabled 0` 是软开关（每帧 Release，成本 O(1)）；⑥ 忘记 `Forget` 的调用点（本轮可不调用，`States().erase` 只在总开关关闭/未加载路径），模型销毁后 map 里残留的键只在 `MasterEnabled()` 变 0 时被 `erase`（不 deref）；⑦ 注释预算只可收紧；⑧ 不覆盖部署件。

## 12. 署名与出处（AC-18）

- 上游：https://github.com/Shotboom12/aetheria-physics — `client/Engine/Source/Retail/CapePhysics.h`、`client/Engine/Source/Retail/JigglePhysics.h`、`patches/client-cape-physics.patch`，提交 `81d7cd05e23a5eb87b37fd72a625bf7a872bca95`（2026-11-14）。新代码是**按 §4 表重写**，不是拷贝（命名空间/签名不同，无 `StrengthScale`，时钟注入）。
- 参数来源：Rwise（弹簧参数）；框架：Kalibros（BodyShape 程序化骨骼槽框架，本仓库沿用 `0x80` 槽）；血统：Esteria / wowdecomp（本仓库 `M2Model`、`M2Data` 数据布局与 `skinSectionId & 0xFFFF` 读法）。
- 未取上游 `models/`、未新增任何 `*.mpq / *.m2 / *.blp`；diff 不含 `ThirdParty/`。

---

*本文件为 r21 TECH 阶段唯一交付文档；蓝图/状态块另走 `logs/teamflow/tf-mxv4jcu1-3asfo3/` 机器通道，不在本文出现。*
