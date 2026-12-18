# PRD · Vulkan 管线 / 剖析 / 录制 / Rigid / 地形可见性移植（20261218-r1）

> 补齐轮（QA 缺陷 D4）：原始 PRD 未落盘，本文件依据 `meta.json`、`TECH-CHANGE.md` 与 prd 阶段结论重建，不扩大原需求范围。

- 需求：`req-1`（纯技术改动，tech-driven）
- 基线依赖：无既往任务夹；本地 Vulkan 基线 `af4e8a4b`
- 交付基线提交：`c28f7335`（分支 `CoA64`）
- 上游权威实现：wowdecomp `b6b85a390e6012fdeae91b610bff73c6cce880ae`（`D:\DSH-source\wowdecomp`）

## 目标

把上游的管线索引/last-hit、描述符跨帧保留、分段常量环、剖析探针、异步命令录制、Rigid M2 实例化与地形可见性优化分块移植到本地 Vulkan 渲染路径，并与本地既有优化（管道磁盘缓存、FNV 哈希索引、slice 单写）融合去重；渲染结果保持不变。

## 范围

- ① 管线核心（描述符保留、寄存器环分段、热缓存 v2）
- ② 剖析数据面（FrameBudget / TurnCosts / GxPerf / 阶段切点 / `perf` 控制台命令）
- ③ 异步命令录制（GxRecording + Recorder + Drain 点）
- ④ Rigid M2 实例化（程序指纹、管线键、深度过滤）
- ⑤ 地形可见性（12 个头 + World.cpp 集成 + 10 秒 WorldPerf 汇总）
- 逐组独立提交、可单独回滚；① 为其余前置。
- 明确跳过：Retail / GreatSea / Forever 浮空地形、`Tools/RetailAssets`、`WOW_RENDER_IPO`（IPO 已开）。

## 功能 AC

无用户可见功能新增。可观察差异仅两条：`perf` 控制台命令输出 Gx draw/三角形计数与帧内分段/事件耗时（管线侧计数不在该命令，仍在引擎 `vulkan.log`）；`Cache/VulkanPipelines.bin` 升 v2，首次启动重建缓存。各观测出口逐个列在 `ACCEPTANCE.md`「观测面」，详见 `TECH-CHANGE.md`「行为影响」。

## 验收基线

本需求以 `TECH-CHANGE.md` 的 V1–V7 为唯一验收基线，判定明细与人工补测清单见 [ACCEPTANCE.md](</D:/DSH-source/CustomRacesCoa/docs/teamflow/20261218-r1-vulkan-terrain-port/ACCEPTANCE.md>)。
