# ping-20261216 —— 给 3.3.5 客户端补上零售的 `C_Ping` / `PING_*`

12-15 18:27 起手（`Modules/Ping.h` + `CoA.cpp` 接入），12-15 21:00 修 `SaveBindings`，12-16 07:13 定稿（`Ping.cpp` 最后一次改动）。

## 1. 解决什么问题

零售客户端的 ping（世界标记 / 单位标记 / 技能标记，默认 `CTRL-G`）在 FrameXML 层是**完整**的，随上游包一起装进客户端：

| 文件 | 大小 | 来自 |
|---|---:|---|
| `Interface\FrameXML\PingManager.lua` | 35,941 B | `patch-B.MPQ`（上游，233,585,971 B） |
| `Interface\FrameXML\PingSlashCommands.lua` | 2,220 B | 同上 |
| `Interface\FrameXML\PingTutorial.lua` | 12,768 B | 同上 |
| `Interface\FrameXML\PingUI.lua` | 20,851 B | 同上 |
| `Interface\FrameXML\PingStrings.lua` | 12,994 B | `patch-ZZZZZZZZZZZZZZZZZZZZZZZZZZZ.mpq`（汉化包，见 `docs/mpq-merge-20261216/`） |

但这四个 Lua 依赖 9 个 `C_Ping` native 和 4 个 `PING_*` 事件，3.3.5 内核一个都没有。缺任何一个，`PingManager.lua` 的自检就以 `natives=N/9` 计数失败并**静默停用**整套 ping：界面上什么都不会发生，只在客户端目录的 `Logs\Ping.log` 留一行 `selfcheck: state=world ping=present natives=8/9 missing=GetPointScreenPosition …`。

本主题补上这 9 个 native、4 个事件、"光标世界目标"求解器与屏幕投影，并顺手修掉 FrameXML 存键位时会踩到的 `SaveBindings(0)` 报错。

## 2. 改在哪些文件

新增（整文件）：

- `src/customracescoa/CoA/Source/Modules/Ping.h` —— opcode / 常量 / `Kind` / `Result` / `ServerState` / `Ping::Init|Reset|Status|Ready`
- `src/customracescoa/CoA/Source/Modules/Ping.cpp` —— 协议收发、native 注册、事件队列、键位绑定、日志

接入（只有两行，不需要动 CMake）：

- `src/customracescoa/CoA/Source/CoA.cpp:257-258` —— `{ "Ping", CoA::Ping::Init }` 进模块表
- `src/customracescoa/CoA/Source/Modules/Modules.h:224` —— `namespace CoA::Ping { void Init(); }`
- `src/customracescoa/CoA/Source/CMakeLists.txt:1` 是 `file(GLOB_RECURSE PRIVATE_SOURCES CONFIGURE_DEPENDS "*.cpp")`，所以 `Ping.cpp` 自动进编译，无需改构建脚本

FrameXML 侧（P2）：

- `src/customracescoa/WoW/Source/Ui/UIBindings_Scripts.cpp:108-112` —— `Script_SaveBindings` 收到 `set == 0` 时改成账号集 1 继续写，不再 `luaL_error`。原因写在文件里：`PingManager`/`PingTutorial` 调 `SaveBindings(GetCurrentBindingSet())`，而 `GetCurrentBindingSet()` 在有人存过之前返回默认的 0。

### 协议与常量（`Ping.h`）

| 项 | 值 |
|---|---|
| CMSG | `HelloOpcode=0x8F8`、`SendOpcode=0x8FA`、`RestrictOpcode=0x8FD` |
| SMSG | `StateOpcode=0x8F9`、`ReceiveOpcode=0x8FB`、`ResultOpcode=0x8FC`、`CancelOpcode=0x8FE` |
| 版本 | `Version=1`；`StateFlagEnabled=0x01` |
| `Kind` | `Unit=0`、`Point=1`、`Action=2` |
| `Result` | `Success=0` … `FailedSilent=8` |
| `ServerState` | `received, enabled, restrictTo, burst, windowMs, cooldownMs, maxPointDistance` |

### 9 个 native（`Ping.cpp` 的 `s_bindings[]`，`CoA::LuaReg::AddModule` 注册到 `C_Ping`）

`IsPingSystemEnabled` · `GetCooldownInfo` · `PlayPingSound` · `GetCursorWorldTarget` · `GetUnitScreenPosition` · `GetPointScreenPosition` · `SendUnitPing` · `SendPointPing` · `SendActionPing`

- `GetCursorWorldTarget(forcePoint)` 返回多返回值：命中单位给 `"unit", guid`；否则给 `"point", map, x, y, z, transport`（`Ping.cpp:173`）。

