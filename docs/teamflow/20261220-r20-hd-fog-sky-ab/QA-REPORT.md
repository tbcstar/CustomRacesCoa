# r20 QA 复验报告 · hdPostfxFogRef 上游雾/天空判据接入

- 需求夹：`docs/teamflow/20261220-r20-hd-fog-sky-ab/`（无 PRD，验收依据 = `TECH-CHANGE.md`）
- 基线 `b953f428` · 分支 `CoA64` · 复验时间 2026-12-20 08:25–08:27（第 2 轮，针对上轮 QA-01…QA-05 的修复）
- **结论：本轮无阻塞缺陷**。上轮 3 条 P1 / 2 条 P2 全部按缺陷行自带的检测命令复验关闭（QA-05 走判据显式允许的「登记独立任务 + 修正归因」备选分支）；默认 0 逐字等价在真机 Vulkan 上复证（0/3072 通道差），部署件与工作区 exe SHA256 一致且新鲜到足以包含全部改动。
- **AC-2/3/5/6/9/10/11/13 与 §3.5 A/B 表仍为「待人工实机验证」** —— 环境限制（沙箱无法启动客户端、本模型无图像输入），非交付缺陷。在这些项补测前，r20 只能表述为「判据已接入且默认零影响」，不得表述为画面已改善。

## 一、范围与环境

- 被测改动（`git diff --name-only b953f428` 全部 5 条）：`HdFog.cpp`、`Shaders/Fog.comp`、`Shaders/Spirv.inc`、`docs/teamflow/memory.md`、`.gitignore`（carried fix，§8 声明 sha1 `a1ff7f19…`）。`HdStages.cpp/.h` 相对基线 **零 diff**（`git diff b953f428 -- …HdStages.*` 输出 0 行）。
- `git status --porcelain`：4 M（上述白名单文件）+ 1 ??（任务夹），**无**依赖目录/构建产物/缓存/密钥；根级 `Data/`、`WTF/` 已被 ignore（`.gitignore:424-425`）。
- 环境限制（非交付缺陷）：agent 沙箱无法启动 CoA64 客户端取同机位截图、无法启动浏览器、本模型无图像输入 ⇒ 像素级验收必须由用户实机完成（第七节）。

## 二、回归契约复跑（上一轮留在 `logs/teamflow/tf-mxv2rfrs-okvk6h/scripts/` 的全部探针，逐条重跑）

| # | 探针 | 命令 | 退出码 | 复跑结果（逐字） |
|---|---|---|---|---|
| 1 | 范围闸 | `node …/check-r20-scope.mjs` | 0 | `8 paths inside the whitelist or declared as carried; 1806 added lines (7 comment-only) … no donor identifier`；`70 donor files fingerprinted` |
| 2 | 范围闸自检 | `node …/check-r20-scope.mjs --self-test` | 0 | `22/22 whitelist verdicts + code/comment token split + verbatim fingerprint` |
| 3 | 契约闸 | `node …/check-r20-fogref-contract.mjs` | 0 | `54 asserts; mask 0 keeps the base expression, bits 1/2/4 are one site each, Spirv.inc matches its .comp`；Spirv sha256 `a2377675…`、834285B |
| 4 | 注释地板门 | `node …/check-r20-comment-floor.mjs` | 0 | `RESULT: PASS (5/5)` |
| 5 | 量化口径门 | `python …/check-r20-metrics-parity.py` | 0 | `RESULT: PASS (6/6)` |
| 6 | 位掩码真机 GPU 机检 | `python …/check-r20-fogref-gpu.py` | 0 | `R20 FOGREF GPU CHECK PASS`（AMD RX 9070 XT / api 1.4.367），16 条 PASS 全绿 |
| 7 | 量化脚本（同帧） | `python …/r20_metrics.py logs/…/qa2-user-before.png` | 2 | `hi245 0.77% / hi245_max 12.23% / pure255 0.00%`；AC-2 PASS、AC-3 PENDING（退出码 2 = 设计内的「待人工实机验证」） |
| 8 | 产品测试套件（node） | `node --test "Tools/__tests__/*.test.mjs"` | 1 | `# pass 24 # fail 1`；红项 `not ok 3 - no commit adds a comment run longer than the limit` |
| 9 | 同上（增量基） | `$env:COMMENT_DIFF_BASE='b953f428'; node --test …` | 0 | `# pass 25 # fail 0` ⇒ 本单增量注释 0 命中 |
| 10 | 注释棘轮 | `node Tools/comment_budget.mjs` | 0 | `OK, 353 grandfathered files` |

