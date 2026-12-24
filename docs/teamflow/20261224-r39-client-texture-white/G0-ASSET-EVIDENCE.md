# G0 真实资产取证（r39）· 第 3 轮修订（dev，2026-12-24）

来源：`docs/teamflow/20261224-r39-texture-issues-input/` 四张截图 + `D:/Game/ascension-live - 副本/Data` 的 patch MPQ + 运行中服务端 DB（MCP）。取证脚本：`logs/teamflow/tf-my12yctl-f2ixa3/scripts/g0_*.py`。

## 1. 截图内可读事实
| 图 | 文件 | 画面 |
|---|---|---|
| 01 | 01-world-spectral-mount.png | 世界坐骑：蓝紫幽灵马，模型与贴图可见（半透明发光，不发白） |
| 02 | 02-world-white-square-particles.png | 世界粒子：6 个纯白方块（卡面内可见粉白色残片）+ 正常烟雾 |
| 03 | 03-collections-mount-preview-white.png | 收藏-坐骑「嗜血装甲恐蝠」预览：通体纯白 |
| 04 | 04-collections-pet-preview-white.png | 收藏-小伙伴「修理工 5000 型」预览：通体纯白 |

任务夹里的 `before-01-…` 至 `before-04-…` 为修复前原图；当前没有修复后实机截图。

## 2. 03 收藏坐骑「嗜血装甲恐蝠」资产链（已解析）
1. `Spell.dbc`（patch-ZZZZZ）字符串「嗜血装甲恐蝠」→ spell 530523-530526；`VanityCollection.dbc` rec 8910（ID 71622、item 8200056、creaturePreview=11000110、learned spell 633301）。
2. 服务端 `creature_template_model`：CreatureID=11000110（「嗜血装甲恐蝠」）→ CreatureDisplayID=945378、DisplayScale=1.0。
3. `CreatureDisplayInfo.dbc` row 945378 = [ID 945378, ModelID 10967, scale 1.0, alpha 255, var 240876/240905/240935, ParticleColorID 51, ...]。`CreatureModelData.dbc` 10967 = `creature\felbatmountforsaken\felbatmountforsaken.mdx`（实际文件 `.m2`，见 patch-CF.MPQ）。
4. `g0_preview_variations.py` 解出三个 TextureVariation 字符串（patch-ZZZZZ 字符串块）→ BLP:
   - `creature/felbatmountforsaken/felbatmountforsaken_body_red.blp`
   - `creature/felbatmountforsaken/felbatmountforsaken_armor_red.blp`
   - `creature/felbatmountforsaken/felbatmountforsaken_wings_red.blp`
5. 三个 BLP 头（`g0_preview_blp_offsets.py`，patch-CF）：512×512、DXT（colorEncoding=2）、alphaSize=8、preferredFormat=1/7/1、10-11 级 mip；offsets/sizes 与文件长度逐级对账吻合，mip0=262144 B，无越界。`qa_r39_real_asset_probe.py --require-ok <上面3条>` → UNRESOLVED=0/3，全部 mip status=ok（body/wings → DXT3 hasAlpha=1；armor → DXT5 hasAlpha=1）。
6. `g0_preview_texture_decode.py` 实际解码（标量 BC2/BC3 解码）出图并目视：body_red 红色恶魔蝠皮、armor_red 灰蓝装甲、wings_red 暗红翼膜，RGB 均值 66.7/27.2/25.9、62.7/61.3/67.3、58.1/24.7/25.2，白像素占比 0-4.5%。**贴图内容正常，不是白图**。

## 3. 04 收藏小伙伴「修理工 5000 型」资产链（已解析）
1. 服务端 `creature_template_model`：CreatureID=80879（「修理工 5000 型」）→ CreatureDisplayID=90773、DisplayScale=0.55。
2. `CreatureDisplayInfo.dbc` row 90773 = [90773, ModelID 11486, scale 1.0, alpha 255, TextureVariation 152150, ParticleColorID 51, ...]；`CreatureModelData.dbc` 11486 = `creature\gnomebot2\gnomebot2.mdx`（实际 `.m2`，patch-CG.MPQ）。
3. `g0_preview_variations.py`：offset 152150 → `gnomebot2_rusty` → `creature/gnomebot2/gnomebot2_rusty.blp`（patch-CG.MPQ，350,724 B）。
4. 头：512×512、colorEncoding=2、alphaSize=8、preferredFormat=7(DXT5)、10 级；mip offsets/sizes 与文件长度吻合。resolver → DXT5 hasAlpha=1，10 级 status=ok（0/1 unresolved）。
5. 解码目视 = 锈色机器人贴图（RGB 均值 64.3/48.0/38.8，白像素 0%），**不是白图**。

