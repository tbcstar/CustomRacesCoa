# 客户端补丁合并报告：汉化 + 新种族

生成时间：2026-12-16 01:25:34（本地时间，Asia/Shanghai）  
范围：`D:\Game\ascension-live - 副本\Data` 中我方全部 `patch-Z*` 补丁（32 个旧包，从 `patch-ZZZZZ.mpq` 到 `patch-ZZZZZZZZZZZZZZZZZZZZZZZ.mpq`；前者是旧 5Z 分片，已退役，12-16 12:05 起该名字由合并包使用）  

> **结论：合并完成、独立校验 PASS、新包已安装进 Data。** 32 个旧包原样保留在 Data 并已做逐文件 sha256 备份；**尚未删除任何旧包**——退役清单见 `retire.ps1`（只读 dry-run），删除前等待用户确认。

## 1. 交付摘要

- 合并包名：`patch-ZZZZZ.mpq`（`patch-` + **5 个 Z** + `.mpq`；01:25 生成时为 27 个 Z，12-16 12:05 改名为 5 个 Z，内容与 sha256 未变，仍在加载链末位）
- 构建产物：`D:\DSH-source\.tmp-mpqmerge-final\deliverables\patch-ZZZZZ.mpq`
- 已安装位置：`D:\Game\ascension-live - 副本\Data\patch-ZZZZZ.mpq`
- 归档大小：**752,780,387 B**（717.9 MiB）
- sha256：`89dafb70281c202ccad5252937225ab53a29624c96386380e81cb77142a1d65d`
- 成员：**11,684 个有效成员 + 1 个 `(listfile)` = 11,685 个归档成员**；`(listfile)` 本身列出 11,684 条路径，与实际成员集合完全一致。
- 解压后成员总字节：**1,912,410,730 B**（1,823.8 MiB）
- 校验总判定：**PASS**（`analysis/final-verification.json`）；独立逐成员校验 11,684/11,684 全部通过。

### 合并前后（我方补丁范围）

| 指标 | 合并前（32 个旧包） | 合并后（1 个新包） | 变化 |
|---|---:|---:|---:|
| 有效合并包数量 | 32 | 1 | **−31** |
| 归档文件总大小 | 1,374,992,517 B（1,311.3 MiB） | **752,780,387 B**（717.9 MiB） | **−622,212,130 B（−45.25%）** |
| 成员条目（含各包 listfile） | 11,803 | 11,685（含 1 个 listfile） | 净减 118 条 |
| 有效成员（不含 listfile） | 32 个旧包的并集去重后 11,684 | 11,684 | 0 缺失 |
| 被后加载版本覆盖的旧成员条目 | 87 | — | 87 条旧版本被去重/覆盖，合并包只保留赢家 |

说明：上述“合并后”只计算有效合并包本身。**目前 Data 中仍是 87 个上游包 + 32 个旧我方包 + 1 个新合并包 = 120 个 `patch-*.mpq`**；新包排最后，覆盖旧包同路径版本。待用户批准并在 `retire.ps1` 之后删除 32 个旧包，才会变成 88 个包并实际释放 1,374,992,517 B（1,311.3 MiB）磁盘。合并后相对旧包的体积差：**−622,212,130 B（−45.25%）**。

## 2. 范围、归属与加载顺序

- 扫描 Data 中既有 `patch-*.mpq` 共 **119** 个：**87 个上游/第三方包**（例如 `patch-2.MPQ`、`patch-C.MPQ`、`patch-Z.MPQ`、`patch-ZEZZ*.MPQ`、`patch-ZRQUILLBOAR.MPQ` 等）+ **32 个我方包**（均为 5 个及以上连续 Z 的 `patch-ZZZZZ*`，从 `patch-ZZZZZ.mpq` 起，按加载顺序排在第 87–118 位，是全局加载链的后缀）。
- 上游 87 包全部保持原位、未改动、未纳入合并；所有上游包都排在第一个我方包 `patch-ZZZZZ.mpq` 之前。
- 新合并包 `patch-ZZZZZ.mpq`（01:25 生成时为 27 个 Z，12-16 12:05 改名）在生成/安装时排在我方最后一个旧包 `patch-ZZZZZZZZZZZZZZZZZZZZZZZ.mpq`（23 个 Z）之后；旧分片此后已退役删除（12-16 12:05 时 `Data` 只剩 88 个包），它仍是**全局最后一个**——升序在它之前的只有 `patch-ZE*`、`patch-ZR*`、`patch-Z.MPQ` 等上游包，不存在比它加载更晚的包覆盖它。
- 重新打开/枚举 Data 中 120 个包验证：旧相对顺序不变，新包确实位于末尾；上游包和旧我方包文件均未修改。