### 2.1 第 6 条的关键断言（「代码真的能跑」的证据）

- `mask 0`：`kFogSingle` / `kFogMarch` 对基线**逐通道位级相等**（`differing channels=0/3072`）⇒ 默认支路在本仓库引擎上原样。
- `bit 2`：天空 texel 在 `kFogSingle` 回到场景原色（0 差异，含 alpha），`kFogMarch` 天空为 `(0,0,0,1)`；非天空 texel 两 pass 均 0 差异 ⇒ AC-6「无新暗块」在 shader 层是恒等构造。
- `bit 1`：`0.998..0.99999` 三带被重分类（1152 通道变化），clear=1.0 仍判天空；单独开 bit1 会把该带**踢出**天空类（方向与 AC-2 相反，见 open 项 QA-06）。
- `bit 4`：水面 z=0/20/40 时雾对水前表面取值变化 768/896/1024 通道，天空 texel 0 变化 ⇒ 只切天。`mask 5` 地面行 0 差异。

## 三、缺陷行复验（按各行判据原文复跑，不替换等价物）

| 编号 | round-1 级 | round-2 级 | 复跑的检测命令 | 实测输出 | 判定 |
|---|---|---|---|---|---|
| QA-01 白名单外改动使两闸转红 | P1 | 已关闭 | `node …/check-r20-scope.mjs` | exit 0；`HdStages.cpp/.h` 相对 `b953f428` 0 行 diff | 关闭 |
| QA-02 部署件陈旧 | P1 | 已关闭 | `(Get-FileHash 部署).Hash -eq (Get-FileHash bin/Win/CoA64.exe).Hash` | 两侧均 `A69803D2…`；部署 mtime 08:23:20 ≥ 全部源码（HdStages.cpp 08:19:32、HdFog.cpp 08:04:57、Fog.comp 08:01:45、Spirv.inc 08:01:52） | 关闭 |
| QA-03 副产物未 ignore | P1 | 已关闭 | `git check-ignore -q Data` / `-q WTF` | 两条均 exit 0；`check-ignore -v` → `.gitignore:424:/Data/`、`:425:/WTF/` | 关闭 |
| QA-04 量化口径用错 | P2 | 已关闭 | `python …/r20_metrics.py shots/qa2-user-before.png` | `hi245 0.77%`（落在 0.75±0.2 内）；判据行 `(c[0]+c[1]+c[2])/3.0 >= 245`，`max(c)` 仅存于诊断列 | 关闭 |
| QA-05 既有基线红项归因 | P2 | 已关闭（备选分支） | `node --test Tools/__tests__/comment_budget_diff.test.mjs` | 仍 exit 1，但红项实测 = **两个**既有 offender：`HdStages.cpp:1` 5 行、`HdStages.h:1` 11 行（均 `b953f428` 引入）；`…/check-r20-comment-floor.mjs` 5/5 钉死「增量 0 命中 + 已登记 + §8.1 归因含两项」，`memory.md:22` 待办已登记 | 关闭（判据显式允许的备选） |

命中数复算 vs 修复摘要：QA-01 越界命中 1→0；QA-02 陈旧部署 1→0；QA-03 未 ignore 路径 2→0；QA-04 `max(c)` 判据 1→0（同帧 12.23%→0.77%）；QA-05 既有 offender 1（上轮报告）→2（修复摘要与实测一致，**无分歧**）。

## 四、上轮未覆盖的新增面（本轮补测）

