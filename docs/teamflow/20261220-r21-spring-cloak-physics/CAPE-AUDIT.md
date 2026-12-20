# r21 AC-5 斗篷链离线审计（CAPE-AUDIT）

> 本文件由 `Tools/coa/audit_cape_chains.py` 实跑生成；判据与运行时 `CapePhysics::Detect` 逐条同构，脚本不参与运行期。

## 复算命令

```bat
python Tools/coa/audit_cape_chains.py
python Tools/coa/audit_cape_chains.py --root <dir|mpq> [--root ...] [--json <out>] [--md <out>]
python -m unittest discover -s Tools/coa/tests -t Tools/coa -p test_cape_audit.py
```

默认 `--json` / `--md` 写回本目录的 `cape-audit.json` / `CAPE-AUDIT.md`。除这两个输出外脚本只读：模型用 `open(..., "rb")` 读取，MPQ 只用 `mpq_extract.MPQ.find/read_file`；不写 MPQ、不写游戏目录。

## 结论摘要（实跑）

- RACES.md 登记：84 个种族条目 / 94 个 race id。
- 实扫并解析的模型：74 个（松散 21、MPQ 53）；M2 解析失败 0 个。
- **eligible（36..40 链齐备且全部 Detect 判据通过）= 6 个模型行 / 5 个唯一模型路径**；其中可归属 RACES.md 种族的 5 行（race id：96, 101, 104），未归属种族的 1 行（仅作参照，不计入自定义种族覆盖）。
  - `custom/slimegiant/unknown/3490792.m2` — Slime Giant，ids 104，races-extras/assets/faun_fix_patch；appended=false，rest=flare，1502..1510 geoset=1502,1503,1504,1505,1506
  - `custom/venthyr/native/vampire_female.m2` — Venthyr，ids 101，races-extras/intermediates/kv_out/patch；appended=false，rest=flare，1502..1510 geoset=—
  - `custom/venthyr/native/vampire_male.m2` — Venthyr，ids 101，races-extras/intermediates/kv_out/patch；appended=false，rest=flare，1502..1510 geoset=—
  - `custom/slimegiant/unknown/3490792.m2` — Slime Giant，ids 104，races-extras/assets/mpq/patch-ZZZZA.MPQ；appended=false，rest=flare，1502..1510 geoset=1502,1503,1504,1505,1506
  - `Character/NightElf/Male/NightElfMale.m2` — 未归属，ids —，races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ；appended=false，rest=flare，1502..1510 geoset=—
  - `custom/thintwins/native/male/thintwinsmirrormale.m2` — Thin Human / Forgotten, Thin Twins，ids 96，races-extras/assets/mpq/patch-ZZZZZY.MPQ；appended=false，rest=flare，1502..1510 geoset=1502,1503,1504,1505,1506,1507,1508,1509,1510
- appended=true 的模型：0 个。
- 1502..1510 geoset 命中（模型数）：1502=3、1503=3、1504=3、1505=3、1506=3、1507=1、1508=1、1509=1、1510=1。
- skip 统计：missing-key=68、missing-model=69。

### PRD Q3（36..40 链与 1502..1510 几何集齐备性）

**直接回答**：本次可读到的模型里，链齐备且可归属 RACES.md 种族的只有 3 个种族（Slime Giant、Venthyr、Thin Human / Forgotten, Thin Twins）；其中带 1502..1510 geoset 的：Slime Giant、Thin Human / Forgotten, Thin Twins。其余模型/种族见下表（missing-key / missing-model）。

已扫模型里，带完整 36..40 链并通过全部判据的是：Slime Giant `custom/slimegiant/unknown/3490792.m2`（races-extras/assets/faun_fix_patch）；Venthyr `custom/venthyr/native/vampire_female.m2`（races-extras/intermediates/kv_out/patch）；Venthyr `custom/venthyr/native/vampire_male.m2`（races-extras/intermediates/kv_out/patch）；Slime Giant `custom/slimegiant/unknown/3490792.m2`（races-extras/assets/mpq/patch-ZZZZA.MPQ）；未归属 `Character/NightElf/Male/NightElfMale.m2`（races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ）；Thin Human / Forgotten, Thin Twins `custom/thintwins/native/male/thintwinsmirrormale.m2`（races-extras/assets/mpq/patch-ZZZZZY.MPQ）。

其中 1 行 race 为 —（未归属 RACES.md 种族，为 MPQ 内的 stock HD 模型），不计入自定义种族覆盖结论。

其余 68 个模型行全部进 skip（原因见全表，含缺 key / 父断 / pivot 不合法 / M2 解析失败）；RACES.md 中 69 个种族在本次 roots 内找不到模型文件，记 `skip:missing-model`。

1502..1510 几何集（只记录、不参与 eligible）：1502 命中 3 个模型、1503 命中 3 个模型、1504 命中 3 个模型、1505 命中 3 个模型、1506 命中 3 个模型、1507 命中 1 个模型、1508 命中 1 个模型、1509 命中 1 个模型、1510 命中 1 个模型。

### PRD Q4（appended / customFlare 归属）

全部已扫模型 appended=false：没有任何模型命中「36..40 是骨骼数组末尾的连续 5 根」这一启发式。因此 eligible 模型的 rest 来源为 `flare`(0)，`customFlare`(0.82) 分支在本仓库已扫模型上不触发。

## 判定口径（与 CapePhysics::Detect 逐条同构）

