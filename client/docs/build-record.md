# 自建 CoA64 构建记录

## 源码

| 项 | 值 |
|---|---|
| 源仓库 | `D:\DSH-source\wowdecomp`（分支 `Esteria`，只读引用） |
| 构建副本 | `D:\DSH-source\CoA-Client\src\wowdecomp`（不含 `.git`，gitignored） |
| 代码生成（ASECM3） | `Extensions/ASECM3/tools/generate_semantics.py`、`generate_schema.py`、`generate_buffer_inputs.py`、`generate_surface_shader.py`、`generate_distortion_shader.py` |
| 生成原因 | 源仓库里 ASECM3 的 `.generated.inc` 与 data 哈希不一致，CMake 会 FATAL；生成器写的是构建副本 |

## 配置

```powershell
cmake -S src/wowdecomp -B build/x64 -G "Visual Studio 18 2026" -A x64 `
      -DWITH_OPTIM=OFF -DWOWDECOMP_RETAIL_ASSETS=ON
cmake --build build/x64 --config Release --target Wow --parallel
```

- `-DWITH_OPTIM=OFF`：仓库内 vendored `zlib-ng` 缺 `arch/x86` 源文件，x64 默认会因
  `No SOURCES given to target: zlib-ng` 失败；关掉优化后走 generic 实现。
- `-DWOWDECOMP_RETAIL_ASSETS=ON`：`MountCustomize` 扩展无条件参与构建，引用
  `Retail::Db2::appearance::*` / `Retail::CascSource` 等符号；不开启会把 14 个外部符号留给链接器报错。
- 生成器 `install_m3_vulkan_shaders.py` 需要 `--translated/--client`，当前未运行（Vulkan shader 安装可选）。

## 产物

构建成功后生成：

| 文件 | 大小 | SHA256 |
|---|---|---|
| `src/wowdecomp/bin/Win/Wow64.exe`（已复制为 `dist/CoA64.exe`） | 19,074,048 B | `53DFEC2D7FC8A124E568759CE8B3DE4F6E585234F9459245A6B1289F1A51531C` |
| `src/wowdecomp/bin/Win/XvidDecoder.dll`（已复制为 `dist/XvidDecoder.dll`） | 455,680 B | 见 dist/build-info.txt |

## 结果

- 构建：`cmake --build ... --target Wow` exit 0；`Wow64.exe` 链接成功。
- 冒烟启动（`test-client-bare`：本 exe + hard-link 的 Data + 最小 WTF，不加载 live 的 dxvk/LuxVelum/OptiScaler）：
  - 首次启动弹系统对话框「找不到 XvidDecoder.dll」；把同一次构建出的 `XvidDecoder.dll` 放到 exe 旁即可继续。
  - 之后进程能走完 DBC 加载（236 store）、扩展加载（Extensions.log）、Vulkan 初始化（vulkan.log：pipelines/present/queries ready），
    随后以 `0xC0000374`（STATUS_HEAP_CORRUPTION）退出，未到登录界面。
  - 试过补 pack 的 `Vulkan/`、`VulkanShaders/`、`Esteria*.bin` 目录与 live 的 `WTF/Config.wtf`，退出点不变；
    `Errors\` 未产生崩溃文件（该构建的崩溃记录器没抓到）。
- 结论：**客户端能构建、能启动到渲染器初始化**；到登录界面的失败与本机运行时组合有关（我们构建的 exe 与 live 客户端自带的
  DLL/静态扩展/数据版本不同，且缺少与 live 一致的 Vulkan 翻译产物）。真正实机建号还缺一个可登录的服务端与匹配的客户端补丁集，
  见 `docs/verification-checklist.md`。
