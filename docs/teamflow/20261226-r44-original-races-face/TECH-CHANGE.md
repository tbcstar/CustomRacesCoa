# r44 技术变更单 · 原十族脸部错乱定因

> 类型：tech-driven 回归定因与修复契约（不新增、不改写历史 PRD 功能 AC）｜阶段：tech｜分支：CoA64 @ a96bccca｜产物夹：docs/teamflow/20261226-r44-original-races-face/
> 需求出处：用户报「新种族脸正常，原有 10 个种族花脸或像人类」；截图 5 张见 docs/teamflow/20261226-original-races-face-input/01-orc.png … 05-bloodelf.png（CoA64 窗口，角色创建/自定义外观）。
> 基线：无前置 PRD；取代：无。本单不改变既有 AC；若修复不得不改既有行为，另起条目并在本夹补记。

## 0. 目标（一句）
用同机同 Data 的 CoA32/CoA64 对照加数据/代码二分，判定原十族花脸属于共享数据/DBC/贴图问题还是 64 位 C++/渲染回归，再只在被判定的一层做可证伪的最小修复，并给出 32 位是否同样的实测结论。

## 1. 已核实起点（可复查）
- 提交面：a96bccca（r43，UIParent.lua 两处 nil 守卫）与 9fab1ed9（r41）的 git 改动都只在 docs/teamflow（及共享 MPQ）；r41 的 r40 BLP 回滚与重编 exe 发生在部署件，不入 git。→ 这两次提交本身不解释「原十族脸像人类」。
- 代码面：`WoW/Common/ComponentCore/CharacterComponent.cpp:1908-1919` 当 `RetailRaceActive(this)` 为真时，皮肤走 Retail 数据后直接 return；原十族走 legacy：`:1926` 取 `GetSectionsRecord(...)`，`:1940` 用 `rec->m_textureName[textureIndex]`，`:1943` 拼路径加载 BLP；SetFace 在 `:2007`；face 组合多处（`:2437-2762`）。
- `WoW/Common/ComponentCore/ComponentUtils.cpp:169-200` 的 `ComponentGetSectionsRecord` 按 `lookup[raceID*2+sexID].m_variation[variation].m_color[colorIndex]` 索引；`WoW/Common/ComponentCore/RetailRace.cpp:1345` 定义 `RetailRaceActive`（RetailRaceId 且 IsRetailModel），`:2319-2323` 的 `RetailRaceSectionArguments` 对 Retail 族给 style=0,color=0。
- 推论（待证，不是结论）：新种族走 Retail 路径、不读 CharSections →「新种族正常、原十族异常」与「CharSections.dbc 记录/face 贴图错位」模式一致，故 H1 列首位；r36 合并 c26a7d98 触及 CharacterComponent（+143）/RetailRace/M2Model/CollectionFit，是 H2 首要候选。
- 环境：`D:\Game\ascension-live - 副本` 同目录并存 CoA32.exe（7,694,848B）与 CoA64.exe（20,668,928B）且共用一个 Data（含 patch-ZZZZZ.mpq），可零构建做 32/64 A/B；备份 `D:\Game\ascension-live-hd-backup-20261226` 只读参照。

## 2. 根因假设（可证伪）
| # | 假设 | 判别预测 | 证伪条件 |
|---|---|---|---|
| H1 | 共享数据/DBC：某 patch 覆盖 CharSections.dbc 或 face*.blp（内容/版本/路径错位） | 32/64 同现，且原十族 FACE 行或 BLP 哈希异于基准 | 32/64 对照不成立，或 DBC/BLP 与基准一致 |
| H2 | 64 位专属 C++/渲染：x64 下布局/读取/索引/纹理槽取错（r36 graphics-port 或 r41 重建） | 仅 CoA64 现、CoA32 正常；revert/apply 命中 | 同 Data 下 32 也现，或 64 下二分无差异 |
| H3 | 配置/缓存：WTF/Cache 或账号外观缓存 | 清缓存/新账号后消失 | 清缓存后仍现 |
| H4 | 非缺陷（审美/设计） | — | 被截图否定（人类五官），不成立 |

## 3. 技术方案（先判层，后定位，再最小修）
A. 定层（零代码，先做）：
- A1 同机同 Data，分别用 `D:\Game\ascension-live - 副本\CoA32.exe` 与 `CoA64.exe` 进角色创建，对原种族（至少兽人、矮人、暗夜精灵、牛头人、血精灵）加人类对照各截一张；记录两 exe 路径/mtime/SHA256。32 同现→数据面（H1/H3）；仅 64→代码面（H2）。
- A2 数据面（32 同现）：只读复制/备份后逐项隔离——最近改动的 patch-*.mpq、CharSections.dbc、face BLP；把原十族 FACE 记录（raceID/sexID/baseSection/variationIndex/colorIndex/textureName）与备份/基准客户端比对，定位到具体文件与行。
- A3 代码面（仅 64）：在独立目录跑 r41 部署件与近期 exe 做时间二分；再对 r36 合并 c26a7d98 在 CharacterComponent 的 hunk 做最小 revert/apply 双向验证，锁定首个命中函数。
- A4 两者都不成立：停下并保留 probe 原始结果，回澄清；不猜、不改默认 cvar/画质、不关特效。
B. 修复：只在判定的层做最小改动。数据面只更正来源错误的那一个 DBC 行/贴图/MPQ（保留备份与 SHA256，不重打包整个 Data、不动其他表/资产）；代码面只改命中函数/分支，修通用根因，不写种族或文件名特例，不加依赖。
C. 因果闭环：旧状态红、修复后绿；代码面 revert→复现、apply→消失；数据面旧/新文件对照加 32/64 各一次截图。未闭环前不得写「已修复」。

