# r35 技术变更单 · 天赋检视 UAF（进副本崩溃 0xC0000005）

- 需求 / runId：req-35 / tf-mxyvtyds-2q3r8s；分支 CoA64；类型：技术驱动返工（不新增功能 AC）
- 基线依赖：无（r35 全新定因；历史任务夹一律不改，含 r34 待实机项）
- 取代：无（与 r34 BN 契约无交集）

## 1. 背景与目标（一句话）
玩家进副本（黑石深渊 12-22 14:55 / 15:04）非正常退出，错误 0xC0000005 @ rva 0x77F63；目标是把天赋检视（SMSG_INSPECT_TALENT）路径的双重释放/UAF 连根修掉，且正常路径的天赋页、点数统计、预览点校验零变化。

## 2. 定因（已核对源码，权威输入）
崩溃链：`Packet_SMSG_INSPECT_TALENT` → `CGTalentInfo_Inspect::SetInspectTarget`（TalentInfo.cpp:1201）→ `UpdateTalentGroups`（:1068）→ `CGTalentGroup_C::UpdateTabs`（:999）→ `m_tabs.SetCount(count)`（:1001）→ `TSGrowableArray::SetCount`（stpl.h:984）→ `TSFixedArray::ReallocData`（stpl.h:742）→ 浅拷贝 fallback（stpl.h:752-765）→ 旧 `TalentGroupTab_C` 析构把 `m_tiers` 里的 `TalentGroupTier_C*` 全 `delete`，新副本继续持旧指针。
崩溃现场：`TalentGroupTier_C::~`（TalentInfo.cpp:757）→ `m_items.Clear()` → 哈希摘链读 `[ptr+0x18]`；`this` = `"nents\co"`（0x6F635C73746E656E），说明该块已被路径字符串复用。
触发条件：连续检视两名天赋页数不同的玩家（如 3 页 ↔ 4 页，CoA 自定义职业常见）时 `count != 旧 m_count`，`alloc` 跨过 `m_alloc` 即进 `ReallocData`；页数相同则不进，故不是必崩。

## 3. 技术方案（5 处，最小面）

### 3.1 SMem.cpp:85-87 —— NOREALLOC 让「原地重分配」能成功
现状：`if (flags & SMEM_FLAG_NOREALLOC) return nullptr;` 无条件失败（`SMEM_FLAG_NOREALLOC 0x10`，storm.h:58）。
改法：该分支先按既有 8 字节对齐规则算 `size = (bytes + 7) & ~7`（同 SMem.cpp:42/:89），`size == 0` 维持返回 `nullptr` 且不释放；否则 `return _expand(ptr, size) ? ptr : nullptr;`（成功=原地扩/缩，失败=保持调用方语义）。不触碰 `SMEM_REALLOC_NULL`（:75）、`!ptr`（:79）、常规 `realloc`（:90-110）与 ZEROMEMORY 补零（:106）分支。
注释：1-2 行写「NOREALLOC=不许搬移，故只能原地 expand」。如 SMem.cpp 未含 `<malloc.h>` 则补 include。

### 3.2 stpl.h:752-765 —— fallback 对平凡类型字节搬移
现状：无条件 `new (&m_data[i]) T(olddata[i])`（:759）后紧跟 `olddata[i].~T()`（:760），对持有动态内存的元素就是「浅拷贝 + 析构旧」。
改法：fallback 内加 `if constexpr (std::is_trivially_copyable<T>::value)` → `memcpy(this->m_data, olddata, sizeof(T) * copycount)` 且**不**析构旧元素；非平凡 `T` 保持现有循环逐字不变。上方 :745-747「超出 count 的尾部元素先析构」对两种分支都保留；增长段的 `[m_count, count)` 仍由调用方默认构造（:789-791），不回填。
注释：1-2 行写「平凡类型析构无副作用，按字节搬移即可，避免浅拷贝+析构旧造成 UAF」。需要 `#include <type_traits>`（本项目 `CMAKE_CXX_STANDARD 17`，`if constexpr` 可用）。

