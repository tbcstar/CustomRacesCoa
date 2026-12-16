# 自建 CoA64 构建记录

## 源码与构建副本

| 项 | 值 |
|---|---|
| 源仓库 | `D:\DSH-source\wowdecomp`（分支 `Esteria`，只读引用，HEAD `dc9d0a52` 2026-11-24） |
| 构建副本 | `D:\DSH-source\CoA-Client\src\wowdecomp`（不含 `.git`，gitignored） |
| ASECM3 生成器（必跑） | `Extensions/ASECM3/tools/generate_{semantics,schema,buffer_inputs,surface_shader,distortion_shader}.py`（源里 `.generated.inc` 哈希过期，CMake 会 FATAL） |
| 第三方源码 | `Engine/Source/Lumenveil`（Lumenveil）、`Extensions/*`（含 HelloWorld/MountCustomize 等）随源码编译；DXVK/OptiScaler 等只有二进制 |

## 构建命令

```powershell
cmake -S src/wowdecomp -B build/x64 -G "Visual Studio 18 2026" -A x64 `
      -DWITH_OPTIM=OFF -DWOWDECOMP_RETAIL_ASSETS=OFF `
      -DWOWDECOMP_EXTENDED_LIMITS=ON -DWOWDECOMP_DISABLE_SIGNATURE_CHECKS=ON `
      -DWOWDECOMP_EXTENSION_HELLOWORLD=OFF -DWOWDECOMP_EXTENSION_MOUNTCUSTOMIZE=OFF
