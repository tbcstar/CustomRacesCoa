# r23 · HD 天空碎块返工 + hdFogFast 收敛 — ACCEPTANCE

- 需求 req-23 · runId `tf-mxw3qexh-bekvok` · 分支 CoA64 · 基线 `9b4abd9a` · 任务夹 `docs/teamflow/20261221-r23-hd-sky-fogfast-rework/`
- 验收依据：`TECH-CHANGE.md`（r23 合同）、`TECHNICAL.md`、`QA-REPORT.md`、源码 diff 与可执行产物。验收阶段未改源码/冻结文件/部署件，未写历史 r22 文档。

## 1. 验收复核（本轮实际执行）

| 项 | 结果 |
|---|---|
| `node docs/teamflow/20261221-r23-hd-sky-fogfast-rework/scripts/check-r23-contract.mjs` | exit 0，34 passed / 0 failed（人工项仅列 TODO，未计通过） |
| `node --test "Tools/__tests__/*.test.mjs"` | exit 0，54/54 |
| `node Tools/comment_budget.mjs` | exit 0，OK 349 grandfathered files |
| `git diff --check` | exit 0（仅 LF→CRLF 提示） |
| `git diff --stat` | 仅合同白名单：HdSky.cpp/.h、HdFog.cpp、Fog.comp、Spirv.inc、r22 测试、comment_budget.json、memory.md；另有非本轮产生的 `20261220-r22…/ACCEPTANCE.md` 脏改动（未触碰） |
| 构建产物 `bin/Win/CoA64.exe` | 20,495,360 B，2026-12-21 01:40:03，SHA256 `127D09E9A3FCD02254653A691E12A27455CD058FCAD61D1BA1FDEA86ABEF2D05`（同 TECHNICAL/QA，mtime 新于全部改动源） |
| 部署件 `D:\Game\ascension-live - 副本\CoA64.exe` | SHA256 `B95EA8C2E317DDE75C6F4C16D4FD6992BFFF32C89DBCF423284AF04A3E3D096F`，与验收前一致，未被覆盖 |
| 源码 diff 人工复核 | HdSky 六带逐像素/诊断、HdFog 删 hdFogFast、Fog.comp 恢复 32 步、SkyDiagText 唯一状态来源，与蓝图一致 |

## 2. AC 逐条核对（TECH-CHANGE 合同）

| # | 合同判据 | 验收核对 | 结果 |
|---|---|---|---|
| AC-1 | §4.2 删除 `hdSkyFix`/`c_fix`，HD 天空只走修好的路径，Config.wtf 旧值无效 | diff 无 `hdSkyFix`/`c_fix`/`c_zenith`/`c_horizon`；r23 测试/检查器断言其消失 | 通过（离线） |
| AC-2 | §4.2 Forever 逐像素 6 带（节点 0/.17/.20/.23/.24/.25，alpha=1），`hdSky 2` 保留 i.col；六带每帧现拷 | 源码 + fxc 反汇编实读 c26..c32 与 6 带 lrp 链（QA）+ 独立公式模型 | 通过（离线） |
| AC-3 | §4.1/§4.2 `HD::SkyDiagText` 输出 mode/state/ps(FNV-1a64)/info；`hdSkyDiag` 仅在 mode/state/ps 变化时写 | HdSky.h 声明、HdFog 复用调用点、LogSkyDiag 变化门、测试/检查器通过 | 通过（离线）；真实 gx.log 待实机 |
| AC-4 | §4.3 撤回 hdFogFast F1/F2 并删 cvar；Fog.comp 回 `D*u*u` 32 步；flags.y=0；37×16 与 ref 位语义不变 | diff 删除 s_fast/注册/FastBit/两处直通/分层 break；RefBit/c_vp.z/BoundSun/C1 数值保留；Spirv.inc 由 Compile.py 重生一致且 obj 已重建 | 通过（离线） |
| AC-5 | §4.1 T1 定因门：D0–D7 截图、gx.log、根因一行 | 任务夹无实机截图/日志，未执行 | **待人工实机验证**（阻断无条件验收） |
| AC-6 | §6 机器门：构建、node 测试、comment_budget、check-r23、git diff --check；CoATests 不新增红 | 上表全绿；QA 实跑 CoATests 1125/2 既有红（DxvkTest.cpp:92、StreamlineTest.cpp:111），验收未复跑 | 通过（离线） |
| AC-7 | §6 画质闸 V0–V5（默认 60 s、ref 2、hdSky 2、hdFog 0、旧 cvar 无效、r18 曝光阈值、V4 对照） | 未在真实客户端执行 | **待人工实机验证** |
| AC-8 | §4.3/§6 性能闸（GPU p50 −3% 且帧 p50 +2%，≥2/3 轮，p99 不劣化） | 无合格 PresentMon/CapFrameX A/B CSV；按“未测=未过”撤回 F1/F2 并删 cvar，符合合同；收益未证实 | 合同合规；性能实机待验 |
| AC-9 | §6 HdSky-* 4 模块重译、SHA256 回填，`hdSkyDiag state=ready ps≠none` | `hd-pending` 为空，未运行 `install_hd_shaders.py --client` | **待人工实机验证** |
| AC-10 | §5 兼容边界：非 HD/hdSky 0/hdFog 0 与 r18–r21 数值、阶段顺序不回退 | 冻结文件（DayNight*、World、WorldFrame、HdStages、Client_CVar、CloudPS/VS）零 diff；r18/r20 断言保留；契约测试 14/14 | 通过（静态）；观感待实机 |
| AC-11 | §7 部署件不碰；验收副本另记 SHA256/mtime | 部署件哈希未变；新 exe 哈希/mtime 已记于 §1 | 通过 |
| AC-12 | §6 卫生：注释棘轮、diff 干净、白名单 | comment_budget OK；diff --check 干净；§1 文件清单 | 通过 |
| AC-13 | 架构一致性（M3 必查） | 见 §3 | 通过，无返工项 |

