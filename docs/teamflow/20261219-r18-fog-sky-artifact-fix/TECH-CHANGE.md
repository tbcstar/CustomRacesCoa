# r18 · TECH-CHANGE — AR 幽影谷路线 A 过曝修复（T2a/T2b）与深紫碎块同源判定（T1）+ T4 交付自检

> 阶段：dev（T1 → T2a → T2b → T3 → T4 交付自检；**不是 QA**）。状态：**路线 A 两处已落地；AC-6 未达（同源-超允许面，另见 `ARTIFACT-PLAN.md`）；白天 AC-2 未用合规机位复核**。

## 0. 结论速览

- **T1 裁决：同源**（HD::Fog：sky band 78.6% + sky 太阳项归零/阴影 ambient 与太阳 in-scatter 的硬边 + Composite 0.7→1.0 高光肩）。证据 `logs/teamflow/tf-mxugv5xl-kectub/r18-evidence.md` / `.json`。
- **T2a** `Fog.comp` Scatter 太阳项 `BoundSun`（kSun 0.85）：21:40 同条件 → AC-2 PASS，AC-3 FAIL（bottom35 蓝 27.12 < 27.41）。
- **T2b** `Fog.comp` Composite 有界 C1 肩部（knee 0.70 / cap 0.86）：21:40 同条件 → **AC-2 PASS + AC-3 PASS**（`t2b-world.png`）。
- **AC-6：FAIL** — `r18_roi.py --before ab-default --after t2b-world` → afterHits 11895 / N0 11201 = ratio **1.062**，newDarkBlocks **1**（area 42, y341/x1552）。碎块仍在：sky band 像素走 `ray.sky` 零太阳分支只剩 ambient 深紫；修它需改 sky 分支，超出 r18 允许面 → 按 TECHNICAL §4.4 写 `ARTIFACT-PLAN.md`，请 lead 定范围 / 开新任务。
- 未提交（dev 不 commit；由 host 统一收口）。`git diff --check` exit 0；check-r18-contract 26/26；check-r18-spirv 8/8；check-r18-exe 10/10；构建 exit 0；部署 exe SHA256 `6C8574D2588F9E9B49D9F079B0561EDA2F608145CB0BB2D9442AD4BD5EB5B678`。`node --test` 12/13（1 个既有的文档完备性失败，与本 diff 无关，见 §5）。

## 1. 改动文件与可回滚性

| 文件 | hunk | 内容 |
|---|---|---|
| `WoW/Source/WorldClient/HD/Shaders/Fog.comp` | T2a（改后 91-96, 104-106） | 新增 `BoundSun(vec3 s)`（色相保持、线性渐近 kSun=0.85）；sun0/1/2 改为 `ray.sky ? vec3(0.0) : BoundSun(fog.r[10|15|20].rgb * Phase(...))` |
| `WoW/Source/WorldClient/HD/Shaders/Fog.comp` | T2b（改后 160-169） | Composite：`peak>0.7` 的 1.0 渐近肩 → `kKnee 0.70 / kCap 0.86` 的 C1 有界肩（`kKnee + (kCap-kKnee)*(1-exp(-(peak-kKnee)/(kCap-kKnee)))`），保留 `saturate` + `pow(...,1/2.2)` 与 `c_vp.z>2.5` debug3 分支 |
| `WoW/Source/WorldClient/HD/Shaders/Spirv.inc` | 重生 | `python WoW/Source/WorldClient/HD/Shaders/Compile.py <glslang 16.6.0.exe>`；sha256 `667C4E3287F3AAAEBCEF1EC62C0E2DB49B0922EC6129978020131D6D37514365`；相对 HEAD 只有 `kFogSingle` / `kFogMarch` / `kFogComposite` 三数组变 |

**未改**：`HdFog.cpp/.h`、`WorldFrame.cpp`、`HdGrade.cpp`、`HdBloom.cpp`、`Compile.py`、`0.998046875`（`Fog.comp:76`）、sky 零太阳三元式、`useShadow` sky 守卫、debug 1–5 编码、blur、cvar 默认值（hdFog=1, hdFogSun=1, hdFogDensity=3, hdFogAmbient=4.75, hdFogShadow=1, hdFogDebug=0, hdDepthProbe=0, hdGrade=1, hdGradeStrength=1）、LUT 8248427、strength 1.00。

