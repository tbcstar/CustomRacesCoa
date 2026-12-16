# 实机验证清单（自建 CoA64 + 服务端）

## 0. 编译硬性要求（64 位客户端 exe 图标）

- **exe 图标固定**取自 `D:\DSH-source\CoA-Client\dist-new\icon-verify-20261204a` 的 7 张 PNG（`size-016/024/032/048/064/128/256.png`），由 `scripts\make_waystone_icon.py` 生成 `src\customracescoa\waystone.ico`；不得改用其它图标源（旧的 circular96 备份为 `waystone.ico.bak-circular96`）。
- `src\customracescoa\CMakeLists.txt` 在 configure 时自动运行该脚本重建 `waystone.ico`（`waystone.rc` 把它编进 exe），缺图或校验失败直接 FATAL。
- 每次构建前校验：`py -3.12 scripts\make_waystone_icon.py --check` 必须输出 `OK`。

前置：
1. 服务端已部署包内 DBC（`Data/dbc` 整套）、`p1_races.sql`、`p1_racial.sql`，`CoACustomRaces.Enable = 1` 并重启。
2. 客户端用 `scripts\prepare-test-client.ps1` 生成测试目录（`Data`/`Interface`/`x64` 为只读 junction），
   `scripts\apply-client-patches.ps1 -ClientDir <测试目录> -Set minimal -Apply` 应用补丁。
3. 自建 `Wow64.exe` 覆盖测试目录的 `CoA64.exe`。

## A. 启动与登录

| 步骤 | 预期 |
|---|---|
| 启动测试客户端 | 进到登录界面；`Errors\` 无新崩溃日志 |
| 登录账号、角色列表 | 请求成功；若有外观数据，抓包/日志可见 `SMSG_CHAR_ENUM` 尾部块 |

## B. 建号（14/12/20/29）

| 步骤 | 预期 |
|---|---|
| 建 14 高等精灵（任一职业） | 创建成功，出生点为泰达希尔（种族 4 模板的 6 个职业）或 Elwynn（模板没有的职业） |
| 建 12 赞达拉巨魔 | 创建成功，出生点 Durotar |
| 建 20 / 29 熊猫人 | 创建成功，20 联盟（Elwynn）、29 部落（Durotar） |
| 观察角色列表 | 三个种族模型/皮肤显示正常；列表不报错 |
| 服务端日志 | `CoA Custom Races: extra playable races enabled` |
| 数据库 | `playercreateinfo`/`player_race_stats`/`ascension_custom_class_race` 有对应种族行；创建后 `character_retail_look`（若客户端发了 `RLK1`）与 `character_body_shape`（若有 `BSH1`）出现该 guid 行 |

## C. 种族天赋

| 步骤 | 预期 |
|---|---|
| 14 号登录 | 学会 Quel'dorei Meditation / Swiftness of the Rangers / Bow Specialization / Enchanting Specialization |
| 12 号登录 | 学会 Regeneratin' / City of Gold / Pterrordax Swoop / Embrace of the Loa；Embrace 打开 Loa 选择菜单（110564–110569），选一个后学会 |
| 20/29 号登录 | 学会 Quaking Palm / Epicurean / Gourmand / Bouncy / Inner Peace |
| 任意自定义种族 | 不再拥有原版种族天赋技能线（登录同步会剥离） |

## D. 外观与重登

| 步骤 | 预期 |
|---|---|
| 创建时选择身体滑条/Retail 外观（若界面提供） | 服务端落库；重登保持 |
| 登录后周围玩家看到的外观 | 登录/切换时收到 `SMSG_ESTERIA_RETAIL_LOOK`(0x576)/`SMSG_ESTERIA_BODY_SHAPE`(0x575) |
| 重登 | 外观保持（`character_body_shape`/`character_retail_look` 读取成功） |
| Haranir 70/71 | 首次创建无 `HRC1` 解析 → 首登外观默认；落库后（或人为写库）重登带 `extraAppearance`，HXE2 尾段生效 |

## E. 换装/外观回归

| 步骤 | 预期 |
|---|---|
| 穿戴/脱下装备 | 模型正常，无花屏/错位 |
| 使用 Two Forms（Worgen/Dracthyr，若已实现） | 形态切换后周围玩家收到新外观，重登保持 |

## F. 失败时收集

- 客户端：`Errors\*.txt`、`Logs\`、`WTF\Config.wtf`（renderer 设置）。
- 服务端：worldserver 控制台日志、`characters` 库三张外观表与 `characters.extraAppearance`。
- 网络：登录/建号/枚举三个包中 `RLK1`/`BSH1`/`HXE1`/`HXE2`/`BSE1`/`RLE1`/`RLP1` 是否出现。

## 已打 P1 补丁的测试客户端（2026-12-01）

- 客户端：`test-client-coa64`（live 数据只读引用，`Data\patch-ZZZZZZ.MPQ` 为最小 P1 补丁，见 build-record）。
- 创建界面应出现：High Elf、Zandalari Troll、Pandaren（20/29）。
- 建号 14/12/20/29 → 检查模型/贴图/动画（High Elf 用血精灵模型）、起始装备与动作条、Zandalari 弓显示。
- 重登后外观保持；阵营/出生点若与预期相反（20 应为联盟 Elwynn、29 应为部落 Durotar），记录并回报服务端映射问题。