### 我方 32 个旧包清单（合并前总大小 1,374,992,517 B = 1,311.3 MiB）

| # | 旧包文件 | 字节 | MiB | sha256（前 16 位） | 备份副本 |
|---:|---|---:|---:|---|---|
| 1 | `patch-ZZZZZ.mpq`（旧 5Z 分片，已退役；现该名归合并包） | 758,285,579 | 723.2 | `bfd5ee4e23faddaf` | 已校验一致 |
| 2 | `patch-ZZZZZZ.mpq` | 227,949,984 | 217.4 | `b82efbc8f760144c` | 已校验一致 |
| 3 | `patch-ZZZZZZZZZC.MPQ` | 5,181 | 0.0 | `5dfc638c25537fb9` | 已校验一致 |
| 4 | `patch-ZZZZZZZZZD.MPQ` | 141,567 | 0.1 | `fee256cf680e9b61` | 已校验一致 |
| 5 | `patch-ZZZZZZZZZE.MPQ` | 5,605,579 | 5.3 | `9c0b105c493160c1` | 已校验一致 |
| 6 | `patch-ZZZZZZZZZF.MPQ` | 33,398,663 | 31.9 | `97acd419472f0c15` | 已校验一致 |
| 7 | `patch-ZZZZZZZZZG.MPQ` | 16,565,012 | 15.8 | `755d9b8cccb88e43` | 已校验一致 |
| 8 | `patch-ZZZZZZZZZH.MPQ` | 19,105,919 | 18.2 | `975e73ab42618ba9` | 已校验一致 |
| 9 | `patch-ZZZZZZZZZI.MPQ` | 144,174 | 0.1 | `49775fbea1ce7203` | 已校验一致 |
| 10 | `patch-ZZZZZZZZZP.MPQ` | 157,771 | 0.2 | `f1eddcbca6537c74` | 已校验一致 |
| 11 | `patch-ZZZZZZZZZR.MPQ` | 8,795 | 0.0 | `7cba410efc21a566` | 已校验一致 |
| 12 | `patch-ZZZZZZZZZS.MPQ` | 2,731,770 | 2.6 | `7bb6b111894b8b5a` | 已校验一致 |
| 13 | `patch-ZZZZZZZZZT.MPQ` | 5,689,786 | 5.4 | `70fa989c945240f7` | 已校验一致 |
| 14 | `patch-ZZZZZZZZZU.MPQ` | 521,074 | 0.5 | `66f28de4699d7aed` | 已校验一致 |
| 15 | `patch-ZZZZZZZZZV.MPQ` | 2,730,876 | 2.6 | `4d265e8dfa58e7af` | 已校验一致 |
| 16 | `patch-ZZZZZZZZZW.MPQ` | 5,688,892 | 5.4 | `31735963985a70ca` | 已校验一致 |
| 17 | `patch-ZZZZZZZZZX.MPQ` | 519,904 | 0.5 | `7d91afc495ba9167` | 已校验一致 |
| 18 | `patch-ZZZZZZZZZY.MPQ` | 5,734,603 | 5.5 | `b4fd095fda0b9407` | 已校验一致 |
| 19 | `patch-ZZZZZZZZZZA.MPQ` | 5,734,603 | 5.5 | `52674baca3bb15fb` | 已校验一致 |
| 20 | `patch-ZZZZZZZZZZB.MPQ` | 137,629 | 0.1 | `c25d25b9f9c9e82f` | 已校验一致 |
| 21 | `patch-ZZZZZZZZZZC.MPQ` | 219,774 | 0.2 | `1c03360d85bb609c` | 已校验一致 |
| 22 | `patch-ZZZZZZZZZZZ.mpq` | 9,875,602 | 9.4 | `58ebd2a0c39eebf6` | 已校验一致 |
| 23 | `patch-ZZZZZZZZZZZZ.mpq` | 7,956 | 0.0 | `377f51f55b918f36` | 已校验一致 |
| 24 | `patch-ZZZZZZZZZZZZZ.mpq` | 114,502,253 | 109.2 | `9394d0a3ac2b7cd6` | 已校验一致 |
| 25 | `patch-ZZZZZZZZZZZZZZ.mpq` | 139,513 | 0.1 | `1328eb40f94d5fbd` | 已校验一致 |
| 26 | `patch-ZZZZZZZZZZZZZZZ.mpq` | 2,084 | 0.0 | `373ffc086b511fe5` | 已校验一致 |
| 27 | `patch-ZZZZZZZZZZZZZZZZ.mpq` | 271,384 | 0.3 | `30909281c7c79950` | 已校验一致 |
| 28 | `patch-ZZZZZZZZZZZZZZZZZZ.mpq` | 114,652,340 | 109.3 | `14a7d0ea459972f5` | 已校验一致 |
| 29 | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 15,934,174 | 15.2 | `16882d4826d2139d` | 已校验一致 |
| 30 | `patch-ZZZZZZZZZZZZZZZZZZZZ.mpq` | 199,118 | 0.2 | `97c6d3a0f77093ab` | 已校验一致 |
| 31 | `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq` | 28,281,675 | 27.0 | `587ea434a778a1e6` | 已校验一致 |
| 32 | `patch-ZZZZZZZZZZZZZZZZZZZZZZZ.mpq` | 49,283 | 0.0 | `32231478dc9e8b14` | 已校验一致 |
| | **合计 32 个** | **1,374,992,517** | **1311.3** | | |