cmake --build build/x64 --config Release --target Wow --parallel
```

- `WITH_OPTIM=OFF`：vendored zlib-ng 缺 `arch/x86`，x64 默认 `No SOURCES given to target: zlib-ng`。
- `RETAIL_ASSETS`：ON 会链接 `MountCustomize` 需要的 `Retail::Db2::appearance::*`；但 ON 时启动会读 `RetailCasc.ini` 并打印
  `Retail CASC: Cannot read RetailCasc.ini`，live 客户端没有该文件，故最终取 OFF + 关 MountCustomize。
- `EXTENDED_LIMITS=ON`、`DISABLE_SIGNATURE_CHECKS=ON`：对齐 live 的 Esteria 客户端（自定义布局、签名校验关闭）。

## 迭代记录（冒烟 = 本 exe + hardlink 的 live Data + live `XvidDecoder.dll` + 空 WTF）

| # | 配置 | 结果 |
|---|---|---|
| 1 | RETAIL ON，其余默认 | 链接失败（MountCustomize 缺 Retail 符号）|
| 2 | RETAIL ON，EXTENDED_LIMITS 默认 | 启动后 ~2s `0xC0000374`，停在 `Extensions: XML element <HelloWorldFrame> registered` |
| 3 | + EXTENDED_LIMITS ON + 签名校验 OFF | 同点崩溃（记录为 ACCESS_VIOLATION at `ntdll+0x53809`，读 `0x24`）|
| 4 | RETAIL OFF + MountCustomize OFF | 同点崩溃 |
| 5 | + HelloWorld OFF | 多走一步（`3 FrameScript event(s) declared in the glue state`）后仍崩溃 |
| 6 | 用 live 的 `XvidDecoder.dll` 替换自建版 | 崩溃不变 |

崩溃时 `Errors\` 有 `Crash.txt`，但 DBGHELP 初始化失败（error 87），拿不到符号化栈；本机没有 cdb/WinDbg，Release 也没生成 PDB。

## 与 live 客户端二进制对比

完整清单见 `docs/live-binaries-table.md`（19 个 live 根目录 DLL/EXE，含版本与 SHA256 前缀）。

| 文件 | live | 我们的 dist |
|---|---|---|
| `CoA64.exe` | 13.92 MB，无版本资源，SHA256 `A4EBF92A8DDD3D3F…` | 17.91 MB，SHA256 `5B8C089F6D7C5433…`（仍崩溃） |
| `XvidDecoder.dll` | 456,192 B，`E20F8C3B…` | 已改用 live 版本（自建版 455,680 B `EC31101F…`）|
| `Extensions.dll` | 7.0 MB，`A5C2DEA3…` | 无独立文件（扩展静态编进 exe）；未出现在我们进程的已加载模块 |
| `LuxVelum64.dll` | 1.64 MB，`C9086025…` | 无；未出现在我们进程的已加载模块 |
| `d3d9/d3d11/d3d8/d3d10core/dxgi`（DXVK） | 10.0.17763 / 10.0.0.1 | 无；只有二进制、无源码，属于只能复用二进制的覆盖层 |
| `OptiScaler*`、`dlssnr-amd`、`discord_game_sdk`、`Divx*`、`xvidcore` | live 专有覆盖/工具 | 无；只有二进制 |
| `Esteria*.bin` | live 无 | pack `client_root` 有（32 位运行时资产）|
| `WowError.exe`、`CoA32.exe`、启动器、`Newtonsoft.Json` | live 工具 | 不参与客户端 |

崩溃报告里的 Loaded Modules 显示：我们的 exe 没有加载 live 的 `Extensions.dll`/`LuxVelum64.dll`；加载的是系统/驱动 DLL 与 live 根目录的
`XvidDecoder.dll`、DXVK `dxgi`（仅某些测试目录）。因此“DLL 版本对齐”不是本次崩溃的直接原因。

## 关键对照实验（决定性）

同一个测试目录（`test-client-bare2`：hardlink 的 live `Data`、无覆盖层 DLL、live `XvidDecoder.dll`、空 `WTF`）：

| 可执行文件 | 结果 |
|---|---|
| live `CoA64.exe` | **正常启动到登录界面**（账号/密码输入框可见），无崩溃 |
| 我们构建的 `CoA64.exe`（任一配置） | 启动 ~2s 后崩溃（ntdll 内 AV，读 `0x24`），从未到登录界面 |

结论：**数据目录与运行时 DLL 是好的，问题在我们这次构建出的 exe 本身**。与 live 的差异只剩：
1. 源码版本：live 客户端文件时间 2026/11/13，本地 Esteria HEAD 是 2026-11-24，相差约 10 天（期间有 arcade/retail XML 等改动）；
2. 工具链/编译参数（VS18 与 live 构建机、优化/符号设置）。

live exe 内嵌了一个 40-hex 串 `792084a2572c06bfd865feaf553c001f2bdd60fd`，不在本地克隆的对象库里，无法直接定位 live 的构建提交。

## 结论与下一步（需要人类/作者输入）

- 本轮“按 live DLL 对齐后重建”未解决启动崩溃；已确认崩溃不是 `XvidDecoder`、不是 crash logger、不是 retail CASC、不是 HelloWorld 扩展单独造成。
- 下一步二选一：
  1. 拿到 live 客户端的构建提交（作者提供，或上游仓库对应 tag），用该提交重建；
  2. 在本地按 2026-11-12/11-14 的提交（`85736432` / `601c8bbc`）做二分构建，找到与 live 数据兼容的版本。
- 本机没有 WinDbg/cdb，Release 无 PDB；若要直接定位崩溃，需要装 Debugging Tools for Windows 或用 RelWithDebInfo 重新构建后抓栈。

## 产物

| 文件 | 说明 |
|---|---|
| `dist/CoA64.exe` | 当前最终构建，17,913,856 B，SHA256 `5B8C089F6D7C5433CDB5463EC0FA34B414912A8926DAEFFABA3D5E34446DC1A6`；**仍启动崩溃，不可用于实机** |
| `dist/XvidDecoder.dll` | live 客户端复制件 `E20F8C3B…` |
| `dist/build-info.txt` | 上述哈希与构建参数 |
| `scripts/build-coa64.ps1` | 可复现构建（复制源→生成器→配置→构建） |
| `scripts/prepare-test-client.ps1` | 生成测试目录（Data 硬链接、Interface/x64 junction，不改 live） |
| `scripts/apply-client-patches.ps1` | 最小/race/full 补丁子集，覆盖前备份 |

## 重构版 Extensions.dll（ascension-extensions-reconstruction）

- 仓库：`D:\DSH-source\ascension-extensions-reconstruction`，分支 `main`，HEAD `e40258b`；`git branch -a` 只有 `main`，**没有 coa64 分支**。
- 架构：`CMakeLists.txt` 第 4-6 行显式 `if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4) FATAL_ERROR "Extensions.dll must be built for x86 (32-bit)"`；
  目标是 `Ascension.exe`（stock Wow.exe 12340 + LoadLibrary 洞）。**产物 x86**，不是 CoA64 的 x64。
- 本机构建（工作副本 `src/ascension-extensions`，VS18 `-A Win32`，RelWithDebInfo）**成功**：
  `src/ascension-extensions-build-win32/RelWithDebInfo/Extensions.dll`，7,319,040 B，x86（PE machine 0x14C），
  SHA256 `BBAC05B6ED51E036B018F5A2DF41E119EC3D8B48709A8BCABEBE2C7DA63A4851`；已存 `dist-x86/Extensions.dll` + `build-info.txt`。
- 对比：live 的 `Extensions.dll` 也是 x86（PE machine 0x14C，6.98 MB），我们重建版 6.98 MB，同属 Ascension.exe 32 位扩展。

### 为什么不能“改成外部加载 Extensions.dll”

- x64 进程不能加载 x86 DLL（PE machine 不匹配，LoadLibrary 会失败 193）；live `CoA64.exe` 的已加载模块里也没有 `Extensions.dll`，
  说明 CoA64 本来就不使用这个 32 位扩展 DLL。CoA64 的扩展是静态编进 exe 的（`WowExtensions` 静态库）。
- 因此“exe 不静态编译扩展、改为外部加载 Extensions.dll”在 x64 上不可行；可行的是继续静态构建，把崩溃归因到源码版本/构建参数。

### 冒烟结果

| 组合 | 结果 |
|---|---|
| 我们的 x64 exe + live 完整 DLL 集 + 重构版 `Extensions.dll` | 仍 `0xC0000374`（与之前一致） |
| live `CoA32.exe`（x86） + 重构版 `Extensions.dll` + x86 依赖 DLL | 启动失败：`Failed to initialize memory bridge`（32 位链路另有 MemoryBridge/MMgr 组件，不属本仓库） |

### 可行方案（给决策）

1. 继续 x64 静态构建路线，优先解决“我们的构建 vs live 构建”的差异（源码版本/工具链），见上文二分建议；
2. 32 位回退路线：`CoA32.exe`/`Ascension.exe` + `Extensions.dll`，但那是另一套客户端与数据（pack 的 CoACustomRace.exe 路线），
   与自建 CoA64 的决定冲突，且需要 MemoryBridge 等配套组件；
3. 把 32 位扩展重建移植到 x64：不可行——钩子是 Ascension.exe 的绝对地址/32 位 ABI。

## coa-living-voices 仓库核查（2026-12-01）

- 定位：CoA64 语音插件仓库（LivingVoices/CompanionVoice 的 x64 版），GPL-3.0，49.6 MB / 342 文件；`main` HEAD `687bec3`
  （2026-11-30 “Ship CoA64 944998a7: custom races no longer crash the client on quit”），目录 `addons/ exe/ plugin/`。
- `exe/CoA64.exe`：**AFK CoA64 构建，CoA Custom 2.0.2**，x64（PE 0x8664），25,825,280 B，SHA256 `1BFD5FCDE2C0B761…`，
  带 `Plugins\*.dll` 插件加载器；随包还有 `Lumenveil64.dll`、`Visuals.txt`、`VulkanShaders.zip`、`GraphicsData.zip`、`XvidDecoder.dll`。
- `plugin/ClientPlugins.h`：CoA64 的 x64 插件 ABI（`CoaPlugin_OpenLua` + Lua 指针表），这是 CoA64 支持的“外部扩展”方式，
  与 Ascension 的 32 位 `Extensions.dll` 无关。
- `addons/CompanionVoice/RaceVoices.lua`：CoA Custom 种族 → 原版语音映射（HighElf→bloodelf、ZandalariTroll→troll、
  Pandaren→dwarf、Earthen→dwarf、Highmountain→tauren、Vulpera→gnome 等），按 ChrRaces 客户端文件名匹配。
- 冒烟：AFK64.exe 在 live 2.0.6 数据目录（hardlink Data）里启动后崩溃，**异常签名与我们的构建完全相同**
  （`ntdll.dll+0x53809`，读 `0x24`，ACCESS_VIOLATION），说明这不是我们构建独有的 bug，更像“客户端版本（2.0.2 / 自建 Esteria）
  与 live 2.0.6 客户端数据”不匹配。
- 由此找到更可能的正路：本机 `D:\DSH-source\CustomRacesCoa` 是 **CoA64 生产客户端源码**（`BuildCoA64.bat`、`CoA/`、2.0.6 分支），
  AFK 仓库的构建说明也是“BuildCoA64 → copy bin\Win\AFK64.exe”。下一步应改用该源码构建，而不是 wowdecomp Esteria 反编译树。

## 改用 CoA64 生产客户端源码构建（CustomRacesCoa，2026-12-01）

**替换掉 wowdecomp Esteria 反编译树路线。** 原因：

1. `D:\DSH-source\CustomRacesCoa` 是 CoA64 的生产客户端源码（分支 `feat/coa64-206-our-client`，HEAD `3c2f65d6`，
   CoA Custom 2.0.6，`BuildCoA64.bat` + `ThirdParty/` + `CoA/`），与 live 2.0.6 客户端数据同源；
   wowdecomp 只是 3.3.5a 反编译重建，和 live CoA64 不是同一构建。
2. AFK64.exe（CoA Custom 2.0.2，独立构建）在 live 2.0.6 数据下崩溃签名与我们完全一致，说明问题是版本/构建差异，
   而不是我们代码改动。
3. `aspollon/mod-custom-races` 的 `client-patches/coa64-sequence-bounds.patch` 说明生产客户端需要对 M2 序列做
   边界保护（`CM2Model::FindKey` 的 `mid==0` 下溢、`M2Shared` 的序列块越界），这解释了两套旧构建在 2.0.6 数据上
   启动即崩（登录界面前要绘制角色模型）。

### 构建副本与工具链

- 副本：`CoA-Client/src/customracescoa`（robocopy 排除 `.git/out/bin/build`，约 3.67 GB，gitignored）。
- 环境：本机只有 **VS 18（2026）**，`BuildCoA64.bat` 用 `vswhere -version [17.0,18.0)` 找 VS2022，找不到；
  因此手工调用 VS18 的 `vcvars64.bat` + Ninja（Ninja 1.13.2，VS 自带）。
- 依赖处理（全部离线）：
  - **Vulkan headers**：用仓库自带 `ThirdParty/vulkan-headers`（本机无 Vulkan SDK）。
  - **DXVK**：`-DWOWDECOMP_BUILD_DXVK=OFF`（构建需要 meson/glslangValidator；本机没有，且我们只需要客户端本体）。
  - **Streamline/DLSS**：`-DWOWDECOMP_STREAMLINE=OFF`（SDK 276 MB 从 GitHub Release 下载太慢；CoA 在无
    `streamline_headers` 时自动编译 DLSS stub）。
  - **CascLib**（RetailAssets 用）：GitHub codeload 下载 22.4 MB（SHA256 `1B59DEEB…` 与仓库锁定值一致），
    通过 `-DWOWDECOMP_CASCLIB_SOURCE_DIR` 指向离线源码。
- 命令：
  ```bat
  call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
  set "PATH=...\CMake\Ninja;...\CMake\bin;%PATH%"
  cmake -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DWOWDECOMP_BUILD_DXVK=OFF -DWOWDECOMP_STREAMLINE=OFF ^
        -DWOWDECOMP_CASCLIB_SOURCE_DIR=<casclib> -S src/customracescoa -B build-coa64
  cmake --build build-coa64 --target Wow XvidDecoder
  ```
- 构建结果：**成功**。产物 `src/customracescoa/bin/Win/`：`CoA64.exe` 19,945,984 B，x64（PE 0x8664），
  SHA256 `0FABB4DEDB8BFBDED80538827F19D7DEF6E2872DB476350AF92635B4A2CD5DC8`，另有 `CoA64.map`（22.35 MB，
  crash trace 用）与 `CoA64.pdb`（110.86 MB，未入库）；`XvidDecoder.dll` 同树构建。
- 产物已复制 `dist/CoA64.exe`、`dist/XvidDecoder.dll`、`dist/CoA64.map`，`dist/build-info.txt` 记录参数。

### 冒烟结果（live 完整 DLL 集 + 新 exe）

- 测试目录 `test-client-coa64`：live 根目录全部文件（DXVK `d3d9/dxgi`、`Extensions.dll`、`LuxVelum64.dll`、`OptiScaler*`、
  `dinput8.dll`、`dlssnr-amd` 等）+ 本构建 `CoA64.exe`/`XvidDecoder.dll`；`Data` 用硬链接、`Interface`/`x64`/`Fonts`
  用 junction，`WTF` 从 live 复制（只读引用，未改 live）。
- 结果：**进入登录界面**（账号/密码输入框、登录/选项/退出按钮、CoA 载入画面），进程稳定、`Errors\` 为空；
  GlueXML 正常加载（仅有 `CharacterCreateTransmogSelectTemplate` 等缺继承节点的非致命警告，与自定义 GlueXML 有关）。
  截图：`docs/screenshots/coa64-login-2026-12-01.png`。
- **`0xC0000374` 不再出现**。对比：wowdecomp Esteria 构建与 AFK64（2.0.2）在同样的 live 2.0.6 数据下都会崩，
  而本构建（CustomRacesCoa 2.0.6 源码）正常 → 根因是**源码血统/版本差异**，不是我们的服务端改动或 DLL 集。
- 已知差异：本次为过关禁用了 DXVK 构建（`-DWOWDECOMP_BUILD_DXVK=OFF`）与 Streamline/DLSS（`-DWOWDECOMP_STREAMLINE=OFF`，
  DLSS 编译为 stub）；发布版若要 DLSS/Azeroth Remastered，需要补装 meson/glslangValidator 与 Streamline SDK 2.14.16
  （SDK zip 约 276 MB，GitHub Release 上本机下载过慢，已放弃）。
- `aspollon/mod-custom-races` 的 `client-patches/coa64-sequence-bounds.patch`（M2 序列越界保护）**未应用**，本次
  未触发崩溃；若后续 retail 动画（如半人马序列）崩溃，再按该补丁给 `M2Model.cpp`/`M2Shared.cpp` 加边界保护后重编。
- 下一步：登录需要可跑的服务端（DBC/SQL/MySQL）才能继续 M3/M4 实机项（建号 14/12/20/29、外观、Haranir 重登），
  步骤见 `docs/verification-checklist.md`。

## 测试客户端 P1 补丁（14/12/20/29，2026-12-01）

目标客户端：`test-client-coa64`（`Data` 用硬链接、`Interface`/`x64`/`Fonts` 用 junction，`WTF` 复制；**live 原目录未改**）。

现状：live 的 `Data` 已含包内 `patch-T.MPQ`（ChrRaces 79 行、CharBaseInfo、CharSections、CharStartOutfit、
`CharacterCreate.lua` 都在，种族 12/14/20/29 已有 DBC 定义和图标），缺的是 **模型/贴图/动画**（包的 per-race MPQ 未安装）。

### 补丁内容（从包内 client MPQ 抽取，按种族关键词过滤）

- `character\pandaren\*`、`character\zandalaritroll\*`（M2/skin/anim/BLP）
- `Item\ObjectComponents\Weapon\Held\bow_1h_zandalari_*`（34 个，赞达拉弓）
- `Interface\Icons\CoA_Race_{HighElf,Pandaren,ZandalariTroll}.blp`（3 个）
- `DBFilesClient\{ChrRaces,CharBaseInfo,CharSections,CharStartOutfit}.dbc`（自包含；内容与 live patch-T 相同）
- `Interface\GlueXML\CharacterCreate.lua`（种族列表/描述）
- High Elf 不含模型：复用 stock Blood Elf 资源，仅图标（列表里 1 个 highelf 文件）

### 工具与产物

- `scripts/mpq_tool.py`：StormLib x64（v9.40，自行构建到 `build-stormlib/`）的 list/find/extract/create。
- `scripts/scan_race_mpqs.py`：扫描包内 100 个 MPQ 的 listfile，按关键词挑出 4 个种族的文件（结果 `.tmp-mpq-test/race-scan.json`）。
- `scripts/extract_p1_race_files.py`：抽取到 staging（1176 个文件，约 331 MB）。
- `scripts/make_p1_patch.py`：生成 MPQ（含 listfile）。
- 产物：`test-client-coa64\Data\patch-ZZZZZZ.MPQ`，**1181 个条目，363.4 MB，
  SHA256 `FAD2897C572399B2516EA09B52B8DC4018E4830BCE625DF39E045A1FEDAA29CB`**；在 patch 链里排序第 1
  （高于 `patch-ZZZZZ.mpq`），StormLib 可读、带 listfile。

### 校验结果

- ChrRaces：79 行，含 12/14/20/29（flags 0xC；factionID：12→2、14→1、20→2、29→1）。
- CharBaseInfo：4 个种族各 30 个职业。
- `CharacterCreate.lua`：含 `HIGHELF`、`ZANDALARI`、`PANDAREN` 文本。
- 模型抽样存在：`character\zandalaritroll\male\zandalaritrollmale.m2`（6.5 MB）等；补丁后客户端启动仍到登录界面、`Errors\` 为空。
- 回滚：删除 `test-client-coa64\Data\patch-ZZZZZZ.MPQ`；live 目录不变。

### 待实机确认（用户执行）

1. 创建界面是否出现 High Elf / Zandalari Troll / Pandaren（20、29）按钮、名字与图标。
2. 模型：High Elf（血精灵模型+Thalassian）、Zandalari（新 M2）、Pandaren 男女模型/贴图/动画是否正常。
3. 建号进世界、穿脱装备、持 Zandalari 弓显示是否正常；重登外观保持。
4. 阵营/出生点：ChrRaces factionID 显示 20→Horde(2)、29→Alliance(1)，而包内 `playercreateinfo_add` 是
   20 在 Elwynn（联盟）、29 在 Durotar（部落）——两者矛盾，需实机建号确认；若确实反了，服务端 M2 的 20/29 出生点/阵营要互换。
5. Haranir 70/71 重登（本补丁未涉及，用已有服务端数据/后续 M4 外观验证）。

## 登录被拒 / 登录界面文字变红：诊断（2026-12-01）

### 1. 登录被拒 / 卡「正在连接」

- **客户端硬连 3724**。证据：
  - `WTF/Config.wtf` 仍是 live 的 `SET realmList "game.wowstar.online"` 时，`Logs/connection.log` 记录
    `RESPONSE_CONNECTED ... 83.229.121.215:3724`（game.wowstar.online 解析到 83.229.121.215），随后
    `LOGIN_UNKNOWN_ACCOUNT`。
  - 把 `WTF/Config.wtf` 改成 `SET realmList "10.10.10.253"` 后，`netstat` 看到 `10.10.10.253:3724` 的
    TIME_WAIT，`connection.log` 为 `AUTHENTICATING → CHECKINGVERSIONS → HANDSHAKING → LOGIN_UNKNOWN_ACCOUNT`。
  - 结论：客户端连 **3724**，不是 3725；`Data\enUS\Realmlist.wtf`（`set realmlist "10.10.10.253"`）**被
    `WTF/Config.wtf` 的 `realmList` 覆盖**，必须两处一致（或删掉 Config 里的 realmList）。
- 服务端数据（远程 MySQL `10.10.10.253:3306`，账号 `acore/acore`，库名是 **`acore_auth`**，不是 `acore_test_auth`）：
  - `acore_auth.account` **0 行** → `wowtest` 不存在，`LOGIN_UNKNOWN_ACCOUNT` 与之一致；`acore_characters.characters` 有 3 行。
  - `acore_auth.realmlist`：`address=10.10.10.253`、`port=8085`、`gamebuild=12340`；但实测 8085 不通、**8086 开放**。
  - 端口：3724 有 TCP 连接（TIME_WAIT，说明 auth 可达）；3725、8085 不通；8086 通。
- 下一步（服务端侧）：① authserver 必须监听 **3724**（若在 3725 需改 `authserver.conf` 或做端口映射）；
  ② 创建账号 `wowtest`（worldserver 控制台 `account create wowtest <密码>` 或写 `acore_auth.account`）；
  ③ `acore_auth.realmlist.port` 改为实际世界服端口（当前开放的是 **8086**，若坚持 8085 需把 worldserver 改回 8085 并放行）；
  ④ 放行 3724 + 世界服端口，确保玩家机可达。

### 2. 登录界面文字变红

- 与 Fonts、我们的 `patch-ZZZZZZ.MPQ`、Config.wtf 均无关：
  - Fonts junction 正常（36 个字体文件），我们的补丁只含 DBC/Lua/模型，不含 Fonts/GlueXML 字体；
  - live 客户端与我们的构建**都**记录 `Couldn't find inherited font: GameFontNormalHuge2 / SystemFont_Shadow_Med3`，live 正常。
  - 用 live 的完整 DLL 集、同一 Data、**不装我们的补丁**，我们构建的 exe 仍然红字（截图 `docs/screenshots/coa64-login-redtext-2026-12-01.png`）。
