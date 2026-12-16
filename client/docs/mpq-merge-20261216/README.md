# mpq-merge-20261216 —— 把 32 个我方分片包合并成一个

12-15 先做过一次分片合并（`patch-ZZZZZZZZZZZ.mpq`，9,875,602 B）；12-16 01:15 做了彻底合并（`patch-ZZZZZ.mpq`，752,780,387 B），01:25 出报告，本目录归档的就是后者。

> **改名记录（12-16 12:05）**：合并包原名 **27 个 Z**（`patch-ZZZZZZZZZZZZZZZZZZZZZZZZZZZ.mpq`），12-16 12:05 改名为 **5 个 Z** 的 `patch-ZZZZZ.mpq`；**内容与 sha256（`89dafb70…d65d`）完全未变**，只是文件名缩短。
>
> **现状（12-16 12:05）**：32 个旧分片已退役删除，`Data` 里共 **88 个** `patch-*.mpq`（87 个上游 + 本包）；按字母升序排在它之前的只有上游 `patch-ZE*`、`patch-ZR*`、`patch-Z.MPQ` 等，本包仍是全局最后一个。

## 1. 解决什么问题

客户端 `Data` 里的补丁包按**文件名字母升序加载，后加载的覆盖先加载的**。我们自己的修改原本散成 32 个连续 Z 的分片包（12-14 到 12-16 陆续加的汉化、新种族、世界地图等），总计 1,374,992,517 B（1,311.3 MiB）：

- 同一个成员在多包里出现时，靠"谁的名字更长"决定谁赢——难推理、易出错；
- 每加一批素材就要再造一个更长的 Z 名字，运维越来越脆；
- 32 个包各自的 listfile 让"这个文件到底谁提供的"变成猜谜。

合并成**一个**包：成员取每个成员的"加载顺序最后者"（去重后 11,684 条），体积降到 752,780,387 B（**−622,212,130 B，−45.25%**，重复成员与更好的压缩都贡献了），且新包名字排在所有现存补丁之后，是**全局最后一个**，不存在被更晚的包覆盖的问题。

## 2. 归档内容

| 文件 | 大小 | 说明 |
|---|---:|---|
| `report.md` | 28,877 B | 合并完整报告（范围/归属/加载顺序/32 个旧包清单/冲突/校验） |
| `install.ps1` | 5,754 B | 安装（或校验）合并包到 `Data`：复制前后都核对 size + SHA256，幂等，最后确认它在升序加载链尾 |
| `retire.ps1` | 4,551 B | **只读 dry-run**：列出可退役的 32 个旧包与可回收字节，**没有任何删除开关** |
| `merged-members.tsv` | 875,351 B | 合并包的**成员清单**（`size<TAB>crc/flag<TAB>flags<TAB>path`，11,684 行） |
| `final-verification.json` | 3,069 B | 独立逐成员校验结果（PASS） |
| `backup-manifest.json` | 14,007 B | 32 个旧包各自的 size/sha256 + 备份副本信息 |
| `SHA256SUMS.txt` | 2,850 B | 32 个旧包的 sha256（退役前后用它对账） |

### 包名 / sha256 / 成员

| 项 | 值 |
|---|---|
| 包名 | `patch-ZZZZZ.mpq`（`patch-` + **5 个 Z** + `.mpq`；12-16 12:05 由 27 个 Z 改名，见文首改名记录） |
| 大小 | **752,780,387 B**（717.9 MiB） |
| sha256 | `89dafb70281c202ccad5252937225ab53a29624c96386380e81cb77142a1d65d` |
| 成员 | **11,684** 个有效成员 + 1 个 `(listfile)` = 11,685；`(listfile)` 列出的 11,684 条路径与实际成员集合完全一致 |
| 解压后成员总字节 | **1,912,410,730 B**（1,823.8 MiB） |
| 合并前的 32 个旧包 | 1,374,992,517 B，11,803 条（含各包 listfile），去重后 11,684 条，**0 缺失** |
| 被后加载版本覆盖的旧成员条目 | 87 条（合并包只留赢家） |
| 独立校验 | **PASS**（`final-verification.json`），逐成员 11,684/11,684 全过；安装后又对 `Data` 里的副本用 `Get-FileHash` 复核了一次 sha256 |

成员按顶层目录分布（`merged-members.tsv` 统计）：

| 顶层目录 | 成员数 |
|---|---:|
| `Interface`（含 `Interface\FrameXML`、`WorldMap`、`AddOns`…） | 6,196 |
| `custom`（新种族素材，如 `custom\highmountain\native\male\eyes0_0_2.blp`） | 5,325 |
| `DBFilesClient` | 106 |
| `sound` | 32 |
| `character` | 17 |
| `item` / `creature` / `TILESET` / 根目录 | 3 / 1 / 1 / 3 |

与本仓其它主题直接相关的成员（例）：`Interface\FrameXML\PingStrings.lua`（12,994 B，见 `docs/ping-20261216/`）。

## 3. 如何安装

```powershell
# 先关掉游戏客户端；不要在有进程时覆盖
powershell -NoProfile -ExecutionPolicy Bypass -File D:\DSH-source\CoA-Client\docs\mpq-merge-20261216\install.ps1 `
  -Source  'D:\DSH-source\.tmp-mpqmerge-final\deliverables\patch-ZZZZZ.mpq' `
  -DataDir 'D:\Game\ascension-live - 副本\Data'
```

