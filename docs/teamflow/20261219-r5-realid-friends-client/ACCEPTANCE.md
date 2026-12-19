# 验收记录 · 20261219-r5-realid-friends-client

> 本文件由 `20261219-r6-azeroth-exposure-hang` 的越界发现收口任务（dev）补齐：`Tools/__tests__/delivery_contract.test.mjs` 要求所有 full-run 任务夹具备 PRD.md 与 ACCEPTANCE.md。
> **该需求未进入验收，本文件不给出任何通过判定。**

## 状态

| 项 | 值 |
| --- | --- |
| runId | `tf-mxtx5fjn-8nezip`（meta.json 的 `mode=full`、`reqId=req-5`） |
| 需求状态 | **interrupted** — 停在 PRD 确认单（等用户批准），之后未继续 |
| 任务夹现存 | `meta.json`、`PRD.md`，以及后补的本文件 |
| 设计/技术/QA | `TECHNICAL.md`、`DESIGN.md`、`QA-REPORT.md` 均不存在（未产出） |
| 代码实现 | 无。`WoW/Source` 中 `RealId`/`REALID` 命中 0；`NUM_MSG_TYPES` 仍为 `0x51F`（PRD 要求 16 个新操作码 0x5EA–0x5F1 / 0x5CF / 0x5D0 / 0x5D6–0x5D9） |

## 判定总览

| 项 | 判据 | 结论 |
| --- | --- | --- |
| 功能 AC | PRD.md §2 的 AC-1 … AC-30（P0/P1） | ⏸ **未验收**（0/30 有通过判定；代码未实现） |
| 用户故事 US-1…US-7 | 能力协商 / 好友列表与在线状态 / 添加好友 / 收到的邀请 / 备注与删除 / Real ID 私聊 / 禁用与健壮性 | ⏸ 全部未验收 |
| 交付物 | 代码 + TECHNICAL + QA-REPORT | ❌ 未开始 |

## 说明

- 该 run 在 PRD 阶段中断：PRD 里 5 个待澄清项（§11）没有答复，未生成确认单之后的任何阶段产物。
- 本文件只记录客观状态以满足交付契约（任务夹自包含）的完整性检查，**不代表验收通过**。
- 若要继续：从 `tf-mxtx5fjn-8nezip` 的 PRD 确认处恢复，按 PRD 重新进入 technical/QA 流程；在本文件被真实验收记录替换前，AC 结论保持「未验收」。
- 记录时分支 `CoA64`，HEAD `3e6b2ee0`；工作树含 r6 的未提交改动（与 r5 无关）。