**Git/回滚**：按 dev 政策未创建 commit（host 收口时提交；本轮无法代 host 拆 commit）。两处改动是 `Fog.comp` 两个相距 ~55 行的独立 hunk，可分别 revert；若验收要求“各自独立 commit 并各附证据”，可按 hunk 拆为 T2a（`BoundSun` + 104-106 三行）与 T2b（160-169 的 Composite 常量/肩部），各自证据见 §3/§4。

## 2. T1 同源判定（G1，改渲染前）

**裁决：同源**（`r18-evidence.json`：`verdict="同源"`，`r18_evidence.py` exit 0）。

- 修前 21:40 同机位：`ab-default.png`，ROI A'∪B'，掩膜 `R>=0.8G && mean(R,G,B)<130` → **N0 = 11201 px**（全帧 0.3445%）。
- `hdFogDebug 5` raw16 解码（`raw=round(R*255)/255+round(G*255)/65025`，`Fog.comp:175`）：N0 中 raw≥0.998046875 的 **sky band = 0.7858**（8802 px），几何 = 0.2142（2399 px）；`hdFogDebug 2` 纯蓝占掩膜 0.7891，交叉吻合。
- 单变量 A/B（N0 中仍匹配暗掩膜的比例）：

| 条件 | 占 N0 | 读法 |
|---|---|---|
| default（修前） | 1.0000 | 基线 11201 |
| `hdFog 0` | 0.7813 | 整帧变暗紫，按色阈值仍暗 → 单独不具判别力 |
| `hdFogSun 0` | 1.0000 | 关太阳项后碎块仍在（同时亮青雾也没了）→ 不是太阳项**单独**造成 |
| `hdGrade 0` | 0.9877 | 与 Grade/LUT 无关 |
| `hdGradeDebug 1` | 0.9773 | 同上 |
| **`hdFogDebug 3`（fog only, scene=0）** | **0.9646** | 去场景仍有同形暗块 → 暗块由 HD::Fog 自身产生（sky/subset 内 0.9799；geo 子集 0.9083） |
| `hdFogDebug 1`（距离） | 0.9779 | —— |
| `hdFogDebug 4`（阴影） | 0.9755 | geo 子集 0.9033 的 `SunVisible<0.51` → 那 21.4% 多为阴影侧雾 ambient |

- **机制 + file:line**（行号：HEAD（改前）= 括号前；改后 T2a 插 6 行 = 括号内）：
  1. `Fog.comp:76` — `ray.sky = ray.raw >= 0.998046875`：N0 的 78.6% 是 sky band。
  2. `Fog.comp:98-100`（改后 104-106）— sky 的 `sun0/1/2` 被三元强制 `vec3(0.0)`；`useShadow` 也归零（HEAD 101 / 改后 107）→ `S=1`（HEAD 138 / 改后 144）→ `col_i = fog.r[9|14|19].rgb`（仅 emissive ambient，`HdFog.cpp:308` = `emissive^2.2 * hdFogAmbient*0.034`）。
  3. `Fog.comp:104`（改后 110）— sky 的 `D = c_range.x`（`c_range=fog.r[8]={5000,1/5000}`，`HdFog.cpp:296`）整段雾程。
  4. `Fog.comp:141-143`（改后 147-149）— 非 sky 的 `col_i = mix(fog.r[13|18|23].rgb, fog.r[9|14|19].rgb, S_i) + sun_i*S_i`：太阳照到的远景几何拿到无界 sun in-scatter（亮青）；阴影侧（`SunVisible≈0` → `S≈0`）只拿 shadow ambient（也是暗紫）。
  5. `Fog.comp:154-163`（改后 160-169）— Composite 的 `peak>0.7` 肩部渐近 1.0，压不住高光 → 亮侧被推到 255；与暗侧硬边 → 红框内“深紫/近黑碎块”。
  - 一句话：碎块不是 M2 树叶/alpha，而是**同一帧里 S≈0 的雾（sky band + 阴影侧几何）只拿 ambient 深紫、S>0 的太阳 in-scatter 雾亮青**，两类像素在树冠开口边缘相接形成硬边；Composite 渐近肩再把亮侧顶白。
