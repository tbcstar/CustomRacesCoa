# r39 客户端纹理纯白 / 白方块 — 技术设计

基线依赖：`docs/teamflow/20261223-r38-chat-channel-autojoin`。范围、截图与 AC 以本任务夹 `PRD.md` 为准；本文只设计客户端 C++/测试/交接，不改资产、MPQ、Lua、服务端、默认 cvar，不覆盖 `bin/Win/CoA64.exe`。

## 1. 设计结论

先把四张图归到同一条纹理供应链，而不是四个资产特例：

| 图 | 证据 | 设计定性 |
| --- | --- | --- |
| 03 / 04 收藏预览 | 几何、轮廓、明暗和 UI 图标正常，3D 表面整片纯白 | BLP 在“字节布局 → CPU 解码 → GX 上传”链路中选错格式或解码失败，`TextureCreate` 回落到 `TextureCreateSolid(白色)`；全白是 fallback，不是素材原色 |
| 02 世界白方块粒子 | 四边形位置/大小正确，白底中仍有灰烟图案 | 颜色采样与几何正常，透明度没有进入合成：alpha 位丢失、被当成不透明，或上传格式选了无 alpha 变体 |
| 01 幽灵坐骑 | 深蓝紫身体有高光，冰白装甲有蓝紫阴影，非统一纯白 | 暂按“有意的幽灵发光/高光材质”处理，不改 shader；G0 用同模型普通配色与非幽灵坐骑对照确认，若载荷异常则由同一通用修复覆盖 |

根因不是一个资产名，而是 **同一条格式判断写了两份**：`TextureLoadBlpMips` 决定 GPU 上传格式时读 `m_preferredFormat`，`CBLPFile::Lock2` 决定 CPU 解码输入格式时又读同一个字段。BLP2 头的该字段可被导出器写成 0、旧值或与真实 DXT 块大小不一致的值；两边都信任它，DXT1/DXT3/DXT5/BC5 的块步长或 alpha 就会错，严重时解码失败进入纯白 fallback。r36 的 `IsDrawable` 放行“异步结束但没有 GxTex”的模型，只让 fallback 显示出来，不是根因。

因此修复集中在一条共享、可单测的“BLP 布局判定”上：**按文件真实载荷校验并推断存储格式，CPU 与 GPU 两处必须使用同一个判定结果**。不按截图模型名、法术 ID、路径白名单分支。

## 2. 现有链路与问题位置

```
M2 texture filename
  -> TextureCreate (Texture.cpp)
     -> TextureLoadBlpMips: 先按 m_preferredFormat 选 GX 格式
        -> CBLPFile::LockChain2 / Lock2: 再按 m_preferredFormat 选解码输入
           -> pixel buffer
     -> (任何一步失败) TextureCreateSolid(0xFFFFFFFF)

DressUpModel / 粒子四边形 -> 同一 TextureCreate -> GX 采样与混合
```

- `Engine/Source/BLPFile/blp.cpp` 的 `Lock2` 对 DXT 有“输入输出格式相同就直接 memcpy”的快路径；格式判断错误时不会报错，而是把错误字节当纹理。
- `Engine/Source/Services/Texture.cpp` 的 `TextureLoadBlpMips` 独立选择格式，和 `Lock2` 可能得到不同答案；DXT 被按无 alpha 或错误块大小上传时，正是 02 的形态。
- `Texture.cpp` 加载失败后的纯白常量解释了 03/04；所以“把默认色改灰”不算修复，必须让合法载荷被正确解码、让错误载荷明确失败并可定位。
- `Engine/Source/Model2/M2Model.cpp` 的 r36 `IsDrawable` 不改。它解决的是加载结束后永不显示的问题；本设计不靠它恢复贴图，也不回退它引入的肖像行为。

## 3. 数据模型与单一判定规则

不新增持久化存储；新增 `Engine/Source/BLPFile/BlpMipLayout.h/.cpp`，只依赖 BLP 头与尺寸，不依赖 D3D、文件系统、全局日志。

