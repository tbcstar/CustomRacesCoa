# 2026-12-18 Vulkan 启动崩溃：陈旧 .obj 与 ninja 依赖前缀乱码

## 症状

- 新构建 `CoA64.exe` 启动后停在 `vulkan.log` 的 `shaders: ready` 一行；窗口 title 为 `CoA64`，黑窗卡死或数秒后 exit 1。
- 崩溃对话框 `ERROR #132` / `0xC0000005`，地址 `base+0xa04d0d`，读 `0x178`；有时 `0xa04ee2` 读 `0x188`。

## 根因

- `ICreateDrawPath` 内联的 `pipelines::Init()` 在 `CreatePrograms()` 成功之后崩溃：调用 `CreateDescriptorSetLayout` 时 `s.dapi` 为 0。
- 反汇编显示 Init 的其他部分都引用真正的 `s`（`0x1411E90A0`），唯独 `CreateRegsLayout` 内联块用 `s-0x800` 的地址（`s.device` 当 `s+8` 读）。
- `Layouts.cpp.obj`（14:51:30）早于 `Pipelines/Internal.hpp`（15:04:35）：它是按旧版 `State` 布局编译的（`device` 在 0x8，而现在是 0x808）。LTCG 把这个旧 IL 内联进新编译的 `Init()`，偏移写死成旧布局。
- 为什么 ninja 没重编：`CMakeFiles/rules.ninja` 第 17 行 `msvc_deps_prefix` 是乱码 `娉ㄦ剰: 鍖呭惈鏂囦欢:`（CMake 检测前缀时把 UTF-8 输出误当 GBK 再存成 UTF-8），与 cl 实际输出（UTF-8 的 `注意: 包含文件: `）不一致 → ninja 解析不到依赖，所有 obj 的 `#deps` 都是 0，改头文件不触发重编。

## 处置

- 把 `out/build/x64-Release/CMakeFiles/rules.ninja` 的 `msvc_deps_prefix` 改成 UTF-8 的 `注意: 包含文件: `；清掉 GxVulkan 的全部 .obj 后重编（`out/build_trace.bat`），确认 `ninja -t deps` 显示 `#deps 30+`。
- 重新部署后日志走到 `vulkan: frame: first frame presented (2400x1350, 3 images)`，无 AV。

## 教训

- 增量构建后出现「同一函数里只有一段代码读错全局」时，先查陈旧 .obj：比较 obj / 头文件 mtime，并用 `ninja -t deps` 看依赖是否为 0。
- 若 `rules.ninja` 再被 CMake 重新生成，这个前缀问题可能复发；需要重新修这一行或换用英文 VS 语言包（`VSLANG=1033`）。
