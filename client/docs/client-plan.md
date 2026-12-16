# 客户端侧方案（M3 / M4）

## 决策（2026-12-01）

- 不用包里 32 位的 `CoACustomRace.exe` / `EsteriaAppearance.dll`。
- 用 `D:\DSH-source\wowdecomp`（`Esteria` 分支，即 `STRHercules/wowdecomp`）自建 64 位 CoA64 客户端；
  该分支已把 EsteriaAppearance 的能力移植进引擎。
- M4 授权已获（可移植/使用 Esteria 外观代码与客户端实现）。

## M3：P1 三种族（14 / 12 / 20+29）客户端接入

目标：自建 CoA64 客户端 + 最小补丁子集，建号列表出现三种族，建号/登录/换装/重登正常。

1. **构建基线**：以 `wowdecomp` Esteria 分支为源构建 64 位客户端（Vulkan）。构建产物放本目录
   `build/`（不入库）。构建前记录 `git rev-parse HEAD` 与 CMake 参数。
2. **确定最小补丁子集**：包内 100 个 patch（10.4GB）不能整包装。先装 `patch-T.MPQ` + 与种族相关的
   最小 `patch-Z*`，逐次启动记录对应内容（种族列表 / ChrRaces / CharSections / 自定义模型）。
   `patches/MANIFEST.md` 有完整清单与 `dinput8.dll` 哈希。
3. **DBC 同源**：客户端包内 DBC 与服务端 `Data/dbc` 必须来自同一份包文件。
4. **Glue 种族列表**：`CharacterCreate.lua` 对自定义种族是硬编码列表（`EA_ACTIVE()`），
   加种族需改 Lua 重打包，或改成原生查询（参考 wowdecomp `docs/retail-race-customization-plan.md`）。
5. **验证清单**：建号 → 登录 → 换装 → 重登 → 关掉 `CoACustomRaces.Enable` 后不能再建额外种族。

## M4：Esteria 五族（66/68/69/70/71/74）

### 数据（x64 版，来自作者 1.9.5 SQL）

`patches/coa-custom-1.9.5-x64.sql`（参考，不自动执行）：

| 表 | 结构 |
|---|---|
| `character_body_shape` | `guid` + `binary(49)`（对应服务端 `BodyShapeWire.h` 的 49 字节槽位） |
| `character_retail_look` | `guid` + `binary(132)`（`RetailLookWire.h`：版本/种族/性别/数量 + 64×u16 choice） |
| `character_form_look` | `guid` + `binary(132)`（Two Forms 的另一形态） |
| `characters.extraAppearance` | `BIGINT UNSIGNED`（`patches/coa-custom-0_extra_appearance.sql`） |

服务端线协议头已移植到仓库 `src/server/shared/BodyShapeWire.h`、`RetailLookWire.h`（编译期 static_assert）。

### 客户端

- `WoW/Common/ComponentCore/EsteriaAppearance.{h,cpp}`（约 100KB，已把 32 位 DLL 能力移植进引擎）、
  `RetailRace.cpp`、Glue `CharacterCreation.cpp` / `CharacterSelection.cpp`。
- `Esteria*.bin` 目录（外观目录数据）从包内 `client_root` 复制到自建客户端根目录；格式与 32 位 DLL 版本一致
  （客户端源码按 exe 目录读取）。
- 协议：建号 `RLK1`/`BSH1` 尾包、角色列表 `RLE1`/`BSE1` 尾段、世界内 `SMSG_ESTERIA_RETAIL_LOOK`
  （服务端对端头定义见仓库 `RetailLookWire.h` / `BodyShapeWire.h`）。

### 服务端（下一步）

外观持久化读写尚未移植，需要按 hunk 移植（作者覆盖层是基于更早 core 的全文件，不能整文件替换）：

1. `CharacterHandler`：建号/改名/ customize/转种族读 `RLK1`/`BSH1` 尾包，角色列表写 `RLE1`/`BSE1` 尾段。
2. `CharacterDatabase`：`character_body_shape` / `character_retail_look` / `character_form_look` 的
   SELECT/REPLACE 语句；`characters.extraAppearance` 读写。
3. `PlayerStorage` / `PlayerUpdates` / `WorldSession` / `Opcodes`：登录加载、单位 padding 携带外观版本、
   `SMSG_ESTERIA_RETAIL_LOOK`。
4. Two Forms：`110690` 切换法术 + `spell_race_two_forms` 脚本（作者 `race_racials.cpp` 内，依赖未发布的
   `race_racials_generated.h`，需按同一格式补生成头文件）。

## 打包与还原

- 我们的补丁统一放 `patches/`，按 `patch-<字母序列>.MPQ` 命名并登记内容。
- 还原：删除新增补丁 + 用备份覆盖被改文件；`D:\Game\CoA-live-64` 原文件不得直接修改。

## 构建结果（2026-12-01）

- 已用 wowdecomp Esteria 源构建 x64 客户端：`dist/CoA64.exe`（SHA256 53DFEC2D…），构建参数与坑见 `docs/build-record.md`。
- 冒烟启动能到 DBC/扩展/Vulkan 初始化，随后 `0xC0000374` 退出，未到登录界面；实机建号验证需要可登录的服务端与匹配补丁集，
  步骤见 `docs/verification-checklist.md`。