```cpp
enum BlpLayoutStatus {
    BLP_LAYOUT_OK = 0,
    BLP_LAYOUT_UNSUPPORTED,
    BLP_LAYOUT_INCONSISTENT,
};

enum BlpStorageFormat {
    BLP_STORAGE_PAL,
    BLP_STORAGE_DXT1,
    BLP_STORAGE_DXT3,
    BLP_STORAGE_DXT5,
    BLP_STORAGE_BC5,
    BLP_STORAGE_RAW32,
};

struct BlpMipLayout {
    BlpStorageFormat storage;
    uint32_t rowStride;   // 块行字节数（DXT/BC5）或像素行字节数（PAL/RAW）
    uint32_t byteCount;   // 该 mip 在文件里应占的字节数
    bool hasAlpha;        // 该格式能携带 alpha（DXT1 仅 1-bit 时也置 true）
    bool oneBitAlpha;     // 仅 DXT1 + ALPHA_1
};
```

规则（纯函数，可穷举）：
1. `m_colorEncoding == COLOR_DXT`：块数 `ceil(w/4)*ceil(h/4)`；`Dxt1` 每块 8 字节，`Dxt3/Dxt5/BC5` 每块 16 字节。`rowStride` 为每块行字节数，`byteCount = rowStride * ceil(h/4)`。
2. 先看 `m_preferredFormat` 是否合法且 `mipBytes == byteCount`。合法则保留该格式，但仍以载荷大小校验；不合法或大小不符时按载荷推断：8 字节/块只能是 DXT1；16 字节/块先接受合法 16 字节 preferred（Dxt3/Dxt5/BC5），否则按 `m_alphaSize` 取 DXT5(8) / DXT3(4)。仍不能唯一确定就返回 `INCONSISTENT`，不猜。
3. `hasAlpha` 不能只由 preferred 推断：DXT3/DXT5 恒为真；DXT1 当 `m_alphaSize == ALPHA_1` 为 1-bit alpha，`ALPHA_0` 为不透明；BC5 沿用现有两通道语义，不伪造成 RGBA 彩色。
4. `COLOR_PAL`：`rowStride = width`，`byteCount = width*height`；`hasAlpha = m_alphaSize != ALPHA_0`。`COLOR_RAW`：只接受 32 位载荷，`byteCount = width*height*4`，alpha 必须继续走显式转换，不能把 RGB 原始字节当 RGBA。其余编码、零尺寸、短于/长于期望、mip 链中任一层不成立：`UNSUPPORTED` / `INCONSISTENT`。

判定一次后，所有调用方消费同一个 `BlpMipLayout`，不再各自解释 `m_preferredFormat`。`rowStride` 与 `byteCount` 同时用于越界检查和解码，防止“选对格式但按错误步长读”。

## 4. 接口与改动点

### 4.1 新模块 `Engine/Source/BLPFile/BlpMipLayout.h/.cpp`

```cpp
BlpLayoutStatus ResolveBlpMipLayout(const BLPHeader& header, uint32_t width,
                                    uint32_t height, uint32_t mipBytes,
                                    BlpMipLayout* out);
const char* BlpLayoutStatusName(BlpLayoutStatus status);
```

- 无全局状态、无文件 I/O、无日志副作用；`out == nullptr` 返回 `INCONSISTENT`。
- `BlpLayoutStatusName` 仅供现有错误日志格式化为 `preferred=%u alpha=%u mip=%u expect=%u`，不新增日志系统。

### 4.2 `Engine/Source/BLPFile/blp.cpp`

`CBLPFile::Lock2` 保留签名 `int32_t Lock2(const char* fileName, PIXEL_FORMAT format, uint32_t mipLevel, uint8_t* data, uint32_t& stride)`。内部按新 resolver 得到 `BlpMipLayout`；只把 `Dxt1/Dxt3/Dxt5/BC5` 映射成 `BlitFormat`，用 `rowStride` 和 `byteCount` 校验后交给 `Blit`/`LockChain2`。删除“按 preferredFormat 自己选输入格式”的分支；DXT→RGB 的路径不得直接 `memcpy`，块解码必须尊重 stride 与 alpha。失败返回 0，不写输出。

### 4.3 `Engine/Source/Services/Texture.cpp`

`TextureLoadBlpMips` 保留现有签名；每个 mip 都调用 `ResolveBlpMipLayout`。上传格式由 `storage` 与 `hasAlpha` 决定：DXT1 有 alpha 时选带 alpha 的 BC1 变体；DXT3/DXT5 分别选 BC2/BC3；BC5 维持两通道；纯不透明 DXT1 才可选无 alpha 变体。解码输入与上传格式必须来自同一个结果。任一层 `UNSUPPORTED/INCONSISTENT`：调用现有 `TextureReportLoadError` 追加一行结构化原因并返回 0；不再对 DXT 走未校验 `memcpy`，也不把 02 的透明贴图当不透明上传。`TextureCreate` 的缺文件 fallback 保留，但只作缺文件兜底，不能掩盖本次可解码载荷的失败。

