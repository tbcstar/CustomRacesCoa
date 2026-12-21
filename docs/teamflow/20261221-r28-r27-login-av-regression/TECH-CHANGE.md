# r28 · 进入游戏秒崩回归（疑似 r27）— 技术变更单

基线：HEAD `ea9dd772`（含 r26 `58d065ff` 守卫与 r27 读取降级）。用户现象：新构建在点击「进入游戏」后立即弹 `Fatal Exception`（0xC0000005）；同一数据用 r21 旧构建可进。性质：tech 驱动缺陷返修，无新增功能 AC；不修改历史任务夹 PRD/ACCEPTANCE。

## 1. 背景与目标
一句话：已坐实的根因不是 r27，而是 r23 新增的 `LogSkyDiag` 两参日志调用在 MSVC x64 下因 `va_list` 就是 `char*`，把 `char text[640]` 无转换衰变绑定到了 `CGxDevice::Log(const char*, va_list)` 重载；修复=调用点 `static_cast<const char*>(text)` 让变参重载胜出，并在 `CGxDevice.h/.cpp` 的两个 `Log` 重载（声明+定义）加 `__declspec(noinline)` 保持转发外联、正确构造 va_list。同步清理同根类的 5 处裸 `char*` 两参调用，且不回归 r26/r24/r25 与 r27 目标。

## 2. 根因证据（可复算）
- 原始异常栈（`Crash.txt` 的 DBGHELP 段，不是对话框构造的二次 AV）：`ucrtbase+0x65655` → `__stdio_common_vsprintf` → `LogSkyDiag+339 (HdSky.cpp:364)` → `HD::SkyBeginDraw` → `DayNight::DNSky::Render` → 渲染主线程。
- 报告 `x64 Registers`：`RAX=R9=0x20313D796B536468`，按小端正好是 `text` 缓冲区前 8 字节 `hdSky=1 `（`68 64 53 6B 79 3D 31 20`）。`ucrtbase+0x65655` 的 `cmp byte ptr [rax],0 / inc rax` 把这个“字符串指针”当 `%s` 实参去解引用，触发 0xC0000005。口径以首次 AV 上下文与原始栈为准（需求消息里的 `rax=4 … rsp=0x9332efb8b8` 是异常分发后的线程上下文，已被 `KiUserExceptionDispatcher` 改写）。
- **重载陷阱**：MSVC x64 的 `va_list` 就是 `char*`，`char text[640]` 可无转换衰变为 `char*`。因此 `CGxDevice::Log("hdSkyDiag %s\n", text)` 的重载决议选中的是 `Log(const char*, va_list)`（`?Log@CGxDevice@@SAXPEBDPEAD@Z`），而不是变参重载（`?Log@CGxDevice@@SAXPEBDZZ`）。`_vsnprintf` 把 `text` 的字节当成 va_list 取参，`%s` 于是得到 `0x20313D796B536468`。LTCG 内联让故障在这条路径上直接暴露，`noinline` 本身不改变重载绑定。
- 修复前 exe：`LogSkyDiag` 区间内直接出现 `__stdio_common_vsprintf`（坏的 va_list 重载被内联进同一函数），没有对外部 `Log` 的重载调用可区分正确性。
- **修复后最终 exe 反汇编**（`bin/Win/CoA64.exe`，dumpbin，`LogSkyDiag` `0x140953890..0x1409539cf`）：`lea rdx,[rsp+20h]`（`&text`）→ `call ?Log@CGxDevice@@SAXPEBDZZ`（变参重载胜出，地址 `0x1400f05b0`）；区间内无 `__stdio_common_vsprintf`，也没有对 `?Log@CGxDevice@@SAXPEBDPEAD@Z` 的调用。变参 `Log` 在 `0x1400f05b0` 用 `mov qword ptr [rsp+10h],rdx` → `lea rdx,[rsp+38h]` → `call ?Log@CGxDevice@@SAXPEBDPEAD@Z` 正确转发；`__stdio_common_vsprintf` 只出现在 va_list 重载 `0x1400f0500` 的区间。
- 为什么只在本次构建：`CMakeLists.txt:42-43` 开启 LTCG/IPA；r23 `aa446694` 新增 `LogSkyDiag`，r21 旧构建没有它。r26+r27 首次把它带入正式构建，登录后天空着色器仍 `compiling` 时第一帧日志即触发。
- 排除 r27：`MissingFiles.txt` 无 `(from '` 行，`g_sfileReadFailedHook` 零触发；崩溃栈无 `CMapArea/CMap::Load/ProcessIffChunks/AsyncFile/BLP`，`Error.txt` 0 B；r27 的 `m_loadFailed` 状态不在路径上。r26 的 `CharacterComponent.cpp` 也不在栈上。

