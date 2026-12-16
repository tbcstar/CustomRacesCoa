# client-title-20261216 —— 窗口标题显示「时光回溯」

12-16 08:05 落地（`docs/luxvelum-native/PLAN.md` §11 有记录），随 08:19 那次重编进二进制。

## 1. 解决什么问题

客户端窗口标题原本来自 `ConsoleDeviceInitialize(CLIENT_NAME, 1, 1)`，`CLIENT_NAME` 是 ASCII 的产品名，标题栏里显示英文（或按发行名定制时的乱码）。要把它换成中文「时光回溯」，难点不在改字符串，而在**编码**：

- 标题最终经 `Engine/Source/Os/Win64/Gui.cpp:115` 的 `OsGuiSetWindowTitle()` 落地，它做的是 **UTF-8 → UTF-16 转换后 `SetWindowTextW`**（`SUniConvertUTF8to16Len` / `SUniConvertUTF8to16`，`Gui.cpp:116-120`）。
- 所以标题必须是**合法的 UTF-8 字节**。如果直接在源文件里写中文字面量，MSVC 会按当前 ANSI 代码页（本项目在中文 Windows 上是 cp936/GBK）读源码——本工程**没有 `/utf-8` 编译开关**——GBK 字节再被当 UTF-8 解码就成了乱码。
- 因此用转义字节写死：`"\xE6\x97\xB6\xE5\x85\x89\xE5\x9B\x9E\xE6\xBA\xAF"`，与源文件编码、与编译器的代码页假设都无关。

## 2. 改在哪些文件

| 文件 | 行 | 改动 |
|---|---|---|
| `src/customracescoa/GameVersion.h` | 13 | 新增 `#define CLIENT_TITLE_UTF8 "\xE6\x97\xB6\xE5\x85\x89\xE5\x9B\x9E\xE6\xBA\xAF"`（注释说明是 UTF-8 字节，不依赖源文件编码） |
| `src/customracescoa/WoW/Source/Client.cpp` | 1838 | `ConsoleDeviceInitialize(CLIENT_NAME, 1, 1)` → `ConsoleDeviceInitialize(CLIENT_TITLE_UTF8, 1, 1)` |
| `src/customracescoa/Engine/Source/Gx/CGxDeviceD3d/CGxDeviceD3d.cpp` | 3014 | 建窗后 `OsGuiSetWindowTitle(this->m_hwnd, CLIENT_TITLE_UTF8)` |
| `src/customracescoa/Engine/Source/Gx/CGxDeviceD3d9Ex/CGxDeviceD3d9Ex.cpp` | 3013 | 同上 |
| `src/customracescoa/Engine/Source/Gx/CGxDeviceOpenGL/CGxDeviceOpenGl.cpp` | 1717 | 先把 `CreateWindowExA` 的返回值收进 `HWND window`，再 `OsGuiSetWindowTitle(window, CLIENT_TITLE_UTF8)` |
| `src/customracescoa/Engine/Source/Gx/CGxDeviceVulkan/CGxDeviceVulkanWindow.cpp` | 89 | 同上，并把原来写死的 `"World of Warcraft"` 换成 `CLIENT_NAME`，补 `#include "GameVersion.h"` |

前四个后端各自建自己的 `HWND`，所以四个都要改；`WoW/Source/ConsoleDevice/ConsoleDevice.cpp:509` 那条路径用的是 `s_windowTitle`（由 `ConsoleDeviceInitialize` 的名字参数赋值），因此改 `Client.cpp:1838` 就自动覆盖控制台窗口。

## 3. 如何复现

基线 `D:\DSH-source\CustomRacesCoa` @ `e7af6f3a`（分支 `CoA64`，工作区干净）。

```powershell
cd D:\DSH-source\CoA-Client\src\customracescoa
$p = 'D:\DSH-source\CoA-Client\docs\client-title-20261216\T1-window-title-utf8.patch'

git -c core.autocrlf=false apply --check $p
git -c core.autocrlf=false apply         $p

cmake -S . -B out/build/x64-Release -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build out/build/x64-Release --parallel          # -> bin\Win\CoA64.exe
```

装进客户端：见 `docs/ping-20261216/README.md` §3 的 `scripts\prepare-test-client.ps1`，或直接替换客户端目录里的 `CoA64.exe`。

验证：启动后 Windows 标题栏（Alt+Tab、任务栏悬浮）显示「时光回溯」，不是英文、不是 `???`。

## 4. 如何回滚

```powershell
cd D:\DSH-source\CoA-Client\src\customracescoa
git -c core.autocrlf=false apply -R ..\..\docs\client-title-20261216\T1-window-title-utf8.patch
```

回滚后需重编。不影响任何功能，只影响标题字符串。

## 5. 必要条件

1. 必须重编 `CoA64.exe`（纯客户端二进制改动，不涉及 MPQ/DBC）。
2. `GameVersion.h` 与四个 `CGxDevice*` 都在同一编译单元链里，缺 `#include "GameVersion.h"`（Vulkan 那条）会编译失败——patch 已包含。
3. 标题为 UTF-8 字节是**硬要求**：如果以后有人把这行改成中文字面量，在无 `/utf-8` 开关、无 BOM 的源文件里会按 cp936 编译，标题栏将显示乱码。改法：要么保留 `\x` 转义，要么给该文件加 BOM 并确认 MSVC 走 UTF-8 路径。
4. 与「汉化 / 新种族」MPQ 无关；与 `docs/build-icon-20261215/` 的图标规则无关（两者都改 `CoA64.exe`，但改的是不同资源）。

## 6. patch 校验（dry-run 结果）

| patch | 文件数 | 字节 | `git apply --check` | `core.autocrlf=false --check` | 前向应用==当前工作区 | `-R` == 基线 | GNU `patch -p1 --binary --dry-run` |
|---|---:|---:|---|---|---|---|---|
| `T1-window-title-utf8.patch` | 6 | 5,433 | 通过 | 通过 | 逐字节相等 | 逐字节相等 | 通过 |
