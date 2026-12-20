# r23 · HD 天空碎块返工 + hdFogFast 收敛 — TECHNICAL（dev T4 交付自检）

- 需求 req-23 · runId `tf-mxw3qexh-bekvok` · 分支 CoA64 · 基线 `9b4abd9a`（r22） · 任务夹 `docs/teamflow/20261221-r23-hd-sky-fogfast-rework/`。
- 合同：`TECH-CHANGE.md`（§4.2 天空修复、§4.3 hdFogFast 裁决、§6 回归）。本文件只记录 dev 机器门实测与人工待办；**画质、性能、模块重译均未实机执行，一律「待人工实机验证」**，不写 QA-REPORT / ACCEPTANCE。
- 根因 = **待人工实机验证**（未取得 D0–D7 截图与 gx.log；r22「hdSkyFix 顶点色」因果不成立只是静态复核，不宣称已证实）。

## 1. 交付结论

- **T1 天空**：Forever 路径改为逐像素 6 带重建。`SkyPS` 对 `normalize(i.dir.xyz)` 求 `r/cosT/u`（`HdSky.cpp:111-113`），在 `u = 0, .17, .20, .23, .24, .25` 六个节点上对 `c_band0..5` 分段线性插值，`u>0.25` 取 band5（`SkyBand`，`HdSky.cpp:96-102`），Forever 固定 `alpha=1`；`hdSky 2` 保留 `i.col` 顶点色路径。六个带每帧从 `DayNight::g_dnInfo.m_bands.m_skyColors[0..5]` 现拷，无颜色字面量、无跨帧缓存。
- **PS 常量**：`c_sky`（c26，Forever=1）、`c_band0..5`（c27..c32，float4(r,g,b,0)）、`kPsFirst=20`、`kPsCount=13`（`HdSky.cpp:48-54, 161-162, 416-443`）。
- **诊断**：`HdSky.h:25` 新增 `size_t HD::SkyDiagText(char* out, size_t size)`；输出 `hdSky=<mode> state=<idle|compiling|ready|failed> ps=<FNV-1a64> info=<s_threadInfo>`。仅由 `HdSky` 维护状态；`HdFog` 调用同一文本，不复制探测。`SkyBeginDraw` 的 Dome pass 在 mode/state/ps 变化时写 `gx.log` 的 `hdSkyDiag ...`（`HdSky.cpp:352-364, 383, 387`）。
- **T2 雾**：撤回 `hdFogFast` 的 F1/F2 并删除 cvar 注册/读取；`flags.y` 保留为 0 且无 shader 读取；37×16 `Parameters` 布局与 `flags.x=refMask` 不变。`hdFog`/`hdPostfxFogRef`/sky 文本变化时写 `hdFogDiag hdFog=<v> hdPostfxFogRef=<v> flags.x=<v> hdFogFast=absent sky=<SkyDiagText>`（`HdFog.cpp:464-477`）。
- **Fog.comp**：删除 `FastBit`/`fog.flags.y` 与 F1/F2 分支，恢复相对步进 `float t1 = D * u * u;` 与 32 步无 break（`Fog.comp:128-130`）；`RefBit` 位语义、`RefBit(2)` 天空不变式、r18 `BoundSun`/C1 数值不动。`Spirv.inc` 只由 `Compile.py` 重生，未手改。
- **未动边界**：`DayNight.cpp`、`DayNightRender.cpp`、`World.cpp`、`WorldFrame.cpp`、`HdStages.h/.cpp`、`Client_CVar.cpp` 与 BASE 零 diff；CloudPS/CloudVS 逐字节同 BASE；未碰部署件 `D:\Game\ascension-live - 副本\CoA64.exe`（仍为 r22 的 `B95EA8C2…D096F`）。

## 2. 删除的两 cvar 与 F1/F2 撤回依据

| cvar | 原作用 | r23 处理 | 依据 |
|---|---|---|---|
| `hdSkyFix` | r22 主修开关（0=回 r21 旧顶点色路径） | 删除注册、`s_fix`、`c_fix`、`c_zenith`/`c_horizon`；HD 天空恒走修好的 Forever 路径；Config.wtf 旧值无效 | 合同 §4.2：`hdSkyFix 0` 不得再能切回坏路径；源码树全仓仅剩测试/检查器历史文字 |
| `hdFogFast` | r22 F1（天空绕过雾）+ F2（绝对分层短步）开关 | 删除注册/读取/`s_fast`/`fog.flags.y` 与 F1/F2 分支，恢复 32 步 `D*u*u` | 合同 §4.3 未测=未过：r22 的 HUD 170 vs 170、FrameBudget total 5.9–7.1 ms、fog 0.000 只说明 CPU scope（异步 compute 不计 GPU 时间），且可能有帧率上限；没有合格的 PresentMon/CapFrameX A/B CSV，不能证明 GPU 收益，默认不能开 |