## 3. 影响面
| 文件 | 改动 |
| --- | --- |
| `Engine/Source/Gx/CGxDevice/CGxDevice.h` | 两个 `CGxDevice::Log` 重载声明加 `__declspec(noinline)` |
| `Engine/Source/Gx/CGxDevice/CGxDevice.cpp` | 对应两个定义加 `__declspec(noinline)`，禁止 LTCG 内联两级转发 |
| `WoW/Source/WorldClient/HD/HdSky.cpp:364` | 唯一改动行：第二参 `static_cast<const char*>(text)`，排除 `va_list` 重载 |
| `Engine/Source/Gx/CGxDeviceVulkan/CGxDeviceVulkan.cpp:102` | 同根类：`error` 加 `static_cast<const char*>` |
| `Engine/Source/Gx/CGxDeviceD3d9Ex/CGxDeviceD3d9Ex.cpp:3164,3491` | 同根类：`message`、`error` 加 `static_cast<const char*>` |
| `Engine/Source/Gx/CGxDeviceD3d/CGxDeviceD3d.cpp:3192,3544` | 同根类：`message`、`error` 加 `static_cast<const char*>` |
| `Tools/__tests__/r28_gxlog_noinline.test.mjs` | 新增离线源契约：重载注解、HdSky/HdFog 调用、r27/r26/r25 守卫、以及全源码裸 `char*` 两参调用扫描 |
| `docs/teamflow/20261221-r28-r27-login-av-regression/scripts/check-r28-contract.mjs` | 新增构建物门禁：`LogSkyDiag` 必须外联调用变参重载符号/地址（只认 `?Log@CGxDevice@@SAXPEBDZZ` 与其地址），且不得内联出现 `__stdio_common_vsprintf`；self-test 含 va_list 负例 |
| `Tools/__tests__/r23_sky_fogfast_contract.test.mjs`、`docs/teamflow/20261221-r23-hd-sky-fogfast-rework/scripts/check-r23-contract.mjs` | 仅同步 `HdSky.cpp:364` 的 cast 调用行 |
| `Tools/__tests__/r24_body_shape_contract.test.mjs` | 精确追加 r28 任务夹前缀与 Gx/HdSky/门禁/源测试路径；`FORBIDDEN` 的 Gx 整体禁令改为只负向豁免 5 个 Gx 文件 |
| `docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-contract.mjs` | `R28_FACE` 精确追加 5 个 Gx 文件 + HdSky.cpp |
| `docs/teamflow/20261221-r26-hairtex-nullguard/scripts/check-r26-contract.mjs` | `R28_FACE` 精确豁免 HD/Gx 零 diff 与变更白名单（含 r23 测试/门禁、r28 源测试与任务夹），其余 HD/Gx 仍禁止 |
| `docs/teamflow/memory.md` | 同步真实根因、修法、同类清理与待办，同主题行替换 |
| `Tools/comment_budget.json` | `--tighten` 收缩基线：移除已清理的 3 个驱动文件条目（15/15/4 → 2） |

注：上述三个驱动 .cpp 被本次编辑后，按 `Tools/__tests__/comment_budget_diff.test.mjs` 的“编辑过的文件整文件受 2 行注释上限约束”，同步把这 3 个文件内 25 处既有长注释合并为 2 行（只压注释、不改逻辑），并用 `node Tools/comment_budget.mjs --tighten` 移除它们在基线中的 grandfather 条目（347→344 个文件）。