### 4.4 M2 / 收藏 UI / 粒子

不新增前端页面或组件：这是原生客户端渲染。03/04 走 `DressUpModel` 收藏预览，02 走粒子四边形，两者最终都经 `TextureCreate`；修在公共纹理入口即可覆盖。`M2Model.cpp`、`M2Shared.cpp`、`DressUpModelFrame.cpp` 不需改动，作为只读调用链验证。若 G0 证明某张图根本没有进入 BLP 路径（例如 TGA 解码），不得新写资产特例；将同一布局校验原则扩展到该 loader，并重新评审文件边界。

## 5. G0：先证明再修（写代码前）

实施第一件事是取证，不是改公式：用现有 MPQ 读取工具定位四张图的模型与贴图名，记录 BLP 头（width/height、colorEncoding、alphaSize、preferredFormat、mipSizes）及当前 `Lock2` / 上传结果，写入本次运行的检查脚本输出。判定标准：
- 03/04 至少一张模型贴图出现“合法 DXT 载荷但 preferred 与块大小不一致或非法”，当前返回 0 并进纯白 fallback；或证明根因是等价的上传格式错误。
- 02 至少一张粒子贴图有 alpha，当前上传格式/混合路径未保留 alpha；仅整图纯白不能直接归因。
- 01 与一张普通坐骑做同模型/同阶段对照：若只是发光材质、无解码失败，记录“设计性”，不改。

任一条不成立时按事实分支：路径缺失/大小写/未打包就去修通用的资源查找与错误上报（不加白名单）；GPU 格式支持问题就修上传能力判定；只有证据指向布局算法时才落本文 4.1–4.3。分支结论必须进入契约测试或交付记录，禁止把假设当结论。

## 6. 测试策略（先红后绿，离线可证伪）

1. **C++ 最小夹具（先在当前代码红）**：新建 `CoA/Tests/BlpMipLayoutTest.cpp`，用合成 BLP2 字节流覆盖：合法 DXT1；preferred 写成 DXT1/0/255 但载荷是 16 字节/块的 DXT5（alpha 保留）；DXT3 4-bit alpha；BC5 两通道；2×2/3×5 非整块 mip 不越界；截断 mip；RAW 长度不对；PAL alpha；DXT1 alphaSize=1。断言 resolver 的格式/步长/字节数，以及 `LockChain2` 解码后的 alpha 像素和非白像素。
2. **接入不漂移**：`Tools/__tests__/r39_texture_contract.test.mjs` 静态断言 `TextureLoadBlpMips` 与 `Lock2` 都调用 `ResolveBlpMipLayout`，源码中不再保留第二份 `m_preferredFormat` 选格式分支；不得出现 `direbat|fixtron|5000|03-` 等资产特例；编译产物不新增 `.blp/.m2`。
3. **回归与预算**：`out/build/x64-Release/bin/CoATests.exe BlpMipLayout` 和既有 BLP 测试通过；`node --test "Tools/__tests__/*.test.mjs"`；`node Tools/comment_budget.mjs`。既有 `BlpUnknownFormatTest` 仍须全绿。
4. **构建/二进制**：`cmake --build out/build/x64-Release --target CoATests` 与 `--target Wow` 均 exit 0；记录新 exe 路径与 SHA256（不得等于 `bin/Win/CoA64.exe` 基线 `4891033F496FF6ED16E23F72A7C271A42A26AF6591ADE26BD7EE6A40E4BD85FA`），不覆盖部署件。
5. **现场复核**：QA 用新 exe 按 ≤6 步清单打开两个收藏预览、到一个有白方块粒子的场景、抽样≥3 个同类粒子，再开一张已知普通坐骑/角色作回归对照；截图与日志分别标注“基线复现 / 修复后消失 / revert 重现”。

## 7. 任务拆分（文件边界互斥，按 reads 排序）

