# r21 斗篷弹簧物理 — 实机取证指引（≤6 步）

> 状态：**待人工实机验证**。本指引只给出可照做的取证步骤，不代表任何实机项已通过。离线门禁与契约测试结论见本轮 dev 回复的 [Verification evidence] 与 QA 报告；审计结论见 [CAPE-AUDIT.md](CAPE-AUDIT.md)（机器可读：`cape-audit.json`）。
> 对应 AC：AC-7（实机表现）、AC-8/9/10 的运行期半边、AC-14（性能/日志）、AC-15（不覆盖部署件）、AC-16（本指引）。

## 准备（不计入六步）

1. **验收副本**：用本轮验收构建的 exe，复制到一个**新的**验收目录（例如 `D:\Game\r21-verify\CoA64.exe`），不要覆盖部署件。路径 / size / mtime / SHA256 由 QA 或验收阶段记录。
2. **哈希核对**（只读）——部署件必须保持基线：
   - 部署件文件：`D:\Game\ascension-live - 副本\CoA64.exe`
   - 期望 SHA256：`A69803D26AE86408F82AB3AE9E7FB783879450954C612AAA37DC10AD9E69A51C`
   - PowerShell：`Get-FileHash -Algorithm SHA256 'D:\Game\ascension-live - 副本\CoA64.exe'`；同一个命令再对验收副本执行一次并抄下。
3. **登录一个审计 eligible 的种族**（见 CAPE-AUDIT.md 的 eligible 表，race id 来自 `RACES.md`）：
   - Thin Human / Forgotten, Thin Twins（96）— `custom/thintwins/native/male/thintwinsmirrormale.m2`，带 1502..1510 geoset
   - Venthyr（101）— `custom/venthyr/native/vampire_male.m2` / `vampire_female.m2`
   - Slime Giant（104）— `custom/slimegiant/unknown/3490792.m2`，带 1502..1506 geoset
   - 其余种族目前 `skip`（缺 key 或缺 model）；`Character/NightElf/Male/NightElfMale.m2` 是未归属的 stock HD，**不是**自定义种族，不要用它取证。
4. **默认值**：`coaCapePhysics` 为 flags=0、默认 `0`、不写 `Config.wtf`。**不要手改 Config.wtf**；`coaCapeSet` 只改内存态，所有调参可重启客户端一键清除。`enabled` 默认 1，只作软开关，总开关永远是 `coaCapePhysics`。
5. **读数**：聊天栏输入 `/console <命令>`；命令回显形如 `coaCapeSet: <name>=<value>`。每步只改一项，并由下一步或“撤销”行恢复。

## 步骤 1 — 默认关基线（回引擎动画）

- **命令**：`/console coaCapePhysics 0`（幂等，确认默认关）
- **拍什么**：角色静止站立 1 秒后，同机位的正面 + 背面截图（记为基线 A）。
- **判读**：总开关为 0 时没有本功能的驱动，斗篷保持引擎动画；记下基线姿态供步骤 6 对比。
- **撤销**：无需（已是默认 0）。

## 步骤 2 — 开启并跑动 → 拖带

- **命令**：`/console coaCapePhysics 1`
- **拍什么**：先站定 1 秒截一张（应与基线 A 一致）；再向前跑 3–5 秒（连续 3 帧或 5–10 秒录屏），随后停下。
- **判读**：跑动时斗篷明显向后拖带并跟得上身体；站定时没有自发抖动；停下后 2–3 秒内回位；没有尖刺 / 撕裂 / 穿尾。
- **撤销**：`/console coaCapePhysics 0`（或继续下一步）。

## 步骤 3 — 急停 / 原地转向 / 站定 → 回位、不入体

- **命令**：`/console coaCapeSet`（无参回显全部 18 项；只读）
- **拍什么**：命令回显截图（应含 `maxForward=0.012 maxBack=0.3 zeta=0.42 gain=2 turnMix=0.6 …`）；跑动中急停的连续帧、原地快速转 180° 的连续帧、站定 2–3 秒后的截图。
- **判读**：急停有回摆但前摆 ≤ 1.2 cm（`maxForward=0.012`），不进入身体；转向有侧向摆动且能收敛；站定姿态与基线 A 一致；无尖刺。
- **撤销**：只读，不改状态；需要停用时 `/console coaCapePhysics 0`。

## 步骤 4 — 45 码 / 不可见 → 释放并从静止重启

