# R3 CoA64 客户端退出崩溃 — 技术记录

来源：`2026-12-19 10.53.45 Crash.txt`（玩家机 `E:\时光回溯\CoA-live-64\CoA64.exe`），
`Exception 0xC0000005 at 0033:00007FF6EBBB7EC3`，写 `0x0000028DE9DB6060`；
按符号偏移对应 PRD 记录 `0x140037EC3` ← `0x14007D22B` ← `0x140CBE94E`，发生在退出清理而非游戏逻辑。

## 根因

- `WoW/Common/TextureCache.cpp` 的文件级静态 `TSHashTable<CACHEENTRY, HASHKEY_NONE> s_cacheTable` 持有所有 `CACHEENTRY` 节点；节点本身由 `s_entryHeap` 指向的 ObjectAlloc 堆分配。
- 退出链：`DestroyEngineCallback`（WoW/Source/Client.cpp:1695）→ `WowClientDestroy`（Client.cpp:1698）→ `CCharacterComponent::Destroy`（Client.cpp:558）→ `TextureCacheDestroy()`（CharacterComponent.cpp:5709）。修复前 `TextureCacheDestroy()` 只 `delete s_entryHeap`（4 字节句柄持有者），没有摘掉 `s_cacheTable` 的 `m_fulllist` / `m_slotlistarray` 链。
- `DestroyEngineCallback` 后续调用 `ObjectAllocDestroy()`（Client.cpp:1711）释放包含这些节点的堆；进程退出时静态析构 `~TSHashTable()` → `InternalClear(1)` → `m_fulllist.UnlinkAll()` 读写已释放节点，触发访问冲突。

## 修复

- `WoW/Common/TextureCache.cpp` `TextureCacheDestroy()`：在 `delete s_entryHeap` 之前调用 `s_cacheTable.Destroy()`。
- `TSHashTable::Destroy()`（Engine/Source/Storm/H/stpl.h:1055）先 `InternalClear(1)` 摘空全部链表，再把 `m_slotmask` 置回 `0xFFFFFFFF` 并 `m_slotlistarray.Clear()`。之后 atexit 的 `~TSHashTable()` 面对空表是安全的；若登出后再次创建纹理，`Insert` 会因 `m_slotmask == 0xFFFFFFFF` 重新 `Initialize()`。
- 上游 `D:\DSH-source\wowdecomp\WoW\Common\TextureCache.cpp` 同函数同样缺少摘链，本修复为本仓独有。

## 回归护栏

- 新增 `Tools/coa/tests/test_texturecache_destroy.py`：解析 `TextureCacheDestroy()` 函数体，断言 `s_cacheTable.Destroy();` 出现在 `delete s_entryHeap;` 之前。

## 验证结果

- `cmake --build out/build/x64-Release --target Wow`（vcvars64 环境）：exit 0，产出 `bin/Win/CoA64.exe`。
- `python -m unittest discover -s Tools/coa/tests -t Tools/coa`：28 tests OK。
- `node --test "Tools/__tests__/*.test.mjs"`：8 pass / 4 fail，均为本次改动之前已存在的失败（见下）。

## 预先存在的失败（非本次改动引入）

- `WoW/Source/WowServices/HwidTrailer.h:40` 的 5 行注释块（在提交 759028f7 中引入）触发 comment_budget 两项、comment_budget_diff 两项失败。
- `Tools/__tests__/delivery_contract.test.mjs` 要求每个 task 夹都有 PRD.md / ACCEPTANCE.md；r2（20261218-r2-hwid-version-check-fix）与 r3 夹在 patch 模式下只有 meta.json。

## 遗留手工验证

- 在玩家机用新 `CoA64.exe` 进入游戏后正常退出，确认不再产生 `Logs/Errors/*Crash.txt`；本机没有可驱动的客户端登录会话，未执行。