### 4 个事件

`PING_RECEIVED` · `PING_PIN_CANCELLED` · `PING_SYSTEM_ERROR` · `PING_SYSTEM_STATE_CHANGED`

### 两个 CVar

| CVar | 默认 | 作用 |
|---|---|---|
| `pingDefaultBindingApplied` | `1` | 默认键是否已经尝试过；清成 0 可在下次进世界时重新尝试绑定 |
| `HelpTipBitfield` | `0` | 教学提示的"已读"位，`C_CVar.GetBitfield/SetBitfield` 读写 |

### 键位

模块自己做一次绑定，`Ping.cpp` 里内嵌的 Lua 片段只接受两个键：

```lua
local allowed = { F8 = true, ['CTRL-G'] = true }
local candidates = { 'F8', 'CTRL-G' }
```

绑定条被占用就不写（不抢玩家已有的键）。想立刻换键：清 `pingDefaultBindingApplied`，重进世界。

### 日志：`<客户端>\Logs\Ping.log`

缺失则创建 `Logs`（`Ping.cpp:66-68`）。**注意：代码里没有 `sent:` / `recv:` 前缀**——真实固定格式如下（引号内为 `printf` 格式串，`%s/%u` 之外的字面量是固定的）：

| 场景 | 行格式 | 位置 |
|---|---|---|
| 自检：不在世界 | `selfcheck: state=none ping=absent natives=0/9 missing=- enabled=no-lua-state` | `Ping.cpp:774` |
| 自检：在世界但没有 `_G._ping` | `selfcheck: state=world ping=absent natives=0/9 missing=- enabled=no-table` | `Ping.cpp:781` |
| 自检：有表 | `selfcheck: state=world ping=present natives=N/9 missing=<none 或 a,b> enabled=<1\|0\|no-function\|call-error>` | `Ping.cpp:814` |
| 自检：连续重复被合并 | `selfcheck: ok` | `Ping.cpp:821` |
| 钩子：没有 Lua 状态 | `hooks: state=none result=no-lua-state msg=%s` | `Ping.cpp:709` |
| 钩子：装钩子抛错 | `hooks: state=world result=error msg=%s` | `Ping.cpp:715` |
| 钩子：结果 | `hooks: state=world result=%s msg=%s` | `Ping.cpp:721` |
| 绑定：未取到 | `binding: toggle=- g=- set=0` | `Ping.cpp:738`/`:744` |
| 绑定：已尝试 | `binding: toggle=%s g=%s set=%s` | `Ping.cpp:758` |
| 服务端状态 | `state: enabled=%u restrict=%u burst=%u window=%u cooldown=%u range=%u` | `Ping.cpp:474` |
| 发送 | `send unit pin=%u type=%u` / `send point pin=%u type=%u map=%u` / `send action pin=%u type=%u spell=%u` | `Ping.cpp:403`/`:428`/`:448` |
| 收到 | `received unit\|point\|action pin=%u type=%u` | `Ping.cpp:531`/`:554`/`:574` |
| 结果 | `result pin=%u result=%u` | `Ping.cpp:598` |
| 取消 | `cancel pin=%u` | `Ping.cpp:618` |
| 握手 | `[Ping] hello sent (version %u)` | `Ping.cpp:847` |
| Lua 片段编译 | `[Ping] lua syntax: hooks=%s binding=%s` | `Ping.cpp:882` |

## 3. 如何复现

基线：`D:\DSH-source\CustomRacesCoa` @ `e7af6f3a`（分支 `CoA64`，工作区干净，12-14 08:39 检出，早于 12-15/16 的全部工作；`CoA/Source/Modules/Ping.{h,cpp}` 在基线里不存在）。patch 由 `git diff --no-index` 生成，前向/反向都逐字节校验过。

```powershell
cd D:\DSH-source\CoA-Client\src\customracescoa
$docs = 'D:\DSH-source\CoA-Client\docs\ping-20261216'

# 1) 打补丁（-p1 指向 src\customracescoa 根）
git -c core.autocrlf=false apply --check "$docs\P1-ping-native-module.patch"
git -c core.autocrlf=false apply         "$docs\P1-ping-native-module.patch"
git -c core.autocrlf=false apply         "$docs\P2-savebindings-set0.patch"
#   等价的 GNU 写法：patch -p1 --binary < "$docs\P1-ping-native-module.patch"

# 2) 重编 CoA64.exe（Ninja 构建树，RelWithDebInfo）
cmake -S . -B out/build/x64-Release -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build out/build/x64-Release --parallel
#   产物：src\customracescoa\bin\Win\CoA64.exe（12-16 09:21:36 那版为 20,112,384 B）

# 3) 装进客户端（复制一份测试客户端，不动正式客户端；Data 文件硬链接、Interface/x64 为 junction）
powershell -NoProfile -ExecutionPolicy Bypass -File ..\..\scripts\prepare-test-client.ps1 `
  -LiveClient 'D:\Game\CoA-live-64' `
  -TestDir    'D:\DSH-source\CoA-Client\test-client-ping' `
  -BuiltExe   'D:\DSH-source\CoA-Client\src\customracescoa\bin\Win\CoA64.exe'