- 布局只取 `Engine/Source/Model2/M2Data.h`：`MD20`@0x00、version@0x04、bones count@0x2C / offset@0x30、numSkinProfiles@0x44；`M2CompBone` 88 字节，boneId@0x00、parentIndex u16@0x08（0xFFFF→无父=-1）、pivot@0x4C。
- skin：`<stem><NN>.skin`（NN=00..numSkinProfiles-1）；`M2SkinProfile.skinSections` count@0x1C / offset@0x20；`M2SkinSection` 48 字节，skinSectionId@0x00，geoset = `id & 0xFFFF`（M2Model.cpp:4528）。
- 发现：按骨骼数组下标遍历，key−36∈[0,4] 且该槽未取 → 取**首次**出现；缺任一 key → `missing-key`。
- `parent[k] == index[k-1]`（k=1..4）→ 否则 `parent-order`；`0 <= parent[0] < boneCount` → 否则 `root-parent`。
- float32 下 `pivot[k].z < pivot[k-1].z − 0.05f` 且 `abs(pivot[k].y) <= 0.1f`（k=1..4）→ 否则 `pivot-z` / `pivot-y`。
- 通过后：`tip[k]=pivot[k+1]`（k<4），`tip[4].z=pivot[4].z−0.27f`；spine 取 `FindBoneIndexByKey(4)`（先用 m_boneIndicesById[4]，越界则线性扫 boneId==4），只记录。
- `appended = (bone[0]+5<=boneCount 且 bone[0]+7>=boneCount) 且 ∀k bone[k]==bone[0]+k`；rest=`customFlare`（0.82）否则 `flare`（0）。
- `eligible = 全部判据通过`；**1502..1510 geoset 只记录，永不参与 eligible**。
- 与 TECH §7 第 353 行「8 键」的出入：`Detect` 只检查 6 个 key（链 36..40 五个 + spine key 4 一个），没有第 7/8 个可报；本报告逐键给出这 6 个的 index / parent / pivot（JSON：`keys` 5 条 + `spine` 1 条）。

## 扫描来源（本次实跑）

| root | kind | m2 数 | 备注 |
| --- | --- | --- | --- |
| races-extras/assets/faun_fix_patch | loose-dir | 12 | — |
| races-extras/intermediates/kv_out/patch | loose-dir | 9 | — |
| races-extras/assets/mpq/patch-ZZZD.MPQ | mpq | 0 | — |
| races-extras/assets/mpq/patch-ZZZZA.MPQ | mpq | 12 | — |
| races-extras/assets/mpq/patch-ZZZZC.MPQ | mpq | 0 | — |
| races-extras/assets/mpq/patch-ZZZZD.MPQ | mpq | 0 | — |
| races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | mpq | 20 | — |
| races-extras/assets/mpq/patch-ZZZZZY.MPQ | mpq | 21 | — |

## 模型审计全表（74 行）

列说明：index/parent/pivot.z 按 key 36,37,38,39,40 的顺序；「所在包」为松散目录或 MPQ 的仓库相对路径。全表按 eligible → 已归属种族 → 路径排序。

