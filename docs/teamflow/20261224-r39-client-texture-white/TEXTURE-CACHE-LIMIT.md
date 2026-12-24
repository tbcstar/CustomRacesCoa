# 纹理缓存上限（TextureCacheLimit）依据

从 [Texture.cpp](</D:/DSH-source/CustomRacesCoa/Engine/Source/Services/Texture.cpp>) 的 `TextureCacheLimit()` 上移出的说明（r39，2026-12-24）。

- 原版把已释放纹理缓存上限固定在 64 MB（内存 < 1 GB 时为 32 MB），按 2008 年 32 位客户端设定。
- 缓存过小时，掉出缓存的纹理会反复销毁重建（单次会话可达数千次）。
- x64 客户端按物理内存缩放：< 1 GB → 32 MB；< 8 GB → 256 MB；否则 1 GB。

函数本身见 Engine/Source/Services/Texture.cpp:1115 附近，符合注释预算（VERIFY/OFFSET + 代码）。