# r36 英文化清单（LOCALIZE-LIST）

性质：**只盘点、不翻译**；不动 `client/` 下 MPQ 与 DBC。范围：`upstream/graphics-port`（`3ebf63b1`）与本轮 `upstream/races-port` 合并（`743eebe0`）后的用户可见英文文案。**本版为 dev 合并落位后的校正版（2026-12-23）**：行号按合并解工作树实测，附 `← HEAD` 基线值，并在原四列内注明「新增 / 存量」；只登记原文，不附译名。中文名待用户确认后另开 MPQ 单。

## 0. 行号口径与复核方式

- 基线 = `HEAD 743eebe0`（= 已合并的 `upstream/races-port`）。合并解在 `CreatureAppearance.h` 插入两组各 2 行（`:442-443` 的 `PackExtra` 控制项、`:457-458` 的 `if (PackExtra…)` + `Hair Style`），因此该文件基线行号出现 **+2**（`:453` 之前）到 **+4**（`:456` 之后）的位移。
- 下表行号一律是**工作树现值**；`← HEAD :N` 是基线值，标「新增行」表示基线里不存在该行。
- 复核方式（每条都能直接重跑）：`git show 743eebe0:<file> | Select-String -Pattern '<原文>'` 取基线行号；`git diff 743eebe0 -U0 -- <file>` 判断某行是新增/改写还是仅位移。
- 已核**未漂**：`RetailRace.cpp:196`、`CharacterSelectionDisplay.cpp:115` / `:123`、`ConsoleDetect.cpp:312` / `:411`（基线同值）。
- 已**失效**（旧版清单）：`RetailRace.cpp:1332` → 现 `:1248`（`CreatorFitScale` 为本次合并带入，基线无此函数）；`ConsoleDetect.cpp:412` → 现 `:411`（`:412` 是 `else if` 分支行）；`ConsoleDetect.cpp:442` → 现 `:312`（`:442` 是 gx.log 的 `SStrPrintf`）。

## 1. C++ 字符串（直接显示，优先级高）

| 文案原文 | 文件:行 | 载体 | 说明 |
| --- | --- | --- | --- |
| `Skin Color` / `Eye Color` / `Beard` / `Cap` / `Extra (Shoulder Mushroom)` | `CoA/Source/Modules/Esteria/CreatureAppearance.h:455`（← HEAD `:453`） | C++ | 存量：Fungarian（玩家 93 / 内部 84）五槽标签 |
| `Hair Style` | `CoA/Source/Modules/Esteria/CreatureAppearance.h:458`（新增行） | C++ | **本次新增**：受 `:457` 的 `if (PackExtra[race-80][gender&1][0] > 1)` 守卫；**Murloc 男性该槽实为 `whim_armor` 头部装甲件**（`:443` 注释、`PackCounts.inl:38`），不可盲译「发型」 |
| `Eye Color` / `Hair Color` | `CoA/Source/Modules/Esteria/CreatureAppearance.h:460`（← HEAD `:456`） | C++ | 存量：`race == 92`（Snagtooth，玩家 94）走 Eye Color，其余 Hair Color |
| `Cap / Extra / Beard` / `Glow Color` / `Features` | `CoA/Source/Modules/Esteria/CreatureAppearance.h:462`（← HEAD `:458`，本轮改写） | C++ | 存量行 + **本次新增文案**：本轮追加 `race == 94 ? "Glow Color"`；内部 94 = Satyr（玩家 117），故 `Glow Color` 只对 Satyr 可见 |
| `Hair Style` / `Horn Style` / `Hair` | `WoW/Common/ComponentCore/RetailRace.cpp:196`（未漂） | C++ | 存量：`FirstOption` 标签，按种族/性别取一 |
| `Skin Color` / `Face` / `Hair Style` / `Hair Color` / `Facial Features` | `CoA/Source/Modules/Esteria/EsteriaAppearance.cpp:1175`（← HEAD `:1167`） | C++ | 存量：Naga（玩家 21 / 内部 54）女性五槽标签；男性见 `:1173` |

> 本次合并新增的界面文案只有 4 条：`Hair Style`（`CreatureAppearance.h:458`）、`Glow Color`（同文件 `:462`）、`Satyr` / `Murloc`（`EsteriaAppearance.cpp:1561` / `:1563`）。其余条目为存量登记，便于打包时一次取齐，不代表本轮新增。

## 2. 种族显示名（DBC / 客户端 MPQ，仓库无原文）