- **为何 r6 / r8 没解决**：r6 修的是 HD ambient band 缩放，r8 把 Grade 采样线性化（LUT 8248427）。本 A/B 里 `hdGrade 0` 仍 0.9877 暗、`hdGradeDebug 1` 0.9773 暗 → 碎块与 Grade/LUT 无关；白块来自**未受限的 sun in-scatter + Composite 1.0 肩**，ambient 缩放不约束太阳项，也给不了 sky/阴影侧同样的太阳散射，所以两处既有修复都碰不到这个太阳/ambient 落差。
- **取证偏差（如实）**：位置 **[45,71]**（用户截图 [44,72]；发 `/console` 时一次 SendKeys 误走几步，Lua 精确位 0.45887649,0.71451551）；用 `hdTime 21.667` 强制 21:40 光照（右上时钟仍为真实 22:2x）；窗口 2416×1389 → 裁 (11,31) 得客户区 2394×1358；ROI 用用户红框归一化矩形沿 x 平移 **0.112**（`r18-rois.json`）。→ 结论用于同源判定/修后自测自洽；**完全同机位 [44,72] 的复拍留给 QA**。

## 3. T2a — Scatter 太阳项 `BoundSun`（线性域、色相保持软限幅）

```glsl
vec3 BoundSun(vec3 s) {
    float p = max(s.r, max(s.g, s.b));
    const float kSun = 0.85;
    return p > 1e-5 ? s * (kSun * (1.0 - exp(-p / kSun)) / p) : vec3(0.0);
}
// sun0/1/2 = ray.sky ? vec3(0.0) : BoundSun(fog.r[10|15|20].rgb * Phase(cosSun, ...));
```

- 色相保持：按峰值 p 等比缩放三分量；上界 < kSun=0.85（线性）→ 显示最高 `0.85^(1/2.2)*255 ≈ 232`（实拍峰值见下）。
- 保持：L76 `0.998046875`、sky 零太阳三元式、L104 D、useShadow、debug 1–5、blur 全部未动。
- 实测（`t2a-world.png`，21:40、[45,71]）：top35 [59.05,85.64,132.55]，bottom35 [31.84,35.10,27.12]，ge245_luma 0.072%，ge245_max 8.161%，all255 0.0285%（最大 255 块 56 px）→ **AC-2 PASS；AC-3 FAIL（蓝 27.12 < 27.41）**。ROI：afterHits 12459，ratio 1.1123，newDarkBlocks 6 → 仍未达 AC-6。

## 4. T2b — Composite 有界 C1 肩部

```glsl
const float kKnee = 0.70;
const float kCap = 0.86;
if (peak > kKnee) col *= (kKnee + (kCap - kKnee) * (1.0 - exp(-(peak - kKnee) / (kCap - kKnee)))) / peak;
return pow(saturate(col), vec3(1.0 / 2.2));
```

- `r18_sim.py` exit 0：knee 处左右斜率 1.000000 / 0.999997（C1），peak≤knee 恒等（暗部不降），上界 `cap^(1/2.2)*255 = 238.10 < 245`，单调。
- 复用同一返回路径（`c_vp.z>2.5` debug3 分支、`saturate`、1/2.2 gamma 未动），未加第二套 tone map。
- 实测（`t2b-world.png`，21:40、[45,71]）：top35 [58.99,85.49,132.40]，bottom35 [30.94,35.12,28.56]（≥ 基线 90% 线 [28.85,32.66,27.41]，也 ≥ 用户图线 [28.8,26.7,28.5]），ge245_luma 0.072%，ge245_max 7.980%，all255 0.0725%，largest255Block 62 px → **AC-2 PASS + AC-3 PASS**（`r18-metrics-t2b.json`，exit 0）。
- 试调 cap：knee 0.62/cap 0.74 → 21:40 bottom35 蓝 27.19 < 27.41 **AC-3 FAIL**、白天无改善 → 已回退 .70/.86（`t2b-cap74.png` / `r18-metrics-cap74.json`）。
- **AC-6 仍 FAIL**（`r18-roi-after.json`）：beforeHits 11201 → afterHits **11895**，ratio **1.0620**，newDarkBlocks **1**（area 42, y341/x1552）。按 raw 深度拆：残余 N0 命中里 sky 子集 8609/8802（97.8%）、几何子集 2310/2399（96.3%）；另有 976 个暗像素落在 N0 外（新暗块来源之一）。→ 路线 A 的允许面（非 sky 太阳项 + 高光肩）压不住 S≈0 的 ambient 暗侧：**不宣称修好，按未解决上报**。

