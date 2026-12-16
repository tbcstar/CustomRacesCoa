# build-icon-20261215 —— 让 `CoA64.exe` 的图标必须来自校验过的母版

12-15 21:16 落地（`CMakeLists.txt` 最后一次改动时间），随后 12-16 09:21 的 configure 重生了 `waystone.ico`。

## 1. 解决什么问题

客户端 exe 的图标不是代码生成的，而是**资源文件引用一个磁盘上的 `waystone.ico`**：

```
waystone.rc:1   BlizzardIcon.ico ICON "waystone.ico"
```

以前这个 `.ico` 可能在任何时候被谁手工覆盖成任意图（或长期不更新），构建产物看起来就与"审批过的图标"脱钩——`docs/verification-checklist.md` §0 已经规定母版是 `dist-new\icon-verify-20261204a`（7 个 PNG，size-016 … size-256），由 `scripts\make_waystone_icon.py` 合成 `.ico`。本主题把这条规定**落到构建里**：

1. 每次 configure 都从母版重新生成 `waystone.ico`，生成失败就 `FATAL_ERROR`（不再静默用一个来路不明的 ico）。
2. 让 `waystone.rc` 编译出的 RC 对象**依赖** `waystone.ico`，ico 变了就重编资源、重链接 exe（否则改了 ico 也不重新链接，图标还是旧的）。

## 2. 改在哪些文件

只有一处：`src/customracescoa/CMakeLists.txt`（+17 / -1 行）。

| 行 | 内容 | 作用 |
|---|---|---|
| 1 | 首行补 UTF-8 BOM（`EF BB BF`） | CMake 只有看到 BOM 才确定按 UTF-8 读该文件；这是 `+1/-1` 的那一行，对图标规则本身无功能影响 |
| 13-24 | `set(WAYSTONE_ICON_SCRIPT ${CMAKE_SOURCE_DIR}/../../scripts/make_waystone_icon.py)` + `if (EXISTS …)` 块 | configure 时 `find_package(Python3 COMPONENTS Interpreter)` → `execute_process(COMMAND python make_waystone_icon.py --out ${CMAKE_SOURCE_DIR}/waystone.ico)`，失败即 `FATAL_ERROR "waystone.ico build failed: icon-verify-20261204a is the required icon source"`；找不到 python3 也 `FATAL_ERROR` |
| 177 | `set_property(SOURCE ${CMAKE_SOURCE_DIR}/waystone.rc APPEND PROPERTY OBJECT_DEPENDS ${CMAKE_SOURCE_DIR}/waystone.ico)` | RC 对象依赖 ico，ico 更新会触发重编+重链接 |

`waystone.rc` 本身由 `CMakeLists.txt:159-175` 的 `foreach (target Wow WowClient MapViewer M2Viewer GxTest MpqTest BlpTest DbcTest …)` 加进各个 target，所以 `Wow`/`WowClient` 都会带上这个图标资源；资源 ID 仍是 `BlizzardIcon.ico`。

`${CMAKE_SOURCE_DIR}/../../scripts/` 从 `src/customracescoa` 出发解析为 `D:\DSH-source\CoA-Client\scripts\make_waystone_icon.py`。脚本与母版都在库的 `scripts/` 与 `dist-new/` 下（`dist-new` 不入库的部分见各主题"必要条件"说明）。

## 3. 如何复现

基线 `D:\DSH-source\CustomRacesCoa` @ `e7af6f3a`（分支 `CoA64`，工作区干净）。

```powershell
# 0) 先确认母版与生成结果一致（不做这一步只会得到一个"能编译但对不上母版"的 ico）
py -3.12 D:\DSH-source\CoA-Client\scripts\make_waystone_icon.py --check
# 期望输出：OK: ...\src\customracescoa\waystone.ico == ICO built from ...\dist-new\icon-verify-20261204a (200896 bytes)

cd D:\DSH-source\CoA-Client\src\customracescoa
$p = 'D:\DSH-source\CoA-Client\docs\build-icon-20261215\I1-cmake-waystone-icon.patch'

git -c core.autocrlf=false apply --check $p
git -c core.autocrlf=false apply         $p

# 1) configure 会重生 waystone.ico
cmake -S . -B out/build/x64-Release -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build out/build/x64-Release --parallel     # -> bin\Win\CoA64.exe
```

验证：`waystone.ico` 的 mtime 在 configure 之后被刷新（当前这版 200,896 B / 12-16 09:21:06）；用资源查看器打开 `bin\Win\CoA64.exe`，图标与 `dist-new\icon-verify-20261204a` 一致；exe 属性→"详细信息"里图标正常显示。

## 4. 如何回滚

```powershell
cd D:\DSH-source\CoA-Client\src\customracescoa
git -c core.autocrlf=false apply -R ..\..\docs\build-icon-20261215\I1-cmake-waystone-icon.patch
```

回滚后图标来源重新变回"磁盘上碰巧存在的那个 `waystone.ico`"，构建不再校验母版。要重编一次才会反映到 exe。

## 5. 必要条件

1. **`scripts\make_waystone_icon.py` 与 `dist-new\icon-verify-20261204a`（7 个 PNG）必须在**。脚本缺失时 `if (EXISTS …)` 为假、整块被跳过（不报错、也不校验），所以"没报错"不等于"图标是对的"。
2. **python3 必须在 PATH 或能被 CMake 找到**；否则 configure 直接 `FATAL_ERROR`。（注意：不满足条件时不是降级，而是硬失败——这是有意为之。）
3. 首次 configure 之后必须**重编**：ico 变了但 `waystone.rc` 没重编的话，exe 里仍是旧图标（`OBJECT_DEPENDS` 就是为这个加的）。
4. 与「窗口标题」（`docs/client-title-20261216/`）互不影响：两者都改 `CoA64.exe` 的资源/字符串，但一个是 rc 图标、一个是运行期标题。

## 6. patch 校验（dry-run 结果）

| patch | 文件数 | 字节 | `git apply --check` | `core.autocrlf=false --check` | 前向应用==当前工作区 | `-R` == 基线 | GNU `patch -p1 --binary --dry-run` |
|---|---:|---:|---|---|---|---|---|
| `I1-cmake-waystone-icon.patch` | 1 | 1,605 | 通过 | 通过 | 逐字节相等 | 逐字节相等 | 通过（会提示 `cmake_minimum_required(VERSION 3.10)` 行"尾随空白"——那是首行 BOM 造成的误报） |