### 3.3 TalentInfo.h:43-53 + TalentInfo.cpp:762 之后 —— `TalentGroupTab_C` 转移语义拷贝
声明 `TalentGroupTab_C(const TalentGroupTab_C& source);`（语义=窃取），实现要点：`m_tabId / m_pointsSpent / m_previewPointsSpent` 值拷贝；`m_tiers`（`TSGrowableArray<TalentGroupTier_C*>`，布局 = `m_alloc/m_count/m_data` + `m_chunk`）四个字段整体搬移到 this，随后把源 `m_data=nullptr / m_alloc=0 / m_count=0 / m_chunk=0`（对 const 源用一次 `const_cast`，注释说明「fallback 随后即析构源，故可转移」）。
可选加固：`TalentGroupTab_C& operator=(const TalentGroupTab_C&) = delete;` 钉死「拷贝=转移」唯一入口（已 grep 确认 `TSFixedArray<TalentGroupTab_C>::Set/operator=` 无调用点，唯一拷贝来源就是 stpl.h:759 的 fallback）。
禁止做法：把它写成普通深拷贝（复制 tiers 会复制 hash 里的 `TalentGroupItem_C*`，与 `m_items` 的指针身份脱钩，点数/预览会错）。

### 3.4 TalentInfo.cpp:1201-1210 —— `SetInspectTarget` 补 `Reset()`
顺序固定为：`ResetTabInfo()`（:1202）→ `ClntObjMgrObjectPtr` 取 player（:1203）→ **player 非空时先 `CGTalentInfo_Inspect::Reset();`** → `BuildTabInfo(...)`（:1206）→ 记录 `m_inspectTarget = guid`（:1207）→ `UpdateTalentGroups(...)`（:1208）。对照 `CGTalentInfo_Inspect::UpdateTalentData`（:1219）本来就是先 `Reset()` 再 `UpdateTalentGroups`。
`Reset()` 会把 `m_numTalentGroups` 归零，`UpdateTalentGroups` 因 `if (!numGroups) return;`（:1069）早退——这正是期望：检视页只由随后的 `SMSG_INSPECT_TALENT` 数据填充，不再拿上一名目标的组去 `SetCount`。

### 3.5 TalentInfo.cpp:1136-1148 —— 宠物天赋组同族缺陷
现状确认（同一缺陷族）：`UpdatePetTabInfo` 在 `family` 变化时先 `BuildTabInfo(nullptr, &m_petTabs, family)`（:1139）再 `m_petTalentGroup.UpdateTabs(&m_petTabs)`（:1140），组里仍是上一家族页数不同的 tabs → 同样进 `ReallocData`；且 `TalentGroupTab_C::AddItem`（:788/:800）插 tier 节点**不查重**，复用旧 tier 会把同一列的天赋重复插入 → 显示重复。
改法：在该 `if (m_petTalentTab != family)` 块内、`UpdateTabs` 之前加一行 `CGTalentInfo::m_petTalentGroup.m_tabs.Clear();`（只清页数组，保留 `m_items` 天赋点记录）。**不得**改调 `m_petTalentGroup.Reset()`——它会清 `m_items` 从而丢掉宠物已加点数。

## 4. 行为兼容性（用户可见范围）
- 正常路径（检视页数相同的目标）零变化：`UpdateTabs` 仍按 `m_items` 重算 `m_pointsSpent`（:1003-1021），清零重建不改变统计口径。
- 可见变化 1：检视窗口在 `SMSG_INSPECT_TALENT` 到达前显示空页（此前会显示上一名目标的残留页，是脏数据）。属修正，不是回归。
- 可见变化 2：宠物换不同家族后页数/条目正确重建，不再重复/错位，点数不重复累加。
- 无 cvar、默认值、分辨率、画质、协议、资源格式变化；不新增依赖。