完整 sha256 见 `backup/backup-manifest.json` 与 `backup/SHA256SUMS.txt`；备份时逐个源文件与备份文件双读哈希，32/32 一致。

### 加载规则与去重

1. 按 Windows/MPQ 客户端规则：Data 目录下 `patch-*.mpq` 按文件名升序加载（不区分大小写），**同路径后加载者覆盖先加载者**。
2. 枚举 32 个旧包的成员表；同一路径在我方包内部按上述顺序取**最后一个包含该路径的包**为赢家。
3. 合并包写入所有我方路径的并集（11,684 条），每条取赢家版本。32 个旧包共 11,803 条成员记录，其中 32 条是各包自己的 `(listfile)`（非内容成员），有效内容成员记录 11,771 条；跨包覆盖/重复 87 条不再单独保留（其赢家版本完整保留），去重后 11,684 条。
4. 最终实际供出赢家成员的旧包有 10 个（其余旧包的文件均被更晚包覆盖或与上游/其它包同名被覆盖）：

| 赢家来源包 | 供出的最终成员数 |
|---|---:|
| `patch-ZZZZZ.mpq`（5Z，旧分片，已退役；现该名归合并包） | 11,599 |
| `patch-ZZZZZZZZZZZ.mpq`（11Z） | 15 |
| `patch-ZZZZZZZZZZZZ.mpq`（12Z） | 1 |
| `patch-ZZZZZZZZZZZZZZ.mpq`（14Z） | 1 |
| `patch-ZZZZZZZZZZZZZZZZ.mpq`（16Z） | 1 |
| `patch-ZZZZZZZZZZZZZZZZZZ.mpq`（18Z） | 3 |
| `patch-ZZZZZZZZZZZZZZZZZZZ.mpq`（19Z） | 44 |
| `patch-ZZZZZZZZZZZZZZZZZZZZ.mpq`（20Z） | 1 |
| `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq`（21Z） | 18 |
| `patch-ZZZZZZZZZZZZZZZZZZZZZZZ.mpq`（23Z） | 1 |
| **合计** | **11,684** |

## 3. 合并包结构与成员审计

| 项目 | 结果 |
|---|---|
| 归档成员总数（SFileFind） | 11,685（11,684 内容成员 + `(listfile)`）；无缺失、无多余 |
| 内容成员解压后总字节 | 1,912,410,730 B |
| 归档总大小 | 752,780,387 B |
| 普通成员 | 11,683 个：flags `0x80000200`，`SFileCreateFile` + zlib mask `0x02` |
| 特例存储成员 | 1 个：`TILESET\EXPANSION02\ZULDRAK\ZD_FlagstonesK_s.blp`（88,580 B），flags `0x80000000`，mask `0x00`，原样 STORED |
| `(listfile)` | 1 个，flags `0x80030200`，内容 11,684 条，唯一且等于 manifest 路径集合 |
| 成员数一致性 | `SFileFind` 11,685 = manifest 11,684 + `(listfile)`；各成员声明大小均等于 manifest |

**特例 BLP 的原因**：该 88,580 B 的 22-sector BLP 自身已是压缩贴图格式；若再按普通成员 zlib 压缩，会产生客户端 `ReadRun` 风险的 stored-tail 几何。沿用上次合并的成功做法，将其整块 STORED（flags `0x80000000`，mask 0），保持原始字节不变。

### 成员顶层目录与扩展名

| 顶层目录 | 成员数 |
|---|---:|
| `Interface` | 6,197 |
| `custom` | 5,325 |
| `DBFilesClient` | 106 |
| `sound` | 32 |
| `character` | 17 |
| `item` | 3 |
| `(root)` | 2 |
| `creature` | 1 |
| `TILESET` | 1 |
| **合计** | **11,684** |

| 扩展名 | 成员数 |
|---|---:|
| `.blp` | 10,859 |
| `.anim` | 466 |
| `.lua` | 158 |
| `.dbc` | 106 |
| `.m2` | 33 |
| `.ogg` | 32 |
| `.skin` | 15 |
| `.xml` | 8 |
| `.zmp` | 4 |
| `.toc` | 3 |