| 种族 | 仓库内线索（工作树现值） | 载体 | 备注 |
| --- | --- | --- | --- |
| `Satyr`（玩家 117 / 内部 94） | `EsteriaAppearance.cpp:1561`（名称）、`:1463`（模型集）、`:1512`（纹理 bin）、`:1424`（选择表）、`:50`（映射） | DBC ChrRaces + C++ | **本次新增**；Horde；`DBC 待取` |
| `Murloc`（玩家 30 / 31 / 内部 96） | `EsteriaAppearance.cpp:1563`、`:1465`、`:1514`、`:1426`、`:52-53` | DBC ChrRaces + C++ | **本次新增**；Alliance / Horde 共用；`DBC 待取` |
| `Tortollan`（玩家 126 / 内部 93） | `EsteriaAppearance.cpp:1560`、`:1462`、`:1511`、`:1423`、`:49` | DBC ChrRaces + C++ | Alliance；`DBC 待取` |
| `Quillboar`（玩家 108 / 内部 95） | `EsteriaAppearance.cpp:1562`、`:1464`、`:1513`、`:1425`、`:51` | DBC ChrRaces + C++ | Horde；`DBC 待取` |
| `Snagtooth`（玩家 94 / 内部 92） | `EsteriaAppearance.cpp:1559`（名称）、`:48`（映射）、`CreatureAppearance.h:460` | DBC ChrRaces + C++ | 与内部 94（Satyr）**不是同一 id**，登记时勿串行；`DBC 待取` |
| `Saberon`（玩家 97 / 内部 64） | `EsteriaAppearance.cpp:1535`（模型名前缀）、`:67`（映射）、`:787`（归联盟）、`CreatureAppearance.h:91` | DBC + C++ 前缀 | Alliance；`DBC 待取` |
| `Vrykul`（玩家可玩女性） | `EsteriaAppearance.cpp:1530`、`CreatureAppearance.h:50`、`:489` | DBC + C++ | 女性模型为独立选项集；`DBC 待取` |
| `Kul Tiran`（16 / 双胞胎 124） | `WoW/Common/ComponentCore/RetailRace.cpp:1248`（`CreatorFitScale` `case 16`，本次合并带入；旧清单 `:1332` 已失效）、`CharacterSelectionDisplay.cpp:115`（未漂）、`CollectionLimbs.inc:56-57`、`CollectionHeads.inc:4-5` | DBC | 双胞胎 race = 124（`kKulTiranTwinRace`）；`DBC 待取` |
| `Dreamtalon` | `WoW/Source/Object/ObjectClient/UnitSound_C.cpp:131`（row 999464）、`Engine/Source/Model2/CollectionFit.h:192`（`Dreamtalon()`，本轮新增文件）、`:99` / `:133` / `:159` | DBC ChrRaces + M2 路径 | `DBC 待取` |

> DBC 原文不在仓库（在客户端 MPQ）。登记时写「DBC ChrRaces row N / 列 Name_Lang」，不要凭代码注释猜中文名。
> **id 口径陷阱**：本客户端 `race 16 = Kul Tiran`（`RetailRace.cpp:1248` + `CollectionLimbs.inc:56-57` 的 kultiran 落位行），而零售 `ChrRaces` 的 row 16 是 Vrykul —— 零售 `Name_Lang` 不能当本客户端 race 16 的名字用。仓库内的 `races-extras/sources/db2/ChrRaces.csv:17`（Vrykul）/ `:33`（Kul Tiran）只是零售 schema 样本，不能作为 CoA 自定义种族 92-96 的原文来源（`races-extras/sources/0_Install_AllRaces/RACES_PACK/data/ChrRaces.csv` 为纯数字列 schema）。

## 3. FrameXML / GlueXML

**本次合并无新增界面文本**（无 `.xml` / `.lua` / `.toc` 改动）。两个口径分开写清，避免把上游文件数当成净落盘数：

- 上游侧 `git diff --name-only 743eebe0...3ebf63b1` = 48 文件：30 `.cpp` / 11 `.h` / 2 `.inl` / 4 `.inc` / 1 `.c`。
- 合并解净差 `git diff --name-only 743eebe0` = 39 文件：19 `.cpp` / 9 `.h` / 2 `.inl` / 4 `.inc` / 3 `.md` / 1 `.json` / 1 `.mjs`（后 5 个是任务夹文档与门禁脚本 `docs/teamflow/20261223-r36-graphics-port-merge/*` 与 `docs/teamflow/memory.md`）。
- 两侧 `.xml` / `.lua` / `.toc` 计数均为 **0**（复核：`git diff --name-only <range> | Where-Object { $_ -match '\.(xml|lua|toc)$' }`）。

若后续冲突解决引入 XML/Lua 改动，必须在本节新增条目。

## 4. 控制台变量与提示语

- 本次合并**未新增 CVar**（`Engine/Source/ConsoleBase/ConsoleVar.cpp` 仅注释与节点删除修复）。
- `WOW_KULTIRAN_SELECT_SCALE`（`WoW/Source/Glue/CharacterSelectionDisplay.cpp:123`，未漂）是本地环境变量（默认 0.8），不进 UI，不翻译。
- 存量英文提示（**非本次新增**，但一并登记、行号已校正，打包时按需处理）：`ConsoleDetect.cpp:411` 显示设备致命文案（`Failed to find a suitable display device.  Exiting program.`，`ShowFatalMessageBox(11, …)`）、`:312` 远程桌面致命文案（`Running World of Warcraft through a Remote Desktop connection is not supported.  Exiting program.`，`ShowFatalMessageBox(12, …)`）、`:256` 与 `:295` 的 `World of Warcraft` 标题。

## 5. 口径

1. 用户改写的代码/注释用中文；upstream 原样英文注释与字符串不动（不为统一而批量翻译）。
2. 用户可见英文按表格登记；缺原文的 DBC 行标 `DBC 待取`，不得编造。
3. 只清单，不翻译、不改 MPQ/DBC；汉化打包另开单，需用户先确认中文名。
4. 登记必须同时给「玩家 race id」与「Esteria 内部 id」：C++ 标签/catalog 键的是内部 id，DBC 行键的是玩家 id，只写一个会错位（内部 94 = Satyr，玩家 94 = Snagtooth）。
5. 同一英文词在不同种族可能指不同内容（`Hair Style` 在 Murloc 男性 = `whim_armor` 头件；`Glow Color` 仅 Satyr），译名按种族分开定，不做全局替换。