| race(id) | 模型虚拟路径 | 所在包 | boneCount | index[36..40] | parent[36..40] | pivot.z[36..40] | max&#124;pivot.y&#124; | 1502..1510 | appended | eligible | rest | skip |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Thin Human / Forgotten, Thin Twins (96) | custom/thintwins/native/male/thintwinsmirrormale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 192 | 24,31,41,50,101 | 16,24,31,41,50 | 1.427 → 1.277 → 1.037 → 0.787 → 0.544 | 0.000 | 1502,1503,1504,1505,1506,1507,1508,1509,1510 | false | true | flare | — |
| Venthyr (101) | custom/venthyr/native/vampire_female.m2 | races-extras/intermediates/kv_out/patch | 212 | 37,51,85,108,123 | 23,37,51,85,108 | 2.461 → 2.069 → 1.732 → 1.310 → 0.776 | 0.000 | — | false | true | flare | — |
| Venthyr (101) | custom/venthyr/native/vampire_male.m2 | races-extras/intermediates/kv_out/patch | 223 | 49,58,95,119,134 | 36,49,58,95,119 | 2.461 → 2.069 → 1.732 → 1.310 → 0.776 | 0.000 | — | false | true | flare | — |
| Slime Giant (104) | custom/slimegiant/unknown/3490792.m2 | races-extras/assets/faun_fix_patch | 208 | 94,112,117,157,185 | 8,94,112,117,157 | 2.036 → 1.646 → 1.362 → 1.028 → 0.694 | 0.000 | 1502,1503,1504,1505,1506 | false | true | flare | — |
| Slime Giant (104) | custom/slimegiant/unknown/3490792.m2 | races-extras/assets/mpq/patch-ZZZZA.MPQ | 208 | 94,112,117,157,185 | 8,94,112,117,157 | 2.036 → 1.646 → 1.362 → 1.028 → 0.694 | 0.000 | 1502,1503,1504,1505,1506 | false | true | flare | — |
| — | Character/NightElf/Male/NightElfMale.m2 | races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | 235 | 22,28,36,44,108 | 16,22,28,36,44 | 1.902 → 1.604 → 1.307 → 1.010 → 0.713 | 0.000 | — | false | true | flare | — |
| Tuskarr (15) | Character/Tuskarr/Male/TuskarrMale.m2 | races-extras/intermediates/kv_out/patch | 112 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Vrykul (18) | Character/Vrykul/Male/VrykulMale.m2 | races-extras/intermediates/kv_out/patch | 134 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Murloc (30/31) | Creature/Murloc/MurlocPlayer.m2 | races-extras/intermediates/kv_out/patch | 57 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Murloc (30/31) | Creature/WhimMurloc/WhimPlayer.m2 | races-extras/intermediates/kv_out/patch | 64 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Furbolg (50) | Character/Furbolg/FurbolgRace.m2 | races-extras/intermediates/kv_out/patch | 73 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Centaur (75/102) | custom/centaur/unknown/4036647.m2 | races-extras/assets/faun_fix_patch | 208 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Centaur (75/102) | custom/centaur/unknown/4036647.m2 | races-extras/assets/mpq/patch-ZZZZA.MPQ | 208 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Centaur (75/102) | custom/centaur/unknown/4081379.m2 | races-extras/assets/faun_fix_patch | 208 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Centaur (75/102) | custom/centaur/unknown/4081379.m2 | races-extras/assets/mpq/patch-ZZZZA.MPQ | 208 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Faceless One (87) | Creature/FacelessOne/FacelessPlayer.m2 | races-extras/assets/faun_fix_patch | 118 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Faceless One (87) | Creature/FacelessOne/FacelessPlayer.m2 | races-extras/assets/mpq/patch-ZZZZA.MPQ | 118 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Banshee (90) | Creature/Banshee/BansheePlayer.m2 | races-extras/assets/faun_fix_patch | 156 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Banshee (90) | Creature/Banshee/BansheePlayer.m2 | races-extras/assets/mpq/patch-ZZZZA.MPQ | 156 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Mantid (106) | custom/mantid/mt00/mantid.m2 | races-extras/assets/faun_fix_patch | 128 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Mantid (106) | custom/mantid/mt00/mantid.m2 | races-extras/assets/mpq/patch-ZZZZA.MPQ | 128 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Kyrian (107) | custom/kyrian/native/kyrianfemale.m2 | races-extras/assets/faun_fix_patch | 251 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Kyrian (107) | custom/kyrian/native/kyrianfemale.m2 | races-extras/assets/mpq/patch-ZZZZA.MPQ | 251 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Kyrian (107) | custom/kyrian/native/kyrianfemale.m2 | races-extras/intermediates/kv_out/patch | 251 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Kyrian (107) | custom/kyrian/native/kyrianmale.m2 | races-extras/assets/faun_fix_patch | 251 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Kyrian (107) | custom/kyrian/native/kyrianmale.m2 | races-extras/assets/mpq/patch-ZZZZA.MPQ | 251 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Kyrian (107) | custom/kyrian/native/kyrianmale.m2 | races-extras/intermediates/kv_out/patch | 251 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Ethereal (109) | custom/ethereal/e/etherial.m2 | races-extras/assets/faun_fix_patch | 138 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Ethereal (109) | custom/ethereal/e/etherial.m2 | races-extras/assets/mpq/patch-ZZZZA.MPQ | 138 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Sylvari (110) | custom/vorkai/fmm/faunmale.m2 | races-extras/assets/faun_fix_patch | 191 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Sylvari (110) | custom/vorkai/fmm/faunmale.m2 | races-extras/assets/mpq/patch-ZZZZA.MPQ | 191 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Sylvari (110) | custom/vorkai/fnf00/faunfemale.m2 | races-extras/assets/faun_fix_patch | 185 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Sylvari (110) | custom/vorkai/fnf00/faunfemale.m2 | races-extras/assets/mpq/patch-ZZZZA.MPQ | 185 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Hozen (112) | custom/hozen/unknown/536927.m2 | races-extras/assets/faun_fix_patch | 141 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| Hozen (112) | custom/hozen/unknown/536927.m2 | races-extras/assets/mpq/patch-ZZZZA.MPQ | 141 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/BloodElf/Female/BloodElfFemale.m2 | races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | 262 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/BloodElf/Female/BloodElfFemale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 162 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/BloodElf/Male/BloodElfMale.m2 | races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | 260 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/BloodElf/Male/BloodElfMale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 151 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Draenei/Female/DraeneiFemale.m2 | races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | 235 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Draenei/Female/DraeneiFemale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 149 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Draenei/Male/DraeneiMale.m2 | races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | 239 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Draenei/Male/DraeneiMale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 154 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Dwarf/Female/DwarfFemale.m2 | races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | 234 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Dwarf/Female/DwarfFemale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 143 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Dwarf/Male/DwarfMale.m2 | races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | 231 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Dwarf/Male/DwarfMale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 148 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Gnome/Female/GnomeFemale.m2 | races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | 211 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Gnome/Female/GnomeFemale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 128 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Gnome/Male/GnomeMale.m2 | races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | 198 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Gnome/Male/GnomeMale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 127 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Human/Female/HumanFemale.m2 | races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | 219 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Human/Female/HumanFemale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 122 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Human/Male/HumanMale.m2 | races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | 228 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Human/Male/HumanMale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 138 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/NightElf/Female/NightElfFemale.m2 | races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | 248 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/NightElf/Female/NightElfFemale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 147 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/NightElf/Male/NightElfMale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 134 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Orc/Female/OrcFemale.m2 | races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | 234 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Orc/Female/OrcFemale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 135 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Orc/Male/OrcMale.m2 | races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | 238 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Orc/Male/OrcMale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 137 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Scourge/Female/ScourgeFemale.m2 | races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | 216 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Scourge/Female/ScourgeFemale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 140 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Scourge/Male/ScourgeMale.m2 | races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | 255 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Scourge/Male/ScourgeMale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 143 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Tauren/Female/TaurenFemale.m2 | races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | 239 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Tauren/Female/TaurenFemale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 148 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Tauren/Male/TaurenMale.m2 | races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | 236 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Tauren/Male/TaurenMale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 145 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Troll/Female/TrollFemale.m2 | races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | 229 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Troll/Female/TrollFemale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 128 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Troll/Male/TrollMale.m2 | races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ | 245 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |
| — | Character/Troll/Male/TrollMale.m2 | races-extras/assets/mpq/patch-ZZZZZY.MPQ | 130 | —,—,—,—,— | —,—,—,—,— | — → — → — → — → — | — | — | false | false | — | missing-key:36,37,38,39,40 |

