# CoARealID

CoA64 客户端的 Real ID 好友界面插件。全部状态（好友、邀请、等待票据、最近结果）由客户端内置的 C++ `CoA::RealId` 模块维护，本插件只读取 `CoARealID.GetState()` 快照并渲染；插件自身不保存任何数据。

## 依赖

- 带 `CoA::RealId` 模块与 `CoARealID.*` natives 的 CoA64 客户端（`Interface: 30300`）。缺少 natives 时插件不会报错崩溃，但界面为空、不显示子页签。
- 与客户端 `BattlenetUI_Scripts.cpp` 无关；不需要也不修改任何 FrameXML 文件。

## 安装

1. 将整个 `CoARealID` 目录复制到 `<游戏目录>/Interface/AddOns/CoARealID`（保证 `CoARealID.toc` 直接位于该目录内）。
2. 启动客户端，在角色选择界面的「插件」列表中启用 **CoA Real ID**，进入世界。
3. 服务端 `SMSG_REALID_FEATURE(enabled=1)` 到达后，打开好友界面（默认快捷键 `O`），好友主标签下会出现 `Real ID` 二级子页签。

## 卸载

1. 退出游戏，删除 `<游戏目录>/Interface/AddOns/CoARealID` 整个目录即可。
2. 也可只在插件列表中取消启用。

## 持久化说明

- 没有 `SavedVariables`，不写磁盘、不写 WTF、不写任何 cvar。
- 好友列表、邀请、备注和等待状态只在本次会话内存中；下线/重登由 C++ 模块重新同步。
- 兼容层的全局覆盖只在 `FEATURE enabled` 期间生效，禁用/重置时恢复原 stock 全局。

## 文件职责

| 文件 | 作用 |
|---|---|
| `CoARealID.toc` | 插件清单（`Interface: 30300`），装载顺序 Core → UI → Dialogs → Chat → Compat，无 SavedVariables |
| `Core.lua` | 命名空间 `CoARealIDUI`、唯一文案表/颜色表、事件帧（`COA_REALID_STATE` / `_RESULT` / `_WHISPER`）、`Refresh()` 读取 `GetState()`、结果分发 `ApplyResult`、兼容层触发 |
| `UI.lua` | `FriendsFrame` 内 `Real ID` 子页签、302×307 面板、邀请卡、好友行池（44px）、底部动作与私聊输入条 |
| `Dialogs.lua` | 添加好友（`RealIDAddFrame`）、编辑备注（`RealIDNoteFrame`）、删除确认（`RealIDRemovePopup`） |
| `Chat.lua` | `COA_REALID_WHISPER` → 默认聊天框 `[Real ID]` 行；私聊失败提示（`kind=3`） |
| `Compat.lua` | 兼容层：`enabled` 时保存并覆盖 16 个 stock `BN*`/`GetRealIdAccountID` 全局，禁用/重置时还原 |

## 行为要点

- 邀请、接受/拒绝、删除、改备注、私聊都只调用 `CoARealID.*` natives；界面上的 5 秒等待态来自 `GetState().pending`，插件没有本地计时器。
- 结果文案只按 `SMSG_RESULT` 的 code 取 `Core.lua` 中的唯一码表；`SMSG_RESULT` 没有请求 id，结果归属由 C++ `Store` 完成，Lua 只按 `kind` 落位（邀请→添加对话框、接受→邀请卡、私聊→聊天失败行）。
- 备注最多 127 码点、私聊最多 255 码点、目标不截断；码点计数/截断统一经 `CoARealID.CountCodePoints` / `CoARealID.LimitText`。
- 离线好友只显示 `displayName` 与 `note`，不显示角色/职业/等级/区域，也不显示 AFK/DND。
- `enabled=false` 或会话结束：隐藏子页签与面板，关闭对话框、清空选中与缓存；好友视图回到原 stock 好友列表。
