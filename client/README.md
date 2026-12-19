# CoA-Client —— 时光魔兽客户端工作区

本目录存放**我们自己的**客户端改动：修改/新增的文件、补丁、编译产物与说明。原版客户端只读引用，不复制。

## 来源

| 用途 | 位置 | 说明 |
|---|---|---|
| 线上客户端（只读引用） | `D:\Game\CoA-live-64` | 44GB 的 Data 不复制进本仓库；只从这里读取需要的原文件并在本目录记录改动 |
| 客户端源码（参考） | `D:\DSH-source\wowdecomp`（分支 `Esteria`） | CoA64/wowdecomp 客户端源码，含 Esteria 外观运行时移植（`WoW/Common/ComponentCore/EsteriaAppearance.*`） |
| 包内客户端文件（只读来源） | `D:\DSH-source\CoA Custom Races\CoA-Custom\files` | `client/`（100 个 patch MPQ + dinput8.dll）与 `client_root/`（CoACustomRace.exe、Esteria*.bin/.dll、Vulkan、presets） |
| 2.0.6 客户端树（参考） | `D:\DSH-source\CustomRacesCoa` | `feat/coa64-206-our-client`，CoA64 专有许可 |

## 目录

| 路径 | 内容 |
|---|---|
| `assets/` | 我们自己的小资产（例：`CoA-Crest.ico`，替换客户端窗口图标用） |
| `patches/` | 我们发布的补丁文件与其清单；`MANIFEST.md` 记录包内 patch 文件清单（名称/大小/dinput8 哈希） |
| `scripts/` | 构建、打包、校验脚本（以后加） |
| `docs/` | 客户端侧方案与评估（`client-plan.md`） |
| `addons/CoARealID/` | 自研 Real ID 好友插件（纯 Lua；状态来自 `CoA::RealId` C++ 模块；安装/卸载见该目录 README） |

## 部署（手工步骤，尚未自动化）

1. 备份 `D:\Game\CoA-live-64` 里的同名文件。
2. 把包内 `CoA-Custom\files\client\*.mpq` 与 `dinput8.dll` 复制到客户端根目录。
3. 需要 Esteria 三族外观时，把 `client_root` 的 `EsteriaAppearance*.bin`、`Esteria*.bin` 与
   `EsteriaAppearance.dll`（32 位）放到客户端根目录；**注意 64 位客户端不能直接加载 32 位 DLL**，
   M4 需改用 `wowdecomp` Esteria 源码编译的 64 位实现。
4. 客户端可执行文件以 `D:\Game\CoA-live-64` 的原 exe 为基础；需要包内 `CoACustomRace.exe` 时先确认
   其对应客户端版本（32 位 vs CoA64）。

## 还原

- 用备份覆盖回同名文件；删除新增的 `patch-*.MPQ`、`Esteria*.bin` 与 `dinput8.dll` 即可恢复原状。
- 我们自己的改动必须全部落在本目录内，并在这里登记，禁止直接改 `D:\Game\CoA-live-64` 的原文件。

## 图标替换（已留档）

客户端窗口图标由引擎 `LoadImageA(instance, "BlizzardIcon.ico", ...)` 加载，资源名固定，替换 `waystone.rc`
引用的 `waystone.ico` 内容即可；`assets/CoA-Crest.ico` 是为本项目生成的多尺寸透明图标（16/24/32/48/64/128/256）。