`hdFogFast` 字符串在 `WoW/Source` 中只保留 `HdFog.cpp` 的 `hdFogFast=absent` 诊断字面量（检查器已验证）。

## 3. 改动文件

| 文件 | 改动 |
|---|---|
| `WoW/Source/WorldClient/HD/HdSky.h` | 新增 `SkyDiagText` 声明；公开三入口签名不变 |
| `WoW/Source/WorldClient/HD/HdSky.cpp` | 6 带逐像素 `SkyBand`、c26–c32、`kPsCount=13`、删 `hdSkyFix`/`c_fix`、`SkyDiagText` 与 `hdSkyDiag` 变化门 |
| `WoW/Source/WorldClient/HD/HdFog.cpp` | 删 `hdFogFast` 注册/读取与 `flags.y` 写；`hdFogDiag` 变化门 |
| `WoW/Source/WorldClient/HD/Shaders/Fog.comp` | 删 `FastBit`/F1/F2，恢复 `D*u*u` 32 步 |
| `WoW/Source/WorldClient/HD/Shaders/Spirv.inc` | `Compile.py` 重用 glslang 16.6.0 重生（未手改） |
| `Tools/__tests__/r22_sky_contract.test.mjs` | 仅删被 r23 取代的 hdSkyFix/c_fix/FastBit/kPsCount=9 断言与白名单项 |
| `Tools/__tests__/r23_sky_fogfast_contract.test.mjs`（新） | 新契约：删除项、6 带+alpha=1、诊断 API/日志、F1/F2 撤回、r18/r20 保留 |
| `docs/teamflow/20261221-r23-hd-sky-fogfast-rework/scripts/check-r23-contract.mjs`（新） | 一命令机器检查器（34 项） |
| `Tools/comment_budget.json` | 删除 `HdSky.h` 旧基线条目（12→不再列入），`comment_budget: OK, 349 grandfathered files` |
| `docs/teamflow/memory.md` | r23 合同条目与待办更新为当前交付/人工门状态 |
| `docs/teamflow/20261221-r23-hd-sky-fogfast-rework/TECHNICAL.md` | 本文件 |

注：工作区原有的 `docs/teamflow/20261220-r22-hd-sky-fragment-perf/ACCEPTANCE.md` 未提交改动非本阶段产生，未触碰。

## 4. 构建产物

| 项 | 值 |
|---|---|
| 构建命令 | 设 `VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat` 后 `cmake --build out/build/x64-Release --target Wow`（经 VS 自带 cmake；本机 PATH 无 cmake，vcvars 内 vswhere 报错不阻断） |
| exe | `D:\DSH-source\CustomRacesCoa\bin\Win\CoA64.exe`，20,495,360 B，2026-12-21 01:40:03 (+08:00) |
| exe SHA256 | `127D09E9A3FCD02254653A691E12A27455CD058FCAD61D1BA1FDEA86ABEF2D05` |
| 重编 | 重跑 `Compile.py` 后删除 `out/build/x64-Release/WoW/Source/WorldClient/CMakeFiles/WorldClient.dir/HD/HdFog.cpp.obj` 再构建，`[3/5] Linking CXX static library lib\WorldClient.lib` → `[4/5] Linking CXX executable bin\Win\CoA64.exe`，exit 0 |
| HdSky-* 4 模块 SHA256 | **待人工实机验证**：`D:\Game\ascension-live - 副本\VulkanShaders\hd-pending` 为空，未运行客户端因此无 4 个 `HdSky-*` 模块二进制可哈希。人工：用新 exe 启动一次生成 pending → `python Tools/HdMaterials/install_hd_shaders.py --client "<验收客户端>"` → 回填 SkyVS/SkyPS/CloudVS/CloudPS 四模块与 manifest 的 SHA256；未重译则 `ShaderUsable` 失败回退 Blizzard 天空，`hdSkyDiag state/ps` 可判读 |

## 5. 机器门结果（本轮实测）

