# Luxvelum 原生并入：设计对齐与现状（PLAN.md）

> 状态：2026-12-16。本文是「原生并入」的设计对齐文档，不含实现步骤细节。
> 重要前置结论：**体积雾、现代水面、亮度/对比/gamma 三块在这个源码树里已经落地并编进 exe**（前序会话完成）。本文给出真实入口对照、替代数据来源、开关矩阵、风险清单，以及与原 brief 的差异。
> 所有行号对应本仓库当前工作副本（`src/` 不在 git 历史里，行号会随改动漂移，用符号名检索更稳）。

---

## 1. 结论（先看这一段）

| Brief 要求 | 当前事实 | 结论 |
| --- | --- | --- |
| 我们「有 D3D9 管线、M2、地形，**没有**体积雾与现代水面」 | `Engine/Source/Lumenveil/`（Renderer.cpp 143 KB：雾/光束/灯光/水体/湿面/法术光）与 `WoW/Source/WorldClient/HD/`（HdFog/HdWater/HdGrade/HdAO/HdBloom…）都已存在，并挂在 `WorldFrame.cpp` 的绘制顺序里 | brief 的前提已过期 |
| 阶段 1：移植 march + composite，`Quality=low`、`Temporal=0` | `LumenveilRenderer` 已有 march 三档变体、temporal、composite；`Quality`（1..3）、`Temporal`（0..0.97）都能单独调 | 已具备，不需要第二次移植 |
| 参数用一个 ini 开关，沿用 `WTF\Luxvelum.ini` 键名与默认值，缺键即关 | 现读 `CoAVolFog.ini` 的 `[CoAVolFog]`；**键名与 Luxvelum.ini 基本同名**（Enable/Quality/Temporal/StockFog/DataMode/ColorSpace/Density/Haze/GroundFog/FarFog/…），差别只在**文件名与节名**；缺 `Quality` 默认 2，缺 `Enable` 默认 1 | 已由 §13 补齐（`WTF\Luxvelum.ini` 只读兼容） |
| 默认关闭也能编译、开启后不影响 UI 层 | 编译期默认 `visuals=2`（Azeroth Remastered 包），Lumenveil 需 `visuals=1`；名字等世界文字在 `WorldDone` 之前已 deferred（`WorldFrame.cpp:1892-1899`） | 已满足 |
| 阶段 2 现代水面、阶段 3 亮度/对比/gamma | 水面 pass 与 `HD::Grade::World()`（1877/1878）都已在 | **lead 2026-12-16 拍板：阶段 2/3 取消**，不再写第三套 |

## 2. 渲染循环的真实插入点（`WoW/Source/Ui/WorldFrame.cpp`）

| 行 | 调用 | 作用 |
| --- | --- | --- |
| 2213–2226 | 抓/还原 `m_projection` + `GxXformView` | 外层帧保存，`WorldDone` 在同一份视图下算 |
| 2220 / 2222 | `Lumenveil::FrameBegin()` / `FrameEnd()` | 每帧入口/收尾（End 里恢复 stock fog、清区域状态） |
| 1814 / 1816 | `Lumenveil::OpaqueBegin()` / `OpaqueDone()` 夹 `scene->Draw(M2PASS_0)` | 不透明 M2 绘制区间，抓基线/深度 |
| 1817 | `HD::CaptureCamera()` | HD 包相机 |
| 1819 | `HD::AO::World()` | HD 环境光遮蔽 |
| 1827–1832 | `HD::ContactShadowPrepare` / `RenderDetailDoodads` / `HD::ContactShadowRenderOpaque` / `HD::GIRenderOpaque` | HD 接触阴影 + GI |
| 1833 / 1878 | `HD::Frame::Close()` | 关闭 HD 帧状态 |
| 1836 | `g_renderPipelineHook->opaqueDone` | 外部渲染钩子 |
| 1840–1856 | 两条液体分支：`Lumenveil::LiquidBegin` → `CWorldScene::RenderLiquidPass()` → `LiquidEnd` | 水面（水下/水上是不同顺序） |
| 1864 | `HD::Fog::World()` | HD 包的雾 |
| 1876 / 1877 | `HD::Bloom::World()` / `HD::Grade::World()` | HD 泛光 + 世界色彩分级 |
| 1888 | `g_renderPipelineHook->endWorld(viewportNDC)` | 世界目标拷回 |
| 1892 | `PlayerNameRenderDeferred()` | 玩家名字（世界空间文字） |
| 1899 | `Lumenveil::WorldDone()` | 体积雾/水域/灯光合成（在 UI 名字之前） |
| 1904 | `FFX::Finish()` | 后处理收尾 |