零 diff 面：`HdSky.h`、`HdFog.cpp`、r23/r24/r25/r26/r27 的既有功能行为、cvar、渲染/Shader 文件、`SFileReadFile`、`MapArea.*`、`Map.cpp`；不回退 r26 CharSections 守卫、r25 蒙皮锚点、r27 读取降级。`HdSky.cpp` 只有调用点 cast 这一行改动。

## 4. 技术方案
1. **P0（根因）**：`HdSky.cpp:364` 的 `CGxDevice::Log("hdSkyDiag %s\n", text)` 第二参加 `static_cast<const char*>(text)`，使 `char*`/`char[]` → `va_list`（`char*`）不再是可行的隐式转换，排除 `Log(const char*, va_list)`，由 `Log(const char*, ...)` 变参重载胜出。
2. **共享入口 ABI**：`CGxDevice.h` 的声明与 `CGxDevice.cpp` 的定义同时给两个 `Log` 重载加 `__declspec(noinline)`；变参入口在独立函数帧内 `va_start` 后转发给 va_list 入口，避免 LTCG 内联后再出现错误 ABI。格式串、2 MiB 预算、写盘语义不变。
3. **同类清扫**：全仓扫描 active 源码中两参 `CGxDevice::Log(` 且第二参为裸 `char*`/`char[]` 标识符的调用，5 处全部改走变参重载（`Vulkan:106 error`、`D3d9Ex:3197 message / 3525 error`、`D3d:3225 message / 3578 error`）。仅保留 `Gx.cpp` 包装与 `CGxDevice.cpp` 内部转发的显式 va_list 调用。
4. **不改崩溃处理/不吞异常**：`SErrDisplayError` 的二次 AV 只是表象，不加 `__try`、不延长字符串扫描、不屏蔽致命框；保持原错误报告链。
5. **可观测性**：修后首次天空帧会正常写出 `hdSkyDiag hdSky=1 state=compiling ps=none info=`，完成后写 `state=ready ps=<16位hash>`，不再在格式化阶段崩；未新增 cvar/日志等级。

## 5. 行为兼容性影响
- 用户可见：仅在「进入游戏后天空着色器仍在编译/状态变化」这段原先必崩的窗口恢复为正常进入；无新设置、无渲染像素路径变化、无资源策略变化。
- API：`CGxDevice::Log` 签名、格式串、写盘内容与 `m_logBytes` 语义不变；仅禁止内联，换来正确 va_list。日志写盘仍受 `m_log == nullptr` 与 2 MiB 上限约束。
- 同根类 5 处仅把第二参显式转为 `const char*` 以选对重载，错误路径日志文本不变。
- 兼容：r23/r25/r26/r27 的旧功能行为不变；本次不回滚任何既有提交。

## 6. 回归与验证计划
离线门禁（逐条记录真实退出码/摘要，不得只写通过）：
- `cmake --build out/build/x64-Release --target Wow`
- `node docs/teamflow/20261221-r28-r27-login-av-regression/scripts/check-r28-contract.mjs --self-test`（6 例：内联 vsprintf、外部符号、外部地址、va_list 符号、va_list 地址、无关调用）
- `node docs/teamflow/20261221-r28-r27-login-av-regression/scripts/check-r28-contract.mjs`（正式；只认变参重载，检查 `LogSkyDiag` 区间无 `__stdio_common_vsprintf`）
- `node --test Tools/__tests__/r28_gxlog_noinline.test.mjs Tools/__tests__/r23_sky_fogfast_contract.test.mjs Tools/__tests__/r24_body_shape_contract.test.mjs`（r28 含全源码裸 `char*` 两参调用扫描）
- `node --test "Tools/__tests__/*.test.mjs"`；`node Tools/comment_budget.mjs`；`git diff --check`
- `python -m unittest discover -s Tools/coa/tests -t Tools/coa`
- `node docs/teamflow/20261221-r26-hairtex-nullguard/scripts/check-r26-contract.mjs`（RESULT: PASS）；`node docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-contract.mjs`；`node docs/teamflow/20261221-r27-mpq-read-nonfatal/scripts/check-r27-contract.mjs`
- QA 复验探针：`node logs/teamflow/tf-mxx36ewr-h7rhzw/scripts/qa-r28-overload-gate-probe.mjs`、`qa-r28-overload-sites.mjs`、`qa-r28-doc-sync.mjs` 全部 exit 0。
回归地板：既有红不得新增——CoATests `DxvkTest.cpp:92`、`StreamlineTest.cpp:111`、`HotPatchTest.cpp:216`、`RealmDataTest.cpp:27`，以及 r22 唯一预期红 `r22_sky_contract.test.mjs`；r23 门禁的既有红（BASE `9b4abd9a` 差异本就含 r24–r27 路径 + r22 预期红）非 r28 新增。

