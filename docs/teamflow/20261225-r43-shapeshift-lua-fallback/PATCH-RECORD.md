# r43 · 32 位 UIParent.lua:2504 姿态条报错的早期 Lua 兜底（实施记录）

## 结论
已在共享客户端包 `Data\patch-ZZZZZ.mpq` 内新增 `Interface\FrameXML\UIParent.lua`（patch-B 原文 + 两处 nil 守卫）。CoA32.exe、CoA64.exe、仓库 C++ 源码均未改动；不升版本号。

## 改动
- 源：`Data\patch-B.MPQ` 的 `Interface\FrameXML\UIParent.lua`，129,024 B，sha256 `9004412f464a6622265f45d95cd1e0ff3834ecf61c90d5eac3636bd30e9cf399`。
- 目标成员：`Data\patch-ZZZZZ.mpq` 内 `Interface\FrameXML\UIParent.lua`，129,270 B，sha256 `e2b01a24a4f51d4a812bdab9dfbe5d9b86e8f0ca3aba2cbfc23200badf6c0a20`。
- 两处循环（patch-B 行 2503-2506 / 2522-2525，对应 Size 50 / 64 两个分支）：改为先取 `local normalTexture = _G["ShapeshiftButton"..i.."NormalTexture"]`，`if ( normalTexture ) then` 再 `SetWidth/SetHeight`，循环上界 `GetNumShapeshiftForms()` 与后续布局逻辑（行 2529 起）原样保留。
- 未重定义 `GetNumShapeshiftForms` / `GetShapeshiftFormInfo` 等任何全局，未碰安全模板；只改原函数体，不新增 taint。
- 精确 diff：`artifacts/r43.diff`；改前/改后整文件：`artifacts/UIParent.patch-B.lua`、`artifacts/UIParent.r43.lua`。

## 包指纹与回滚
- 改前 `patch-ZZZZZ.mpq`：768,361,794 B，sha256 `a9733c8f233eab18d49718641f820ea4a7f6fbedf6e2ada6d5619be9887b8e8e`。
- 改后 `patch-ZZZZZ.mpq`：768,491,103 B，sha256 `ce3f0a11d929010f9d748f038aae7496ef113e6f542e7ccb5a51eb5aa4b089c3`。
- 整包备份：`D:\Game\ascension-live - 副本\_addon-backups\20261225-r43-shapeshift-lua\patch-ZZZZZ.mpq.bak`（768,361,794 B，sha256 与改前一致）。
- 回滚：完全退出游戏后把备份文件放回 `Data\patch-ZZZZZ.mpq` 即可。`Data\patch-B.MPQ` 全程未改。
- 重现/恢复脚本：`scripts/apply_r43_shapeshift_lua_guard.py`（不带 `--apply` 仅生成 artifacts/diff；带 `--apply` 备份并写入；已应用时幂等返回 already applied）。

## 已做验证
- 从 patch-ZZZZZ.mpq 回读成员 == `artifacts/UIParent.r43.lua`（129,270 B，sha256 一致）；`BonusActionBarFrame.lua` 仍为 10,510 B 原文；patch-B 的 UIParent.lua sha256 未变。
- `mpq_tool.py list` 在 patch-ZZZZZ.mpq 中可见新增的 `Interface\FrameXML\UIParent.lua`（129270）。
- artifacts 中 diff 仅两处 hunk（各 +4 行净增），无其他差异。
- 仓库 `git status` 仅新增未跟踪的任务夹（无源码改动）。

## 待实机验证（本阶段未启动游戏）
1. 完全重启 32 位客户端（CoA32.exe），用多形态且 count≥13 的角色：切换形态、切换动作条显示、打开界面选项修改多动作条，不再弹 `UIParent.lua:2504: attempt to index field '?' (a nil value)`，且后续界面布局正常。
2. 64 位客户端（CoA64.exe，共用同一 Data）：同角色切姿态正常、无 taint、DragonUI 不被禁用。

## 范围外观察
- 32 位 `GetNumShapeshiftForms()` 仍返回按 rank 计数的结果（如 26），姿态条宽度、多播条 X 偏移等按 count 计算处保持旧行为；`MainMenuBar.lua:199` 仅在载具退出按钮可见时按 count 取按钮，属同源潜在点，本次不改。