## 5. 回归与验证计划
离线（dev 必过，逐条贴输出）：
1. `node docs/teamflow/20261222-r35-talent-inspect-uaf/scripts/check-r35-contract.mjs`（新写；钉住 §3.1-§3.5 五个锚点，自带 `--self-test` 负例）。
2. `docs/teamflow/20261222-r35-talent-inspect-uaf/scripts/r35_realloc_probe`（新写；cl 独立 TU，用 stpl.h + 桩/真实 SMem 跑「页数 3→4」的 `SetCount`：断言无二次释放、新旧内容一致、源已置零；探针形态可参考 `logs/teamflow/tf-mxyvtyds-2q3r8s/scripts/hash_clear_probe*.cpp`）。
3. 构建：`cmd /c 'call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul && cmake --build out/build/x64-Release --target Wow'` → exit 0，产物 `out/build/x64-Release/bin/Win/CoA64.exe`，记录 path/mtime/SHA256（不覆盖部署件、不降优化等级）。
4. 回归底线：`node --test "Tools/__tests__/*.test.mjs"`、`node Tools/comment_budget.mjs`（新增注释同步 `Tools/comment_budget.json` 基线）、`python -m unittest discover -s Tools/coa/tests -t Tools/coa`、r26/r27/r28/r29/r30/r31/r32/r33/r34 既有门禁、`git diff --check`。已知红仅 `DxvkTest.cpp:92`、`StreamlineTest.cpp:111`、`HotPatchTest.cpp:216`、`RealmDataTest.cpp:27`（既有，非本轮），不得新增红。
待人工实机（未回填一律不得写已修复）：
- M1 副本内连续检视 ≥3 个不同职业玩家（页数不同）不崩；M2 检视后再次收到 `SMSG_INSPECT_TALENT` 不崩；M3 离开副本 / 切换目标不崩；M4 更换不同家族宠物后宠物天赋页显示正确、点数不重复累加。取证：`Error.txt` 无新 0xC0000005 + `gx.log` 一次 + 崩溃前后 `/reload` 各一次。

## 6. 额外核查结论（P3，判定与证据）
- 宠物天赋组：确认同族缺陷并已并入 §3.5（证据：AddItem 不查重 + 页数随家族变化）。
- 哈希节点清理（`TSHashTable::InternalClear/InternalDelete/UnlinkAll`）：静态看 `InternalDelete`（stpl.h:1018-1021）不显式 `Unlink`，但节点析构会析构 `TSHashObject` 的 `m_linktoslot/m_linktofull` 两个 `TSLink` 成员（stpl.h:169-177），`TSLink` 析构即摘链，故 `Clear()` 的「先释放后遍历」不产生悬垂。探针实测（`logs/teamflow/tf-mxyvtyds-2q3r8s/scripts/hash_clear_probe{,2,3,4}.cpp`，同一 `stpl.h`）：单槽 2 节点与跨槽 2 节点 `Clear()` 各只释放一次并正常返回，释放时两组 prev/next 均为 0，`InternalDelete` 后 `Head()` 正确前进到下一节点。**结论：语义自洽，本轮不改**；日后出现新 UAF 另立单，禁在本单盲改 `InternalClear`。

## 7. 风险与回滚
- 风险 R1：`_expand` 增长常失败（堆尾无空位）→ 仍走 fallback；正确性由 §3.3 转移语义兜底，性能只是少了偶尔一次 malloc+拷贝，不劣化。
- 风险 R2：转移语义拷贝使「拷贝后源为空」，若未来出现真正的复制需求会读到空源 → 只有 stpl.h:759 这一处来源（已 grep 证明无 `Set/operator=` 调用点），并在 §8 列为裁决点。
- 风险 R3：`_expand` 依赖 CRT 堆；本项目 `SMemAlloc` 用 `malloc`/`calloc`（SMem.cpp:43），同堆，安全；若将来改 HeapAlloc 则换 `HeapReAlloc(..., HEAP_REALLOC_IN_PLACE_ONLY)`。
- 回滚：一次 revert 三文件（`Engine/Source/Storm/Source/SMem.cpp`、`Engine/Source/Storm/H/stpl.h`、`WoW/Source/Ui/TalentInfo.h/.cpp`）即回到当前崩溃态；无数据格式、无配置迁移、无部署副作用。

## 8. 假设与待澄清
- 宠物路径取「只清 `m_tabs`」而非 `Reset()`：默认保留宠物已加点数；若产品希望「换家族即清空宠物天赋」，改成 `Reset()`（一行差异，用户裁决）。
- `SetInspectTarget` 提前 `Reset()` 使「数据未到时检视页为空」：若 UI 期望保留残影，改动点在 UI 层，不在本单。
- `TalentGroupTab_C` 拷贝=转移：若将来需要并行保留两份页数据，必须新增显式 `DeepCopy()`，不得复用拷贝构造。（其余算法/命名/依赖无二义选择）

## 9. 交付口径
本单完成=§3 五处落码 + §5 离线全绿 + SHA256 记录；实机四项由 QA 回填，未回填前状态一律「待人工实机验证」。