未归属种族的行（race 为 —）来自 MPQ 里的 stock HD 模型或无法按路径 token 归属的模型，仅作参照，不计入种族覆盖。

### skin 读取备注（不影响 eligible）

- `Character/NightElf/Male/NightElfMale.m2`: missing:Character/NightElf/Male/NightElfMale00.skin
- `Character/Tuskarr/Male/TuskarrMale.m2`: missing:Character/Tuskarr/Male/TuskarrMale00.skin
- `Character/Vrykul/Male/VrykulMale.m2`: missing:Character/Vrykul/Male/VrykulMale00.skin; missing:Character/Vrykul/Male/VrykulMale01.skin; missing:Character/Vrykul/Male/VrykulMale02.skin
- `Creature/Murloc/MurlocPlayer.m2`: missing:Creature/Murloc/MurlocPlayer00.skin; missing:Creature/Murloc/MurlocPlayer01.skin
- `Creature/WhimMurloc/WhimPlayer.m2`: missing:Creature/WhimMurloc/WhimPlayer00.skin
- `Character/Furbolg/FurbolgRace.m2`: missing:Character/Furbolg/FurbolgRace00.skin
- `Creature/FacelessOne/FacelessPlayer.m2`: missing:Creature/FacelessOne/FacelessPlayer00.skin; missing:Creature/FacelessOne/FacelessPlayer01.skin; missing:Creature/FacelessOne/FacelessPlayer02.skin; missing:Creature/FacelessOne/FacelessPlayer03.skin
- `Creature/FacelessOne/FacelessPlayer.m2`: missing:Creature/FacelessOne/FacelessPlayer00.skin; missing:Creature/FacelessOne/FacelessPlayer01.skin; missing:Creature/FacelessOne/FacelessPlayer02.skin; missing:Creature/FacelessOne/FacelessPlayer03.skin
- `Creature/Banshee/BansheePlayer.m2`: missing:Creature/Banshee/BansheePlayer00.skin; missing:Creature/Banshee/BansheePlayer01.skin; missing:Creature/Banshee/BansheePlayer02.skin; missing:Creature/Banshee/BansheePlayer03.skin
- `Creature/Banshee/BansheePlayer.m2`: missing:Creature/Banshee/BansheePlayer00.skin; missing:Creature/Banshee/BansheePlayer01.skin; missing:Creature/Banshee/BansheePlayer02.skin; missing:Creature/Banshee/BansheePlayer03.skin
- `custom/mantid/mt00/mantid.m2`: missing:custom/mantid/mt00/mantid00.skin; missing:custom/mantid/mt00/mantid01.skin; missing:custom/mantid/mt00/mantid02.skin; missing:custom/mantid/mt00/mantid03.skin
- `custom/mantid/mt00/mantid.m2`: missing:custom/mantid/mt00/mantid00.skin; missing:custom/mantid/mt00/mantid01.skin; missing:custom/mantid/mt00/mantid02.skin; missing:custom/mantid/mt00/mantid03.skin
- `custom/kyrian/native/kyrianfemale.m2`: missing:custom/kyrian/native/kyrianfemale00.skin
- `custom/kyrian/native/kyrianfemale.m2`: missing:custom/kyrian/native/kyrianfemale00.skin
- `custom/kyrian/native/kyrianmale.m2`: missing:custom/kyrian/native/kyrianmale00.skin
- `custom/kyrian/native/kyrianmale.m2`: missing:custom/kyrian/native/kyrianmale00.skin
- `custom/ethereal/e/etherial.m2`: missing:custom/ethereal/e/etherial00.skin; missing:custom/ethereal/e/etherial01.skin; missing:custom/ethereal/e/etherial02.skin; missing:custom/ethereal/e/etherial03.skin
- `custom/ethereal/e/etherial.m2`: missing:custom/ethereal/e/etherial00.skin; missing:custom/ethereal/e/etherial01.skin; missing:custom/ethereal/e/etherial02.skin; missing:custom/ethereal/e/etherial03.skin
- `custom/hozen/unknown/536927.m2`: missing:custom/hozen/unknown/53692700.skin; missing:custom/hozen/unknown/53692701.skin; missing:custom/hozen/unknown/53692702.skin; missing:custom/hozen/unknown/53692703.skin
- `custom/hozen/unknown/536927.m2`: missing:custom/hozen/unknown/53692700.skin; missing:custom/hozen/unknown/53692701.skin; missing:custom/hozen/unknown/53692702.skin; missing:custom/hozen/unknown/53692703.skin
- `Character/BloodElf/Female/BloodElfFemale.m2`: missing:Character/BloodElf/Female/BloodElfFemale00.skin
- `Character/BloodElf/Female/BloodElfFemale.m2`: missing:Character/BloodElf/Female/BloodElfFemale00.skin
- `Character/BloodElf/Male/BloodElfMale.m2`: missing:Character/BloodElf/Male/BloodElfMale00.skin
- `Character/BloodElf/Male/BloodElfMale.m2`: missing:Character/BloodElf/Male/BloodElfMale00.skin
- `Character/Draenei/Female/DraeneiFemale.m2`: missing:Character/Draenei/Female/DraeneiFemale00.skin
- `Character/Draenei/Female/DraeneiFemale.m2`: missing:Character/Draenei/Female/DraeneiFemale00.skin
- `Character/Draenei/Male/DraeneiMale.m2`: missing:Character/Draenei/Male/DraeneiMale00.skin
- `Character/Draenei/Male/DraeneiMale.m2`: missing:Character/Draenei/Male/DraeneiMale00.skin
- `Character/Dwarf/Female/DwarfFemale.m2`: missing:Character/Dwarf/Female/DwarfFemale00.skin
- `Character/Dwarf/Female/DwarfFemale.m2`: missing:Character/Dwarf/Female/DwarfFemale00.skin
- `Character/Dwarf/Male/DwarfMale.m2`: missing:Character/Dwarf/Male/DwarfMale00.skin
- `Character/Dwarf/Male/DwarfMale.m2`: missing:Character/Dwarf/Male/DwarfMale00.skin
- `Character/Gnome/Female/GnomeFemale.m2`: missing:Character/Gnome/Female/GnomeFemale00.skin
- `Character/Gnome/Female/GnomeFemale.m2`: missing:Character/Gnome/Female/GnomeFemale00.skin
- `Character/Gnome/Male/GnomeMale.m2`: missing:Character/Gnome/Male/GnomeMale00.skin
- `Character/Gnome/Male/GnomeMale.m2`: missing:Character/Gnome/Male/GnomeMale00.skin
- `Character/Human/Female/HumanFemale.m2`: missing:Character/Human/Female/HumanFemale00.skin
- `Character/Human/Female/HumanFemale.m2`: missing:Character/Human/Female/HumanFemale00.skin
- `Character/Human/Male/HumanMale.m2`: missing:Character/Human/Male/HumanMale00.skin
- `Character/Human/Male/HumanMale.m2`: missing:Character/Human/Male/HumanMale00.skin
- `Character/NightElf/Female/NightElfFemale.m2`: missing:Character/NightElf/Female/NightElfFemale00.skin
- `Character/NightElf/Female/NightElfFemale.m2`: missing:Character/NightElf/Female/NightElfFemale00.skin
- `Character/NightElf/Male/NightElfMale.m2`: missing:Character/NightElf/Male/NightElfMale00.skin
- `Character/Orc/Female/OrcFemale.m2`: missing:Character/Orc/Female/OrcFemale00.skin
- `Character/Orc/Female/OrcFemale.m2`: missing:Character/Orc/Female/OrcFemale00.skin
- `Character/Orc/Male/OrcMale.m2`: missing:Character/Orc/Male/OrcMale00.skin
- `Character/Orc/Male/OrcMale.m2`: missing:Character/Orc/Male/OrcMale00.skin
- `Character/Scourge/Female/ScourgeFemale.m2`: missing:Character/Scourge/Female/ScourgeFemale00.skin
- `Character/Scourge/Female/ScourgeFemale.m2`: missing:Character/Scourge/Female/ScourgeFemale00.skin
- `Character/Scourge/Male/ScourgeMale.m2`: missing:Character/Scourge/Male/ScourgeMale00.skin
- `Character/Scourge/Male/ScourgeMale.m2`: missing:Character/Scourge/Male/ScourgeMale00.skin
- `Character/Tauren/Female/TaurenFemale.m2`: missing:Character/Tauren/Female/TaurenFemale00.skin
- `Character/Tauren/Female/TaurenFemale.m2`: missing:Character/Tauren/Female/TaurenFemale00.skin
- `Character/Tauren/Male/TaurenMale.m2`: missing:Character/Tauren/Male/TaurenMale00.skin
- `Character/Tauren/Male/TaurenMale.m2`: missing:Character/Tauren/Male/TaurenMale00.skin
- `Character/Troll/Female/TrollFemale.m2`: missing:Character/Troll/Female/TrollFemale00.skin
- `Character/Troll/Female/TrollFemale.m2`: missing:Character/Troll/Female/TrollFemale00.skin
- `Character/Troll/Male/TrollMale.m2`: missing:Character/Troll/Male/TrollMale00.skin
- `Character/Troll/Male/TrollMale.m2`: missing:Character/Troll/Male/TrollMale00.skin

