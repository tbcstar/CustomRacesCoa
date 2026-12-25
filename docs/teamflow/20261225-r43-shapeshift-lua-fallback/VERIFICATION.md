# r43 · 开发独立验证记录

验证对象：`D:\Game\ascension-live - 副本\Data\patch-ZZZZZ.mpq` 内 `Interface\FrameXML\UIParent.lua`（`D:\Game\ascension-copy` 是指向该目录的 Junction，同一文件）。

## 自动化检查（全部通过）
- 命令：`python logs/teamflow/tf-my2zc8oh-t5nek1/scripts/check-r43-lua-guard.py` → exit 0，31 条 ok。
- 包内回读：`patch-ZZZZZ.mpq` 的 UIParent.lua = 129,270 B，sha256 `e2b01a24…0a20`；与 `artifacts/UIParent.r43.lua` 逐字节一致。
- 基线未改：`patch-B.MPQ` 的 UIParent.lua = 129,024 B，sha256 `9004412f…f399`；与 `artifacts/UIParent.patch-B.lua` 一致。
- 全文件 diff 仅 2 个 replace hunk（循环体 50 / 64 两个分支），每个 hunk 删 2 行加 6 行（local + 注释 + if + 2 个 guarded setter + end）；无顶层函数/全局赋值增删，未重定义 GetNumShapeshiftForms / GetShapeshiftFormInfo / CastShapeshiftForm / GetShapeshiftFormCooldown。
- 存档扫描（`scripts/find_uiparent_maps.py`）：Data 下仅 patch-B.MPQ 与 patch-ZZZZZ.mpq 含该成员，patch-ZZZZZ 字母序最后，生效。
- patch-ZZZZZ.mpq 改后：768,491,103 B，sha256 `ce3f0a11d929010f9d748f038aae7496ef113e6f542e7ccb5a51eb5aa4b089c3`；改前备份 `_addon-backups\20261225-r43-shapeshift-lua\patch-ZZZZZ.mpq.bak`（768,361,794 B）。

## Lua 5.1 端到端循环执行（lupa.lua51，真实执行从包内回读文件抽出的两段循环）
| 场景 | 原始循环 | 守卫后循环 |
|---|---|---|
| count=26（32 位按 rank 计数） | 抛 `attempt to index field '?' (a nil value)`（复现报错） | 无错误；按钮 1..12 的 SetWidth/SetHeight 各调用 1 次；循环后的 AFTER_LOOP 标记执行 |
| count=13 | 抛错 | 无错误；1..12 设置、13 跳过；后续继续 |
| count=0 | — | 无调用；后续继续 |
| count=12（64 位去重后） | 设置 1..12 | 与原始循环调用序列逐项相同（对 64 位行为无影响） |

## 未验证 / 待人工
- 未启动 CoA32.exe / CoA64.exe 实机：需完全重启 32 位客户端、多形态角色切换姿态并展开多动作条，确认不再报 UIParent.lua:2504 且布局正常；64 位切姿态无 taint。

## 范围外观察（同源，未改）
- `MainMenuBar.lua:199` 在载具退出按钮可见时按 GetNumShapeshiftForms() 取按钮，32 位多 rank 计数下可能同类越界；本次不改。
- 32 位姿态条宽度/多播条 X 偏移等仍按未去重的 count 计算（旧行为保持）。