| 门 | 命令 | exit | 结果 |
|---|---|---|---|
| Wow 构建 | 上述 vcvars + `cmake --build out/build/x64-Release --target Wow` | 0 | 先无改动 exit 0；删 `HdFog.cpp.obj` 后重编并链接 `bin/Win/CoA64.exe` exit 0（stderr 的 vswhere 噪声无影响） |
| 全部 node 测试 | `node --test "Tools/__tests__/*.test.mjs"` | 0 | 54 tests / 54 pass / 0 fail |
| r22+r23 契约测试 | `node --test Tools/__tests__/r22_sky_contract.test.mjs Tools/__tests__/r23_sky_fogfast_contract.test.mjs` | 0 | 14 tests / 14 pass |
| 注释棘轮 | `node Tools/comment_budget.mjs` | 0 | `comment_budget: OK, 349 grandfathered files` |
| Spirv 重生 | `python WoW/Source/WorldClient/HD/Shaders/Compile.py C:/Users/yuan/AppData/Local/Temp/glslang-16.6.0/bin/glslang.exe` | 0 | `wrote ...\HD\Shaders\Spirv.inc`；随后删 `HdFog.cpp.obj` 重建（见 §4） |
| r23 契约闸 | `node docs/teamflow/20261221-r23-hd-sky-fogfast-rework/scripts/check-r23-contract.mjs` | 0 | `r23 contract: 34 passed, 0 failed`（含 Spirv.inc 与重跑 Compile.py 一致、嵌入 HLSL fxc 4/4 编译干净、`HdFog.cpp.obj` 新于源/生成物） |
| 空白检查 | `git diff --check` | 0 | 干净（仅 LF→CRLF 提示） |
| CoA 客户端检查 | `$env:VCVARS=<vcvars64>; cmd /c Tools\coa\check.bat` | 1 | 首跑 `1125 tests, 2 failed checks` = 已知既有环境红 `CoA/Tests/DxvkTest.cpp:92`、`CoA/Tests/StreamlineTest.cpp:111`，无新增。**注意**：CoATests 非幂等，残留 `Data/`、`WTF/` 时复跑多出 `HotPatchTest.cpp:216`、`RealmDataTest.cpp:27`（4 failed）；已删除本次测试残留 `Data/`、`WTF/`，与 r22 TECHNICAL §5 记录一致 |
| shader 模块安装 | `python Tools/HdMaterials/install_hd_shaders.py --client "<验收客户端>"` | 未运行 | **待人工实机验证**（`hd-pending` 为空，见 §4） |

说明：首次跑 r23 闸时 33/34，失败项为 `HdFog.cpp.obj` 新于 `Spirv.inc`（本轮重跑 `Compile.py` 更新了生成物时间戳）；按合同删除该 obj 并重编后复跑 34/34。此后未再改源码/生成物。

## 6. 待人工实机验证（未通过，不得记作已修复）

1. **HdSky-* 4 模块重译与 SHA256**：新 exe 启动一次生成 `VulkanShaders*\hd-pending\HdSky-*.bin` → `install_hd_shaders.py --client` → 回填 SkyVS/SkyPS/CloudVS/CloudPS 与 manifest SHA256；重启后 `gx.log` 应有 `hdSkyDiag hdSky=1 state=ready ps=<16 位十六进制≠none> info=...`，且 4 模块与 manifest 指纹匹配。
2. **画质**：默认进图等 60 s 无深紫碎块；`hdSky 2` 保 3.3.5 观感；`hdPostfxFogRef 2` 无碎块；旧命令 `hdSkyFix`/`hdFogFast` 不再存在（不改变画面）；`hdFog 0` 去雾无暗斑；r18 曝光阈值 V5 / V4 对照（top35<200、≥245≤2%、bottom35≥基线 90%）。
3. **诊断**：`gx.log` 的 `hdFogDiag` 随手改 `hdFog`/`hdPostfxFogRef`/sky 状态变化而行，始终 `hdFogFast=absent`；`hdSkyDiag` 仅在 mode/state/ps 变化时一行。
4. **性能**：如需恢复 F1/F2，须另立需求并给关闭 vsync/帧率上限的 PresentMon/CapFrameX A/B CSV（GPU 时间 p50 改善 ≥3% 且帧时间 p50 ≥2%、3 轮对 ≥2 轮成立、p99 不劣化）；本轮按未测=未过保持撤回。

## 7. 风险与边界

- 根因仍「待人工实机验证」：若实机仍见碎块且 `hdSkyDiag` 为 ready 且指纹匹配，下一嫌疑是 CloudPS/glow/深度带写者，须按 T1 证据另改（CloudPS/CloudVS 本阶段逐字节未动）。
- Forever 去掉了逐顶点 face highlight（有意，消除不连续顶点项），靠现有 glow 与 r18 曝光阈值兜底；观感/曝光回退时按 TECH-CHANGE 回滚，不以压暗遮。
- 未改 `HdStages` 装配顺序、r18 数值、r19 阶段链、r20 位语义/默认 0、r21 斗篷；未碰部署件 `CoA64.exe`。