# 4) 验证：进世界后看测试客户端的 Logs\Ping.log
Get-Content 'D:\DSH-source\CoA-Client\test-client-ping\Logs\Ping.log' -Tail 12
```

期望看到（有服务端支持时）：

```
selfcheck: state=world ping=present natives=9/9 missing=none enabled=1
binding: toggle=CTRL-G g=CTRL-G set=1
state: enabled=1 restrict=0 burst=3 window=2000 cooldown=15000 range=40
[Ping] hello sent (version 1)
send point pin=1 type=3 map=0
```

只有 `selfcheck` / `hooks` / `binding` 三类行、`state:` 为 `enabled=0` 是**正常的**：说明客户端侧已就绪，只是服务端还没回 `SMSG_PING_STATE`。

## 4. 如何回滚

```powershell
cd D:\DSH-source\CoA-Client\src\customracescoa
git -c core.autocrlf=false apply -R ..\..\docs\ping-20261216\P2-savebindings-set0.patch
git -c core.autocrlf=false apply -R ..\..\docs\ping-20261216\P1-ping-native-module.patch   # 会删除 Ping.h / Ping.cpp
```

`-R` 的结果与基线 `D:\DSH-source\CustomRacesCoa` 的同名文件逐字节一致（`git diff --no-index` 为空），已校验。回滚后需要重编一次 `CoA64.exe`；`Logs\Ping.log` 可以留着，无副作用。

## 5. 必要条件

1. **`CoA64.exe` 必须是打过 P1 的**。否则 FrameXML 的自检失败、整套 ping 静默停用，不会报错（这是最容易被误判成"功能没做"的一点）。
2. **FrameXML 必须来自 `patch-B.MPQ`**（上游包，233,585,971 B，里面是 `PingManager.lua` 等 4 个文件）。这个包不能删；我们的汉化/新种族合并包只多提供 `PingStrings.lua`。
3. **中文提示串**：需要 `patch-ZZZZZZZZZZZZZZZZZZZZZZZZZZZ.mpq` 在场（提供 `Interface\FrameXML\PingStrings.lua`）。缺它 ping 仍能工作，只是字符串回落到上游包里的那份。
4. **`Logs\` 目录可写**（客户端目录下默认有；`Ping.cpp` 会自建）。
5. **`CTRL-G` 只在绑定条空闲时被自动绑定**。玩家手动改过键、或 `F8`/`CTRL-G` 已被占用，则不会覆盖；用 `pingDefaultBindingApplied=0` 重新触发。
6. P2 与 P1 相互独立：只打 P2 不影响其它功能（`SaveBindings(0)` 本来就是个兼容性缺陷），只打 P1 不改键位保存行为。

## 6. patch 校验（dry-run 结果）

在本仓库根上以 `src/customracescoa` 为工作目录执行，全部 PASS（完整报告见本节末表后说明）：

| patch | 文件数 | 字节 | `git apply --check` | `core.autocrlf=false --check` | 前向应用==当前工作区 | `-R` == 基线 | GNU `patch -p1 --binary --dry-run` |
|---|---:|---:|---|---|---|---|---|
| `P1-ping-native-module.patch` | 4 | 43,829 | 通过 | 通过 | 逐字节相等 | 逐字节相等 | 通过 |
| `P2-savebindings-set0.patch` | 1 | 808 | 通过 | 通过 | 逐字节相等 | 逐字节相等 | 通过 |

校验器同时验证了 11 个 patch（见各主题目录），失败数 0。GNU `patch` 对部分 patch 会打印 `trailing whitespace` 之类的无害警告。

单独复跑一遍：

```powershell
cd D:\DSH-source\CoA-Client\src\customracescoa
git -c core.autocrlf=false apply --check ..\..\docs\ping-20261216\P1-ping-native-module.patch
git -c core.autocrlf=false apply --check ..\..\docs\ping-20261216\P2-savebindings-set0.patch
"C:\Program Files\Git\usr\bin\patch.exe" -p1 --binary --dry-run -i ..\..\docs\ping-20261216\P1-ping-native-module.patch
```