## 5. T3 / T4 交付自检

| 检查 | 命令 | 结果 |
|---|---|---|
| 空白字符/冲突 | `git diff --check` | exit 0 |
| 静态契约 | `node logs/teamflow/tf-mxugv5xl-kectub/scripts/check-r18-contract.mjs` | exit 0，**26/26 PASS**（仅 Fog.comp+Spirv.inc 改；hunk 全在允许区段；sky 阈值单处 L76、sky 三 Sun 守卫、useShadow、debug、blur、HdFog cvar 默认/RawStats、HdGrade 默认未动） |
| SPIR-V 可重现 | `node logs/teamflow/tf-mxugv5xl-kectub/scripts/check-r18-spirv.mjs C:/Users/yuan/AppData/Local/Temp/glslang-16.6.0/bin/glslang.exe` | exit 0，**8/8 PASS**；重编前后 sha256 同为 `667C4E32…514365`；仅 `kFogSingle,kFogMarch,kFogComposite` 变 |
| exe 内嵌 | `node logs/teamflow/tf-mxugv5xl-kectub/scripts/check-r18-exe.mjs` | exit 0，**10/10 PASS**；5 个 kFog 数组各恰好嵌入 1 次（Single 4642 / March 3622 / Blur 1995 / Composite 2315 / Probe 291 words） |
| 构建 | `cmd /c logs\teamflow\tf-mxugv5xl-kectub\scripts\build-wow.bat` | exit 0（增量：up-to-date，无重编；前序 dev 曾在删 `HdFog.cpp.obj` 后完整重编成功） |
| 部署 / SHA | 工作区 `bin/Win/CoA64.exe` vs `D:/Game/ascension-live - 副本/CoA64.exe` | SHA256 均为 `6C8574D2588F9E9B49D9F079B0561EDA2F608145CB0BB2D9442AD4BD5EB5B678`，20430848 B，mtime 22:44:31 > Fog.comp 22:43:49 / Spirv.inc 22:44:00 |
| 指标门 | `r18_metrics.py`（bundled python 3.x + numpy 2.3.5） | `t2b-world` exit 0（AC-2+AC-3 PASS）；`t2a-world` exit 1（AC-3 FAIL）；`ab-default` 对同条件基线 exit 0；`t2b-day` exit 1（AC-2 FAIL）；`t2b-final` exit 1（AC-3 FAIL，见 §6） |
| ROI 门 | `r18_roi.py --before ab-default --after t2b-world --rois r18-rois.json` | **exit 1，FAIL**：afterHits 11895、ratio 1.062、newDarkBlocks 1 |
| CPU 复算 | `python logs/teamflow/tf-mxugv5xl-kectub/scripts/r18_sim.py` | exit 0（单调、C1、cap 显示 238.1<245、knee 下恒等、BoundSun≤kSun） |
| 仓库测试 | `node --test "Tools/__tests__/*.test.mjs"` | exit 1，**12/13 pass，1 fail**：`Tools/__tests__/delivery_contract.test.mjs:34` “every full-run docs/teamflow task folder has PRD.md and ACCEPTANCE.md” 报历史任务夹缺 PRD/ACCEPTANCE（r11/r12/r14/r15/r17/r6/r8 等）及 **r18 尚无 ACCEPTANCE.md**（验收阶段未到）。**既有文档完备性失败，与本次 Fog.comp/Spirv.inc diff 无关**，未修（不在允许面）。 |

说明：本机 PATH 的 `python` 无 numpy；`r18_metrics/r18_roi/r18_evidence` 须用 `C:/Users/yuan/.dsh/dsh-runtimes/dsh-primary-runtime/dependencies/python/python.exe`。`r18_sim.py` 不依赖 numpy，PATH python 可跑。