- **根因：缺 CoA64 运行期视觉资产**。把 AFK/CoA64 包（`coa-living-voices/exe`）的
  `Lumenveil64.dll`、`Visuals.txt`（=1，Lumenveil）、`VulkanShaders/`、`forever_data/`、`DBFilesClient/*.cdbc`
  放进测试客户端后，文字恢复正常白/金色（截图 `docs/screenshots/coa64-login-fixed-2026-12-01.png`）。
- 已把上述资产装进 `test-client-coa64`（来自 `D:\DSH-source\coa-living-voices\exe`）；live 目录未改。
- 次要：`SET realmName "征服艾泽拉斯"` 显示为 `????`（Config.wtf 为 GBK 写入），不影响登录；可在登录后用实际服务器名覆盖。

## 2026-12-01 第二批：种族补丁更新（P2/P3/P4 图标 + 105 的 DBC 行）

服务端三批数据（`apps/coa-custom-races/export_race_batch.py` 生成，见主仓库
`docs/coa/custom-races.md`）对应到客户端的只有两件事：**种族选择图标**与**让 105 出现在名单里**。

### 先核对了现状（没有动的都确认过一致）

`scripts/check_race_icons.py` 按 3.3.5a 加载顺序（文件名不区分大小写、后者覆盖前者）解析测试客户端
Data 里生效的 ChrRaces / CharBaseInfo / CharacterCreate.lua，再逐个种族查图标 BLP：

- 19/20 个种族的 `CoA_Race_*` 图标**原本就齐**：12/14/20/29 来自我们的 patch（P1），
  13/48/49/59/62/63/66/67/68/69/70/71/74/80/81 来自已装的 `patch-T.MPQ`，Lua 的
  `CHAR_CREATE_EXTRA_RACE_ICONS` 也都有对应名字 → 这些**一个字节都没改**。
- 只有 105 吉尔哥布林缺：生效的 ChrRaces（patch-T 的 79 行版本）没有 105 行，
  图标 `CoA_Race_Unshackled.blp` 只在包内 `patch-ZZZZZC.MPQ` 里，本机没装。

### 改动（都写进 `patch-ZZZZZZ.MPQ`，重建后 1184 条目 / 362.2MB）

| 内容 | 来源 | 说明 |
|---|---|---|
| `Interface\Icons\CoA_Race_Unshackled.blp` | 包内 `patch-ZZZZZC.MPQ` | 105 的种族图标，12094 B |
| `DBFilesClient\ChrRaces.dbc` | patch-T 版 + 新增 105 行 | 79 → 80 行，其余 79 行语义逐字段核对未变 |
| `DBFilesClient\CharBaseInfo.dbc` | patch-T 版 + 105 的 30 个职业 | 1920 → 1950 行，原有行字节不变 |
| `DBFilesClient\{CharSections,CharStartOutfit,CharHairGeosets,CharacterFacialHairStyles}.dbc` | 包内最新 `patch-ZZZZZZF.MPQ` | 与 ChrRaces 同源的 V2.0.6 角色创建数据；原有种族仍覆盖 |
| `Interface\GlueXML\CharacterCreate.lua` | patch-T 版 + 2 行 | 只加 `Unshackled` / `Gilgoblin` → `CoA_Race_Unshackled` 两行 |
| `character\pandaren\*`、`character\zandalaritroll\*`、武器、P1 的 3 个图标 | P1 原有 | 内容不变，只是随补丁重建 |

