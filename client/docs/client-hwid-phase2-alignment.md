# 客户端 HWID Phase 2：64 位尾部与 32 位逐字节对齐（2026-12-14）

> 本页是**可入库副本**：`/src/` 整体在 `.gitignore` 里（第 12 行），客户端源码树无法入库，
> 因此同一份内容另存于 `src/customracescoa/docs/2026-12-14-client-hwid-phase2-alignment.md`（工作区磁盘）。
> 改一处请同步另一处。复现脚本见 `docs/hwid-phase2/`。

## 结论

`CoA64.exe`（64 位）与 `CoA32.exe` + `Extensions.dll`（32 位）在同一台机器上产生**完全相同**的 HWID 尾部，
5 个 kind 全部一致，因此已入库的 HWID 封禁对 64 位玩家生效。253 实测：同机 32 位/64 位尾部逐字节相同，
`account_hwid` 两代哈希一致，种子封禁后挑战阶段直接回 `WOW_FAIL_BANNED`。

## 尾部结构

登录包（`AUTH_LOGON_CHALLENGE`）里账号名之后的全部字节：

```
[ver:1][platform:1][count:1] + count × [kind:1][digest:32] + [payloadLen:LE16] + "CHW1"
```

- `ver = 1`，`platform = 0 (Windows)`，`count` ≤ 8。
- `payloadLen`（LE16）= `3 + count × 33`，即不含 magic 的字节数；校验为 `payloadLen + 2 + 4 == tailLen`。
- magic 为 4 字节 ASCII `CHW1`（32 位二进制里以 `"CHW1 "` 出现并 push 4 字节长度）。
- 服务端解码见 `azerothcore-wotlk-coa/src/server/shared/Hwid/HwidTrailer.cpp`（`ParseTrailer` / `EncodeTrailer`），
  双方结构必须逐字节相同。

## 哈希公式（关键，不是裸 SHA-256）

```
digest = HMAC-SHA256(key, byte(kind) || identity_ascii)      // identity 无末尾 NUL
```

- `key`：32 字节固定密钥，**客户端内置**。常量位于 `WoW/Source/WowServices/HwidTrailer.cpp` 的 `kHmacKey`，
  逆向来源为 32 位 `Extensions.dll` 的 `.rdata`（VA `0x106694C4`，紧随 `"CHW1 "` 字符串）。
  **不要把密钥字面量抄进文档、脚本或工单**；需要时从代码常量或 32 位二进制里取。
- 服务端在此之上再用 `HWID.Secret` 做一次 HMAC 密封后落库（`SealComponents`），所以库里存的值与客户端摘要不同。
- 32 位二进制里没有"裸 SHA-256 送服务端"的路径；Phase 2 之前的 64 位实现（裸 SHA-256 + 不同 identity）正是
  哈希对不上的根因。

## 5 个 kind 的 identity 规则

| kind | 名称 | identity 文本 | 采集方式 |
|---|---|---|---|
| 1 | SystemUuid | 32 位大写 HEX、**无短横**、WMI 混序（RFC4122 前 4/2/2 字节小端反转），例 `DAB963CE854EFD124D4D60CF84A91E48` | SMBIOS type 1 偏移 0x08 的 16 字节；全 0/全 FF 视为无效，回退 `HKLM\SOFTWARE\Microsoft\Cryptography\MachineGuid`（去 `-`、转大写） |
| 2 | Baseboard | 基板**序列号**单字段，原样（无分隔符、无拼接），例 `240943671803464` | SMBIOS type 2 字符串表索引 7；`DEFAULTSTRING`/`TOBEFILLEDBYO.E.M.`/`SYSTEMSERIALNUMBER`/`NOTAPPLICABLE`/`NOTSPECIFIED`/全 0 判占位→该 kind 丢弃 |
| 3 | SystemDisk | 物理盘序列号，**仅去首尾空白**，保留大小写与标点，例 `0025_384B_41BA_8A1C.` | 对**卷**句柄 `\\.\C:` 发 `IOCTL_STORAGE_QUERY_PROPERTY`（`STORAGE_DEVICE_DESCRIPTOR`）取 SERIAL；不必打开 `PhysicalDriveN`（非提权也能拿到）。卷打不开时回退卷序列号（`GetVolumeInformation` 的 `0x%08X`）——该 kind 会因此与 32 位不同 |
| 4 | Tpm | `SHA-256(EKPUB)` 的 64 位大写 HEX，例 `F05AA79D…CDED798D` | `NCryptOpenStorageProvider("Microsoft Platform Crypto Provider")` + `NCryptGetProperty("PCP_EKPUB")` 取 283 字节 blob，再 SHA-256。无提供程序/无 TPM 时该 kind 丢弃 |
| 5 | PrimaryMac | MAC 大写无分隔符，例 `60CF84A91E48` | `GetAdaptersAddresses(AF_UNSPEC)` 顺序中第一个 `HardwareInterface && ConnectorPresent` 的适配器；过滤虚拟网卡（TAP、蓝牙）与 loopback；全无时回退"第一个 up 的非 loopback" |

实现位置：`HwidTrailer.cpp` 的 `SystemUuidIdentity` / `BaseboardIdentity` / `SystemDiskIdentity` / `TpmIdentity` /
`PrimaryMacIdentity`，末尾 `CollectComponents()` 按 kind 1→5 顺序打包。