## 键明细（出现过 36..40 链的模型：index / parent / pivot）

### Thin Human / Forgotten, Thin Twins — `custom/thintwins/native/male/thintwinsmirrormale.m2`（races-extras/assets/mpq/patch-ZZZZZY.MPQ）

eligible=true，appended=false，rest=flare，skip=—

| key | index | parent | pivot.x | pivot.y | pivot.z |
| --- | --- | --- | --- | --- | --- |
| 36 | 24 | 16 | -0.1299 | -0.0000 | 1.4272 |
| 37 | 31 | 24 | -0.1277 | -0.0000 | 1.2771 |
| 38 | 41 | 31 | -0.1279 | -0.0000 | 1.0372 |
| 39 | 50 | 41 | -0.1297 | -0.0000 | 0.7874 |
| 40 | 101 | 50 | -0.1344 | -0.0000 | 0.5437 |
| 4 | 3 | 1 | 0.0197 | -0.0006 | 1.2602 |

| tip | x | y | z |
| --- | --- | --- | --- |
| tip[36] | -0.1277 | -0.0000 | 1.2771 |
| tip[37] | -0.1279 | -0.0000 | 1.0372 |
| tip[38] | -0.1297 | -0.0000 | 0.7874 |
| tip[39] | -0.1344 | -0.0000 | 0.5437 |
| tip[40] | -0.1344 | -0.0000 | 0.2737 |