## 4. 影响范围（文件/模块）
- 代码（仅 H2 成立时）：`WoW/Common/ComponentCore/CharacterComponent.cpp`、`WoW/Common/ComponentCore/ComponentUtils.cpp`、`WoW/Common/ComponentCore/RetailRace.cpp`、`WoW/Source/DB/Rec/CharSectionsRec.h`，以及 r36 合并中与 face/纹理槽相关的 M2/Retail 文件（dev 在 TECHNICAL 列出实际命中者与行号）。
- 数据（仅 H1 成立时）：客户端 `Data/patch-*.mpq` 中的 CharSections.dbc 或角色 face BLP（客户端目录，不在仓库源内）。
- 测试/文档：`Tools/__tests__/r44_*.test.mjs`（新增）、必要的 CoATests 用例、`docs/teamflow/20261226-r44-original-races-face/`、`docs/teamflow/memory.md`。
- 禁止：未判层前同时改代码与数据；动 r43 的 UIParent.lua 守卫；改默认 cvar/API/分辨率/画质；动无关种族/自定义外观逻辑；覆盖部署件或备份目录；写 AGENTS.md。

## 5. 行为兼容影响
- 不新增用户可见行为：目标是把原十族在角色创建/自定义外观中的脸恢复为既有正确外观；新种族、Retail 外观与 CollectionFit 不动。属回归修复，不新增 AC、不改写历史 PRD AC。
- 若正确外观必须靠改默认 cvar/画质/Lua/用户配置才能出现 → 方案越界，停手回澄清。

## 6. 回归与验证计划（先红后绿）
- 红夹具：新增 r44 契约/probe 钉住定因结论。数据面：脚本比对原十族 CharSections FACE 行与 face BLP SHA256（旧错新对）；代码面：用 r36 引入的输入构造旧代码红、修复后绿的用例。纯数据面无法离线复现渲染时，以 DBC 行 + BLP 哈希 + 32/64 实机截图为准，不伪造单测。
- 构建（仅代码面）：`cmd /c 'call "C:/Program Files/Microsoft Visual Studio/18/Community/VC/Auxiliary/Build/vcvars64.bat" >nul && cmake --build out/build/x64-Release --target CoATests && cmake --build out/build/x64-Release --target Wow'`，exit 0；记录新 exe 路径/mtime/SHA256（必须 ≠ 部署件）。
- 离线必跑（记 exit code）：`node --test "Tools/__tests__/r44_*.test.mjs"`、`node Tools/comment_budget.mjs`、`git diff --check`；代码面加 `out/build/x64-Release/bin/CoATests.exe` 新增用例，数据面加 DBC/BLP 校验脚本并记哈希。
- 全量 floor：`node --test "Tools/__tests__/*.test.mjs"`、CoATests 全量不得新增红（既有红先复跑核实并在 TECHNICAL 注明，不回退基线红）。
- 实机（待人工，回填前=未过）：同机位 CoA64 原十族 5 张加人类/亡灵对照；新种族各 1 张；CoA32 同角色对照；世界内、理发店/收藏预览各 1 次；gx.log/Error.txt 无新增 Error；≥5 次角色创建/切换不崩溃。
- 验收底线：① 明确回答「32 位是否同样 + 是哪一层」；② 证据可复查（exe 指纹、文件哈希/行号、命令 exit）；③ 原十族脸恢复、新种族与既有行为零回退。

## 7. 风险与回滚
- 32/64 共用 Data 与配置，跑 32 位可能写入同一 WTF/Cache：用独立账号或先备份；全程不覆盖部署件，备份目录只读。
- MPQ/DBC 改动波及全种族/全界面：一次只动一个文件，先备份并记 SHA256；回滚=还原备份文件，必要时重建对应 patch。
- 代码面误伤 r36 graphics-port（Retail/CollectionFit）：只留最小 hunk，按文件分组记录；回滚=r44 单 commit revert，不整包回滚 r36。
- 32 位无法启动/无账号时如实记「待澄清」，不猜结论；数据修复须经用户确认后才动 MPQ。

## 8. 假设与待澄清
1. 「原本的 10 个种族」按经典 8 族 + 血精灵/德莱尼理解；若名单不同，验收样本随之更换。
2. 32 位是否同样尚未实跑（本阶段不跑客户端 GUI）：32 同现则走 H1 数据面、不再按 64 位回归查；32 正常则走 H2。
3. 数据面修复是「更正出错的 patch/文件」还是「回退整个上游 patch」由用户/维护者定；本单默认只更正错文件，不动同包其他内容。
4. 是否允许改客户端 Data/MPQ：默认仅在 H1 成立且用户确认后改，且先备份；不重打包整个 Data。
5. 新种族具体名单未逐一确认：以 `RetailRaceActive==true` 为界，验收覆盖用户所指的新种族。
6. 若 H1/H2 均被证伪：保留 probe 证据回到用户澄清，「花脸是审美」不作为结论。

## 9. 交付物（dev/QA/验收 写回同一产物夹）
- TECHNICAL.md：定层结论（32/64 对照表 + 二分证据）、根因、改动文件/哈希、命令与 exit。
- QA-REPORT.md / ACCEPTANCE.md：按 §6 逐条实跑记录；未回填的实机项一律标「待人工实机验证」，不得计为通过。
