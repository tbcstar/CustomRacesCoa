# 2026-12-24 · 姿态条去重改回 C++（消除切姿态 taint：DragonUI 被禁用 / OrigCastForm()）

## 现象

玩家反馈（本机 12-24 也复现）：切换形态时弹「DragonUI 已被禁用，因为该功能只对暴雪的 UI 开放」+ 报错 `?DragonUI'?OrigCastForm()'?`。

## 根因

12-14 的姿态条每 rank 一条去重是用 Lua 影子块做的，被打进了常驻包 `patch-ZZZZZ.mpq` 的 `Interface\FrameXML\BonusActionBarFrame.lua`（13189 B = `patch-B.MPQ` 原文 10510 B + 2679 B 追加块）。该块在 FrameXML（不安全代码）里重定义 `GetNumShapeshiftForms` / `GetShapeshiftFormInfo` / `GetShapeshiftFormCooldown` / `CastShapeshiftForm` 并包装 `GameTooltip.SetShapeshift`，其中 `CastShapeshiftForm` 内部调用本地变量 `origCastForm`。安全按钮 → 受保护函数被污染 → 客户端报 `ADDON_ACTION_FORBIDDEN`，函数名取的是当前 Lua 函数（`origCastForm` → 截图为 OrigCastForm()），taint 记到调用栈上的 DragonUI。

## 修复

1. `WoW/Source/Ui/SpellBookFrame.cpp` `CGSpellBook::AddKnownSpell` 的 shapeshift 收集分支：在原有「同一 spellId 只收一次」之后，按法术名合并同形态的不同 rank，保留 rank 最高者（`GetSpellProgressionRank`，无 progression 时用 `m_spellLevel`），原地替换 m_spellId 并重算 m_usable/m_noMana、重排、发 `SCRIPT_EVENT_UPDATE_SHAPESHIFT_FORMS`。行为与上方 `s_knownSpells` 的按名去重一致；不依赖 Lua，不再污染任何受保护全局。
2. `patch-ZZZZZ.mpq` 的 `BonusActionBarFrame.lua` 恢复为 `patch-B.MPQ` 原文（10510 B，sha256 `12bf4994a4eaf903…`），去掉 2679 B 追加块。回滚备份：`D:\Game\ascension-live - 副本\_addon-backups\20261224-stance-cpp-dedupe\patch-ZZZZZ.mpq.bak`（改前 768358456 B）。
3. 重编 CoA64.exe（VS18 vcvars64 + `cmake --build out/build/x64-Release --target Wow`），部署到 `D:\Game\ascension-live - 副本\CoA64.exe`（旧 exe/map/pdb 备份在 `_exe-backups\20261224-stance-cpp-dedupe\`）。

## 指纹

- 新 `CoA64.exe`：20,668,928 B，sha256 `4891033f496ff6ed16e23f72a7c271a42a26af6591ade26bd7ee6a40e4bd85fa`（旧 live 20,668,416 B，`e0b598fd…`）
- `patch-ZZZZZ.mpq`：768,361,794 B，sha256 `A9733C8F233EAB18D49718641F820EA4A7F6FBEDF6E2ADA6D5619BE9887B8E8E`
- `patch-B.MPQ` 未改（233,760,247 B）。

## 验证

- 构建通过；`node Tools/comment_budget.mjs` OK；`git diff --check` 干净。
- MPQ 重开后读回成员 == patch-B 原文（10510 B）。
- 待实机：完全重启游戏（MPQ 与 exe 只在启动时读）→ 变身/切形态几次：不再出现 OrigCastForm / DragonUI 被禁用；姿态条每个形态只有一条（取最高 rank）；不再出现之前 `UIParent.lua:2510 attempt to index field '?'` 的崩溃。

## 回滚

旧 `CoA64.exe`/map/pdb 与 `patch-ZZZZZ.mpq.bak` 放回原位即可（两者须成对回退：旧 exe + 含 Lua 块的旧 MPQ）。