结论：**体积雾的插入点是 1899（`WorldDone`），水面是 1844/1850（`LiquidBegin..End`）**——都在 `HD::Grade::World()` 之后、UI 名字与 `FFX::Finish()` 之前。

## 3. 能力 → 我们的函数 → 替代数据

| Luxvelum 能力 | 我们的入口 | Luxvelum 靠 hook 抓的 | 我们用什么替代 |
| --- | --- | --- | --- |
| 体积雾 march/composite | `LumenveilRenderer::Render…`（Renderer.cpp，march 三档 + temporal + composite） | 32 位客户端 D3D9 深度/颜色拷贝 | `GxEffects::Get()`（Vulkan 后端唯一实现，`Effects.cpp:1234`）+ 视口回读（`engine::CaptureOpaqueState`，`Lumenveil.cpp:331`） |
| 天光/太阳散射/月亮 | `engine::ReadClientWorld()`（`WoW/Source/Ui/LumenveilInputs.cpp:323`） | 直接读客户端全局 | `DayNight::g_dnInfo`、`DayNight::g_planets`、`CWorldScene::s_activeWorldView`、`World::s_farClip`、`CGGameUI::m_areaID` |
| stock fog 遮蔽 | `PushStockFogOutOfRange()`（`Lumenveil.cpp:148`）、`ReadStockFog/WriteStockFog`（`LumenveilInputs.cpp:373-387`） | hook 雾绘制 | 直接读写 `g_dnInfo.m_fog` / `m_fogInterior` 的 start/end |
| 地表高度/液体 | `engine::ProbeGroundHeight`（`LumenveilInputs.cpp:403`，`__try/__except` 降级）、`LiquidMap::Probe` + `GlobalLiquidMap()`（`liquiddata.bin`：169 地图 / 1,315,462 水块） | 客户端地形/液体查询 | 我们自己的 `World::Intersect` + 液体图 |
| 局域灯/灯笼 | `GlobalLampCatalog()`（`lampdata.bin`：267 地图 / 162,131 灯 / 28,086 窗）+ `lamp_selection.cpp` | 32 位场景扫描 | 预烘焙 lamp 目录 + 自动 tile 化 |
| 法术光 | `EffectTracker` + `effect_lights.cpp` + `kEffectLightStage` | 32 位法术绘制 hook | 我们自己的效果渲染区间（baseline 回读 + ring 3） |
| 湿面/水洼 | `Renderer::RenderWetSurfaces` + `Core/wet_surfaces.cpp`（天气→湿度→日晒干燥） | 32 位天气/地面材质 hook | `FrameInputs::weather/weatherIntensity`（客户端天气）+ sky gather |
| 现代水面 | `m_waterProgram`/反射/波表/记忆（`Renderer.cpp` 水体段） | 32 位水面纹理 hook | 液体图 + 客户端水面绘制区间（1844/1850） |

## 4. 两套包的关系（必须知道）

- `visuals` cvar（`WoW/Source/Ui/Visuals.h`）：`0` stock、`1` Lumenveil、`2` Azeroth Remastered，**默认 "2"**。
- `Lumenveil::Enabled()` = `s_started && Visuals::Current()==Lumenveil && cvar lumenveil && GlobalConfig().Get().enable` —— **mode 2 下整套 Lumenveil pass 不跑**（含体积雾/水面/湿面/法术光）。
- 因此两套包互斥，不存在"同时开互相打架"的问题；`HD::Fog` 与 Lumenveil 同帧最多只有一套在跑。

## 5. 深度、分辨率与色彩通道的事实