实机验证（本阶段不能实跑，一律标「待人工实机验证」）：
1. 备份 `D:\Game\ascension-live - 副本\CoA64.exe`，只替换为本次新构建并记录路径/mtime/SHA256；不要覆盖已验收的部署件。
2. 启动客户端并点「进入游戏」，等待角色出现及天空着色器编译结束（>30 秒）；预期无 `Fatal Exception`、`Errors/` 无新转储、`Error.txt` 为 0。
3. 查 `Logs/gx.log`：应出现 `hdSkyDiag hdSky=1 state=compiling ps=none info=`，随后 `state=ready ps=<非 none>` 与 `hdFogDiag ... sky=hdSky=1 state=ready ...`；核查日志内容与 `hdSkyInfo` cvar。
4. 最小往返：在 1→2→0→1 切换 `hdSky`（或等价 cvar 重载）并重登一次，确认状态变化仍能落日志、无崩溃；退出客户端确保日志 flush。
5. 抽查 r27 回归目标（用已知缺失资源/四机器人排本路径可复现时）：缺资源不弹致命框且 `MissingFiles.txt` 出现 `资源名 (from '...')`；若本机无法复现，记「待人工实机验证」而非已验证。

## 7. 风险与回滚
- 风险：`noinline` 使所有 Gx 日志调用变为外联，代码体积略有变化；调用点本就进行可变参格式化，额外一次调用开销可忽略。门禁以反汇编确认 `LogSkyDiag` 没有重新被内联且只调用变参重载。
- 风险：若只改 `HdSky.cpp` 调用点而不锁共享入口，其它调用方/后续改动仍可能踩到同类重载陷阱；因此同时保留两重载 `noinline` 与全源码 scanner，后者已扫掉 5 处既有裸 `char*` 两参调用。
- 回滚：按逻辑项单独 commit（共享日志 ABI / 调用点 cast / 同根类清扫 / 测试门禁文档）；回退任一修法都会恢复对应失败路径，不可作为交付候选。

## 8. 假设与待澄清
- 无待用户裁决的产品选项。技术取舍：保留两级 `CGxDevice::Log` 接口（变参入口转发给 va_list 入口），以调用点 `static_cast<const char*>` 消歧 + 两重载 `noinline` 保 ABI，不另造新日志 API。
- 验证环境假设：执行者可在本轮构建机运行 `dumpbin` 读取 `bin/Win/CoA64.exe` 与 `bin/Win/CoA64.map`；实机验证须由用户在 `D:\Game\ascension-live - 副本` 完成。

## 9. 交付与状态
- 交付：上述源码、r28 源测试与构建物门禁、r24/r25/r26 精确白名单与门禁、r23 调用行同步、`docs/teamflow/memory.md` 同步；提交按逻辑项拆 commit。
- QA 缺陷收口：R28-QA-01 门禁盲区（正则只认变参重载 + va_list 负例）；R28-QA-02 r26 旧门禁（精确 R28_FACE 豁免后 RESULT: PASS）；R28-QA-03 文档失实（本文件与 memory 按实际重载决议修法、cast 与改动面重写）；R28-QA-04 同类 5 处（全部 cast + r28 源测试永久扫描门禁 5→0）。
- 未完成/未验证：实机进入游戏与 `gx.log` 回填未做，必须先按 §6 人工验证后才能写「已修复」；离线反汇编/门禁通过不等价于实机已修复。