### Venthyr — `custom/venthyr/native/vampire_female.m2`（races-extras/intermediates/kv_out/patch）

eligible=true，appended=false，rest=flare，skip=—

| key | index | parent | pivot.x | pivot.y | pivot.z |
| --- | --- | --- | --- | --- | --- |
| 36 | 37 | 23 | -0.3448 | 0.0000 | 2.4609 |
| 37 | 51 | 37 | -0.3737 | 0.0000 | 2.0688 |
| 38 | 85 | 51 | -0.4246 | 0.0000 | 1.7319 |
| 39 | 108 | 85 | -0.5103 | 0.0000 | 1.3096 |
| 40 | 123 | 108 | -0.6659 | 0.0000 | 0.7763 |
| 4 | 9 | 7 | 0.0037 | 0.0000 | 1.7946 |

| tip | x | y | z |
| --- | --- | --- | --- |
| tip[36] | -0.3737 | 0.0000 | 2.0688 |
| tip[37] | -0.4246 | 0.0000 | 1.7319 |
| tip[38] | -0.5103 | 0.0000 | 1.3096 |
| tip[39] | -0.6659 | 0.0000 | 0.7763 |
| tip[40] | -0.6659 | 0.0000 | 0.5063 |

### Venthyr — `custom/venthyr/native/vampire_male.m2`（races-extras/intermediates/kv_out/patch）

eligible=true，appended=false，rest=flare，skip=—

| key | index | parent | pivot.x | pivot.y | pivot.z |
| --- | --- | --- | --- | --- | --- |
| 36 | 49 | 36 | -0.3448 | 0.0000 | 2.4609 |
| 37 | 58 | 49 | -0.3737 | 0.0000 | 2.0688 |
| 38 | 95 | 58 | -0.4246 | 0.0000 | 1.7319 |
| 39 | 119 | 95 | -0.5103 | 0.0000 | 1.3096 |
| 40 | 134 | 119 | -0.6659 | 0.0000 | 0.7763 |
| 4 | 11 | 7 | 0.0037 | 0.0000 | 1.7946 |

| tip | x | y | z |
| --- | --- | --- | --- |
| tip[36] | -0.3737 | 0.0000 | 2.0688 |
| tip[37] | -0.4246 | 0.0000 | 1.7319 |
| tip[38] | -0.5103 | 0.0000 | 1.3096 |
| tip[39] | -0.6659 | 0.0000 | 0.7763 |
| tip[40] | -0.6659 | 0.0000 | 0.5063 |

### Slime Giant — `custom/slimegiant/unknown/3490792.m2`（races-extras/assets/faun_fix_patch）

eligible=true，appended=false，rest=flare，skip=—

| key | index | parent | pivot.x | pivot.y | pivot.z |
| --- | --- | --- | --- | --- | --- |
| 36 | 94 | 8 | -0.4072 | 0.0000 | 2.0365 |
| 37 | 112 | 94 | -0.4072 | 0.0000 | 1.6463 |
| 38 | 117 | 112 | -0.4072 | 0.0000 | 1.3621 |
| 39 | 157 | 117 | -0.4072 | 0.0000 | 1.0282 |
| 40 | 185 | 157 | -0.4072 | 0.0000 | 0.6938 |
| 4 | 2 | 1 | -0.0302 | 0.0007 | 1.3901 |

| tip | x | y | z |
| --- | --- | --- | --- |
| tip[36] | -0.4072 | 0.0000 | 1.6463 |
| tip[37] | -0.4072 | 0.0000 | 1.3621 |
| tip[38] | -0.4072 | 0.0000 | 1.0282 |
| tip[39] | -0.4072 | 0.0000 | 0.6938 |
| tip[40] | -0.4072 | 0.0000 | 0.4238 |

### Slime Giant — `custom/slimegiant/unknown/3490792.m2`（races-extras/assets/mpq/patch-ZZZZA.MPQ）

eligible=true，appended=false，rest=flare，skip=—

| key | index | parent | pivot.x | pivot.y | pivot.z |
| --- | --- | --- | --- | --- | --- |
| 36 | 94 | 8 | -0.4072 | 0.0000 | 2.0365 |
| 37 | 112 | 94 | -0.4072 | 0.0000 | 1.6463 |
| 38 | 117 | 112 | -0.4072 | 0.0000 | 1.3621 |
| 39 | 157 | 117 | -0.4072 | 0.0000 | 1.0282 |
| 40 | 185 | 157 | -0.4072 | 0.0000 | 0.6938 |
| 4 | 2 | 1 | -0.0302 | 0.0007 | 1.3901 |

