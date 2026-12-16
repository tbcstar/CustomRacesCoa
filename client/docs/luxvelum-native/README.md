# luxvelum-native —— Lumenveil 上跑 LuxVelum 的 native 兼容层（含 12-15/16 的源码改动）

这个目录原本只放两份设计文档（`PLAN.md`、`LUXVELUM-INI-MAP.md`，写于 12-16 之前）。本 README 是后加的总入口：说明 `patches/` 下 6 个补丁**分别对应哪一段实现**、怎么打、怎么重编、怎么回滚、以及哪些外部条件必须满足。

设计与验收口径请看（**不要在这里重复**）：

- `docs/luxvelum-native/PLAN.md` —— §2 渲染循环插入点、§3 能力→函数、§4 两套包关系、§5 深度/分辨率/色彩、§6 风险清单、§9 开关矩阵、§10 关键文件清单、§11 窗口标题、§12 阶段 1 重编证据、§13 `WTF\Luxvelum.ini` 只读兼容层
- `docs/luxvelum-native/LUXVELUM-INI-MAP.md` —— §1 覆盖层机制、§2 54 键对照表、§3 本 port 自有的常量、§4 有意忽略的键、§5 验收、§6 回滚、§7 实现落点

## 1. 解决什么问题

客户端的 Lumenveil 是这套渲染管线的 native 实现（雾/水面/局部光照/色彩分级）。市面上的 LuxVelum 配置生态是一堆 `LuxVelum.ini` + `Lux*.lua`，玩家从一个 mod 安装里拿到的是**别人的 ini**。本主题做两件事：

1. **native ini 兼容层**：读 `<客户端>\WTF\Luxvelum.ini` 的 `[Luxvelum]` 段，把 `Lux*` 键名映射到 Lumenveil 的参数（只读，绝不回写）。玩家不必改我们的设置文件，也不必跑 Lua。
2. **补齐 25 个键**（其中水面 9 项来自 `luxvelum-keys` 那条线的补全）：这些键原本在 Lumenveil 里没有对应参数，等于"ini 里写了但客户端不认"。补齐后这些键才真正生效。

实测（12-16 的 `Keytest.log`）：

```
Luxvelum.ini overlay (read-only, never written back): D:\Game\ascension-live - 副本\WTF\Luxvelum.ini, 53 keys applied, 1 ignored: Multisampling
```

即该 ini 共 86 个键：映射表 54 条中命中 53 条、有意忽略 1 条（`Multisampling`，原因见 INI-MAP §4），其余键不在映射表里。

## 2. `patches/` 里有什么

6 个补丁按"能单独理解、按序打"切分，全部以 `src/customracescoa` 为根（`-p1`）：