- **命令**：`/console coaCapeSet maxForward`（只读回显 `coaCapeSet: maxForward=0.012`，确认 1.2 cm 硬限）
- **拍什么**：
  - 45 码：用另一个玩家（或双开小号）观察其斗篷——先把对方留在 45 码外，自己在 45 码内跑动，拍对方静止画面；再走到 45 码内，拍对方恢复拖带的画面。**本地玩家自己不受 45 码裁剪**，始终参与步进。
  - 不可见：让目标进入不渲染状态（隐身 / 遮罩 / 淡出 / 角色选择或加载切换），隐身期间与重新可见后各拍一组；对照 `CAPE-AUDIT.md` 里列出的可见性谓词（隐藏位、禁用待定、alpha/alphaScale/fadeAlpha）。
- **判读**：45 码外或不可见期间该单位不再被本功能驱动（无残留拖尾、不卡在最后姿态）；回到范围内或重新可见后从静止起步，无突跳；范围内恢复拖带。
- **撤销**：只读；若异常，`/console coaCapePhysics 0`。

## 步骤 5 — customFlare 微调并恢复 0.82

- **命令**：`/console coaCapeSet customFlare 0.5`（改一项；回显 `coaCapeSet: customFlare=0.5`）
- **拍什么**：命令回显截图；同机位的站定斗篷截图（与基线 A 对比）。
- **判读**：T1 审计显示当前全部 eligible 模型 `appended=false`、rest=`flare`（0），所以改 `customFlare` **预期无可视变化**（只证明回显与可逆）。若将来审计出现 appended 模型，静止外摆应随 `customFlare` 变化（默认 0.82）。
- **撤销 / 恢复**：`/console coaCapeSet customFlare 0.82` → 回显 `coaCapeSet: customFlare=0.82`。非数字或越界会回显 `invalid number … (unchanged)` / `out of range […] (unchanged)`。

## 步骤 6 — 关总开关 → 回到默认并记录

- **命令**：`/console coaCapePhysics 0`
- **拍什么**：关闭后同一机位的静止 + 跑动 / 急停截图或连续帧（与基线 A 对比）；同时记录 `Error.txt` / `gx.log` / `vulkan.log` 是否新增错误。
- **判读**：≤1 帧回到引擎动画；跑动 / 急停 / 转向不再有本功能的拖带；站定姿态与基线 A 相同；总开关回到默认 0（`Config.wtf` 无需改动）。
- **撤销 / 收尾**：已是默认。要清掉 `coaCapeSet` 的内存调参，重启客户端即可（不会写 `Config.wtf`）。

## 待人工实机回填表（回填前一律「待人工实机验证」）

| 项 | 取证步骤 | 当前状态 |
| --- | --- | --- |
| AC-7 跑动拖带 / 急停前摆 ≤1.2 cm 不入体 / 转向侧摆收敛 / 站定回位 / 无穿尾 | 步骤 1 → 2 → 3 | 待人工实机验证 |
| AC-8/9/10 运行期半边：45 码外其他玩家不步进、不可见释放、无残留、0→1 从静止起步 | 步骤 4（逻辑半边已由 CoATests 的 `CapePhysicsWithinRangeBoundary` / `CapePhysicsVisiblePredicateTable` / `CapePhysicsReleaseClearsOnly0x80` 离线覆盖） | 待人工实机验证 |
| AC-14 运行期 p50 劣化 ≤5% 与 `Error.txt` / `gx.log` / `vulkan.log` 无新增错误 | 步骤 6 记录日志；开/关同场景同机位用现有 `perf` 控制台命令或外部计时多次采样 | 待人工实机验证 |
| AC-15 验收副本路径 / size / mtime / SHA256 与部署件哈希未变 | 准备 1–2，回填记录 | 待人工实机验证（构建哈希由验收记录） |
| AC-16 本指引六步逐项执行并附截图 / 连续帧 | 步骤 1 → 6 | 待人工实机验证 |

## 离线已证（不是实机结论）

- 默认值 / 检测 / 释放 / 限幅 / 帧率无关 / NaN / 控制面：`CoA/Tests/CapePhysicsTests.cpp` 25 个 `COA_TEST`（`out/build/x64-Release/bin/CoATests.exe CapePhysics`）。
- 源码契约：`node --test Tools/__tests__/cape_r21_contract.test.mjs`（含 flags=0 默认 0、18 名称、diff 白名单、注释预算）。
- 审计：`python Tools/coa/audit_cape_chains.py` 复算 [CAPE-AUDIT.md](CAPE-AUDIT.md)；审计脚本 unittest 在 `Tools/coa/tests/test_cape_audit.py`。
- 30 / 60 / 144 fps 的真实帧率只由离线模拟覆盖；实机帧率与 p50 以步骤 6 的记录为准。
