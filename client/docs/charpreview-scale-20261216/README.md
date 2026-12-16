# charpreview-scale-20261216 —— 角色创建 / 选择界面上 Worgen 与 Highmountain Tauren 的舞台缩放

12-15 23:37（`RetailRace.cpp`）与 23:38（`EsteriaAppearance.cpp`）。

## 1. 解决什么问题

角色创建界面和选择界面的模型不是按包围盒自动取景的，而是**每种族一个固定缩放**，在每次转身时由朝向设置函数重新应用（所以不能做一次性 resize，下一帧转身就被冲掉）。参考注释（`RetailRace.cpp:1289-1290`）：

> Stage size of a race in the creator and on the character screen. The facing setters apply it on every turn of the model, so it has to live here (a one-off resize is undone by the next turn). Keep in step with FixedPreviewScale (EsteriaAppearance.cpp).

两个新种族的模型出处与既有种族不同，沿用默认 `1.0f` 时表现不对：

- **Worgen（race 13）**：舞台模型被裁切（镜头切掉头/脚），需要缩到 `0.667f`（"shrunk by a third"）。
- **Highmountain Tauren（race 66）**：模型按大尺寸制作，默认值下撑满/溢出取景框；先试过 `.445` 但"看着太小"，最终取 `.567f`。

## 2. 改在哪些文件

同一张表在两个模块里**各自持有一份**（有意重复，注释互相点名"keep in step"），所以两个都要改：

| 文件 | 行 | 上下文 | 改动 |
|---|---|---|---|
| `src/customracescoa/WoW/Common/ComponentCore/RetailRace.cpp` | 1298-1299 | `float RetailRacePreviewScale(uint32_t race)`（:1291） | 新增 `case 13: return .667f;` 与 `case 66: return .567f;` |
| `src/customracescoa/CoA/Source/Modules/Esteria/EsteriaAppearance.cpp` | 493-494 | `float FixedPreviewScale(unsigned race)`（:484） | 同样两条 |

两处都是往已有的 `switch (race)` 里加 `case`，没有改动其它种族的既有值（Dracthyr `54/58 → .5f`、Kyrian `107 → .6f`、Venthyr `101 → .7f`、Faceless `87 → .7f`、Vrykul `56/57 → .55f`、Centaur `.55f`、其余 `1.0f` 全未动）。

## 3. 如何复现

基线 `D:\DSH-source\CustomRacesCoa` @ `e7af6f3a`（分支 `CoA64`，工作区干净）。

```powershell
cd D:\DSH-source\CoA-Client\src\customracescoa
$p = 'D:\DSH-source\CoA-Client\docs\charpreview-scale-20261216\S1-preview-scale-worgen-hmtauren.patch'

git -c core.autocrlf=false apply --check $p
git -c core.autocrlf=false apply         $p

cmake -S . -B out/build/x64-Release -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build out/build/x64-Release --parallel          # -> bin\Win\CoA64.exe
```

装进客户端见 `docs/ping-20261216/README.md` §3（`scripts\prepare-test-client.ps1`）。

验证：

1. 建号界面选 Worgen：模型完整在取景框内，头与脚都可见、不裁切。
2. 建号界面选 Highmountain Tauren：模型既不满出框、也不显小（对比 `.445` 那版明显偏小）。
3. 转动模型（拖拽转身）后缩放保持不变——若回滚或漏改，转身后缩放会被朝向设置函数重新写成默认值。

## 4. 如何回滚

```powershell
cd D:\DSH-source\CoA-Client\src\customracescoa
git -c core.autocrlf=false apply -R ..\..\docs\charpreview-scale-20261216\S1-preview-scale-worgen-hmtauren.patch
```

回滚后需重编。纯视觉改动，不影响任何逻辑/协议。

## 5. 必要条件

1. 必须重编 `CoA64.exe`。
2. **两个文件必须同时改**：`EsteriaAppearance.cpp` 的 `FixedPreviewScale` 与 `RetailRace.cpp` 的 `RetailRacePreviewScale` 是两张独立表，只改一处会在不同入口（建号 / 角色选择 / 理发店）看到不一致的缩放。
3. 需要服务端允许这两个种族进建号流程（race 13 / 66 在 `RetailRace.cpp:54` 一带的映射表里存在），否则看不到效果——本 patch 不涉及服务端。
4. 数值是观感校准值（`.667` / `.567`），不是从模型文件算出来的；换模型或换镜头参数后需要重新目测。

## 6. patch 校验（dry-run 结果）

| patch | 文件数 | 字节 | `git apply --check` | `core.autocrlf=false --check` | 前向应用==当前工作区 | `-R` == 基线 | GNU `patch -p1 --binary --dry-run` |
|---|---:|---:|---|---|---|---|---|
| `S1-preview-scale-worgen-hmtauren.patch` | 2 | 1,440 | 通过 | 通过 | 逐字节相等 | 逐字节相等 | 通过 |