## 4. 02 世界白色方块粒子 — 仍未定位到唯一 BLP（本轮无新增实证）
- 画面：6 张不同大小的纯白四边形（最大一张在画面中央），卡面内残留粉白/紫纹图案，旁边灰烟正常；无 UI 文字。
- 已排除：不是 `spells\tokyodance.blp`（4096²，preferredFormat/alphaEncoding=7、alphaSize=0；标量解码出的是完全不透明的动漫角色跳舞图集，各向 alpha 均 ≥128，不含白色方块底板）。
- 现有 14:19 客户端日志属于截图之后的另一次运行（截图 mtime 12:35:36–12:35:56，日志 14:19–14:21），`gx.log`/`SpellVisual.log`/`MissingFiles.txt` 里没有可对应到该画面的贴图名。该次运行用的是部署的基线 exe。
- 剩余缺口：缺少第 2 张截图发生时的角色/NPC/法术入口（截图无 UI）与该次运行的 gx.log 中的贴图名/拒绝记录。没有可信的贴图文件名可报。

## 5. 关键更正：旧代码对 03/04 的贴图与修复后等价（r39 diff 不能解释 03/04 的纯白）
- 旧 `PumpBlpTextureAsync`/`TextureLoadBlpMips`：`opaque = (m_alphaSize==0)`；`GetBlitFormat(PIXEL_FORMAT(preferredFormat))`。03/04 的 4 张 BLP 的 preferredFormat 1/7 恰与载荷 codec DXT3/DXT5 一致（r39 新 resolver 结论相同），alphaSize=8 → opaque=false。
- 新链路给出同一 storage/hasAlpha；这些文件的 mipSizes 也不是 legacy 旧值（和 D1 的 3 张不同）。**对 03/04 的 4 张贴图，新旧代码走同一条格式/opaque 判定**。所以「BlpMipLayout 修好了 03/04 纯白」的说法不成立，本轮 r39 代码改动不解释 03/04 的纯白。
- 03/04 的纯白眼下的候选：贴图加载失败后 `TextureCreate` 回落 `FillInSolidTexture(白)`（`Texture.cpp`），或者预览端传入/替换贴图槽（`ReplaceMonsterSkin`，M2TEX_MONSTER_1..3）的问题；尚无日志级证据定位。

## 6. 全量真实 BLP 扫描对账（修正 D6 计数）
- patch*.mpq 全量 DXT（g0_real_blp_scan.py）：**217,015** 条 = 217,005 一致（DXT1 92,610 / DXT5 123,625 / DXT3 770）+ 10 条按旧 preferred 规则不一致。
- 这 10 条 = mismatch_pref1_payload16 1（`character/pandaren/pandafemalehair_08.blp`）+ inconsistent_size 2（两张 pandaren 皮肤）+ inconsistent_alpha 7（6 张 pref=11 BC5 + `spells\tokyodance.blp`）。
- QA 已逐条复测：3 条默认 + 7 条追加 → UNRESOLVED=0/10（新 resolver 全部 status=ok）。旧版 G0 只列 3 条、合计写 217,005+3，已按本表更正。

## 7. 结论
- 已证：03（felbatmountforsaken 的 body_red/armor_red/wings_red.blp）与 04（gnomebot2_rusty.blp）的资产链和贴图内容正常；不是白图。r39 的 BlpMipLayout 对它们新旧等价，不能作为 03/04 的根因修复。
- 02 未定位资产。
- 仍缺：新 exe 实机 after 截图 / revert 重现；03/04 纯白的日志级根因；02 的入口与贴图名。

## 8. 人工实机步骤（沿用 QA-REPORT §8，6 步）
1. 用 `bin/Win/CoA64.exe`（SHA256 A1718FCF…3A011）启动，核对指纹，进角色无崩溃。
2. 收藏-坐骑「嗜血装甲恐蝠」、小伙伴「修理工 5000 型」预览，留 after 截图。
3. 世界幽灵坐骑对照普通坐骑；若为设计性发光记「设计性」。
4. 到白方块场景（第 2 张截图），抽样 ≥3 个同类粒子，记录相关贴图文件名（gx.log）。
5. 抽样 ≥5 个普通坐骑/角色/法术回归；无崩溃、帧率降幅 ≤10%。
6. 查 gx.log/Errors 无新增 `BLP layout` 纹理加载错误，异常则用旧 exe 做 revert 重现。