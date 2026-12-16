# MPQ 多扇区读取偏移修复（2026-12-14）

> 客户端源码树 `/src/` 在 `.gitignore` 里，这里记录改动与验证证据；代码本身在磁盘。

## 问题

`IOMpqUnit.cpp:927`（`ReadRun()`）原来按**当前扇区**的大小推进偏移：

```cpp
this->m_next->Read(raw, start + i * sectorSize, sectorSize, nullptr)
```

`sectorSize` 对最后一个扇区是 `m_lastSectorSize`。当一个“尾段连续存储”的 run 里包含文件尾扇区时，
第 2 个及之后的扇区就按文件尾扇区大小（常见 2564）去乘，导致读到错误数据 → adler 校验失败
（`IOMpqUnit.cpp:945-947`）→ `ReadSectors` → `SFileReadFile` Fatal `0x85100086`，客户端直接崩。

典型实例：`lichking.MPQ` 的 `10006 ZD_FLAGSTONESK_s.blp`（88580 B，22 扇区，尾段存储 4 个扇区）：
`start=72701`，正确偏移 `72701+3*4096=84989`，错误偏移 `72701+3*2564=80393`。

## 改动（一行）

```diff
-            if (!this->m_next->Read(raw, start + i * sectorSize, sectorSize, nullptr)) {
+            if (!this->m_next->Read(raw, start + i * this->m_sectorSize, sectorSize, nullptr)) {
```

读取长度仍用 `sectorSize`（最后一个扇区只读实际长度），只有偏移基数换成固定的 4096 字段。
`// VERIFY: 78cbfb13 manual` 标记保留。

## 二进制证据

新 `CoA64.exe` 与修复前同尺寸（20,056,064 B），`.text` 只多出一处簇（该函数长 4 字节，跳转目标整体后移），
循环里的乘法参数从寄存器 `r12d`（当前扇区大小）改为 `dword ptr [r13+0x80]`（`m_sectorSize`）：

```
old: mov r8d, r12d ; imul r8d, r14d ; add r8d, edx   (edx = start)
new: mov r8d, r14d ; imul r8d, [r13+0x80] ; add r8d, edx
```

## 数据验证（lichking.MPQ，2,553,948,549 B，16,181 块）

用自有解析器解密块表后逐块重算（脚本 `D:\DSH-source\.tmp-mpqfix\replay2.py`）：

| 项 | 结果 |
|---|---|
| 多扇区压缩块 | 13,385 |
| 修复前偏移会算错、且尾段存储 run >= 2 的块 | **12**（正好是崩溃集合） |
| `10006 ZD_FlagstonesK_s.blp` | 正确 84989 = 块表 `start+3*4096`；旧值 80393；adler32 正确载荷 `0x3C611435`、旧读取 `0x0538ED87`；StormLib 解出的尾扇区 adler 同为 `0x3C611435` |
| `2319 SP_CrystalsongGrassD_s.blp` | 正确 84265、旧值 82733；adler32 正确载荷 636814210、旧读取 13504727；StormLib 参考同值 |

其余 10 个受影响块：2048、2177、2300、7721、9609、9814、9929、9942、9966、16180。

## 部署

- 新 exe：20,056,064 B，sha256 `8EC9B59A36C6E9D7C4B1D59DE56C6ECA86F371B99B4E043FD5FF570A9AD0937E`
- 备份：`D:\Game\ascension-live - 副本\CoA64.exe.bak-mpqfix`（修复前 `C12B5CA1…200E0D`）
- 客户端 `Data\enUS\Realmlist.wtf` 与 `WTF\Config.wtf` 仍为 `10.10.10.253`；抓包代理未启动。