- 后端：`GxDefaultApi()` 返回 `GxApi_Vulkan`（`Gx.cpp`），`gxApi` cvar 在 `ConsoleDevice_CVar.cpp:566`；D3D9 是可选后端。
- 深度/颜色拷贝能力只在 Vulkan 后端：`GxEffects::Get()` 仅 Vulkan 非空（`Effects.cpp:1234`），`CopyDepth` 在 `Effects.cpp:1082`。
- march 分辨率：`Renderer.cpp:2475` `scale = cfg.quality == 1 ? 4u : 2u`（Quality=1 即 1/4 边长）；档位选择 `2580 std::clamp(cfg.quality,1,3)-1`。
- 色彩：`ColorSpace`（0/1）决定 sRGB/线性，composite 前必须一致。
- 投影合法性：`engine::IsPerspective`（`Lumenveil.cpp:99`）要求 `p[11]≈1`、`p[15]≈0`，否则跳过（UI/小地图等正交视图不参与雾）。

## 6. 风险清单（按"会不会静默画错"排序）

1. **非透视/非世界视图误处理**：靠 `IsPerspective` + `OpaqueViewport` 双闸；新增 pass 也要走同一闸。
2. **farClip 推导失败**：`BuildFrameInputs`（`Lumenveil.cpp:374`）用 `farClip = proj[14]/(1-proj[10])`，失败兜底 `clientFarClip`，再失败 1000——雾距离会突变。
3. **sRGB 不一致**：`ColorSpace` 与 `HD::Grade` 的编码必须对齐，否则 composite 偏灰。
4. **半分辨率边缘**：march 是半/四分之一分辨率，靠 temporal + 上采样；`Temporal=0` 时要确认不抖动。
5. **水面分支顺序**：1844/1846 与 1850/1852 是"先雾后水/先水后雾"两条分支（水下/水上），新增水体 pass 必须同时覆盖两条。
6. **与 HD 包重复合成**：任一时刻只允许一套（见 §4），不要在 mode 2 下额外插 Lumenveil 的 composite。
7. **UI 层**：`WorldDone` 已在 1892 名字之前、`FFX::Finish` 之前，雾不会覆盖 UI；新 pass 不要挪到 1904 之后。

## 7. 与 brief 的差异（唯一待办，已于 §13 补齐）

- brief 要求"参数用一个 `WTF\Luxvelum.ini` 开关，沿用键名与默认值，缺键即关"。原实现键名同名但文件名/节名不同，且缺 `Enable` 默认开 → §13 加了 `WTF\Luxvelum.ini` 只读覆盖层（缺 `Enable` 视为关，不写回用户文件）。
- 阶段 2/3 取消（lead 决策）：现代水面（`RenderLiquidPass` + 水体 pass）与世界亮度（`HD::Grade::World()`）都已存在，不再做第三套。

## 8. 构建与二进制证据（2026-12-16）

- 工具链：VS18（`Visual Studio\18\Community`），`cmake`/`ninja` 不在 PATH，需 `vcvars64.bat`；构建目录 `out\build\x64-Release`（Ninja，RelWithDebInfo）。
- 命令：`vcvars64.bat && cmake --build out\build\x64-Release --target Wow XvidDecoder`。
- 基线 exe（改动前）：`bin\Win\CoA64.exe` 20,083,712 B / 07:16:02 / SHA256 `1CCEC3128C3533D30D69F096A6039D0D2F6007A5E96EED659F321F7FE9E942D8`。

## 9. 开关矩阵（给实机验证用）

| 想看到的 | `visuals` | 其它 |
| --- | --- | --- |
| 原版（stock） | 0 | — |
| Lumenveil 体积雾/水面/湿面/法术光 | 1 | `lumenveil 1`；`CoAVolFog.ini` 或 `WTF\Luxvelum.ini` 的 `Enable=1` |
| Azeroth Remastered（HD 雾/水/分级） | 2（默认） | HD cvars（`HD::Fog/Grade…`） |
| 关闭 Lumenveil 雾（保留其它） | 1 | `CoAVolFog.ini` 里 `Enable=0`，或 `lumenveil 0` |
| 低配体积雾 | 1 | `Quality=1`、`Temporal=0` |
| 诊断画面 | 1 | `DebugView`、`lumenveilDepthView` |

