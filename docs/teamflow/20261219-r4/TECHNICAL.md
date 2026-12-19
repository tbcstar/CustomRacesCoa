# R4 CoA64 客户端退出崩溃 — 技术记录

来源：`C:\Users\yuan\Downloads\Errors\2026-12-19 11.56.43 Crash.dmp`（玩家机 `E:\时光回溯\CoA-live-64\CoA64.exe`），
ERROR #2232418436 (0x85100084)，Exception 0xC0000005 at 0033:00007FF7BCC67ECA，读 0x000001FFD1C07008。
与 r3（20261219-r3-coa-client-crash-fix）的 10.53.45 崩溃栈同一条链：r3 只修了栈顶的 TextureCache 析构，未触及根因。

## 根因

- minidump 中 `global_State.strt`：size=0x100000（1,048,576），nuse=1,048,811，哈希表刚越过满载阈值，正在向 2,097,152 槽翻倍。
- `Engine/Source/lua-5.1/src/lstring.c` 的 `newlstr` 在 `tb->nuse > tb->size` 时调用 `luaS_resize(L, tb->size*2)`；
  `luaS_resize` 走 `luaM_newvector(L, newsize, GCObject *)`，而 `llimits.h:30` 的 `MAX_SIZET=0x1000000` 是 32 位基线遗留值，
  `lmem.h:20` 检查 `(n+1) <= MAX_SIZET/sizeof(GCObject*)` = `0x1000000/8` = 2,097,152。`newsize+1=2,097,153` 超限。
- 结果：`luaM_toobig` → `luaG_runerror("memory allocation error: block too big")`；该调用没有保护帧（errorJmp），
  `luaD_throw` → `panic` → `exit(1)`，接着 atexit 静态析构 `TSHashTable` 调 `UnlinkAll` 踩已释放节点，呈现为 0xC0000005。
- 栈底崩溃只是 exit(1) 的附带症状；真正修复点在 Lua 字符串表的扩容判断。

## 修复

- `Engine/Source/lua-5.1/src/lstring.c`（`newlstr` 的扩容条件）：在原有 `tb->nuse > tb->size && tb->size <= MAX_INT/2` 之外，
  增加 `cast(size_t, tb->size) * 2 + 1 <= MAX_SIZET / sizeof(GCObject *)`，复刻 `luaM_newvector` 的验收式。
- 1,048,576 槽触顶后不再翻倍；后续新串继续挂在 1M 槽的链上（nuse 可超过 size，查找均摊仍可用），避免把整机进程拖进 panic/exit。
- 不改 `llimits.h` 的 `MAX_SIZET`（不扩大其他 Lua 向量分配上限），保持单点最小改动。

## 回归护栏

- 新增 `Tools/coa/tests/test_lua_strt_growth.py`：
  - 断言 `newlstr` 扩容条件含 `MAX_SIZET / sizeof(GCObject *)` 的槽数上限；
  - 数值校验 0x80000 翻倍允许、0x100000 翻倍被拒（0x200001 > 0x200000）。
- 一次性运行时探针 `logs/teamflow/tf-mxtw0goq-jylbpn/scripts/probe_lua_strt_growth.py`（logs 为临时区）：
  链接改后的 `out/build/x64-Release/lib/lua.lib`，停止 GC 后连续 intern 1,060,000 个唯一字符串，再查询末串并 `lua_close`。

## 验证结果

- `cmd /c logs\teamflow\tf-mxtw0goq-jylbpn\scripts\build-lua-check.bat`（vcvars64 后 `cmake --build out/build/x64-Release --target lua --target Wow`）：exit 0，lua.lib 重编、`bin/Win/CoA64.exe` 重链。
- `python -m unittest discover -s Tools/coa/tests -t Tools/coa`：30 tests OK（含新增 2 条）。
- `node --test "Tools/__tests__/*.test.mjs"`：12 pass / 0 fail。
- `python logs\teamflow\tf-mxtw0goq-jylbpn\scripts\probe_lua_strt_growth.py`：exit 0，`after_fill nuse=1060039 size=1048576`、`lookup=ok`、`closed=1`。

## 遗留手工验证

- 玩家机用新 `CoA64.exe` 进入插件/字符串量大的场景后正常退出，确认不再产生 `Logs/Errors/*Crash.txt`；本机无可用登录会话，未实跑客户端。