| tip | x | y | z |
| --- | --- | --- | --- |
| tip[36] | -0.4072 | 0.0000 | 1.6463 |
| tip[37] | -0.4072 | 0.0000 | 1.3621 |
| tip[38] | -0.4072 | 0.0000 | 1.0282 |
| tip[39] | -0.4072 | 0.0000 | 0.6938 |
| tip[40] | -0.4072 | 0.0000 | 0.4238 |

### 未归属 — `Character/NightElf/Male/NightElfMale.m2`（races-extras/assets/mpq/patch-ZZZZZ-HD.MPQ）

eligible=true，appended=false，rest=flare，skip=—

| key | index | parent | pivot.x | pivot.y | pivot.z |
| --- | --- | --- | --- | --- | --- |
| 36 | 22 | 16 | -0.2418 | 0.0000 | 1.9015 |
| 37 | 28 | 22 | -0.2418 | 0.0000 | 1.6043 |
| 38 | 36 | 28 | -0.2418 | 0.0000 | 1.3071 |
| 39 | 44 | 36 | -0.2418 | 0.0000 | 1.0099 |
| 40 | 108 | 44 | -0.2418 | 0.0000 | 0.7126 |
| 4 | 3 | 1 | -0.0023 | 0.0000 | 1.5371 |

| tip | x | y | z |
| --- | --- | --- | --- |
| tip[36] | -0.2418 | 0.0000 | 1.6043 |
| tip[37] | -0.2418 | 0.0000 | 1.3071 |
| tip[38] | -0.2418 | 0.0000 | 1.0099 |
| tip[39] | -0.2418 | 0.0000 | 0.7126 |
| tip[40] | -0.2418 | 0.0000 | 0.4426 |

## 1502..1510 geoset（只记录，不参与 eligible）

| geoset | 命中模型数 | 模型（最多列 6 个） |
| --- | --- | --- |
| 1502 | 3 | custom/slimegiant/unknown/3490792.m2; custom/slimegiant/unknown/3490792.m2; custom/thintwins/native/male/thintwinsmirrormale.m2 |
| 1503 | 3 | custom/slimegiant/unknown/3490792.m2; custom/slimegiant/unknown/3490792.m2; custom/thintwins/native/male/thintwinsmirrormale.m2 |
| 1504 | 3 | custom/slimegiant/unknown/3490792.m2; custom/slimegiant/unknown/3490792.m2; custom/thintwins/native/male/thintwinsmirrormale.m2 |
| 1505 | 3 | custom/slimegiant/unknown/3490792.m2; custom/slimegiant/unknown/3490792.m2; custom/thintwins/native/male/thintwinsmirrormale.m2 |
| 1506 | 3 | custom/slimegiant/unknown/3490792.m2; custom/slimegiant/unknown/3490792.m2; custom/thintwins/native/male/thintwinsmirrormale.m2 |
| 1507 | 1 | custom/thintwins/native/male/thintwinsmirrormale.m2 |
| 1508 | 1 | custom/thintwins/native/male/thintwinsmirrormale.m2 |
| 1509 | 1 | custom/thintwins/native/male/thintwinsmirrormale.m2 |
| 1510 | 1 | custom/thintwins/native/male/thintwinsmirrormale.m2 |

## RACES.md 覆盖：skip:missing-model（69 个种族）

「missing-model」= 本次 roots 内没找到模型文件，**不等于**该种族没有模型。候选虚拟路径按 `Engine/Source/Retail/{Ethereal,Centaur,SlimeGiant}.h` 的 Path(id) 约定（传 body FileDataID）给出；没有约定的记 —。