## 10. 关键文件清单

- `Engine/Source/Lumenveil/Lumenveil.cpp|h`：控制器（Startup/FrameBegin/WorldDone/Enabled）。
- `Engine/Source/Lumenveil/Renderer.cpp|h`：全部 pass（march/temporal/composite/水面/湿面/灯/法术光）。
- `Engine/Source/Lumenveil/LumenveilInputs.cpp`：`engine::ReadClientWorld` / `ReadStockFog` / `ProbeGroundHeight`。
- `Engine/Source/Lumenveil/Core/`：`config.*`、`wet_surfaces.*`、`effect_lights.cpp`、`lamp_selection.cpp`、`fog_model.cpp`、`fog_data.cpp`。
- `Engine/Source/Lumenveil/OptionsPages.cpp` + `OptionsMeta.inc`：中文选项页（五个页 + 调试）。
- `WoW/Source/WorldClient/HD/`：`HdFog/HdWater/HdWaterWaves/HdWaterRipples/HdGrade/HdAO/HdBloom/HdLights/HdSky/HdTerrain/HdSurfaceCover…`（22 个 cpp）。
- `WoW/Source/Ui/Visuals.h`：post-payment 三档 cvar。
- `WoW/Source/Ui/WorldFrame.cpp`：插入点（§2）。
- `docs/luxvelum-native/LUXVELUM-INI-MAP.md`：`WTF\Luxvelum.ini` 键映射。

## 11. 窗口标题「时光回溯」（2026-12-16 加入）

| 文件 | 改动 |
| --- | --- |
| `GameVersion.h` | 新增 `CLIENT_TITLE_UTF8 "\xE6\x97\xB6\xE5\x85\x89\xE5\x9B\x9E\xE6\xBA\xAF"`（= 时光回溯） |
| `WoW/Source/Client.cpp:1838` | `ConsoleDeviceInitialize(CLIENT_TITLE_UTF8, 1, 1)` |
| `Engine/Source/Gx/CGxDeviceVulkan/CGxDeviceVulkanWindow.cpp:84` | 用 `CLIENT_NAME` 建窗（原硬编码 `"World of Warcraft"` 移除）+ `OsGuiSetWindowTitle` 设中文 |
| `CGxDeviceD3d9Ex.cpp:3009` / `CGxDeviceD3d.cpp:3010` / `CGxDeviceOpenGl.cpp:1713` | 建窗后、`ShowWindow` 前 `OsGuiSetWindowTitle(window, CLIENT_TITLE_UTF8)` |
| 原理 | UTF-8 串不能喂 `CreateWindowExA`（ANSI 会乱码），必须 ASCII 建窗 + `SetWindowTextW`（`Engine/Source/Os/Win64/Gui.cpp:115`） |

## 12. 阶段 1 重编证据（2026-12-16 08:06）

| 项 | 值 |
| --- | --- |
| 编译结果 | `[8/10] Linking lib\Gx.lib`、`[9/10] Linking bin\Win\CoA64.exe`，exit 0，零 error |
| 重编单元 | `Client.cpp`、`CGxDeviceD3d`、`D3d9Ex`、`OpenGl`、`VulkanWindow`（obj 08:06:05-06） |
| 新 exe | 20,083,712 B / 08:06:38 / SHA256 `F7CBC5DD310ABB8B40395337E66727FD31D80C76A6CE28D94B422D74BFF96715` |
| 标题字节验证 | exe 内 UTF-8 `E6 97 B6 E5 85 89 E5 9B 9E E6 BA AF` 出现 1 次；`VulkanWindow.cpp.obj` 内 `"World of Warcraft"` 0 次、`CoA64` 2 次 |
| 未受影响 | `lumenveil`×13、`CoAVolFog`×15、`visuals`×6、`HD Fog`×1 仍在 exe 内；只改 6 个源文件（1 头 + 5 调用点） |