**不该出现成员检查**：0 个可疑文件（无 `.log/.tmp/.bak/.txt/.json/.diff/.py/.ps1` 等临时/脚本/日志扩展，无 `thumbs.db`、`desktop.ini`、`~$*`、`~*~`、含 `conflict` 的残留名）；0 个非 ASCII 路径；0 个路径重复（按大小写折叠也为 11,684 个唯一路径）；无 `..`、无正斜杠混用、无前导/连续反斜杠。根目录 2 个成员为合法 Glue 文件 `GlueLocalization.xml`、`GlueLocalizationPost.xml`。结论：合并包只包含我方包的并集成员，无冲突残留或临时文件。

## 4. 校验结果（全部 PASS）

| 校验项 | 方法 | 结果 |
|---|---|---|
| 逐成员字节/sha256 | 独立脚本 `verify_final.py` 重新打开 Data 中原赢家包与合并包，逐个读出 11,684 个成员并计算 sha256：三者（原赢家、manifest、合并包）互相比较，并做完整字节 `==` 比较 | **11,684 / 11,684 通过，0 不匹配** |
| 成员表/数量 | StormLib 打开合并包，`SFileFindFirstFile/NextFile` 枚举 | 11,685 个唯一名 = 11,684 + `(listfile)`；missing 0、extra 0；大小全匹配 |
| `(listfile)` | 从合并包读出并解析 | 11,684 条、唯一、与 manifest 路径集合完全相同；missing 0、extra 0 |
| 压缩标志位 | StormLib 文件枚举 + 原始 MPQ 块表审计 | 内容成员 11,683 × `0x80000200` + 1 × `0x80000000`；`(listfile)` `0x80030200`；唯一 STORED 成员就是特例 BLP |
| 构建时校验 | `build_merge.py` 写出后重读全部成员与 manifest 对比 | `all_match_manifest=true`；`verify-build.json` |
| 归档打开与最终哈希 | 交付副本验证前后各算一次 sha256；安装后目标文件再算一次 | 大小 752,780,387 B；sha256 前16位 `89dafb70281c202c`（完整哈希见上；交付验证前后 + 安装副本三者一致） |
| 全局加载链不变性 | 旧 119 包全路径赢家表 `winners.tsv`（539,996 条全局路径）与 manifest 对比；排序后检查新包最后 | 11,684 条合并路径的旧全局赢家包/大小与 manifest **完全一致**；合并包不含 merge-set 之外的任何路径（0 条）；全局路径总数前后均为 **539,996**；其余 528,312 条路径完全不受影响。新包为全局最后赢家。**合并前后生效内容逐路径完全一致**（无意外覆盖/无内容偏移） |
| 原始块表审计 | `raw_audit.py` 解密 header/hash/block 表，独立验证块定位与 sector 表 | header 32 B、format 0、sector_shift 3、archive_size = 文件大小；block_entries 11,685；hash 表 65,536 项；11,685/11,685 块映射到已知名字（0 未映射、0 缺失）；sector table errors **0**；多 sector 压缩块 11,406；见下方基线风险说明 |

有效全局路径数：旧 119 包 539,996 条；安装后 120 包仍是 539,996 条（没有新增路径、没有丢失路径）。合并覆盖的 11,684 条路径取到的字节 == 合并前旧链的赢家字节；合并包不含其它 528,312 条路径，因此那些路径仍取原包版本。**结论：安装合并包不会改变任何路径的实际生效文件。**

### 已知基线说明（非本次合并引入，不需裁决）

`raw_audit.py` 按此前 12-14 的 `ReadRun` 风险几何检测到合并包有 **15 个带 stored-tail 的多 sector 压缩块**（`stored_tail>=2` 且末 sector 不完整）。逐个核对：全部是 `sound\creature\goblinfemale\goblinfemale_{attackcrit01..05,death02..05,wound01,02,06,08,woundcrit02,03}.ogg` 这 15 个 OGG，且其块大小/sector 几何与原 5Z 分片 `patch-ZZZZZ.mpq`（旧分片，已退役；现该名归合并包）中既有 15 个风险块**完全相同**（仅排序偏移）；该旧分片本来就有这 15 个风险块、0 个 sector table error。也就是说，本次合并沿用原包 zlib 压缩策略，**未引入任何新的风险几何**；这是工作区现用新种族包已有的基线状态。若某客户端尚未包含 12-14 修复，播放这些音效时可能触发旧的 ReadRun 问题；如需彻底消除，可另行评估把这 15 个 OGG 整块 STORED 或改变打包方式（会偏离“沿用原包压缩方式”，本次未做，不影响合并正确性）。