## 3. 架构一致性（M3）

- 蓝图遵循：不新增模块；HdSky 独占四模块生命周期/就绪态/SkyPS 指纹；HdFog 仅在 `HdFog.cpp:470` 复用 `HD::SkyDiagText`，无第二套探测；HdSky.h 三入口签名不变、仅新增 `SkyDiagText`；HdFog.h 四入口、37×16 布局与 ref 位语义未动；Fog.comp→Spirv.inc 仍单向生成（检查器临时目录重跑一致）；r19 装配顺序未动。
- 重复实现/适配漂移/结构破坏：未发现。已知观察（P3，非返工项）：`SkyBand` 六个节点与 `DayNight.cpp` 的 `s_skyThetaTable` 各存一份且无跨文件绑定断言（蓝图即为常量节点）；`SkyDiagText` 读 `s_threadInfo` 未做状态门。
- 判定：**符合蓝图，无架构级返工项。**

## 4. 缺陷与观察

- 开放 P0–P2：无。
- P3（QA 已列，不阻断）：QA-R23-01 `SkyDiagText` 编译期读非原子 `s_threadInfo` 可能撕裂（仅诊断文本）；QA-R23-02 截断时返回 snprintf 应有长度而非已写数（当前缓冲不触发）；QA-R23-03 `hdFogDiag` 早退帧也先打 `flags.x=<ref>`，属配置值而非“当帧生效值”；QA-R23-04 CoATests 既有非幂等（非本轮）。
- 其它：任务夹无实机截图/CSV → 无人眼复核材料，按 QA 人工清单处理；r22 ACCEPTANCE.md 脏改动非本轮产生，未触碰。

## 5. 验收条件（满足前不得称“已修复”或“无条件通过”）

1. **实机重译**：新 exe 启动一次生成 hd-pending → `python Tools/HdMaterials/install_hd_shaders.py --client "<验收客户端>"` → 重启；回填 SkyVS/SkyPS/CloudVS/CloudPS 与 manifest SHA256；`gx.log` 有 `hdSkyDiag hdSky=1 state=ready ps=<16 hex≠none>` 且指纹匹配。
2. **实机画质 V0–V5**：默认等 60 s 无深紫碎块；`hdPostfxFogRef 2` 无碎块；`hdSky 2` 保 3.3.5 观感；`hdFog 0` 无暗斑；旧命令 `hdSkyFix`/`hdFogFast` 不再存在且不改画面；r18 曝光阈值（top35<200、≥245≤2%、bottom35≥基线 90%）；截图回填。
3. **诊断日志**：`hdFogDiag` 随 fog/ref/sky 变化且恒 `hdFogFast=absent`；`hdSkyDiag` 仅在 mode/state/ps 变化时一行。
4. **根因**：D0–D7 同机位证据未取得前保持“待人工实机验证”，不得宣称 r22 顶点色因果或 r23 已修复碎块。
5. **性能**：本轮 F1/F2 撤回维持；如需恢复须另立需求并交关闭 vsync/帧率上限的 PresentMon/CapFrameX A/B CSV（GPU p50 改善≥3%、帧 p50≥2%、≥2/3 轮成立、p99 不劣化）。
6. 以上回填后可复审为无条件通过；如实机仍见碎块，按 TECHNICAL §7 下一嫌疑（CloudPS/glow/深度带）继续定位。

## 6. 验收意见

离线交付完整、合同与蓝图一致、机器门全绿、无新增 P0–P2；缺的是真实客户端/GPU 的 HdSky 模块重译、画质与性能证据（环境限制，非代码缺陷）。按合同“未回填一律写待人工实机验证、未测=未过”，本轮为**有条件通过**：不计作碎块已修复、性能已改善。

验收结论：⚠️ 有条件通过
