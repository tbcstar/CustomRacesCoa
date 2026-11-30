# 客户端侧方案（M3 / M4）

## M3：P1 三种族（14 高等精灵 / 12 赞达拉 / 20+29 熊猫人）接入

目标：客户端建号界面出现三个种族，能建号并正确显示模型，服务端 DBC 与客户端 DBC 同源。

步骤：

1. **确定补丁范围**：包内 100 个 patch 文件不分配套说明，不能整包覆盖线上客户端。先只装与种族/外观
   直接相关的 `patch-T.MPQ`（72 族基础数据）与最小 `patch-Z*` 子集，逐个客户端启动验证，记录哪个文件
   负责哪块（建号列表、ChrRaces、CharSections、自定义模型）。
2. **DBC 一致性**：客户端 MPQ 里的 DBC 必须与服务端 `Data/dbc` 用同一份包内文件，否则建号后模型/DBC
   行对不上。
3. **Glue 种族列表**：`CharacterCreate.lua`（在 `patch-Z*.MPQ` 内）对自定义种族有硬编码列表
   （`wowdecomp` 的 `docs/retail-race-customization-plan.md` 提到 `EA_ACTIVE()` 是硬编码种族表）。
   加种族时要么改 Lua 并重打包，要么换成原生查询。
4. **回归**：原版 10 种族建号/进游戏不受影响；关掉 `CoACustomRaces.Enable` 时服务端拒绝额外种族。

## M4：Esteria 五族（66/68/69/70/71/74）

- 服务端：`extraAppearance BIGINT` 列（包内 `0_extra_appearance.sql` 只加列，读写代码在作者的 core，
  从 own.7 的 `src/server/coa/EsteriaRacials/` + `Player/PlayerStorage/PlayerUpdates/CharacterDatabase`
  覆盖文件移植）；角色列表与建号包需要追加扩展字节。
- 客户端：包内 `EsteriaAppearance.dll` 是 **32 位**，CoA64 是 64 位，不能直接加载。可行路径是
  `D:\DSH-source\wowdecomp` 的 `Esteria` 分支：它已把 DLL 能力移植进引擎
  （`WoW/Common/ComponentCore/EsteriaAppearance.cpp`、`RetailRace.cpp`），协议与包内服务端一致
  （`HRC1` 建号尾包、`HXE1/HXE2` 角色列表尾包、单位/对象 padding 64 位、`Esteria*.bin` 目录）。
  该仓库无 LICENSE，需先拿到许可才能基于它发布。
- 参考：`STRHercules/EsteriaWoW` 的 `modules/mod-custom-server` 是服务端外观系统的另一实现，
  协议细节可对照。

## 图标

`assets/CoA-Crest.ico` 用于替换客户端窗口图标：引擎按固定资源名 `BlizzardIcon.ico` 加载，
用本文件覆盖 `waystone.rc` 引用的 `waystone.ico` 后重编客户端目标 `Wow` 即可。

## 打包与还原

- 我们的补丁统一放在 `patches/`，按 `patch-<字母序列>.MPQ` 命名并记录内容清单。
- 还原：删除新增补丁 + 用备份覆盖被改文件；`D:\Game\CoA-live-64` 的原文件不得直接修改。