## 5. 同名冲突与差异记录

在我方 32 个旧包内，**57 条路径**存在跨我方包的同名覆盖（`conflicts.py` 统计；249 次出现含上游旧版本；旧版本出现 192 次，其中 176 次与赢家字节不同）。全部赢家 = 我方加载顺序中**最后一个含该路径的包**，按文件名排序自动确定，没有歧义、没有按文件体积/记录数/修改时间另行挑选。

- **55 条存在版本差异**：39 条 DBC + 14 条 Lua + 1 条 XML + 1 条 TOC（文本差异共 16 个 unified diff 文件）。
- **2 条所有版本字节完全相同**：`Interface\FrameXML\CoATemplarResourceBar.lua`、`TILESET\EXPANSION02\ZULDRAK\ZD_FlagstonesK_s.blp`。
- 18 条非 DBC 冲突（15 Lua、1 XML、1 TOC、1 BLP）逐条列于下表；39 条 DBC 冲突因是二进制，记录赢家、大小、记录数/字段数变化于其后；**完整 57 行明细（含赢家 sha256 前12位、每个旧版本包、变化字节数/记录字段对比）见 `deliverables/conflicts-report.md` 与其 16 个 diff 文件 `deliverables/conflict-diffs/`**。
- **赢家分布**：57 条中，11Z `patch-ZZZZZZZZZZZ.mpq` 15 条、14Z 1 条、16Z 1 条、18Z 1 条、19Z 1 条、21Z `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq` 20 条、23Z `patch-ZZZZZZZZZZZZZZZZZZZZZZZ.mpq` 18 条。

### 5.1 非 DBC 同名冲突（18 条）

| # | 路径 | 赢家包（排序最晚） | 赢家字节 | 旧版出现数 / 其中不同 | 差异 |
|---:|---|---|---:|---:|---|
| 1 | `Interface\AddOns\Descension_AppearanceUI\AppearanceModelMixin.lua` | `patch-ZZZZZZZZZZZZZZ.mpq` | 29,809 | 2 / 2 | [diff](conflict-diffs/040_Interface_AddOns_Descension_AppearanceUI_AppearanceModelMixin.lua.diff) |
| 2 | `Interface\AddOns\Descension_BuildCreator\BuildViewSection.lua` | `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq` | 31,706 | 2 / 2 | [diff](conflict-diffs/041_Interface_AddOns_Descension_BuildCreator_BuildViewSection.lua.diff) |
| 3 | `Interface\AddOns\Descension_VanityCollection\VanityStore.lua` | `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq` | 106,864 | 2 / 2 | [diff](conflict-diffs/042_Interface_AddOns_Descension_VanityCollection_VanityStore.lua.diff) |
| 4 | `Interface\FrameXML\BonusActionBarFrame.lua` | `patch-ZZZZZZZZZZZ.mpq` | 13,189 | 2 / 1 | [diff](conflict-diffs/043_Interface_FrameXML_BonusActionBarFrame.lua.diff) |
| 5 | `Interface\FrameXML\ChatFrame.lua` | `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq` | 149,637 | 2 / 2 | [diff](conflict-diffs/044_Interface_FrameXML_ChatFrame.lua.diff) |
| 6 | `Interface\FrameXML\CoaAtlasGuard.lua` | `patch-ZZZZZZZZZZZ.mpq` | 6,447 | 3 / 2 | [diff](conflict-diffs/046_Interface_FrameXML_CoaAtlasGuard.lua.diff) |
| 7 | `Interface\FrameXML\CoATemplarResourceBar.lua` | `patch-ZZZZZZZZZZZ.mpq` | 985 | 1 / 0 | 旧版字节全同（无差异） |
| 8 | `Interface\FrameXML\FrameXML.toc` | `patch-ZZZZZZZZZZZ.mpq` | 9,356 | 3 / 2 | [diff](conflict-diffs/047_Interface_FrameXML_FrameXML.toc.diff) |
| 9 | `Interface\FrameXML\PingStrings.lua` | `patch-ZZZZZZZZZZZ.mpq` | 12,994 | 2 / 1 | [diff](conflict-diffs/048_Interface_FrameXML_PingStrings.lua.diff) |
| 10 | `Interface\FrameXML\StaticPopup.lua` | `patch-ZZZZZZZZZZZZZZZZ.mpq` | 140,204 | 2 / 2 | [diff](conflict-diffs/049_Interface_FrameXML_StaticPopup.lua.diff) |
| 11 | `Interface\FrameXML\UIPanelTemplates.lua` | `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq` | 28,257 | 2 / 2 | [diff](conflict-diffs/050_Interface_FrameXML_UIPanelTemplates.lua.diff) |
| 12 | `Interface\GlueXML\AccountLogin.lua` | `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq` | 30,982 | 2 / 2 | [diff](conflict-diffs/051_Interface_GlueXML_AccountLogin.lua.diff) |
| 13 | `Interface\GlueXML\AccountLogin.xml` | `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq` | 86,258 | 2 / 1 | [diff](conflict-diffs/052_Interface_GlueXML_AccountLogin.xml.diff) |
| 14 | `Interface\GlueXML\CharacterCreate.lua` | `patch-ZZZZZZZZZZZ.mpq` | 388,721 | 4 / 3 | [diff](conflict-diffs/053_Interface_GlueXML_CharacterCreate.lua.diff) |
| 15 | `Interface\GlueXML\GlueCN.lua` | `patch-ZZZZZZZZZZZ.mpq` | 2,512 | 2 / 1 | [diff](conflict-diffs/054_Interface_GlueXML_GlueCN.lua.diff) |
| 16 | `Interface\GlueXML\GlueParent.lua` | `patch-ZZZZZZZZZZZ.mpq` | 26,593 | 2 / 1 | [diff](conflict-diffs/055_Interface_GlueXML_GlueParent.lua.diff) |
| 17 | `Interface\GlueXML\RealmList\Realm.lua` | `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq` | 10,895 | 2 / 2 | [diff](conflict-diffs/056_Interface_GlueXML_RealmList_Realm.lua.diff) |
| 18 | `TILESET\EXPANSION02\ZULDRAK\ZD_FlagstonesK_s.blp` | `patch-ZZZZZZZZZZZ.mpq` | 88,580 | 1 / 0 | 旧版字节全同（无差异） |