`install.ps1` 默认参数已指向构建目录与 `D:\Game\ascension-live - 副本\Data`，上面的写法只是把两个路径写明。它会：核对源文件 size+sha256 → 复制 → 复核目标 size+sha256 → 重新按升序枚举 `Data` 里的 `patch-*.mpq` 确认新包在末尾。重复执行是幂等的；`-Force` 用于替换一个内容不同、或客户端进程疑似在跑的场合。

安装时（12-16 01:25）`Data` 里是 87 个上游包 + 32 个我方旧包 + 1 个合并包 = **120 个** `patch-*.mpq`，旧包当时故意不删（见 §5）；此后 32 个旧包已退役删除，当前为 **88 个**（见文首「现状」）。

## 4. 如何卸载 / 回滚

**卸载（移除合并包，回到 32 个旧分片的原始行为）**——因为旧包一个都没删，这一步是纯回滚：

```powershell
Remove-Item 'D:\Game\ascension-live - 副本\Data\patch-ZZZZZ.mpq' -WhatIf   # 先看
Remove-Item 'D:\Game\ascension-live - 副本\Data\patch-ZZZZZ.mpq'           # 再删
```

**退役 32 个旧包（释放 1,311.3 MiB）**——先 dry-run 拿清单，删除必须由人单独批准：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File D:\DSH-source\CoA-Client\docs\mpq-merge-20261216\retire.ps1
```

`retire.ps1` 会校验：合并包已按预期 sha256 安装；每个旧包仍在 `Data` 且 size/sha256 与记录一致；`backup\` 里有逐字节相同的备份副本。它**只打印候选与可回收字节，不删任何东西**（脚本本身没有删除开关）。

删除后想恢复旧的 32 分片状态：从 `D:\DSH-source\.tmp-mpqmerge-final\backup\` 按 `SHA256SUMS.txt` 把 32 个包拷回 `Data` 即可（备份就是为此存在的）。

## 5. 必要条件

1. **文件名必须排在所有现存补丁之后**。加载顺序是字母升序比较文件名，本包 `patch-ZZZZZ.mpq` 用 5 个 Z 已压在 `patch-ZE*`、`patch-ZR*`、`patch-Z.MPQ` 等上游包之后，是加载链末位。我方包名与覆盖规则见 **§7「补丁包命名与覆盖规则」**（常驻包不超过 5 个 Z；临时热修可用 `patch-ZZZZZA/B…` 但必须并回常驻包；禁止更长的 Z 串）。
2. **先装新包、再退役旧包**。顺序反了（先删旧包）会在新包未就位时丢内容；`retire.ps1` 的设计前提就是"合并包已装好"。
3. **旧包在退役前不要手动删**：它们同时是回滚路径和 `backup-manifest.json` 的对账依据。
4. **磁盘**：`Data` 所在盘需要 ≥ 752,780,387 B 空闲；彻底退役后才真正回收 1,311.3 MiB。
5. **不要在客户端运行时覆盖/删除包**（`install.ps1 -Force` 会提示这一风险）。
6. **上游 87 个包一个都不要动**：合并范围只含我方 32 个 `patch-ZZZZZ*`，上游包（`patch-2.MPQ`、`patch-B.MPQ`、`patch-ZEZZ*.MPQ` 等）保持原位且全部排在我方第一个包之前。

## 6. 证据

- 合并前：32 个包逐一记录 size+sha256（`backup-manifest.json`、`SHA256SUMS.txt`），41 个文件已在 `backup\` 留副本（32 包 + 清单）。
- 合并后：`final-verification.json` 为 PASS；`merged-members.tsv` 是与包内 `(listfile)` 对照过的成员表；`report.md` 记录了 120 个包的重新枚举顺序与"新包在末尾"的验证结果。
- 安装后：对 `D:\Game\ascension-live - 副本\Data\patch-ZZZZZ.mpq` 单独跑 `Get-FileHash -Algorithm SHA256`，结果与上表一致。
- 后续：32 个旧包已按用户批准退役删除；合并包于 12-16 12:05 由 27 个 Z 改名为 `patch-ZZZZZ.mpq`（内容与 sha256 未变）。当前 `Data` 是 **88 个** `patch-*.mpq`，不是 120 个。


## 7. 补丁包命名与覆盖规则

1. 常驻补丁包一律不超过 5 个 Z：当前唯一常驻包是 `patch-ZZZZZ.mpq`（752,780,387 B，sha256 `89DAFB70281C202C…`）。升序在它之前的是上游的 `ZE*`、`ZRQUILLBOAR/ZRSATYR/ZRTORTOLLAN`（`ZR` < `ZZ`），所以它仍是最后加载、最高优先级。
2. 临时热修包允许后缀名 `patch-ZZZZZA.mpq` / `patch-ZZZZZB.mpq` / …（排在 `patch-ZZZZZ.mpq` 之后，实测其后没有任何包，仍能覆盖），但**必须在下一轮合并时并回常驻包并删除**，不得长期留在 Data 里。
3. 禁止再造 `patch-ZZZZZZ…` 这种更长的 Z 串——覆盖顺序只由名字排序决定，长名字不带来任何额外保证，只会让"谁最后"变得不可读。