## 6. 未验 / 未解决（如实）

1. **AC-6 FAIL（同源碎块未修掉）**：见 §4 与 `ARTIFACT-PLAN.md`。修它需改 `ray.sky` 天空分支（或 S≈0 的阴影 ambient），超出 r18 AC-4 允许面（sky 零太阳不变量），本轮不夹带。
2. **白天 AC-2 未用合规机位复核**：合规条件为 AR 幽影谷 (45,74)、14:00–15:00、同机位四连拍（PRD AC-2）。本轮只试了强制 `hdTime 14.5`（漂移位 [45,71]，`t2b-day.png`）：top35 [194.72,140.76,193.37]，ge245_luma 5.477%，ge245_max 38.642%，all255 1.6821%，largest255Block 38396 → **FAIL**；bottom35 [46.49,42.11,41.08] ≥ 白天线 [30.4,32.4,36.7] → AC-3 PASS。该强制 14:30 观感/数值比 r16 QA 的 (45,74) 14:00–15:00 基线 top35≈(60,90,134) 亮很多，**不能代表 PRD 白天机位**；需 QA 在原机位复拍。
3. **最终 exe 未复拍**：AC-2/3 的 PASS 数值来自 `t2b-world.png`（22:38:40，`kKnee .70/kCap .86` 同一 shader 源码的先前构建）；最终 exe（22:44:31，SHA `6C8574…`，回退 .74 后重生并删 obj 重编）未再取 21:40 指标。两者内嵌 kFog SPIR-V 与当前 `Spirv.inc` 逐字节相同（check-r18-exe），但**字节级 exe 不同**，需 QA 用部署 exe 复拍。
4. **完全同机位 [44,72] 未复拍**：本轮为 [45,71] + hdTime 21.667 + ROI xShift 0.112；回退重建重启后位置漂到 [44,70]（`t2b-final.png`，22:45:26）：top35 [51.18,37.88,73.62]，bottom35 [32.09,30.08,28.86]（G 30.08 < 32.66）→ AC-3 FAIL；场景为另一视角/时段，**不可与 21:40 基线比 AC-2/3/6**，仅记为最终 exe 启动后的一次实拍。
5. **AC-9** 三模式（Lumenveil / 原本 Vulkan 逐像素一致）未验；**AC-10** 夜晚/沙漠/转向未验；**AC-11** p50/日志未验；**AC-13** 用户配合未做；**AC-14** 由验收阶段回复。
6. **两处独立 commit**：按 dev 政策未创建（工作区两 hunk，host 收口可按 hunk 拆）。
7. Config.wtf：hdTime 已回 -1（文件无 hdTime 行）、其余 cvar 默认；游戏已退出。

## 7. 复现命令（本机）

```
PY=C:/Users/yuan/.dsh/dsh-runtimes/dsh-primary-runtime/dependencies/python/python.exe
$PY logs/teamflow/tf-mxugv5xl-kectub/scripts/r18_evidence.py --shots logs/teamflow/tf-mxugv5xl-kectub/shots --gxlog "D:/Game/ascension-live - 副本/Logs/gx.log" --out logs/teamflow/tf-mxugv5xl-kectub/r18-evidence.json
$PY logs/teamflow/tf-mxugv5xl-kectub/scripts/r18_metrics.py logs/teamflow/tf-mxugv5xl-kectub/shots/t2b-world.png --baseline-json logs/teamflow/tf-mxugv5xl-kectub/r18-baseline-2140.json
$PY logs/teamflow/tf-mxugv5xl-kectub/scripts/r18_roi.py --before logs/teamflow/tf-mxugv5xl-kectub/shots/ab-default.png --after logs/teamflow/tf-mxugv5xl-kectub/shots/t2b-world.png --rois logs/teamflow/tf-mxugv5xl-kectub/r18-rois.json
node logs/teamflow/tf-mxugv5xl-kectub/scripts/check-r18-contract.mjs
node logs/teamflow/tf-mxugv5xl-kectub/scripts/check-r18-spirv.mjs C:/Users/yuan/AppData/Local/Temp/glslang-16.6.0/bin/glslang.exe
node logs/teamflow/tf-mxugv5xl-kectub/scripts/check-r18-exe.mjs
```