工程注意：
- `MIB_IF_ROW2`/`GetIfEntry2` 在部分 SDK 下不可直接声明，本实现用本地镜像结构 + 运行时 `GetProcAddress("iphlpapi.dll","GetIfEntry2")`；
  只填 `InterfaceIndex` 也足以取回 `InterfaceAndOperStatusFlags`（`+1152` 字节，bit0 `HardwareInterface`、bit2 `ConnectorPresent`）。
- 磁盘序列号走卷句柄是刻意的：`PhysicalDriveN` 在非提权下可能 `ACCESS_DENIED`，而 32 位客户端读的就是卷描述符。

## 对齐验证（可复现的证据）

1. **字节级**：32 位客户端与 64 位客户端登录同一服务端，抓包尾部 174 B 完全相同（`[ver=1][platform=0][count=5]` +
   5×33 + `A8 00` + `CHW1`）。
2. **哈希级**：本机 5 个 identity 用上面的公式重算，5/5 命中尾部 digest（`repro_hwid.py`）。
3. **数据库级**：253 `acore_test_auth` 的 `account_hwid`（账号 `WOWTEST`, id 2）只有两代行；新 64 位登录只把
   `last_seen` 前移，**未插入新行** → 服务端密封后的哈希与 32 位时代完全一致。
4. **封禁级**：把 32 位时代的 kind1/kind2 哈希写入 `hwid_banned`，64 位挑战阶段直接回 `00 00 03`
   （`WOW_FAIL_BANNED`，无密码校验）；清理后恢复 `00 00 00` 正常下发挑战。

## 降级情形与 N-of-M 的影响

封禁匹配是 N-of-M：`HWID.MatchThreshold`（默认 2）个 kind 命中即拒。因此单个 kind 采集失败**不致命**：

- 无 TPM 的机器只发 4 类；由 32 位 5 类入库的封禁，仍有 4 类可比，2 项阈值照常命中。
- 卷被锁死（序列号回退）只会让 kind3 与 32 位不一致，其余 kind 仍可匹配。
- 网卡枚举顺序变化（插拔 USB 网卡/扩展坞）会让 kind5 漂移，32 位同源同缺陷，不是 64 位新引入的问题。
- 若某机器**所有** kind 都采不到，客户端不发尾部，`HWID.Required=1` 时登录被拒（行为与 32 位一致）。

## 复现脚本清单

| 脚本 | 位置 | 用途 |
|---|---|---|
| `repro_hwid.py` | 与本文同目录（`docs/hwid-phase2/` 有可提交副本） | 给定 5 个 identity 与密钥，复算 HMAC 摘要并与抓包尾部比对；密钥从 `HwidTrailer.cpp` 的 `kHmacKey` 取，用 `--key-hex`/`HWID_KEY_HEX` 传入，**不在脚本里内置** |
| `align_test.c` | 逆向期临时目录 `D:\DSH-source\.tmp-hwid\phase2\`（未入库） | 运行时用 SMBIOS / 卷描述符 / `GetAdaptersAddresses` / NCrypt 现场取 identity 并比对，x86/x64 双构建均 5/5 命中；内含密钥字面量，**不入库** |
| `ext_info.py` / `fn.py` / `thunks.py` | 同上（未入库） | 32 位 `Extensions.dll` 的 PE 解析、函数反汇编、导入 thunk 与调用点映射（下次轮换密钥时重走这条路） |
| `ban_test.py` / `probe_ctl.py` | 同上（未入库） | 直接向 253 发挑战帧验证 `00 00 03` / `00 00 00` 两类响应 |

`repro_hwid.py` 的输入尾部一般来自抓包（登录时在 3724 前置一个透明转发代理，落盘 hex），不是仓库资产；
需要样本时按上表用 `ban_test.py` 的思路自抓一份。

## 维护提示

- **上游若升级 `Extensions.dll`**（Ascension 轮换密钥或改 identity 格式），本对齐会失效：重新抓 32 位尾部，
  用 `fn.py` 反汇编 `0x29A050`/`0x29CAD0` 附近确认哈希调用与 identity 格式，更新 `kHmacKey` 与五个 identity 函数，
  再用 `align_test.c` 回归 5/5。
- 服务端契约（解码、密封、`account_hwid`/`hwid_banned` 语义）不需要跟着改；客户端对齐即生效。
- 回归只需两步：同机 32 位 + 64 位各登录一次 253，比对 `account_hwid` 是否只更新 `last_seen`。

## 变更记录（2026-12-14）

- `WoW/Source/WowServices/HwidTrailer.cpp`：新增 `kHmacKey`/`HmacSha256`，`AddIdentity` 改为 HMAC；kind1 改 WMI 混序、
  kind2 只取序列号、kind3 走卷句柄、kind4 改 NCrypt `PCP_EKPUB`、kind5 增加 physical+connector 过滤。
- `HwidTrailer.h`：注释同步为"客户端内置密钥做 HMAC，服务端再用 Secret 密封"。
- 产物：`CoA64.exe` 20,056,064 B，sha256 `C12B5CA19CC9B4B07D339B110B00A8E6B0365A2141C8DF502F5678EAE6200E0D`；
  部署于 `D:\Game\ascension-live - 副本\CoA64.exe`，上一版备份 `CoA64.exe.bak-phase2`（`05205EA2…A23B30`）。
- 客户端 `/src/` 不被 git 跟踪，本页与 `repro_hwid.py` 的入库副本放在仓库 `docs/` 下。