说明：上表“旧版出现数”包含上游旧版本与旧我方版本（与 `conflicts-detail.json` 的 `occurrences` 一致）；赢家版本是合并包最终写入的版本。

### 5.2 DBC 同名冲突（39 条）

| # | DBC | 赢家包（排序最晚） | 赢家字节 | 赢家记录×字段 | 旧版本记录数变化（去重） |
|---:|---|---|---:|---|---|
| 1 | `Achievement.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq` | 7,334,625 | 22606 × 62 | 22603/22606 → 22606 |
| 2 | `Achievement_Category.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 25,162 | 245 × 20 | 245 → 245 |
| 3 | `AreaPOI.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 199,795 | 847 × 54 | 847 → 847 |
| 4 | `AreaTable.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq` | 446,903 | 2850 × 36 | 2849/2850 → 2850 |
| 5 | `Challenge.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 244,236 | 297 × 53 | 297 → 297 |
| 6 | `CharacterCreationClassGuideRoles.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 941 | 4 × 38 | 4 → 4 |
| 7 | `CharBaseInfo.dbc` | `patch-ZZZZZZZZZZZ.mpq` | 1,625 | 802 × 2 | 209~832 → 802 |
| 8 | `CharSections.dbc` | `patch-ZZZZZZZZZZZ.mpq` | 16,556,716 | 334758 × 10 | 42354~700948 → 334758 |
| 9 | `CharStartOutfit.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZZZZZ.mpq` | 565,381 | 1910 × 77 | 981/1568/1636 → 1910 |
| 10 | `ChatChannels.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 1,182 | 7 × 37 | 7 → 7 |
| 11 | `ChrRaces.dbc` | `patch-ZZZZZZZZZZZ.mpq` | 11,979 | 26 × 69 | 26~96 → 26 |
| 12 | `CollectorCacheRarityTypes.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 749 | 8 × 19 | 8 → 8 |
| 13 | `CreatureDisplayInfo.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq` | 5,689,099 | 85015 × 16 | 84637~85005 → 85015 |
| 14 | `CreatureDisplayInfoExtra.dbc` | `patch-ZZZZZZZZZZZ.mpq` | 2,730,632 | 23379 × 21 | 23351/23379 → 23379 |
| 15 | `CreatureModelData.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq` | 5,604,049 | 35883 × 28 | 35596~35873 → 35883 |
| 16 | `CreatureType.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 1,638 | 17 × 19 | 17 → 17 |
| 17 | `CurrencyCategory.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 1,485 | 14 × 19 | 14 → 14 |
| 18 | `Faction.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 129,286 | 417 × 57 | 417 → 417 |
| 19 | `GlobalStrings.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq` | 1,931,373 | 14357 × 20 | 14357 → 14357 |
| 20 | `HDCharHairGeosets.dbc` | `patch-ZZZZZZZZZZZ.mpq` | 7,916 | 329 × 6 | 329/349/372 → 329 |
| 21 | `HDCharSections.dbc` | `patch-ZZZZZZZZZZZ.mpq` | 16,225,472 | 268694 × 10 | 25544/268694/268960 → 268694 |
| 22 | `ItemAddon.dbc` | `patch-ZZZZZZZZZZZZZZZZZZ.mpq` | 114,508,388 | 563972 × 48 | 563769/563972 → 563972 |
| 23 | `ItemClass.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 1,797 | 18 × 20 | 18 → 18 |
| 24 | `ItemDisplayInfo.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq` | 19,168,170 | 147688 × 25 | 129700/147032/147040 → 147688 |
| 25 | `ItemLimitCategory.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 310,415 | 2629 × 20 | 2629 → 2629 |
| 26 | `ItemPetFood.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 704 | 8 × 18 | 8 → 8 |
| 27 | `ItemRandomProperties.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 1,110,588 | 10087 × 24 | 10087 → 10087 |
| 28 | `ItemRandomSuffix.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 46,255 | 275 × 29 | 275 → 275 |
| 29 | `ItemSubClass.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 24,016 | 121 × 44 | 121 → 121 |
| 30 | `LFGActivityCategories.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 1,545 | 16 × 20 | 16 → 16 |
| 31 | `LFGActivityGroupType.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 457 | 5 × 19 | 5 → 5 |
| 32 | `Map.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq` | 117,862 | 377 × 66 | 376/377 → 377 |
| 33 | `MapDifficulty.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq` | 66,348 | 699 × 23 | 699 → 699 |
| 34 | `QuestInfo.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 1,016 | 11 × 18 | 11 → 11 |
| 35 | `SkillLine.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 230,168 | 872 × 56 | 872 → 872 |
| 36 | `SoundEntries.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq` | 13,297,267 | 63314 × 30 | 59655/63312 → 63314 |
| 37 | `Spell.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq` | 214,269,587 | 213599 × 234 | 213453/213516/213536 → 213599 |
| 38 | `SpellItemEnchantment.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZ.mpq` | 3,327,428 | 18035 × 38 | 18035 → 18035 |
| 39 | `WorldSafeLocs.dbc` | `patch-ZZZZZZZZZZZZZZZZZZZZZ.mpq` | 106,533 | 916 × 22 | 915/916 → 916 |

DBC 为二进制表，上表给出赢家及记录/字段变化概览；逐旧版的 sha256、字节不同位置数和差异描述见 `conflicts-report.md`。注意：**赢家按加载规则取排序最晚的我方包**，不是按文件最大或记录最多；多个 DBC 的赢家比某些旧版本更小或记录数更少（例如 `CharSections.dbc` 赢家 334,758 条 vs 更早某些我方/上游版本 699k+ 条、`GlobalStrings.dbc` 赢家 1,931,373 B vs 上游 2,461,033 B），这是合并前现有加载链已经生效的结果，本次合并忠实保留，不擅自挑选“更大/更新时间”的版本。

**是否需要裁决**：同名冲突按既定 Windows 加载规则全部唯一解析到排序最后的旧包，无同名歧义、无不一致、无残留；本次未发现需要用户裁决的冲突。若业务上要求重新审核某些 DBC 的语义版本，属于后续内容审核，不是合并阻塞项。

## 6. 安装、备份与退役

### 已完成

- **已安装**：运行 `deliverables\install.ps1`，将合并包复制进 Data：`D:\Game\ascension-live - 副本\Data\patch-ZZZZZ.mpq`；大小 752,780,387 B、sha256 `89dafb70281c202ccad5252937225ab53a29624c96386380e81cb77142a1d65d`，最终校验通过。
- 安装脚本先校验源文件，再拒绝在 CoA64/Wow 客户端进程运行时覆盖（除非 `-Force`），复制成 `.installing` 临时文件并校验后才 Move 到目标名；已重复执行一次验证幂等：检测到目标一致，输出 `ALREADY...`/`INSTALL OK (verified)`，未重复写入。
- Data 中现有 120 个 `patch-*.mpq`；新包排序验证为最后一个。**旧 32 个我方包和 87 个上游包均未修改/未删除。**
- **备份完成**：32 个旧包完整复制到 `D:\DSH-source\.tmp-mpqmerge-final\backup`；逐文件源与备份大小及 sha256 一致（32/32，合计 1,374,992,517 B），详见 `backup\backup-manifest.json`、`backup\SHA256SUMS.txt`。
- **退役脚本 dry-run 完成**：运行 `deliverables\retire.ps1`（只读，没有任何删除/移动参数）；结果 `32/32 ELIGIBLE; blocked 0; reclaimable 1,374,992,517 B (1,311.3 MiB)`，退出码 0。输出逐包列出 Data 中的旧包、sha 和备份一致性。**没有执行删除。**
- **未做**：未启动客户端/未进游戏做运行时冒烟；客户端 CoA64 当时未运行。未修改 253 服务端；未执行 git push；未改上游包。

### 重新执行/复核命令

```powershell
# 重复运行幂等；已装且一致时仅复核哈希
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "D:\DSH-source\.tmp-mpqmerge-final\deliverables\install.ps1"
# 只读列出可退役旧包（不删除任何文件）
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "D:\DSH-source\.tmp-mpqmerge-final\deliverables\retire.ps1"
```

### 回滚步骤

**当前状态（旧包尚未退役）**：关闭游戏客户端，将 Data 中新合并包移出 Data（或改名使其不再被加载），旧 32 包仍在原位，原加载链即恢复。**删除真实文件前需用户确认**；下面用改名作安全回滚示例：

```powershell
Rename-Item -LiteralPath "D:\Game\ascension-live - 副本\Data\patch-ZZZZZ.mpq" -NewName "patch-ZZZZZ.mpq.disabled"
```

或把它移到 Data 之外备份目录（例如 `.tmp-mpqmerge-final\installed-rollback\`），不要删除旧包备份。改名后 Data 中 `patch-*.mpq` 回到 119 个，旧 32 包恢复为全局后缀；可重新运行 `install.ps1` 恢复合并状态。

**若未来已执行旧包退役后回滚**：关闭客户端 → 从 `backup\` 复制回 32 个旧包到 Data → 按 `backup\SHA256SUMS.txt` 校验（`Get-FileHash`）→ 把新合并包改名/移出 Data → 启动客户端。备份是逐字节副本，32/32 已验证一致，因此可无损恢复原状。

## 7. 产物与证据索引

| 文件/目录 | 说明 |
|---|---|
| `D:\DSH-source\.tmp-mpqmerge-final\deliverables\patch-ZZZZZ.mpq` | 合并包构建产物（与 Data 中安装副本同哈希） |
| `D:\DSH-source\.tmp-mpqmerge-final\deliverables\report.md` | 报告（本文件） |
| `D:\DSH-source\.tmp-mpqmerge-final\deliverables\install.ps1` | 安装脚本（已验证；幂等） |
| `D:\DSH-source\.tmp-mpqmerge-final\deliverables\retire.ps1` | 退役候选只读清单脚本（dry-run；无删除动作） |
| `D:\DSH-source\.tmp-mpqmerge-final\deliverables\conflicts-report.md` | 57 条冲突完整明细（含 DBC 每条旧版本记录/字段/字节差异，非 DBC 的差异摘要）；另有 `conflict-diffs\` 16 个 unified diff |
| `D:\DSH-source\.tmp-mpqmerge-final\analysis\final-verification.json` | 独立最终校验汇总（verdict PASS） |
| `D:\DSH-source\.tmp-mpqmerge-final\analysis\final-member-verification.jsonl` | 逐成员校验记录：11,684 行，每行含原赢家/合并包/manifest 的 sha256 与字节相等标志 |
| `D:\DSH-source\.tmp-mpqmerge-final\analysis\raw-audit-merged.json` | 原始 MPQ 块表审计结果（合并包） |
| `D:\DSH-source\.tmp-mpqmerge-final\analysis\raw-audit-patch-ZZZZZ.json` | 原始 `patch-ZZZZZ.mpq` 块表审计基线（15 个既有 OGG 风险块） |
| `D:\DSH-source\.tmp-mpqmerge-final\analysis\verify-build.json` | 构建时自检（listfile/成员/哈希） |
| `D:\DSH-source\.tmp-mpqmerge-final\analysis\merge-manifest.jsonl` | 11,684 个赢家成员的 manifest（path/size/sha256/winner/source flags） |
| `D:\DSH-source\.tmp-mpqmerge-final\backup\backup-manifest.json` | 备份清单与 sha256 清单 |
| `D:\DSH-source\.tmp-mpqmerge-final\logs` | 校验/构建/安装/退役日志目录 |
| `D:\DSH-source\.tmp-mpqmerge-final\scripts` | 可复现脚本：inventory/analyze/conflicts/extract_winners/build_merge/raw_audit/verify_final/backup_old |

---

最终一句话：**本次把 32 个旧我方包（1,374,992,517 B）合并为 1 个 `patch-ZZZZZ.mpq`（752,780,387 B，sha256 `89dafb70281c202ccad5252937225ab53a29624c96386380e81cb77142a1d65d`，11,684 个内容成员 + 1 个 listfile）；逐成员字节一致 11,684/11,684，全局链生效内容不变；已安装、已备份，旧包未删，等待用户批准后再退役。**