1. **`.gitignore` carried fix 的安全性**（上轮只验「有没有 ignore」，未验「会不会误伤资产」）：新规则根级锚定（`/Data/`、`/WTF/`），`git ls-files Data/`=0、`git ls-files WTF/`=0（根级无助记文件），而 `races-extras/**/client/Data/*.MPQ` 共 241 个跟踪文件不受根级锚定影响；`git status` 仍只列白名单。
2. **部署件是否真含本单改动**（上轮只比 mtime/SHA，属间接证据）：直接读二进制，`hdPostfxFogRef` 在 `bin/Win/CoA64.exe` 偏移 15334200 命中 ⇒ 部署的确实是含新 cvar 的构建，不是同名旧包。
3. **AC-3 比较分支此前从未被执行**（上轮一律 `PENDING`）：以自身为基线 → `AC-3 PASS`（100%）；以 r18 白天图 `t2b-day-12.png` 为基线 → `[FAIL] bot35 R 32.2 >= 90% x 47.8`，exit 1 ⇒ 该分支不是橡皮章，正反向都能判。
4. **范围闸自检** `--self-test` 22/22（上轮未跑）。

## 五、架构与接口一致性（强制项）

- **按蓝图落地**：三条判据同处 `Fog.comp` 单编译单元；解码点唯一（`#define c_ref` :39 + `RefBit()` :42，使用点 :80/:91/:105/:173）；`Composite` 仍**只有一份定义**（:171）且两处调用已同步（:203 `FogPixel`、:278 pass 3），未复制 `CompositeSky`；`Parameters` 尾部追加 `Row flags`（`HdFog.cpp:43`）+ `static_assert == 37*16`（:45），C++ 侧唯一写入 `p.flags.x`（:283），注册 :470、钳位 `Int(s_ref,0,7,0)` :514、`hdFogInfo` 仅非 0 追加 ` ref=%d` :558。
- **零改动边界**：`HdFog.h`、`HdStages.cpp/.h`、`WorldFrame.cpp`、`Engine/`、`Effects.cpp` 相对 `b953f428` 全部零 diff ⇒ 公共 API 与帧序未被触碰。
- **接口一致性（静态可证）**：`OptionCVars::Register(const char*,const char*,const char*)`（`OptionCVars.h:16`）与 `Int(const CVar*,int32_t,int32_t,int32_t)`（:29）签名与调用处（`HdFog.cpp:470/:514`）一致；`Client_CVar.cpp:711`、`WorldFrame.cpp:1795-1891` 调用方未动；链接成功（exe 08:23:20）⇒ 无未解析符号。
- **重复实现检查**：`AzerothRemastered` 在本文件出现 2 次（基线 2 次）⇒ 未新增第 5 份 AR 门副本；未拆第二个 `.comp`；未新增 binding/工作图（Effects 的 4096B 预留未动）。
- 结论：**符合蓝图，无架构级缺陷**。

## 六、缺陷表（仅列本轮复验后仍 OPEN 的项）

| 编号 | 严重级(P0/P1/P2/P3) | 功能模块 | 复现步骤 | 期望行为 | 实际行为 | 关联验收项 | 检测命令 | 通过判据 |
|---|---|---|---|---|---|---|---|---|
| QA-06 | P3 | 语义观察（A/B 用） | 跑 GPU 机检并读 `bit1` 断言 | bit1 作为「天空口径」评估开关 | bit1 把 `0.998046875..0.99999` 带**踢出**天空类（1152 通道变化）⇒ 单独开 bit1 会让该带被判非天空而被雾压暗，方向与 AC-2「恢复本色」相反；§3.5 回填时不得把 bit1 当作修复项 | AC-2 / §3.5 | `python logs/teamflow/tf-mxv2rfrs-okvk6h/scripts/check-r20-fogref-gpu.py`（PASS 行 `P0.bit1 turns the 0.998..0.99999 bands into fogged pixels`） | - |
| QA-07 | P3 | 架构观察（代际副本） | 看 run 脚本目录 | 量化口径单一来源 | r18/r19/r20 各留一份 scope/metrics 脚本副本；本单按契约复制 r19 版本改名、未改判据常量，靠「复制不改常量」纪律维持一致 | §5 | - | - |
| QA-08 | P3 | 文档一致性（TECH-CHANGE） | 读 `TECH-CHANGE.md` §5.1 | 修复后只留修正版结论 | ①§5.1 出现**两个**「2.」条目：第 81 行仍写「唯一红项…`HdStages.cpp:1` 的 5 行」，与第 82 行「两个既有 offender」相抵；②第 84 行仍写 `Data/`、`WTF/`「仓库未 ignore 此二者」，而 `.gitignore:424-425` 已 ignore ⇒ 合同文档残留旧结论 | §5 / 交付文档 | `Select-String -Path docs/teamflow/20261220-r20-hd-fog-sky-ab/TECH-CHANGE.md -Pattern '唯一红项|仓库未 ignore'` | 命中 0（旧句已删或改写为现状） |