| patch | 字节 | 文件 | 作用 |
|---|---:|---|---|
| `L0-1-ini-overlay.patch` | 12,469 | `Engine/Source/Lumenveil/Core/config.{h,cpp}` | 新增 15 个设置项 + 只读覆盖层本体（`kLuxvelumSection = "Luxvelum"`、`LuxvelumOverlay`、`g_luxvelumOverlay`、`FloatAlias` 表、`[0,1]`/`[-0.9,0.9]` 等夹取） |
| `L0-2-water-shaders.patch` | 10,114 | 新增 `Core/shaders/vf_luxvelum.hlsli`；`vf_lamps.hlsl`、`vf_water.hlsl`、`vf_water_reflect.hlsl` | 水面/灯具着色器：声明 `cLuxvelum`(`c67`) … `cLuxvelumTransparent`(`c72`) 六个常量寄存器，`vf_lamps` 的各向异性改用 `cLuxvelumNoise.w`（=LocalLightPhase），`vf_water` 加泡沫 `FoamShare()` 与区域色调、深层吸光/浊度常量 |
| `L0-3-march-composite-model.patch` | 25,531 | `Core/engine.h`、`Core/fog_model.{h,cpp}`、`Core/shaders/vf_march.hlsl`、`vf_composite.hlsl`、`Renderer.{h,cpp}`、`Lumenveil.cpp`、`WoW/Source/Ui/LumenveilInputs.cpp` | 把 ini 的水面/光照参数接进 CPU 侧 march 模型与 composite shader：`HoldClientWaterRipples()`、`kWaterMinWind`、`LightStay`（夜里不衰减）、`InteriorAware`（室内按 `InteriorDensity`/`InteriorFarFog` 收），以及水面 `quality/waves/foam/zoneColors`；`Renderer.cpp` 上传 `c67`…`c72`（`kWaterLuxvelumRegister = 67` 等） |
| `L0-4-log-utf8-path.patch` | 3,099 | `Core/log.{h,cpp}`、`Core/region_settings.cpp` | `LogUtf8Path()`：客户端给的是 ANSI（中文 Windows 上 GBK）路径，日志按 UTF-8 读 → 转码后再打，避免日志里的路径乱码；`region_settings.cpp:864` 的调用点已改 |
| `L0-5-options-pages.patch` | 8,040 | `Engine/Source/Lumenveil/OptionsPages.cpp` | 设置页的中文标签在这段时间被整体转码（**`+` 侧是 cp936/GBK 字节，`-` 侧是干净 UTF-8 + BOM**；文本内容未变），同时把 4 处日志换成 `LogUtf8Path()` 并加 `settings: no preset saved yet (%s)`、注册 `lumenveilSave`/`lumenveilPresetSave`/`lumenveilPresetLoad`/`lumenveilSync` 四个 CVar |
| `L0-6-spirv-inc.patch` | 3,115,210 | `Engine/Source/Lumenveil/Shaders/Spirv.inc`、`DebugSpirv.inc` | 由 `Shaders/Compile.py` 重新生成的 SPIR-V 字节（L0-2/L0-3 改了 `.hlsl` 就必须重新生成）。**体积大是因为基线是 CRLF、重生成的是 LF，整个文件都算"改动"**，内容本身没变多 |

> L0-5 的 GBK 字节是有意保留的现状记录，不是建议的写法：MSVC 在没有 `/utf-8` 开关、且文件无 BOM 时按 ACP（cp936）读源码，该文件又带 `#pragma execution_character_set("utf-8")`，所以这样能编译。要改造的话见 §5 第 6 条。

## 3. 如何复现

基线 `D:\DSH-source\CustomRacesCoa` @ `e7af6f3a`（分支 `CoA64`，工作区干净）。

```powershell
cd D:\DSH-source\CoA-Client\src\customracescoa
$P = 'D:\DSH-source\CoA-Client\docs\luxvelum-native\patches'

# 1) 按序打（顺序无强依赖，但 L0-3/L0-5 改的是同一棵树的相邻区域，按序最省心）
foreach ($n in 'L0-1-ini-overlay','L0-2-water-shaders','L0-3-march-composite-model',
              'L0-4-log-utf8-path','L0-5-options-pages','L0-6-spirv-inc') {
    git -c core.autocrlf=false apply --check "$P\$n.patch"
    git -c core.autocrlf=false apply         "$P\$n.patch"
}

# 2) 重编（12-16 09:21 那版就是这样出来的）
cmake -S . -B out/build/x64-Release -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build out/build/x64-Release --parallel       # -> bin\Win\CoA64.exe（20,112,384 B @ 2026-12-16 09:21:36）

# 3) 装进客户端：见 docs/ping-20261216/README.md §3（scripts\prepare-test-client.ps1）
# 4) 验证
Get-Content '<测试客户端>\Logs\Keytest.log' -Tail 5
#   期望一行：Luxvelum.ini overlay (read-only, never written back): <...>\WTF\Luxvelum.ini, 53 keys applied, 1 ignored: Multisampling
```

若改了 `.hlsl`（不是只打补丁），必须重新生成 SPIR-V，否则 `Spirv.inc` 与 shader 不匹配：

