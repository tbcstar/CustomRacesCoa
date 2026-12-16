# 客户端两天改动总目录（2026-12-15 / 12-16）

这个文件是**入口**，不是内容。这两天在 CoA64 客户端上做的每一件事，都已经拆成
「一个主题 = 一个 `docs\<主题>-<日期>\` 目录」，目录里有能独立复现的 `*.patch`、
写明问题与必要条件的 README，涉及打包的还有包指纹与安装/卸载脚本。先看下面的表，
再点进对应目录。

## 一、覆盖了什么

| 主题 | 目录 | 提交 | patch | 这两天做的事 |
|---|---|---|---|---|
| ping 系统 | `docs\ping-20261216\` | `fc66102` | `P1-ping-native-module.patch`<br>`P2-savebindings-set0.patch` | 补 9 个 `C_Ping` native + 4 个 `PING_*` 事件 + `GetCursorWorldTarget` + 屏幕投影 + 默认绑定 `CTRL-G` + `Logs\Ping.log` 固定行格式；并修掉零售 FrameXML 会触发的 `SaveBindings(0)` 崩溃 |
| 客户端窗口标题 | `docs\client-title-20261216\` | `a53d44e` | `T1-window-title-utf8.patch` | 进程窗口标题由 ASCII `ConsoleDeviceInitialize(...)` 改成 UTF-8 字面量，四个图形后端（D3D11/D3D9Ex/OpenGL/Vulkan）都走 `CLIENT_TITLE_UTF8` |
| 角色预览缩放 | `docs\charpreview-scale-20261216\` | `b926450` | `S1-preview-scale-worgen-hmtauren.patch` | 狼人（13）与高岭牛头（66）在创建/理发店预览里被缩得看不清，两处 `FixedPreviewScale`/`RetailRacePreviewScale` 表格补两行 |
| 构建期图标 | `docs\build-icon-20261215\` | `1d7b275` | `I1-cmake-waystone-icon.patch` | `waystone.ico` 改为构建时由母版 PNG 生成、`waystone.rc` 显式依赖它，去掉手工放 ico 的隐式步骤；`CMakeLists.txt` 补 BOM 防中文注释被误读 |
| LuxVelum 兼容层 | `docs\luxvelum-native\` | `5dc69bf` | `L0-1`…`L0-6`（6 个） | native ini 兼容层（`WTF\Luxvelum.ini` 只读叠加）+ 25 个键补全（含水 9 项）；细节与键映射见该目录的 `PLAN.md`、`LUXVELUM-INI-MAP.md`，本目录 README 只做索引与 patch 说明 |
| MPQ 合并 | `docs\mpq-merge-20261216\` | `a25fc84` | 无（产物是 MPQ 与脚本） | 32 个旧补丁包合并成一个 `patch-ZZZZZ.mpq`（752,780,387 B），装/卸脚本、成员清单、sha256、回滚备份 |
| 纹理缓存移植（12-16 已存在） | `docs\cacheport-20261216\` | `4b02bb5`（仅重新入库） | `P0-1`…`P1-a`（5 个） | 校验它在库、内容与当前代码一致；**没有重写** |
| 补丁字节保存 | `docs\.gitattributes` | `8def36f` | — | 本仓库 `core.autocrlf=true` 会把 `*.patch` 的 CRLF 上下文行规整成 LF，套用即失败；用 `*.patch -text -diff` 钉死 |

补丁总数 11 个（ping 2、标题 1、缩放 1、图标 1、luxvelum 6）。全部已用

### 我方补丁包的命名规则

常驻补丁包不超过 5 个 Z、临时热修包 `patch-ZZZZZA/B…` 必须并回、禁止更长的 Z 串——完整规则（含为什么 `patch-ZZZZZ.mpq` 仍是最后加载）见 [`mpq-merge-20261216/README.md`](mpq-merge-20261216/README.md) 第 7 节「补丁包命名与覆盖规则」。
`git apply --check` 与 `patch -p1 --dry-run` 验证，结果见第三节与各 README。

## 二、12-14 及更早的客户端活，去哪找

| 工作 | 归档位置 |
|---|---|
| HWID Phase2（ligacy/rig，排除 M2/ADT/MINIMAP/TILESET） | 本仓库只有笔记 `343e0bc`（`docs\hwid-phase2.md`）；源码改动落在 `D:\DSH-source\CustomRacesCoa` |
| MPQ 扇区偏移修（`0f1b03a3` 的回归） | `a271755`，笔记 `docs\mpq-sector-offset-fix.md` |
| 图标母版脚本 + 验收清单 | `5b1ea15`（`docs\verification-checklist.md`、`scripts\make_waystone_icon.py`） |
| 狼人相机修复 | `e428c77` + `docs\build-record.md`（`f40308a`） |
| 原版种族名汉化（客户端侧） | `89a05cb`（`scripts\set_race_names.py` + `docs\build-record.md`） |

## 三、怎么用这些补丁

基线一律是 `D:\DSH-source\CustomRacesCoa` @ `e7af6f3a`（分支 `CoA64`，工作区干净）。
注意它不等同于 `D:\DSH-source\wowdecomp`：后者既没有 `e7af6f3a`，也没有
`CoA\Source\Modules\Ping.cpp`，`Lumenveil\Core\config.cpp` 还停在 11-27。

在 `src\customracescoa` 的副本上（**不要在 src\ 里直接试**）：

```
copy /Y patch 文件到临时副本        :: 只动副本
git -c core.autocrlf=false apply --check <patch>     :: 期望 exit 0
git -c core.autocrlf=false apply        <patch>
patch -p1 --binary --dry-run -i <patch>              :: 可选的第二重验证
```

`patch` 里带的是 CRLF 内容行（源文件是 CRLF），所以**必须**用
`-c core.autocrlf=false`，否则 Git 先做换行转换，`--check` 会报内容不匹配。
这段坑的来龙去脉写在 `docs\build-icon-20261215\README.md` 与本目录对应提交里。

## 四、没覆盖的主题（有证据的「没做」，不是漏做）

| 主题 | 结论 | 证据 |
|---|---|---|
| `glowfont` | 这两天没有客户端侧改动 | `src\customracescoa` 内 12-14～12-16 有 mtime 的文件全表已过一遍，没有 glowfont 相关文件；`git log` 也没有对应提交 |
| `zzfx` / 屏幕特效 | 同上 | 同上 |
| `hit-test` / `cursorworld` | 客户端侧只存在 **Ping 内部**的屏幕投影辅助（`P1-ping-native-module.patch` 内的 `ScreenFromWorld`），没有独立主题 | 扫描结果里没有 `hit-test`/`cursorworld` 命名的文件或提交 |
| 字面量汉化的客户端侧 | 不在 12-15/16，属更早的 `89a05cb` | 见第二节；这两天只动了 LuxVelum 的 UTF-8 路径日志（`L0-4`），不是界面汉化 |

这几条如果要补，需要先有对应的源码改动或日志证据，否则不应写成「已做」。

## 五、想真正「从零复现一个客户端」，还缺什么

1. **源码树本身就入库不了**：`.gitignore:12` 是 `/src/`。仓库里只有补丁 + 脚本 +
   文档，`src\customracescoa` 的完整快照永远不在 `CoA-Client` 里。
2. **基线在另一个仓库里，且没验证已推送**：`D:\DSH-source\CustomRacesCoa` @
   `e7af6f3a` 有 `origin`(tbcstar) 与 `afk` 远端。若 `e7af6f3a` 没推上去，
   换台机器就取不到这份基线，只有 patch 而无处可套。
3. **两条构建路径不一致**：新代码走 `src\customracescoa` + `out\build\x64-Release`
   （Ninja/RelWithDebInfo）；`scripts\build-coa64.ps1` 走
   `src\wowdecomp` → `build\x64`（VS 18 生成器 + `--target Wow`），而
   `src\wowdecomp` 是 11-27 的陈旧 robocopy 副本。从零复现必须先决定用哪条，
   或者把 `build-coa64.ps1` 改成从 `customracescoa` 取源。
4. **工具链版本没有指纹**：CMake 4.3.1-msvc1（Ninja 生成器）、MSVC 14.51.36231
   （VS 18 Community）、Python 3.12 只存在于 `CMakeCache.txt` 与脚本硬编码路径里，
   `docs\` 没有记录「哪个版本编出哪个 exe」。build-record 里只有日志行。
5. **二进制产物不留指纹**：`*.exe` 被 `.gitignore:3` 排除，`bin\Win\CoA64.exe`
   （当前 20,112,384 B）没有哈希/签名入库，无法校验手上的 exe 对应哪一次提交。
6. **上游 MPQ 包没有清单**：`Data` 里 87 个上游包里，只有被替换的 32 个记录了
   sha256（`docs\mpq-merge-20261216\SHA256SUMS.txt`），其余上游包的指纹、
   以及「一个干净客户端到底该有哪些包」都没有记录；而
   `scripts\apply-client-patches.ps1` 的 `-PackageClient` 指向的
   `D:\DSH-source\CoA Custom Races\CoA-Custom\files\client` 也不在库。缺一份
   「干净客户端包清单 + 指纹」。
7. **客户端运行时状态不在库**：`WTF\`（含 `Luxvelum.ini`、`Config.wtf`、
   绑定缓存）、`Interface\`、`x64\` 都是安装产物，`.gitignore` 的
   `/test-client*/` 明确排除，没有「安装后可验证的目录树」。
8. **图标母版不在库**：`dist-new\icon-verify-20261204a` 是 `waystone.ico` 的
   必需输入（`CMakeLists.txt` 里缺它会 FATAL_ERROR），但 `git ls-files dist-new`
   为 0，母版 PNG 只在本机，脚本 `--check` 是唯一的等价性证明。

结论：这七笔提交让「**改了哪里、为什么、怎么套回去**」可复现；但「**从零克隆就能
编出同一个 exe**」还差第 1、2、3、4、5 五条，其中第 1 条由 `.gitignore` 的策略
决定，短期内无法在这个仓库里解决。