DBC 行是怎么加的：`scripts/add_race_dbc_rows.py`。ChrRaces 的行里存的是字符串块偏移，
两个 DBC 的字符串块不同，所以脚本先按「两文件共有的种族里该字段的值是否变化」判定哪些字段是
字符串偏移，然后用包内最新 DBC 的字符串块做基底、把旧行的字符串重新落位，新增行保持源行原值。
写盘前逐行校验：旧行每个字符串字段解码后必须与原来相同、新增行必须与源行逐字段相等，否则拒绝写。
校验结果：`79→80 行，字符串块 1502→1897 B，race 105 file='Unshackled' name='Gilgoblin'，RESULT: PASS`
（脚本 `scripts/add_race_dbc_rows.py`，核对脚本 `.tmp-mpq-test/verify_chrraces.py`）。

### 验证

- `scripts/check_race_icons.py --data test-client-coa64\Data --races 12,14,20,29,13,48,49,59,62,63,67,80,81,105,66,68,69,70,71,74`
  → **20/20 race icon(s) usable**（105 由 `patch-ZZZZZZ.MPQ` 提供，其余由 patch-T 提供）。
- 补丁内容抽查：`(listfile)` 1184 条目；`Interface\Icons\` 4 个 `CoA_Race_*.blp`；6 个 `DBFilesClient\*`。
- 冒烟：`CoA64.exe` 启动 25s 未退出、`Errors\` 为空（改 DBC 后没有加载期崩溃）；建号界面截图留待登录后。
- 补丁 sha256 `6BF997F13B67946E4618E8719C1EF9B32BA91593189096E5207B476AF883E39C`（379,998,688 B）。
  回滚＝删除 `Data\patch-ZZZZZZ.MPQ`，live 目录未改。

### 脚本（本轮新增/改名，全部在 `CoA-Client/scripts`）

- `check_race_icons.py`：种族 → 图标是否可用（单遍扫 Data，避免反复打开 90 个 MPQ）。
- `add_race_dbc_rows.py`：给已装的 DBC 追加单个种族的行（ChrRaces 需重排字符串块）。
- `read_chrraces.py`、`find_client_file.py`：读 ChrRaces 行 / 查某个文件由哪个归档提供。
- `scan_pack_listfiles.py`：按正则扫包内 100 个 MPQ 的 listfile。
- `make_race_patch.py`（原 `make_p1_patch.py`）：从 staging 重建累积补丁。
- `patch_charactercreate_lua.py`：给 staging 里的 CharacterCreate.lua 加 105 的两行图标映射。

### 仍未做 / 风险

- 105 的**模型与皮肤**：包内獠牙哥布林模型在 `patch-ZZZZZC.MPQ`（未装），本次只补了 DBC 行与图标，
  预览可能是空模型；要完整外观需要把该 patch 的模型文件也抽进补丁。
- `CharStartOutfit` 现有数据缺 62 与 81 的出生装（包内两版都缺），预览可能不带起始装备外观，
  不影响建号与游戏内背包。
- 62 的信仰图标/模型等 per-race 资源同样在未装的 ZE* 补丁里；本次只保证图标与名单。

## 2026-12-01 第三批：建号界面只保留 CoA 自定义职业

需求：建号界面只渲染 CoA 自定义职业，隐藏原版职业与「Classic Classes」切换按钮；服务端同时拒绝
通过改客户端等方式发来的原版职业建号请求。动手前先确认了机制的落点：客户端是
`Interface\GlueXML\CharacterCreate.lua` 里的 `CharacterCreate_EnableVanillaClasses()`（把
`VANILLA_CLASS_IDS` 里的 1,2,3,4,5,6,7,8,9,11 强行 `CanCreateClass=true`，并把 `CanCreateWCR()` 变成 true），
切换按钮 `CharCreateSwapClassesButton` 的显隐由 `CanCreateCoA() and CanCreateWCR()` 决定，CoA 职业列表是
`COA_CLASS_ORDER` 的 21 个（class 12–32）。

### 客户端改动（`scripts/patch_only_coa_classes.py`，改 staging 里的 lua 后重建补丁）

1. `local VANILLA_CLASS_IDS = {...}` → `{}`：不再把原版职业强判为可创建。
2. `C_CharacterCreate.CanCreateWCR = function() return true end` → `return false`：切换按钮不再显示，
   列表恒走 `CharacterCreate_ShowCoAClasses`（21 个自定义职业）。
3. 文件级调用之后加两行兜底：`CharCreateSwapClassesButton:Hide()`，即使别处再 `SetShown` 也不会出现。
   补丁里还加了 `-- CHAR_CREATE_ONLY_CUSTOM_CLASSES` 标记，脚本可重复运行且不会重复改。

补丁 `Data\patch-ZZZZZZ.MPQ` 重建：1184 条目 / 362.2 MB，sha256
`026A9207CD5361621FD963B0D7540F424C1029A64A7F6A5673307EC836B2F1B7`。
从补丁里解回 `CharacterCreate.lua`（181,403 B）核对：`VANILLA_CLASS_IDS = {}`、
`CanCreateWCR = function() return false end`、`CharCreateSwapClassesButton:Hide()`、`Unshackled` 均在。
冒烟：`CoA64.exe` 启动 22s 未退出、`Errors\` 空；`Logs\GlueXML.log` / `Logs\LUA.txt` 无 Lua 报错
（仍有既有的 Transmog/LevelScaling 缺继承节点警告，与本次无关）。

**回滚**：删掉 `Data\patch-ZZZZZZ.MPQ`（整份补丁）即可；只想回滚职业限制，用 staging 里 patch-T 原版
`Interface\GlueXML\CharacterCreate.lua` 重建补丁（脚本可重复执行，标记行存在即跳过）。
注意：重建补丁前必须先关掉正在运行的 `CoA64.exe`，否则 MPQ 被占用（本轮就因此中断过一次）。

### 还没做的：3D 预览与光环资源

只改了职业列表与按钮；原版职业的模型/图标资源一个字节没动（`Enum.Class` 的其它入口，
如角色选择界面的职业显示，不在本次范围）。如果之后要恢复双列表，把
`CanCreateWCR` 改回 true、`VANILLA_CLASS_IDS` 填回原表即可，或直接换回 patch-T 的 lua。

## 2026-12-01 CoA64.exe 图标替换（最终版：圆形徽章）

**最终图标 = 「圆形徽章」**（早期 96×96 PNG 那张，`dist/icon-work/circular96/`）。中途试过 498×498 的「时光回溯」webp，
用户最终改回圆形徽章，那张的产物归档在 `dist/icon-work/archive-498/`，不再使用。

### 源图与生成方式

- 源图（只读）：`C:\Users\yuan\.dsh\attachments\v1\objects\8f\8fc0b89f30506e5be7e4d58cc52f5aa15c82627ce252240eb67bce9f88afff42`（96×96 PNG，自带 alpha，未做人工抠图）。
- 尺寸：16/24/32/48/64/128/256，全部 **预乘 alpha 后 Lanczos 重采样**（不预乘会在透明边缘出现黑边）。
- 锐化：≤64 为纯降采样（不锐化）；128 = UnsharpMask(radius 1.2, 55%, threshold 3)；256 = UnsharpMask(radius 1.5, 70%, threshold 3)，只作用于 RGB，不动 alpha。
- 帧字节数：961 / 1955 / 3253 / 6794 / 11375 / 41362 / 134804（共 197,215 B），全部以 **PNG 内嵌**写进 `RT_ICON`（CoA64 本来就这么存）。

### 产物路径（重打包直接复用）

| 内容 | 路径 |
|---|---|
| 已替换的 exe | `dist\CoA64.exe`，20,030,976 B，SHA256 `E555972C3C66158EC6C2CFE8059A6D0ADF19F82C6189C95FA66963F2E97C27A1` |
| 备份：本轮替换前（498 版） | `dist\CoA64.exe.bak-random-icon-20261201`，19,953,152 B，SHA256 `E85B42CEEA2AA8E5FC6B5D3C0B0920F7CF0A7F77F67334B2035D7B57E3DE6914` |
| 备份：原始构建产物 | `dist\CoA64.exe.bak-20261201`，19,945,984 B，SHA256 `0FABB4DEDB8BFBDED80538827F19D7DEF6E2872DB476350AF92635B4A2CD5DC8` |
| 最终 ICO（7 尺寸，可复用于其它 exe） | `dist\icon-work\circular96\CoA64-icon-circular96.ico` |
| 生成帧（写入 exe 的原字节） | `dist\icon-work\circular96\frame-{016,024,032,048,064,128,256}.png` |
| 从 exe 抽回的图标 | `dist\icon-work\circular96\extracted-{016..256}.png` |
| 预览（256 / 32 / 32 放大 8× / 全尺寸条） | `dist\icon-work\circular96\preview-256.png`、`preview-32.png`、`preview-32-zoom8x.png`、`preview-sizes-strip.png` |
| Shell 视角抽图（32×32） | `dist\icon-work\circular96\shell-extracted-32.png` |
| 启动验证截图（登录界面） | `dist\icon-work\circular96\launch-printwindow.png` |
| 锐化参数对比 | `dist\icon-work\circular96\sharpen-256-compare.png` |

### 替换方法（Win32，只动资源）

`RT_GROUP_ICON`(14) 的名字是字符串 `BLIZZARDICON.ICO`（不是 ID 1），`RT_ICON`(3) 用 ID 1..N；只更新这两类资源，
`RT_MANIFEST` 与其它资源保持原样：

```python
h = BeginUpdateResourceW(exe, False)
for i in range(1, 8):                     # 删掉旧帧
    UpdateResourceW(h, c_void_p(3), c_void_p(i), 0x409, None, 0)
for i, png in enumerate(frames, 1):       # 写入新帧（PNG 字节）
    UpdateResourceW(h, c_void_p(3), c_void_p(i), 0x409, ptr(png), len(png))
