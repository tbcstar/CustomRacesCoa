| CoA Launcher.exe | 27.72 | 2.8 | 398980E92BDDD83A |
| CoA32.exe | 7.34 | 3, 3, 5, 12340 | E7C2A69CB86804EB |
| CoA64.exe | 13.92 |  | A4EBF92A8DDD3D3F |
| d3d10core.dll | 0.19 | 10.0.17763.1 (WinBuild.160101.0800) | 2B9150F290CC1B09 |
| d3d11.dll | 4.39 | 10.0.17763.1 (WinBuild.160101.0800) | 20E0D58AE836BC9D |
| d3d8.dll | 1.55 | 10.0.17763.1 (WinBuild.160101.0800) | EFB950FC91EC612A |
| d3d9.dll | 7.52 | 10.0.17763.1 (WinBuild.160101.0800) | 493BD66731F40E91 |
| discord_game_sdk.dll | 3.01 |  | D8E7D9FEB3DE8482 |
| DivxDecoder.dll | 0.39 |  | ED34D37B575C91A5 |
| DivxTac.dll | 0.09 |  | 30C3B677D63ED581 |
| dxgi.dll | 25.63 | 10.0.0.1 | F5DC0935E4629CF0 |
| Extensions.dll | 7 |  | A5C2DEA309EAD79B |
| Launcher Selfupdater.exe | 9.92 | 2.8 | EDDC7BCA09EF4A62 |
| LuxVelum64.dll | 1.64 |  | C90860255E10F592 |
| MMgr64.exe | 0.35 |  | FA9CBCD062EDECC0 |
| Newtonsoft.Json.dll | 0.68 | 13.0.3.27908 | E1E27AF7B07EEEDF |
| WowError.exe | 0.2 | 1.0.0.0 | A1A159D1F2E81E93 |
| xvidcore.dll | 0.75 |  | 1C19803A7D0D8FE2 |
| XvidDecoder.dll | 0.44 |  | E20F8C3B923DCA7D |
## 重构版 Extensions.dll（ascension-extensions-reconstruction, x86）

| 文件 | 大小 | 架构 | SHA256 |
|---|---|---|---|
| Extensions.dll（live） | 7.0 MB | x86 (0x14C) | A5C2DEA309EAD79B… |
| Extensions.dll（重建, 本机） | 7,319,040 B | x86 (0x14C) | BBAC05B6ED51E036B018F5A2DF41E119EC3D8B48709A8BCABEBE2C7DA63A4851 |

x64 CoA64 不加载该 DLL（崩溃报告的已加载模块里没有它）；该仓库无 coa64 分支，CMake 强制 32 位。