| race | race id | 候选虚拟路径 | skip |
| --- | --- | --- | --- |
| Zandalari Troll | 12 | — | missing-model |
| Worgen | 13 | — | missing-model |
| High Elf | 14 | — | missing-model |
| Kul Tiran | 16 | — | missing-model |
| Taunka | 17 | — | missing-model |
| Vulpera (classic) | 19 | — | missing-model |
| Pandaren | 20/29 | — | missing-model |
| Naga | 21 | — | missing-model |
| Broken | 22 | — | missing-model |
| Fel Orc | 23 | — | missing-model |
| Forest Troll | 24 | — | missing-model |
| Ice Troll | 25 | — | missing-model |
| Skeleton | 26 | — | missing-model |
| Earthen (classic) | 27 | — | missing-model |
| Drakkari Troll | 28 | — | missing-model |
| Forgotten | 32/33 | — | missing-model |
| Northrend Skeleton | 42 | — | missing-model |
| Leper Troll | 45 | — | missing-model |
| Troglodyte | 46 | — | missing-model |
| Alpha Worgen | 47 | — | missing-model |
| Dark Iron Dwarf | 48 | — | missing-model |
| Mag'har Orc | 49 | — | missing-model |
| Undead Gnome | 51 | — | missing-model |
| Orc (alt) | 52 | — | missing-model |
| Ogre | 53 | — | missing-model |
| Dracthyr | 54/58 | — | missing-model |
| Eredar | 55 | — | missing-model |
| Harpy | 56 | — | missing-model |
| Alpha Goblin | 57 | — | missing-model |
| Void Elf | 59 | — | missing-model |
| Illidari Blood Elf | 60 | — | missing-model |
| Illidari Night Elf | 61 | — | missing-model |
| Lightforged Draenei | 62 | — | missing-model |
| Nightborne | 63 | — | missing-model |
| Highmountain Tauren | 66 | — | missing-model |
| Mechagnome | 67 | — | missing-model |
| Earthen | 68/69 | — | missing-model |
| Haranir | 70/71 | — | missing-model |
| Skyborne | 72/77 | — | missing-model |
| Vulpera | 74 | — | missing-model |
| Jinyu | 78 | — | missing-model |
| Arakkoa | 79 | — | missing-model |
| Darkfallen | 80/81 | — | missing-model |
| Sethrak | 82 | — | missing-model |
| Gnoll | 83 | — | missing-model |
| Two-Headed Ogre | 85 | — | missing-model |
| Sureki | 86 | — | missing-model |
| Qiraji | 88 | — | missing-model |
| Dreadlord | 89 | — | missing-model |
| Titan (F) | 91 | — | missing-model |
| Wretched | 92 | — | missing-model |
| Fungarian | 93 | — | missing-model |
| Snagtooth | 94 | — | missing-model |
| Saberon | 97 | — | missing-model |
| Drakonid | 98/100 | — | missing-model |
| Drakkin | 99 | — | missing-model |
| Grummle | 103 | — | missing-model |
| Gilgoblin (Unshackled) | 105 | — | missing-model |
| Quillboar | 108 | — | missing-model |
| Sporeling | 111 | — | missing-model |
| Stormforged | 114 | — | missing-model |
| Satyr | 117 | — | missing-model |
| Elune's Chosen | 118 | — | missing-model |
| Mo'arg | 119 | — | missing-model |
| Nerubian | 120 | — | missing-model |
| Lich | 122 | — | missing-model |
| Mogu | 123 | — | missing-model |
| Lost One | 125 | — | missing-model |
| Tortollan | 126 | — | missing-model |

## Path(id) 约定候选（已验证均未在本次 roots 命中）

| 候选虚拟路径 | 来源 | 约定头 | 命中 |
| --- | --- | --- | --- |
| retail/ethereal/5926159.m2 | body-id | Engine/Source/Retail/Ethereal.h | false |
| retail/ethereal/6152557.m2 | body-id | Engine/Source/Retail/Ethereal.h | false |
| retail/ethereal/6254042.m2 | body-id | Engine/Source/Retail/Ethereal.h | false |
| retail/ethereal/109.m2 | race-id | Engine/Source/Retail/Ethereal.h | false |
| retail/centaur/4036647.m2 | body-id | Engine/Source/Retail/Centaur.h | false |
| retail/centaur/4081379.m2 | body-id | Engine/Source/Retail/Centaur.h | false |
| retail/centaur/75.m2 | race-id | Engine/Source/Retail/Centaur.h | false |
| retail/centaur/102.m2 | race-id | Engine/Source/Retail/Centaur.h | false |
| retail/slimegiant/3490792.m2 | body-id | Engine/Source/Retail/SlimeGiant.h | false |
| retail/slimegiant/104.m2 | race-id | Engine/Source/Retail/SlimeGiant.h | false |

## 数据来源与免责

- 默认 roots：仓库内可发现的成品散目录（`races-extras/assets/faun_fix_patch`、`races-extras/intermediates/kv_out/patch`）与 `races-extras/assets/mpq` 下的全部 MPQ；`races-extras/sources/**` 等提取临时目录、doodad/item 模型不在默认范围（可用 `--root` 追加）。
- 角色/模型归属：RACES.md 的 Id 表给 race id；散装/MPQ 模型的种族归属按路径 token 推断（JSON `raceMatch` 记录命中的 token），是启发式，不是 DBC 反查。
- 运行时 `Path(id)` 实际以 body FileDataID 调用（Ethereal Bodies 5926159/6152557/6254042，Centaur 4036647/4081379，Slime Giant 3490792）；TECH 示例里 `retail/ethereal/109.m2` 用的是 race id。两种写法都列为候选虚拟路径并查过，均未命中。
- 本审计只覆盖本次 roots 内可读到的文件；找不到的种族一律 `skip:missing-model`，不猜判。
- M2/skin 的解析只读；未修改任何 MPQ、模型或运行期源码。
- 外部旁证（一次性人工探查，不属默认 roots、不由本脚本复算）：开发机活客户端 `D:/Game/ascension-live - 副本/Data` 的顶层 MPQ listfile（约 11 万个 .m2 名）与 `Data/Retail/Cache/Retail/wow-d718abcc…/decoded/2/strict`（4677 个文件）均未找到 6 个 body FileDataID 的 retail 模型。
- 备注：race ids come from RACES.md; race attribution for loose/MPQ models is a path-token heuristic (raceMatch records the token).
- 备注：missing-model means no file was found in the scanned roots, not that the race has no model.
- 备注：TECHNICAL.md section 7 says 8 keys, but Detect only reads 6 keys: chain 36..40 and spine key 4; this report lists those 6.
- 备注：Path(id) in the C++ headers is called with a body FileDataID (Ethereal/Centaur/SlimeGiant Bodies), not a race id; both spellings were tried as candidate virtual paths.
- 备注：geosets 1502..1510 are recorded only and never affect eligible.