## 13. `WTF\Luxvelum.ini` 只读兼容层 + 缺项评估（2026-12-16 08:13）

### 13.1 改动

`Engine/Source/Lumenveil/Core/config.cpp`：`ReadFile()` 末尾追加 `ApplyLuxvelumOverlay(p, c)`；新增匿名命名空间函数 `ReadSectionPairs` / `OverlayInt` / `OverlayFloat` / `ApplyLuxvelumOverlay` + `kLuxvelumSection="Luxvelum"` + float 别名（`WaterReflections→waterReflect`），并用 `ParseHotkey` 覆盖 `OverlayKey`/`ToggleKey`（与我们同名热键）。路径 = `<CoAVolFog.ini 所在目录>\WTF\Luxvelum.ini`，**只读**；缺 `Enable` 键 → 关；有文件但没有 `[Luxvelum]` 节 → 不干预；未知键忽略；值按我们表范围夹紧。`ConfigStore::Read()` 末尾打一行统计到 `Logs\Lumenveil.log`。

### 13.2 统计（用户那份 86 键 ini）

- 生效 **29** / 忽略 **57**，明细与理由见 `LUXVELUM-INI-MAP.md`（理由码 R1–R10）。
- 生效面覆盖它全部"看得见"的总量键 + 两个热键（`OverlayKey=Insert` 生效；`ToggleKey` 为空按缺省保留）；忽略面集中在：hook 机制 1、噪声形状 5、草木风 3、分区表 11、局域灯/室内 11、色彩分级 8（阶段 3 已取消）、水面细分 11、水下介质 3、采样/调试 3。

### 13.3 编译与二进制

- `[2/5] Building CXX object Engine\Source\Lumenveil\CMakeFiles\Lumenveil.dir\Core\config.cpp.obj`、`[3/5] Linking lib\Lumenveil.lib`、`[4/5] Linking bin\Win\CoA64.exe`，exit 0，无 error。
- 新 exe：20,089,856 B / 2026-12-16 08:15:35 / SHA256 `F6F9BD8C36DBF6C0A83B39B160F9D28F097FEEDF4985FA0B909F8296667B06C2`（比标题版 +6,144 B）。

### 13.4 spell lights / wet surfaces 评估（只评估，未改代码）

**结论：不需要补。** 依据：

1. **mode 1 两处都在跑，不是 "Not yet"**：`Renderer.cpp:1457` 的注释只说明两处简化（wet pass 不含地面材质、wet 的 scene 只取 baseline 不含 late draws），pass 本身完整——`RenderWetSurfaces` 由 `WetSurfacesWanted(cfg)`（`surfaceSheen>0 || wetSurfaces>0`）驱动，天气→湿度/水洼→日晒干燥的 `SurfaceWetness::Update` 全在；法术光由 `EffectTracker` + `kEffectLightStage` 收集、`effect_lights.cpp` 跟踪、`lamp_selection.cpp:594` 落面，受 `cfg.effectLight`（0–4，0 关）与室内/时段加权。用户 08:10:03 的 `Logs\Lumenveil.log` 实机确认：`wet surfaces: drawn (sheen 1.00, wetness 0.00, puddles 0.00 …)`、`effect light: 300x169 sums of 8x8 pixels … ring of 3`、`water lamps: 39 lamps and lit windows mirrored on the water`。
2. **mode 2 两处都没有，且这是设计而非缺口**：`Lumenveil::Enabled()` 要求 `Visuals::Current()==Lumenveil`，mode 2 下整套 Lumenveil pass（含 wet/法术光）不跑；`WoW\Source\WorldClient\HD` 的 22 个 cpp **0 处 "spell"**，`HdSurfaceCover` 是地形层覆盖（不是湿滑）。要补等于把 gather/readback（300×169、8×8 求和、ring 3）+ 全屏 light composite 叠到 `HD::Lights` 与 `HdGrade` 之间，再写第二套 wet pass 与 HD bloom 对齐——估 2–3 天 + 1–2 ms/帧，收益只是"mode 2 用户不必切档"，不划算；想要这些效果把 `visuals` 设 1 即可，代价 0。