UpdateResourceW(h, c_void_p(14), name_ptr("BLIZZARDICON.ICO"), 0x409, ptr(group), len(group))
EndUpdateResourceW(h, 0)
```
注意参数顺序是 `(hUpdate, lpType, lpName, wLanguage, lpData, cbData)`；把名字当 type 传会生成一个垃圾资源类型。
`GRPICONDIRENTRY` 是 14 字节（末字段 2 字节 wID），独立 `.ico` 的 `ICONDIRENTRY` 是 16 字节（末字段 4 字节偏移），写 ICO 时别混用。

### 验证

- 资源树：`RT_ICON` id 1..7 与组内 7 条尺寸/字节数一一对应；`RT_MANIFEST`（381 B）与原始备份逐字节相同。
- 从 exe 抽回的 7 个 PNG 与写入帧**逐字节相等**；128/256 帧仍有 2287/9322 个半透明像素（金色边缘抗锯齿保留）。
- 只改 `.rsrc`：`.text/.rdata/.data/.pdata` 与**原始备份**逐段 sha256 相同，入口点、导入表（31 项）不变。Windows 为重排资源把 `.rsrc` 扩到 0x31400 并把 `.reloc` 从 RVA 0x178d000 移到 0x17a2000（SizeOfImage 0x17a6000 → 0x17bb000），这是 `UpdateResource` 的正常行为。
- 启动：用 junction/硬链接搭隔离目录（不改 `test-client-coa64`），`-windowed` 启动，窗口类 `GxWindowClassVulkan`、标题 `CoA64`/`World of Warcraft`，渲染到登录界面（账号 wowtest、realm CoA Test），`Errors\` 为空，关闭 exit code 0。

**回滚**：把 `dist\CoA64.exe.bak-random-icon-20261201`（498 版）或 `dist\CoA64.exe.bak-20261201`（原始）复制回 `dist\CoA64.exe` 即可。

## 2026-12-01 第四批：种族列表收窄到已移植 20 族 + 种族名汉化 + 狼人预览取景

三件事都在客户端补丁里，服务端只多一个可选的 ChrRaces 副本。

### 1) 种族列表只显示已移植的 20 个（`scripts/patch_race_list_and_worgen.py`）

机制：`CharacterCreate.lua` 里 `CharacterCreateEnumerateRaces(...)` 收客户端 `GetAvailableRaces()` 的
（名字, 英文名, 可用）三元组并按序号建按钮，`CharacterCreate_LayoutRaceButtons(numRaces)` 再按
`GetFactionForRace(i)` 摆列。改动：

- 新增 `COA_PORTED_RACE_NAMES` 白名单：中文名 16 个（12/13/14/20/29/48/49/59/62/63/66/67/68/69/70/71/74/80/81/105
  → 赞达拉巨魔/狼人/高等精灵/熊猫人/黑铁矮人/玛格汉兽人/虚空精灵/光铸德莱尼/夜之子/至高岭牛头人/机械侏儒/
  土灵/哈拉尼尔/狐人/暗堕者/吉尔哥布林）+ 英文名兜底（中文名没生效时也不会露出别的种族）。
- 枚举时给每个按钮打 `coaAllowed` / `coaFaction`，不在白名单的直接 `Hide()`；布局函数只摆 `coaAllowed` 的，
  并按按钮上存的阵营分列（不再依赖 `GetFactionForRace(index)` 的 index/race 对应关系）。
- 若当前预选种族被隐藏，自动跳到第一个可用的已移植种族。

注意：**原版 1–11 也一起隐藏**（用户明确只要这 20 个）。想放回某些种族，把名字加进白名单即可。

### 2) 种族名汉化（`scripts/set_race_names.py`）

- 落点选 `ChrRaces.dbc` 而不是 lua 映射：名字来自 DBC，客户端建号/角色选择/提示都读它，服务端读同一张表，
  两边容易保持一致。
- 只改 20 个种族的 `Name`/`NameFemale`/`NameMale` 的 **enUS 槽**（字段 14/31/48），字符串追加到字符串块尾部，
  其它行偏移不变；写盘前逐行校验：非目标行解码必须与原来相同、目标行必须读回新名字。
- 客户端 `patch-ZZZZZZ.MPQ` 里的 `ChrRaces.dbc`：80 行，1/2/6/10 仍是 Human/Orc/Tauren/Blood Elf（未动），
  20 个自定义种族已是中文。
- 服务端一致性：`patches/ChrRaces-zh.dbc`（34,218 B，113 行，与包内 server DBC 同源）已生成，**部署时复制到
  服务端 `Data/dbc/ChrRaces.dbc`** 两边名字就一致了（不覆盖也别怕：服务端只在少数日志/工具里用种族名）。
- 字体：测试客户端 `Fonts\` 里本来就有 CJK 字体（ARHei/ARKai_C/T/ZYHei/bLEI00D 等，还有 `_before_zhfix_20261107`），
  中文能正常渲染；若某台客户端缺字体，会显示方块而不是报错。

### 3) 狼人自定义界面模型过大/被裁切

结论：**是模型比取景框大，不是相机参数配错**。链路：race 13 → display 142817 → model 114066
`Character\Worgen\Male\WorgenMale.mdx`（正式服 Worgen 模型，3.3.5a 原本没有这个可玩种族），
`CreatureModelData` 的高度/宽度字段 18/12，原版人类 12/10 —— 约 1.5 倍；建号预览的相机是按原版身形取的，
所以只露半个身子。包内 lua 本来就有为这种模型准备的机制：

```lua
-- Local server: camera for oversized races
CHAR_CREATE_BIG_RACES = { ["Vrykul"] = 1.8 }
```

本次把 Worgen 加进去：`CHAR_CREATE_BIG_RACES = { ["Vrykul"] = 1.8, ["Worgen"] = 1.5 }`（1.5 = 18/12）。
机制是 `SetCharacterRace` 后 0.6s 把相机位置 x/y 乘 k、z 乘 `1+(k-1)*0.6`，属于包自己的调参口子。
实机若还是偏大/偏小，只改这个 1.5（1.2–1.9 之间）重打补丁即可；其它大模型种族（如 Tuskarr 18）同理加一行。

### 验证

- `lupa` 编译 staging 与补丁里的 `CharacterCreate.lua`：**COMPILE OK**（182,751 字符），改动前三处标记都在。
- 补丁重建：1184 条目 / 362.2 MB / sha256 `EF48F41EDB6AECEAAFBAC574C458FC355457E43DE6596531FA5E8A81DB0F1478`；
  解回 `CharacterCreate.lua`（182,873 B）与 `ChrRaces.dbc`（80 行）逐项核对通过。
- 冒烟：`CoA64.exe` 启动 22s 未退出，`Logs\LUA.txt` / `Logs\GlueXML.log` 无 Lua 报错，无 `Errors\`。
- **仍要实机确认**：建号界面只剩 20 个中文种族名、狼人预览完整入框、选中的种族与职业组合能建号。

### 回滚

删 `Data\patch-ZZZZZZ.MPQ`（整份补丁）。只回滚某一项：分别用 patch-T 原版 `CharacterCreate.lua` 或原版
`ChrRaces.dbc` 覆盖 staging 后重建；`patch_race_list_and_worgen.py`、`set_race_names.py` 都能重跑（前者有
`-- CHAR_CREATE_PORTED_RACES_ONLY` 标记，后者幂等）。

## 2026-12-01 第五批：狼人建号相机（上一版没生效的 bug + 可调值）

上一版把 `CHAR_CREATE_BIG_RACES["Worgen"]` 设成 1.5 但用户反馈“还是太大”。复查发现**这段代码从来没跑过**：

```lua
local f = CreateFrame("Frame")
f:SetScript("OnUpdate", function(self, elapsed) ... end)   -- 少了 f:Show()
```

WoW 的 `OnUpdate` 只对**显示中**的 frame 触发，`CreateFrame("Frame")` 默认隐藏 → 延迟 0.6s 的相机修正永远不执行，
所以改 1.5 没有任何效果（包内给 Vrykul 的 1.8 同样一直没生效）。这不是方向问题。

### 语义（先确认，免得调反）

`C_CharacterCreate.GetCameraPosition()` / `SetCameraPosition(x, y, z)` 读写的建号相机位置，
这段代码把 x/y 乘 k、z 乘 `1+(k-1)*0.6`，即**倍数越大，相机离角色越远、角色在预览框里越小**（k=1 = 原版取景）。
方向上 2.0 一定比 1.5 更小。`UICameraAppearanceChrRaces.dbc` 在全表（含原版种族）都是 0，不是这条链路。

### 改法（`scripts/patch_worgen_camera_tunable.py`）

- 倍数表挪到 lua 顶部（第 150 行附近，名字就是 `COA_CHAR_CREATE_RACE_ZOOM`），带中文注释：
  ```lua
  COA_CHAR_CREATE_RACE_ZOOM = {
  	["Worgen"] = 2.0,
  	["Vrykul"] = 1.8,
  }
  ```
- 机制块修好：`f:Show()`、每次先 `ResetCameraPosition()` 再乘倍数（避免换几次种族后越乘越远）、
  `k == 1` 时不动。
- 删掉了原来那段 `CHAR_CREATE_BIG_RACES`。

### 微调方法

改 `COA_CHAR_CREATE_RACE_ZOOM["Worgen"]` 的数值（每次 ±0.2），重跑
`py -3.12 scripts/make_race_patch.py`（先关 `CoA64.exe`），重进建号界面看效果。还大→2.2/2.4；太小→1.8/1.6。

### 验证与遗留

- `lupa` 编译补丁里的 `CharacterCreate.lua`：COMPILE OK（183,391 字符）；标记
  `COA_CHAR_CREATE_RACE_ZOOM`/`["Worgen"] = 2.0`/`f:Show()`/`ResetCameraPosition()` 均在，旧块已删。
- 补丁重建：1184 条目 / 362.2 MB / sha256 `2DBBC248E1BF51FE3E0810CAF8E2B2F798F2ED34196F9935CC116E3E1B3A77A3`；
  冒烟 22s 无崩溃、无 `Errors\`、`Logs\LUA.txt` 无 Lua 报错。
- **角色选择界面（登录后的角色列表）**：那是另一份 Glue（`CharacterSelect.lua`，来自 patch-T，本补丁不覆盖），
  里面只有一行 `self:SetCamera(0)`，没有按种族调参的口子；它的取景是引擎按 `CreatureModelData` 的包围盒算的。
  查到 Worgen 的包围盒 z-max = 1.294（人类 1.036、Vrykul 2.745），相对其模型高度（18）明显偏小，
  如果角色选择界面也裁切，下一刀应该改 `CreatureModelData.dbc` 的 Worgen 行（需要先确认真是那个界面）。

## 2026-12-01 第六批：狼人“不是狼人模型”与角色选择界面过大（定位 + 修法）

### 定位结果：模型链没被我们改坏

逐段核对（客户端 Data 里生效的那份）：

| 环节 | 值 | 来源 |
|---|---|---|
| `ChrRaces` race 13 | maleDisplay **142817** / femaleDisplay **142818** / file `Worgen` | live(patch-ZZZZZ)、patch-T、包内最新、我们的补丁 **四份完全一致** |
| 客户端 `CreatureDisplayInfo` | 142817 → model 114066，142818 → 114067 | patch-T |
| 客户端 `CreatureModelData` | 114066 → `Character\Worgen\Male\WorgenMale.mdx`，114067 → 女性 | patch-T |
| 模型文件 | `Character\Worgen\...m2` + skin/anim/blp 共 **1102 个**，在 `patch-CHA.MPQ` | 测试客户端与 live 都有 |
| M2 头 | MD20 v264，顶点 Y 范围 -0.755..0.755（高 1.511）；人类 1.246 | 解析确认 |

所以**我们替换 ChrRaces/CharSections 没有改掉 race 13 的模型 id**，模型文件也在。顺带纠正上一轮的错误结论：
上次说“客户端没有 Worgen 模型”是**测错了**——当时游戏在跑，`mpq_tool` 用读写方式开归档失败，探测把每个归档都跳过了。
已把 `scripts/mpq_tool.py` 的只读路径改成 `MPQ_OPEN_READ_ONLY(0x100)`，带锁也能读。

进游戏“不是狼人”这一点**无法从我们侧证实**：这台能连到的 MySQL（10.10.10.253）里 `acore_world` 是空的、
`acore_characters.characters` 只有 3 行（race 10/11/3，**没有 race 13**），说明它不是你实际跑的那个 world 库，
或者那个狼人角色根本没建成功。要定位得看角色本身的 race（`.character info` 或角色列表）与一张截图。

### 角色选择界面过大：加按种族的预览模型缩放

`CharacterSelect.lua` 没有按种族的相机接口（全文只有 `self:SetCamera(0)`），预览是引擎场景
（`UpdateSelectionCustomizationScene()`）。但客户端 exe 里 `SetModelScale`/`GetModelScale` 是 Model frame
的方法（`CharacterSelect` 就是 Model frame，代码里有 `self:AdvanceTime()`），所以从这个界面缩小模型是可行的。

做法（`scripts/patch_charselect_worgen_scale.py`）：把我们补丁里原本没有的 `Interface\GlueXML\CharacterSelect.lua`
**按 patch-T 的原样**收进补丁（59,614 B，未改一个字节），只在**文件尾部追加**一段：

```lua
-- COA_CHAR_SELECT_MODEL_SCALE ---------------------------------------------------------------
-- CoA: 角色选择界面预览模型的缩放（只影响这个界面，不改游戏内角色大小）。1.0 = 引擎默认。
-- 狼人模型偏大，这里给 0.75；还大就 0.65，太小就 0.85。改完重打补丁即可。
COA_CHAR_SELECT_MODEL_SCALE = {
	[13] = 0.75,
}
```

包装 `CharacterSelect_UpdateModel` / `CharacterSelect_OnShow`，按 `GetCharacterInfo(...)` 的 race 取倍数，
`pcall` 调 `frame:SetModelScale(k)`（失败不影响界面）。倍数表是**唯一的微调点**。

### 建号界面（上一批）保持 2.0

`COA_CHAR_CREATE_RACE_ZOOM = { ["Worgen"] = 2.0, ["Vrykul"] = 1.8 }` 仍在 `CharacterCreate.lua` 顶部；
上一批的 `f:Show()` 修好了“机制从来不跑”的 bug（exe 里 `Get/Set/ResetCameraPosition` 三个绑定都确认存在）。

### 验证

- `lupa` 编译补丁里两份 lua：`CharacterCreate.lua` 183,391 字符、`CharacterSelect.lua` 60,657 字符，均 COMPILE OK；
  标记 `COA_CHAR_CREATE_RACE_ZOOM`/`["Worgen"] = 2.0`/`COA_CHAR_SELECT_MODEL_SCALE`/`[13] = 0.75`/`SetModelScale` 全在。
- 补丁重建：**1185 条目 / 362.3 MB / sha256 `6FCBD2F9E7531983C942FB0952C1EE060A145FD6A9629F26F0E65A9123E82E9B`**
  （比上版多一个 `CharacterSelect.lua`）。
- 冒烟：`CoA64.exe` 启动 22s 未退出、无 `Errors\`、`Logs\LUA.txt` 无 Lua 报错（`CharacterSelect.lua` 在 Glue 启动时就会加载，
  有语法错误会记在这里）。
- **必须实机确认**（登录后）：
  1. 角色选择界面里狼人预览是否入框（不放大）；仍大就把 `[13] = 0.75` 往下调（0.65 / 0.55）。
  2. 已有狼人角色进游戏后是不是狼人模型；若不是，先看角色 race 是不是 13（`.character info` 或角色选择界面的种族名）。
  3. 建号界面的狼人预览（相机 2.0）是否合适。

### 回滚

删 `Data\patch-ZZZZZZ.MPQ` 整份回滚；只想撤角色选择界面就删掉 staging 里的 `CharacterSelect.lua` 重建
（补丁里那个文件本来就是 patch-T 的副本）。

## 2026-12-02 第七批：恢复原版种族、补齐 20 族模型、图标核对、狐人崩溃

### 1) 原版 1–11 恢复显示（`scripts/patch_allow_stock_races.py`）

上一版白名单只列了 20 个移植种族，把原版也藏了。现在白名单 = **原版 9 个可玩种族 + 20 个移植种族**
（Human/Orc/Dwarf/Night Elf/Undead/Tauren/Gnome/Troll/Blood Elf/Draenei + 中文名 16 个 + 英文名兜底），
未移植的（Harpy/Ogre/Eredar/Naga/Murloc/Dracthyr/Saberon…）仍然隐藏。
race 9（地精，3.3.5a 不可玩）保持隐藏。以后要放回某个种族，往 `COA_PORTED_RACE_NAMES` 加名字即可。

### 2) 20 族模型补齐：直接引入作者的 per-race patch（体积先说）

先测了一遍：客户端里 `ChrRaces` → display → `CreatureModelData` 的 `.m2` 路径，按路径在归档链里查存在性。
结论是**只有 12/13/14/20/29/49 的模型在本机**（13 Worgen 在 `patch-CHA.MPQ`，14/49 用原版模型），
其余 14 个种族（48/59/62/63/66/67/68/69/70/71/74/80/81/105）的 `.m2` 全在作者包里、没装。

需要的作者归档与体积（按 listfile 统计，只挑与这些种族模型/贴图/动画相关的）：

| 归档 | 体积 | 覆盖 |
|---|---|---|
| patch-ZE1 | 570 MB | 黑铁矮人 564 个文件 |
| patch-ZE2 | 567 MB | 光铸德莱尼 978 |
| patch-ZE3 | 391 MB | 夜之子 1122、虚空精灵 367 |
| patch-ZEA | 448 MB | 土灵 1213 |
| patch-ZZE | 392 MB | 48/59/63/66/68/69/80/81/13/70 的 `.m2` |
| patch-ZZR | 187 MB | 土灵 374、哈拉尼尔 774 |
| patch-ZHA | 276 MB | 哈拉尼尔 1068 |
| patch-ZHM | 171 MB | 至高岭 3080 |
| patch-ZES | 70 MB | 暗堕者 1003 |
| patch-ZVU | 64 MB | 狐人 430 |
| patch-ZE9 | 86 MB | 黑铁矮人 471 |
| patch-ZM | 98 MB | 机械侏儒 1815 |
| patch-ZZT | 60 MB | 哈拉尼尔 `.m2` |
| patch-ZZZZZC | 44 MB | 吉尔哥布林 143 |
| patch-ZZZZZZG | 15 MB | 机械侏儒 `.m2` |
| patch-ZZZ / ZZZA / ZZZC | 223 / 30 / 146 MB | 机械侏儒 / 狼人(4 个) |

合计 **18 个归档 = 3,837,526,878 B ≈ 3.57 GB（表观）**。测试客户端与包在同一个卷（D:），
用 `scripts/link_race_model_patches.py` 做 **NTFS 硬链接** → **不额外占盘**，也不改动作者包（删测试客户端那份不影响包）。

**加载顺序**：3.3.5a 客户端按文件名（不区分大小写）字典序加载，后者覆盖前者。
作者这些名字都排在 `patch-ZZZZZZ` 之后（`patch-ZZZZZZ?.MPQ` 里的字母比 `.MPQ` 的 `.` 大），
我们原来的补丁叫 `patch-ZZZZZZ.MPQ` 会被它们盖掉（ChrRaces/CharBaseInfo/lua 全丢）。所以把我们的补丁
**改名为 `patch-ZZZZZZZZ.MPQ`（8 个 Z）**，比所有作者归档都大 → 永远最后加载、永远生效。
已核对：生效的 `CharacterCreate.lua` 来自 `patch-ZZZZZZZZ.MPQ`。

补装后逐个种族复查：20 个种族的男/女 `.m2` **全部能在客户端解析到**
（12/20/29 来自我们的补丁，49/14 用原版 patch.MPQ，其余来自上表作者归档）；105 的
`CreatureDisplayInfo` 990952/990953 也随 `patch-ZZZZZC` 到位（→ 模型 901425/901426 + Unshackled `.m2`）。

### 3) 种族图标核对：映射与作者最新版**逐条一致**

把我们的 lua 里 `CHAR_CREATE_EXTRA_RACE_ICONS[名字]` 与作者最新 lua（patch-ZZZZZZF 解出来的）逐条比对：
12/13/14/20/48/49/59/62/63/66/67/68/70/74/80/105 **16 个名字全部相同**（20&29、68&69、70&71、80&81 共用是设计如此）。
`CoA_Race_*.blp` 文件也 20/20 都在（19 个在 patch-T，Unshackled 在我们补丁）。
所以“图标错误”不是映射错；如果实机看起来仍不对，需要一张建号界面截图定位是**哪个种族显示成哪个图标**。

### 4) 点「狐人」崩溃：模型缺失所致，已随第 2 步修复

`Errors\2026-12-02 07.34.27 Crash.txt`：`EXCEPTION_ACCESS_VIOLATION` 读 `0x4`
（典型的空指针成员偏移），时间点正是点狐人那一下；同时 `RetailRace.log` 里满是
`model spells\errorcube.m2`（占位错误盒）。根因：狐人 74 的 `.m2`
（`custom\vulpera\native\male|female\...`）只在作者 `patch-ZVU.MPQ` 里，**本机没有**，预览解析空模型后崩。
第 2 步把 `patch-ZVU.MPQ` 装进去后，74 的男/女 `.m2` 已能在客户端解析；`Logs\LUA.txt` 无 Lua 报错
（崩溃不是 lua 错误，所以以前这里看不到线索，要看 `Errors\` 与 `RetailRace.log`）。

### 验证

- 补丁 `patch-ZZZZZZZZ.MPQ`：1185 条目 / 362.3 MB；生效文件名已核对；`lupa` 编译 staging lua：COMPILE OK。
- 客户端 Data 现在 93 个 MPQ（新增 18 个硬链接）；`CoA64.exe` 启动 40s 未退出、**无新的 Crash.txt**、
  `Logs\LUA.txt` 只有两行加载日志。
- 模型存在性脚本 `.tmp-mpq-test/race_models.py`（只读）可复跑：20/20 种族 `.m2` 命中。

### 进游戏看什么

1. 建号界面：**原版 10 个种族回来了**，未移植种族（Harpy/Ogre/…）仍不出现；名单 = 原版 + 20 个移植族。
2. 点 12/13/48/59/62/63/66/67/68/69/70/71/74/80/81/105 任意一个，预览应是真模型（不再是马赛克/错误盒），
   并且**点狐人不再崩溃**。
3. 图标：每个移植族应是 `CoA_Race_*` 专属图标；若某个名字对不上，给截图说明「哪个种族显示了什么图标」。

### 回滚

- 删 `Data\patch-ZZZZZZZZ.MPQ` 与新增的 18 个硬链接（文件名见 `scripts/link_race_model_patches.py` 的 NAMES），
  即回到上一版；
- 作者包 `D:\DSH-source\CoA Custom Races` 未被修改（硬链接只增加引用计数）。

## 2026-12-02 第八批：角色选择预览缩放、地精改名、图标中文键、贴图核对清单

### 1) 角色选择界面预览缩放（`COA_CHAR_SELECT_MODEL_SCALE`）

`CharacterSelect` 在 XML 里是 **`<ModelFFX>`**（不是普通 Model），而且这个界面没有按种族的相机接口。
上一版只包了 `CharacterSelect_UpdateModel`，实际没把缩放刷上去。现在改成 **0.5s 周期**在
`CharacterSelect:IsShown()` 时：`pcall(CharacterSelect:SetModelScale(k))`，失败再用
`CharacterSelect:GetModel()` → `model:SetModelScale(k)`；首次生效时 `message("CoA: 角色选择预览缩放 ...")`
在界面上留一行提示，方便确认到底有没有跑。

倍数是按**模型真实高度**标定的（M2 顶点 Y 跨度，人类 1.25、牛头人 1.66 模型单位）：

| 种族 | 男/女模型高度 | 倍数 |
|---|---|---|
| 13 狼人 | 1.51 / 1.88 | **0.75**（保持） |
| 66 至高岭牛头人 | 3.29 / 2.54 | **0.55** |
| 20/29 熊猫人 | 2.52 / 1.85 | 0.70 |
| 62 光铸德莱尼 | 2.20 / 1.81 | 0.80 |
| 12 赞达拉巨魔 | 1.45 / 1.92 | 0.85 |

其它大模型种族（土灵 1.39/1.53、机械侏儒 0.96、维库未移植）都在牛头人以下，先不动。
**建号界面相机没有改**（`COA_CHAR_CREATE_RACE_ZOOM` 保持 `Worgen=2.0`）。
微调：改表里的数值（±0.05～0.1）后重打补丁；若界面里出现 “CoA: 角色选择预览缩放 …” 提示说明生效，
没出现就是这条 API 在这个 ModelFFX 上不可用，下一步只能改 `CreatureModelData` 的取景字段。

### 2) 吉尔哥布林 → 地精（DBC 与 lua 两处）

- `scripts/set_race_names.py` 的名字表 105 改成 `地精`，已重新生成：
  客户端 `patch-ZZZZZZZZ.MPQ` 里的 `ChrRaces.dbc`（80 行）与服务端副本 `patches/ChrRaces-zh.dbc`（113 行）。
- lua 白名单 `COA_PORTED_RACE_NAMES` 里的 `["吉尔哥布林"]` 也换成 `["地精"]`（英文 `Gilgoblin` 兜底保留）。
- race 9（地精，3.3.5a 不可玩）在白名单外、不会显示，所以界面里不会出现两个“地精”。

### 3) 图标：根因是「按显示名查图标」，不是映射错

`CharCreateRaceButtonMixin:SetRace` 用 `CHAR_CREATE_EXTRA_RACE_ICONS[raceName]` 查图标，`raceName` 是
**显示名**。我们把 20 个种族改成中文名后，表里只有英文键 → 全部落到默认圆图标，看起来就是“图标错”。
本次在 lua 末尾补了 **16 个中文键**（赞达拉巨魔/狼人/高等精灵/熊猫人/黑铁矮人/玛格汉兽人/虚空精灵/
光铸德莱尼/夜之子/至高岭牛头人/机械侏儒/土灵/哈拉尼尔/狐人/暗堕者/地精），值就是对应的 `CoA_Race_*.blp`。
映射本身与作者最新 lua 逐条一致（已核对 16/16），BLP 也 20/20 在。

### 4) 贴图缺失清单（先列再决定补哪个归档）

**身体模型自身的贴图：全齐**。逐个解析 M2 的贴图表（v264：header 0x50 = count/offset，每条 16 字节），
20 个种族的男/女模型 **0 个缺失贴图**（含 105 Unshackled）。

**CharSections（建号皮肤表）引用的贴图有缺失**，且**新旧两版 CharSections 完全相同**（不是我们替换引起）：

| 种族 | 缺失引用数 | 典型文件 |
|---|---|---|
| 14 高等精灵 | 1704 | `Character\BloodElf\FacialLowerHair*.blp` |
| 80/81 暗堕者 | 各 520 | `Character\BloodElf\ScalpLowerHair*.blp` |
| 49 玛格汉兽人 | 231 | `Character\Orc\FacialLowerHair*_11.blp` |
| 12 赞达拉 | 155 | `character\zandalaritroll\male\...nakedtorsoskin00_0x.blp` |
| 13 狼人 | 90 | `Character\Worgen\FacialLowerHair*.blp` |
| 20/48/59/62/63/66/67/68/69/70/71/74/105 | 0 | — |

这些名字在**作者包里也找不到**（逐条在 100 个 MPQ 的 listfile 里查过），属于 HD/正式服皮肤材质；
非 HD 客户端（live 安装也一样）本来就没有。列表可用 `.tmp-mpq-test/missing_texture_sources.py` 复跑。
要补只能装作者的 HD 零售补丁 `patch-retail-001..005.mpq`（合计约 **5.1 GB**），我**没有**动，等你确认。

### 验证

- 补丁重建：`patch-ZZZZZZZZ.MPQ` 1185 条目 / 362.3 MB / sha256
  `A749C57502BF247627D1B83A555AFF3194CABF62073CD88652007D926EB22AF7`；
- `lupa` 编译两份 lua：`CharacterCreate.lua` 185,213 字符、`CharacterSelect.lua` 61,049 字符，均 COMPILE OK；
- 冒烟：客户端启动 30s 未退出、无新 Crash、`Logs\LUA.txt` 只有两行加载日志。

### 进游戏看什么

1. 角色选择界面选狼人/至高岭：模型应在取景框内；并出现 `CoA: 角色选择预览缩放 66 -> 0.55` 之类的提示。
2. 建号界面的种族名：105 显示 `地精`；其余不变（原版 10 个 + 20 个移植族）。
3. 建号界面每个移植族的图标应是专属图标（不再全是默认圆图标）。
4. 14/49/80/81/12/13 的皮肤/发型选项可能仍有空白/马赛克——那是第 4 节列的 HD 材质，属既知缺口。

## 2026-12-02 第九批：装 HD 材质补丁 + 角色选择缩放微调

### 1) HD 零售材质补丁（硬链接）

`patch-retail-001..005.mpq` 实际体积：

| 文件 | 字节 |
|---|---|
| patch-retail-001.mpq | 1,053,878,873 |
| patch-retail-002.mpq | 950,359,501 |
| patch-retail-003.mpq | 970,584,422 |
| patch-retail-004.mpq | 1,106,628,979 |
| patch-retail-005.mpq | 14,217,028 |
| **合计** | **4,095,668,803 B ≈ 4.10 GB（3.81 GiB）**，不是 5.1 GB |

用 `scripts/link_race_model_patches.py`（已把 5 个文件名加进 NAMES）做 **NTFS 硬链接**：与作者包同卷 →
**不额外占盘、作者包未改**。测试客户端 `Data` 现在 **98 个 MPQ**，硬链接归档共 23 个、表观 7.39 GB。

**加载顺序已核对**：`patch-retail-*` 的 `r` 排在 `patch-Z` 之前，所以我们（`patch-ZZZZZZZZ.MPQ`）仍最后加载；
生效文件实测：`CharacterSelect.lua`（61,259 B，来自 patch-ZZZZZZZZ）与 `ChrRaces.dbc`（24,203 B，来自
patch-ZZZZZZZZ），都没有被 HD 包盖掉。

**贴图缺失复查（重要结论：HD 包补不到）**：装完重新跑逐族 CharSections 检查，缺失数**完全没变**：
12 赞达拉 7、13 狼人 90、14 高等精灵 246、49 玛格汉 116、80/81 暗堕者各 26。
再查 5 个 HD 包的 listfile：**0 条** `faciallowerhair/scalplowerhair/nakedtorsoskin` 命中（总共 37k 条目，
是别的内容）。而且**原版种族同样有这类缺口**：人类 84、暗夜精灵 855、血精灵 246（与高等精灵 246 相同）、
兽人 116（与玛格汉 116 相同）、地精（原版）0 —— 说明这些是**可选的 HD 发型/肤色材质，作者根本没发布**，
不是我们移植引入的，也不是这几个包能补的。
→ 结论：HD 包留着（它带来别的零售材质，不影响我们），但**这批缺失无法用作者包解决**；
若实机仍有马赛克，需要具体到「哪个种族、哪个定制项」的截图再定位（下一步只能改 CharSections 行或自己找材质）。

### 2) 角色选择缩放微调（`COA_CHAR_SELECT_MODEL_SCALE`）

- **狼人 13：0.75 → 0.90**（实测 0.75 偏小；想完全用引擎默认就删掉这一行）。
- **至高岭 66：0.55 → 0.45**（0.55 仍超出屏幕；还大继续 0.40）。
- 其余不变：20 熊猫人 0.70、62 光铸德莱尼 0.80、12 赞达拉 0.85。
- **修掉“被缩两次”**：applier 从“每 0.5s 反复 SetModelScale”改成**只在切换角色（selectedCharacterId/race 变化）时设置一次**
  （`lastKey` 记忆）；这样即使引擎的缩放是相乘语义也不会累积。首次生效仍会 `message("CoA: 角色选择预览缩放 …")`。
- 建号界面相机 `COA_CHAR_CREATE_RACE_ZOOM["Worgen"] = 2.0` **未动**。

### 验证

- 补丁重建：`patch-ZZZZZZZZ.MPQ` 1185 条目 / 362.3 MB /
  sha256 `54D35B326868197C5F2AEB875B28EBD453B888E0B4B35AFFBE2470029D653EDB`；
- 从补丁解回 `CharacterSelect.lua`（61,616 B）：`lupa` COMPILE OK，`[66] = 0.45`、`[13] = 0.90`、
  `lastKey`、`COA_CHAR_SELECT_MODEL_SCALE` 全在；
- 冒烟（98 个 MPQ，含 HD）：客户端启动 30s 未退出、**无新 Crash**、`Logs\LUA.txt` 只有两行加载日志。

### 进游戏看什么

1. 角色选择：选狼人 → 比例应正常（不再过小），出现 `CoA: 角色选择预览缩放 13:… -> 0.9` 提示；仍小就改 0.95 或删行。
2. 至高岭牛头人 → 应基本入框（0.45），仍大改 0.40。
3. 建号界面：狼人相机保持上一版效果（不用动）。
4. 贴图：如仍有马赛克，请给「种族 + 具体定制项」截图；这批 HD 包不带这些发型/肤色材质，需要另找来源。

## 2026-12-02 第十批：原版种族名汉化（patch-ZZZZZZZZZ.MPQ）

### 症状与根因

建号列表里原版 9 个可玩种族显示 Human / Orc / Dwarf ...，移植族是中文。ChrRaces.dbc 一直只把
20 个移植族写进 enUS 槽（set_race_names.py 的 NAMES），原版 1–11 从未改过；客户端
WTF/Config.wtf 是 SET locale "enUS"，建号按钮文字来自 GetAvailableRaces() 返回的 enUS 名
（CharacterCreateEnumerateRaces → utton:SetRace(raceName, ...)），所以放回列表后就是英文。

### 改动

- scripts/set_race_names.py：NAMES 增加原版 10 族 —— 1 人类、2 兽人、3 矮人、4 暗夜精灵、5 亡灵、
  6 牛头人、7 侏儒、8 巨魔、10 血精灵、11 德莱尼。race 9 地精保持隐藏、不改名（105 已用「地精」）。
- scripts/patch_allow_stock_races.py：白名单 COA_PORTED_RACE_NAMES 是**按显示名做 key**，只改 DBC 会把
  原版族重新隐藏；追加 -- COA_STOCK_RACE_NAMES_ZH 中文段（10 个 key），英文 key 全部保留作兜底
  （底层 ChrRaces 若换成英文版仍能命中）；脚本改成幂等。

### 部署

只把这两张表打成一个独立小补丁 **patch-ZZZZZZZZZ.MPQ（9 个 Z，341,484 B，2 条目）** 放进
	est-client-coa64/Data，**不重建** 362 MB 的 patch-ZZZZZZZZ.MPQ（8Z 被运行中的客户端独占的风险、
且 9Z 在加载序里排在 8Z 之后，只覆盖 ChrRaces.dbc 与 Interface\GlueXML\CharacterCreate.lua）。

### 验证

- 从 9Z 读回 ChrRaces.dbc（80 行）：1–8/10/11 = 人类/兽人/矮人/暗夜精灵/亡灵/牛头人/侏儒/巨魔/血精灵/德莱尼；
  12/13/20/74/105 仍是原中文；9 仍是 Goblin。
- Lua（185,439 字符）两段白名单都在（英文 + -- COA_STOCK_RACE_NAMES_ZH），COA_CHAR_CREATE_RACE_ZOOM 未动；
  lupa COMPILE OK。
- 加载顺序尾：patch-ZZZZZZG < patch-ZZZZZZZZ < patch-ZZZZZZZZZ < patch.MPQ（客户端实际按
  patch.MPQ → 数字 → 字母的顺序后加载覆盖，9Z 最后生效）。构建时 CoA64.exe 未运行。

### 进游戏看什么

1. 建号列表约 10 个原版族 + 20 个移植族全部中文；移植族名字不变。
2. 未移植族（Harpy/Ogre/…）与 9 地精仍不出现。
3. 若原版族又变英文：说明有更新的 patch 盖住了 9Z，把 9Z 也一起覆盖即可。

### 注意

以后从更新后的 staging 重建 8Z 时，8Z 已包含上面两处改动 → 删掉 patch-ZZZZZZZZZ.MPQ（避免两处来源漂移）。

### 追加（12:20）：建号预览相机倍数 Worgen 2.0 -> 1.2

用户对比两张截图（红框都是围住角色模型）：作者客户端里狼人占屏高 **65.4%**（1332x703），我们客户端
只有 **38.6%**（2351x1356），肉眼可见偏小。角色大小 ≈ 1/相机倍数，所以 2.0 x 38.6/65.4 ≈ **1.18**，
取 **1.2**（与 2.0 相比模型放大 1.67 倍，预计占屏高约 64%，与作者客户端一致）。

- 改 patch_worgen_camera_tunable.py 的 TUNING（已是幂等脚本：文件里已有标记时只同步数值）；staged
  CharacterCreate.lua 第 162 行为 [Worgen] = 1.2。
- 重打 patch-ZZZZZZZZZ.MPQ（9Z，341,504 B，2 条目：ChrRaces.dbc + CharacterCreate.lua）；lupa 编译 OK。
- 再调：1.1 更大、1.4 更小（COA_CHAR_CREATE_RACE_ZOOM 表）；只影响建号/自定义界面预览。

### 追加（12:36）：狼人建号预览回到引擎默认取景（去掉 Worgen 缩放）

用户最终确认：狼人预览要与作者客户端一致（模型基本占满取景框），`COA_CHAR_CREATE_RACE_ZOOM` 里
Worgen 的 1.2 仍属于「被缩小一次」，要回到引擎默认（把条目直接删掉，等价 k=1.0）；Vrykul 1.8 不动。

- `patch_worgen_camera_tunable.py`：TUNING 不再输出 Worgen 行；文件已打过标记时，把
  `["Worgen"] = <数字>` 行删掉（正则只匹配数字行，不会误删图标表 / 族表里同名的字符串键）。
- 重打 `patch-ZZZZZZZZZ.MPQ`（9Z，2 条目 + listfile，341,371 B，
  sha256 `8996a34e6234cadf2e442520816656694ddfcb698d09dc635b39323470b93063`）；从补丁读回
  CharacterCreate.lua，zoom 表只剩 `["Vrykul"] = 1.8`，没有 Worgen 数值行 → 引擎默认取景。