P0/P1/P2：**未发现**。

## 七、人工补测清单（环境限制，非交付缺陷）

会话内无法启动客户端、无图像输入，下列项一律未验，不得写成「已修复」：

| 验收项 | 方法 | 工具 / 前置 |
|---|---|---|
| AC-1 修前基线可复算 | 用用户原始 4 张白天图 + 21:40 图重算 top35/hi245/bottom35 | `r20_metrics.py`（口径已修正，同帧 0.77% 复现 0.75%±0.2） |
| AC-2 白天 AR 幽影谷同机位 | 部署新 exe → 14–15 点在 (45,74) 取 4 张 → top35 每通道 <200、hi245 ≤2%（剔 HUD/太阳盘）、无成片 255 | `D:\Game\ascension-live - 副本\CoA64.exe`（SHA `A69803D2…`）+ `r20_metrics.py --exclude-hud/--sun` |
| AC-3 不整体压暗 | 同上截图比对 bottom35 ≥ 基线 90%（白天线 30.4/32.4/36.7；21:40 线 28.8/26.7/28.5） | `r20_metrics.py --baseline` |
| AC-5 碎块同源判定 | 同机位并列 `hdFog 0` / `hdFogDebug 5` / `hdFogDebug 2` / `hdPostfxFogRef 2·4·6`，两红框 ROI 掩膜 | 聊天栏命令 + 截图 + r18 ROI 口径 |
| AC-6/AC-7 同源处理 | 同源则随路线 A 一并验（ROI 无深紫硬边、修前掩膜命中 ≤10%、无新暗块/光晕）；不同源则走独立方案 | 人工判读 + ROI 掩膜 |
| §3.5 A/B 结论表 | 8 组位掩码 × 6 列逐格实测回填（现全「待人工实机验证」） | `set hdPostfxFogRef N` + 同机位截图 |
| AC-9 三模式回归 | Lumenveil / 原本[Vulkan] 修前后逐像素一致、AR 不过曝、无新报错 | 截图比对 + `Logs\Error.txt` / `gx.log` / `vulkan.log` |
| AC-10 多时段/场景 | AR 夜晚、r6 沙漠、原地转向/相邻场景、21:40 (44,72) | `.hdtime` + 移动 + 截图 |
| AC-11 性能 | 同场景 p50 帧率劣化 ≤5%，无新卡顿/崩溃 | 帧率采样（外部工具） |
| AC-12 部署可核 | 已机械通过（SHA 一致 + exe 内含 `hdPostfxFogRef` + mtime 晚于源码）；**截图须出自该 exe** 仍需人工留证 | `Get-FileHash`、`node -e` 字符串命中 |
| AC-13 用户 6 步流程 | 每步一条聊天栏命令 + 截图，结束恢复默认（不改 Config.wtf） | 人工 |
| 默认基红项（QA-05 备选） | 独立需求把 `HdStages.h:1`（11 行）/`.cpp:1`（5 行）拆到 ≤2 行，再跑默认基 | 已登记 `docs/teamflow/memory.md:22` |

## 八、结论

- **工程面：通过。** 上轮 5 条缺陷按各自检测命令全部关闭；回归契约 10 项探针全绿（除设计内的 exit 1/2 语义项）；默认 0 与基线在真机 GPU 上逐通道位级相等；部署件 SHA 一致、新鲜、且二进制内确实含 `hdPostfxFogRef`。无 P0/P1/P2 缺陷。
- **验收面：待人工实机。** AC-2/3/5/6/9/10/11/13 与 §3.5 全表未验，属环境限制；在这些项补齐前，不得声称「画面已改善」，只能声称「判据已接入且默认零影响」。
- **可提交验收**：建议以本报告 + 第七节清单作为验收输入，人工补测逐项回填后关闭 AC。