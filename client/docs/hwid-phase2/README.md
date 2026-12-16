# HWID Phase 2 复现材料

配套文档：`docs/client-hwid-phase2-alignment.md`（同内容另存于
`src/customracescoa/docs/2026-12-14-client-hwid-phase2-alignment.md`，`/src/` 不入库）。

## 这里有什么

| 文件 | 说明 |
|---|---|
| `repro_hwid.py` | 给定密钥与 5 个 identity，复算 `HMAC-SHA256(key, kind || identity)`，可与抓包尾部逐 kind 比对 |

## 怎么跑

```powershell
# 1) 从 HwidTrailer.cpp 的 kHmacKey 取 32 字节（勿提交、勿贴工单）
$env:HWID_KEY_HEX = '<64 hex 字符>'

# 2) 抓一份登录尾部（账号名之后、含 CHW1 的四字节），存成 tail.bin；或直接用开发机样本
python repro_hwid.py --trailer tail.bin

# 3) 换机器核对：覆盖任意 kind 的 identity 文本
python repro_hwid.py --identity 5=AABBCCDDEEFF --trailer tail.bin
```

预期输出：5 行 `MATCH`，末行 `all compared components match: True`。
开发机上已验证（174 B 尾部 / 5 kind，2026-12-14）。

## 密钥与样本的约定

- **脚本不含密钥**；只从 `--key-hex` / `HWID_KEY_HEX` 读取。
- 尾部样本（`trailer64.bin`）与逆向期工具（`align_test.c`、`fn.py`、`thunks.py`、`ban_test.py`）留在
  `D:\DSH-source\.tmp-hwid\phase2\`，不入库：`align_test.c` 内含密钥字面量，属于本机取证材料。
- `Extensions.dll` 轮换密钥或改 identity 格式后，重抓 32 位尾部并按文档"维护提示"重走一遍。