```powershell
py -3.12 D:\DSH-source\CoA-Client\src\customracescoa\Engine\Source\Lumenveil\Shaders\Compile.py
```

## 4. 如何回滚

```powershell
cd D:\DSH-source\CoA-Client\src\customracescoa
foreach ($n in 'L0-6-spirv-inc','L0-5-options-pages','L0-4-log-utf8-path',
              'L0-3-march-composite-model','L0-2-water-shaders','L0-1-ini-overlay') {
    git -c core.autocrlf=false apply -R "D:\DSH-source\CoA-Client\docs\luxvelum-native\patches\$n.patch"
}
```

逆序回滚后每个文件与基线逐字节一致（含 `Spirv.inc` 恢复成 CRLF 形态），已校验。回滚后需重编。

只回滚兼容层、保留着色器改动是可行的（`L0-1` 单独 `-R` 即可），但那样 ini 里那 15 个键就不会被读——设置项本身还在，只是没人喂。

## 5. 必要条件

1. **`<客户端>\WTF\Luxvelum.ini` 必须在**，否则覆盖层报 `present=false`、一切维持默认（不报错）。它属于玩家的 mod 安装，不是我们发的。
2. **只读**：覆盖层只读不写。想改玩家的键，改 `WTF\Luxvelum.ini` 或让玩家在设置页改，不要指望客户端回写。
3. **必须重编 `CoA64.exe`**：本主题 100% 是客户端二进制 + shader 改动，不经 MPQ/DBC。
4. **L0-6 必须跟着打**。`Spirv.inc` 是编译期嵌进 exe 的 SPIR-V blob；只打 L0-2/L0-3 而不打 L0-6，shader 源码与嵌入字节不一致，水面/光照会按旧常量渲染（表现是"键改了没反应"）。
5. `Multisampling` 键**有意不生效**（INI-MAP §4），不要当 bug。
6. `OptionsPages.cpp` 的 GBK 现状依赖"无 `/utf-8` 开关 + 无 BOM + ACP=cp936"。如果以后给工程加 `/utf-8` 或给该文件加 BOM，必须先把该文件转成 UTF-8（L0-5 的 `+` 侧），否则中文标签会变成乱码或编译报错。
7. 与 MPQ 无关：LuxVelum 的配置生态走 ini，不走 MPQ；客户端侧不需要额外补丁包。

## 6. patch 校验（dry-run 结果）

| patch | 文件数 | 字节 | `git apply --check` | `core.autocrlf=false --check` | 前向应用==当前工作区 | `-R` == 基线 | GNU `patch -p1 --binary --dry-run` |
|---|---:|---:|---|---|---|---|---|
| `L0-1-ini-overlay.patch` | 2 | 12,469 | 通过 | 通过 | 逐字节相等 | 逐字节相等 | 通过 |
| `L0-2-water-shaders.patch` | 4 | 10,114 | 通过 | 通过 | 逐字节相等 | 逐字节相等 | 通过（提示 `#include "vf_common.hlsli"` 行尾随空白） |
| `L0-3-march-composite-model.patch` | 9 | 25,531 | 通过 | 通过 | 逐字节相等 | 逐字节相等 | 通过 |
| `L0-4-log-utf8-path.patch` | 3 | 3,099 | 通过 | 通过 | 逐字节相等 | 逐字节相等 | 通过（提示 `#pragma once` 行尾随空白） |
| `L0-5-options-pages.patch` | 1 | 8,040 | 通过 | 通过 | 逐字节相等 | 逐字节相等 | 通过（提示首行注释尾随空白） |
| `L0-6-spirv-inc.patch` | 2 | 3,115,210 | 通过 | 通过 | 逐字节相等 | 逐字节相等 | 通过（提示首行注释尾随空白） |

`git apply --check` 用仓库默认配置（本仓库 `core.autocrlf=true`）也能过；用 `-c core.autocrlf=false` 应用才能得到逐字节一致的结果，见各主题 README 的统一说明。