**T1 — BLP 布局判定与解码（先做）**
文件：`Engine/Source/BLPFile/BlpMipLayout.h`（新）、`Engine/Source/BLPFile/BlpMipLayout.cpp`（新）、`Engine/Source/BLPFile/blp.cpp`、`CoA/Tests/BlpMipLayoutTest.cpp`（新）。
读取：`PRD.md`、`Engine/Source/BLPFile/blp.h`、`Engine/Source/BLPFile/Types.h`、`Engine/Source/Gx/Types.h`、`CoA/Tests/BlpUnknownFormatTest.cpp`、`CoA/Tests/TestMain.h`。
规格：实现 §3/§4.1–4.2；先提交能复现错误的夹具，再让 resolver 和 `Lock2` 使用它；`LockChain2` 失败必须释放已分配 mip 并返回 0。

**T2 — 纹理上传接入与契约测试（依赖 T1）**
文件：`Engine/Source/Services/Texture.cpp`、`Tools/__tests__/r39_texture_contract.test.mjs`（新）。
读取：T1 的四个文件、`Engine/Source/Services/Texture.h`、`Engine/Source/Model2/M2Model.cpp`、`PRD.md`。
规格：实现 §4.3；上传和解码共用 resolver；记录 `TextureReportLoadError` 的结构化原因；补 Python/Node 契约测试；不改 M2/API。若 G0 发现 TGA 或上传能力分支，先回报再做范围评审，不顺手扩写。

**T3 — 构建、证据与交接自检（依赖 T1/T2）**
文件：`logs/teamflow/tf-my12yctl-f2ixa3/scripts/check-r39-texture.mjs`（新增/扩展本 run 共享脚本）。
读取：T1/T2 全部文件、`PRD.md`、本 `TECHNICAL.md`。
规格：跑齐 §6 的命令，产出可交接的检查输出（exe 路径/SHA256、测试结果、G0 证据、待人工清单）；修正自己发现的问题但不写 `QA-REPORT.md`/`ACCEPTANCE.md`，不跑 QA 全矩阵。

工程约束随任务传递：当前分支 `CoA64`；不擅自 commit/tag；保留两个未跟踪的 `docs/teamflow/20261224-*` 任务目录；不覆盖部署二进制；若新增测试产物，先核对 `.gitignore`，不把日志/缓存塞进项目根。注释只写 why，且受 `Tools/comment_budget.json` 约束。

## 8. 边界与风险

- 误猜损坏格式：16 字节/块存在 DXT3/DXT5/BC5 歧义时，只有 preferred 合法或 alphaSize 唯一指向时才选；否则失败并保留原始诊断，不生成半张纹理。
- 小 mip、非 4 倍尺寸、`hasMips` 与实际 mipOffsets 不一致：所有层级用同一规则校验，任一层失败整张拒绝，避免局部解码后采样越界。
- DXT1 的 1-bit alpha 与无 alpha 变体不能混用；不透明模型不应被强制打开 alpha blend，避免排序/描边回归。
- 性能和内存：resolver 为 O(1) 每 mip；不新增大缓冲。失败回退不重试多次；结构化日志按文件名限一次，避免逐帧刷屏。
- 01 若被证据改判为缺陷，只走同一通用修复；禁止为了截图把发光 shader 关掉。
- 只改 C++/测试/文档，不改 `.blp/.m2/.skin/.dbc`、不改客户端 cvar/配置、不动服务端与 Lua。

## 9. AC 对照

| AC | 设计落点 |
| --- | --- |
| AC-1 | G0 四图逐项取证；01 对照定性；02 alpha、03/04 fallback 分型 |
| AC-2 | G0 先红；夹具在旧代码失败，修复后通过；QA 做 revert 重现 |
| AC-3/AC-4 | 03/04 经公共 BLP/Texture 路径恢复；01 按证据不改或同修 |
| AC-5 | 02 保留 alpha 位和带 alpha 的上传格式；不关粒子特效 |
| AC-6 | resolver 为通用格式规则，契约测试禁止资产名特例，并要求截图外同类样本 |
| AC-7/8 | §6 既有回归、先红后绿、性能与崩溃检查；不触碰 M2 肖像逻辑 |
| AC-9 | T3 构建 `Wow` 与新 exe 指纹记录，不覆盖 `bin/Win/CoA64.exe` |
| AC-10 | QA 现场清单以 G0 资产名与构建路径补齐，≤6 步，明确“待人工” |
| AC-11/12 | 只改约定源/测试/记录；`.gitignore`、注释预算、TECHNICAL 交接 |
