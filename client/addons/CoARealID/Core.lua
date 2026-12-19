-- CoARealIDUI: CoA Real ID addon glue. The C++ CoA::RealId store is the only state.
local ADDON_NAME = "CoARealID"
local UI = {}
_G.CoARealIDUI = UI
UI.ADDON_NAME = ADDON_NAME
UI.KIND_INVITE = 1
UI.KIND_RESPOND = 2
UI.KIND_WHISPER = 3

local L = {
  TAB = "Real ID",
  TITLE = "Real ID 好友",
  COUNT = "%d / 100",
  ADD = "添加好友",
  INVITES = "待处理邀请 (%d)",
  ACCEPT = "接受",
  DECLINE = "拒绝",
  PROCESSING = "处理中…",
  FOOTER_HINT = "选中好友后可私聊、编辑备注或删除。",
  ACT_WHISPER = "私聊",
  ACT_NOTE = "备注",
  ACT_DELETE = "删除",
  NOTE_PREFIX = "备注：%s",
  LEVEL = "%d级",
  TEAM_0 = "联盟",
  TEAM_1 = "部落",
  TEAM_2 = "中立",
  CLASS = "职业%d",
  RACE = "种族%d",
  ZONE = "未知区域",
  AFK = "AFK",
  DND = "DND",
  BOTH = "AFK · DND",
  COMPOSE_TITLE = "Real ID 私聊 · %s",
  COMPOSE_HINT = "输入私聊内容，Enter 发送",
  SEND = "发送",
  CLOSE = "关闭",
  COUNTER_255 = "%d/255",
  COUNTER_127 = "%d/127",
  ADD_TITLE = "添加 Real ID 好友",
  OWN_ID = "我的账号 ID",
  OWN_ID_HINT = "把邮箱或这串账号 ID 告诉对方，对方才能添加你。",
  TARGET_LABEL = "邮箱或账号 ID",
  TARGET_HINT = "name@example.com 或 1–10 位账号 ID",
  NOTE_OPT_LABEL = "备注（可选）",
  NOTE_OPT_HINT = "一句话备注（可留空）",
  SEND_INVITE = "发送邀请",
  CANCEL = "取消",
  SENDING = "发送中…",
  NOTE_TITLE = "编辑备注",
  NOTE_SUBTITLE = "好友：%s",
  NOTE_EDIT_LABEL = "备注（最多 127 字）",
  NOTE_CLEAR_HINT = "留空即清除备注",
  NOTE_EDIT_HINT = "备注只有你自己看得到。",
  SAVE = "保存",
  DELETE_TITLE = "删除 Real ID 好友",
  DELETE_BODY = "确定删除“%s”？同时会从对方的好友列表中移除，且无法撤销。",
  DELETING = "正在删除…",
  EMPTY_TITLE = "还没有 Real ID 好友",
  EMPTY_HINT = "用对方的注册邮箱或账号 ID 添加好友。",
  EMPTY_BTN = "添加 Real ID 好友",
  LOADING = "正在同步 Real ID 好友…",
  UNKNOWN_CONTACT = "未知联系人",
  CHAT_TAG = "[Real ID]",
  CHAT_IN = "%s：%s",
  CHAT_OUT = "你对 %s 说：%s",
  CHAT_FAIL = "给 %s 的消息未发送：“%s” — %s",
}
L.RESULTS = {
  [0] = "邀请已发送",
  [1] = "邮箱或账号 ID 无效",
  [2] = "操作过于频繁，请稍后再试",
  [3] = "好友已达上限（100）",
  [4] = "对方当前无法接收私聊",
  [5] = "你当前对对方不可见，无法发送私聊",
  [6] = "你当前处于禁言状态，无法发送私聊",
  [7] = "消息未通过内容过滤",
}

UI.TEXT = L
UI.L = L
UI.RESULTS = L.RESULTS
_G.REALID_TEXT = L

local C = {
  BNET = { 0.510, 0.773, 1.000 },
  SECONDARY = { 0.78, 0.80, 0.82 },
  FAINT = { 0.60, 0.63, 0.66 },
  OFFLINE = { 0.486, 0.518, 0.541 },
  AMBER = { 1.0, 0.82, 0.0 },
  TEAM = {
    [0] = { 0.35, 0.66, 1.00 },
    [1] = { 1.00, 0.36, 0.33 },
    [2] = { 0.92, 0.84, 0.60 },
  },
  SUCCESS = { 0.55, 0.92, 0.55 },
  ERROR = { 1.00, 0.35, 0.30 },
  ROW_BG = { 0, 0.694, 0.941, 0.05 },
  CARD_BG = { 0, 0.694, 0.941, 0.07 },
  CARD_BORDER = { 0.51, 0.77, 1.0, 0.22 },
  HIGHLIGHT = { 0.243, 0.570, 1.0 },
  WHITE = { 1, 1, 1 },
  GOLD = { 1.0, 0.82, 0.0 },
}
UI.COLORS = C

function UI.Escape(value)
  local s = value
  if s == nil then s = "" end
  if type(s) ~= "string" then s = tostring(s) end
  s = s:gsub("|", "||")
  s = s:gsub("[%z\1-\31\127]", " ")
  return s
end

function UI.Count(text)
  if not CoARealID or not CoARealID.CountCodePoints then return 0 end
  local n = CoARealID.CountCodePoints(tostring(text or ""))
  return tonumber(n) or 0
end

function UI.Limit(text, max)
  local raw = tostring(text or "")
  if not CoARealID or not CoARealID.LimitText then return raw, UI.Count(raw) end
  local limited, n = CoARealID.LimitText(raw, tonumber(max) or 0)
  if type(limited) ~= "string" then return raw, UI.Count(raw) end
  return limited, tonumber(n) or UI.Count(limited)
end

-- Truncate the raw text first so an escaped "||" pair is never split by the cut.
function UI.FitText(fontString, rawText, maxWidth)
  local raw = tostring(rawText or "")
  local escaped = UI.Escape(raw)
  fontString:SetText(escaped)
  if (fontString:GetStringWidth() or 0) <= maxWidth then return escaped end
  local total = UI.Count(raw)
  local lo, hi = 0, total - 1
  local best = "…"
  fontString:SetText(best)
  if (fontString:GetStringWidth() or 0) > maxWidth then return best end
  while lo <= hi do
    local mid = math.floor((lo + hi) / 2)
    local part = UI.Limit(raw, mid)
    local candidate = UI.Escape(part) .. "…"
    fontString:SetText(candidate)
    if (fontString:GetStringWidth() or 0) <= maxWidth then
      best = candidate
      lo = mid + 1
    else
      hi = mid - 1
    end
  end
  fontString:SetText(best)
  return best
end

function UI.SetEscapeEnabled(frameName, enabled)
  if type(UISpecialFrames) ~= "table" then return end
  local present = false
  for i = #UISpecialFrames, 1, -1 do
    if UISpecialFrames[i] == frameName then
      if enabled and not present and i == #UISpecialFrames then
        present = true
      else
        table.remove(UISpecialFrames, i)
      end
    end
  end
  if enabled and not present then table.insert(UISpecialFrames, frameName) end
end

function UI.FormatTime(sentTime)
  local t = tonumber(sentTime) or 0
  if t <= 0 then return "" end
  local ok, formatted = pcall(date, "%Y-%m-%d %H:%M", t)
  if ok and type(formatted) == "string" then return formatted end
  return ""
end

function UI.TeamColor(team)
  local t = tonumber(team) or 2
  return C.TEAM[t] or C.TEAM[2]
end

function UI.TeamName(team)
  local t = tonumber(team) or 2
  local key = "TEAM_" .. tostring(t)
  return L[key] or L.TEAM_2
end

function UI.TeamTextColor(team)
  local t = tonumber(team) or 2
  local key = "TEAM_" .. tostring(t)
  if L[key] then return UI.TeamColor(t) end
  return UI.TeamColor(2)
end

function UI.ClassName(classId)
  local id = tonumber(classId) or 0
  if type(GetClassInfo) == "function" then
    local ok, localized = pcall(GetClassInfo, id)
    if ok and type(localized) == "string" and localized ~= "" then return localized end
  end
  return string.format(L.CLASS, id)
end

local raceFns
local function raceLookups()
  if raceFns then return raceFns end
  raceFns = {}
  if type(_G.GetRaceInfo) == "function" then table.insert(raceFns, _G.GetRaceInfo) end
  if type(_G.GetRaceName) == "function" then table.insert(raceFns, _G.GetRaceName) end
  if _G.C_CreatureInfo and type(_G.C_CreatureInfo.GetRaceInfo) == "function" then
    table.insert(raceFns, _G.C_CreatureInfo.GetRaceInfo)
  end
  return raceFns
end

function UI.RaceName(raceId)
  local id = tonumber(raceId) or 0
  local fns = raceLookups()
  for i = 1, #fns do
    local ok, a = pcall(fns[i], id)
    if ok then
      if type(a) == "string" and a ~= "" then return a end
      if type(a) == "table" then
        local n = a.name or a.localizedName or a.raceName
        if type(n) == "string" and n ~= "" then return n end
      end
    end
  end
  return string.format(L.RACE, id)
end

function UI.ZoneName(zoneId)
  local id = tonumber(zoneId) or 0
  if id > 0 and type(_G.GetAreaName) == "function" then
    local ok, name = pcall(_G.GetAreaName, id)
    if ok and type(name) == "string" and name ~= "" then return name end
  end
  if id > 0 and _G.C_Map and type(_G.C_Map.GetAreaInfo) == "function" then
    local ok, name = pcall(_G.C_Map.GetAreaInfo, id)
    if ok and type(name) == "string" and name ~= "" then return name end
  end
  return L.ZONE
end

function UI.GetFriend(st, presenceId)
  if not st or type(st.friends) ~= "table" then return nil end
  local id = tonumber(presenceId)
  if not id then return nil end
  for i = 1, #st.friends do
    local f = st.friends[i]
    if f and tonumber(f.presenceId) == id then return f end
  end
  return nil
end

function UI.GetInvite(st, inviteId)
  if not st or type(st.invites) ~= "table" then return nil end
  local id = tonumber(inviteId)
  if not id then return nil end
  for i = 1, #st.invites do
    local inv = st.invites[i]
    if inv and tonumber(inv.inviteId) == id then return inv end
  end
  return nil
end

function UI.FindFriendById(presenceId)
  return UI.GetFriend(UI.S, presenceId)
end

function UI.ContactName(st, presenceId)
  local f = UI.GetFriend(st, presenceId)
  if f then return UI.Escape(f.displayName or "") end
  return UI.Escape(L.UNKNOWN_CONTACT)
end

function UI.ReadState()
  if not CoARealID or type(CoARealID.GetState) ~= "function" then return nil end
  local ok, st = pcall(CoARealID.GetState)
  if ok and type(st) == "table" then return st end
  return nil
end

UI.GetState = UI.ReadState

function UI.IsActiveState(st)
  return st ~= nil and st.enabled == true and st.sessionActive == true
end

function UI.IsActive()
  return UI.IsActiveState(UI.S)
end

function UI.ApplyResult(result)
  if type(result) ~= "table" then return end
  local kind = tonumber(result.kind) or 0
  if kind == UI.KIND_INVITE then
    if UI.OnAddResult then UI.OnAddResult(result) end
  elseif kind == UI.KIND_RESPOND then
    if UI.OnRespondResult then UI.OnRespondResult(result) end
  elseif kind == UI.KIND_WHISPER then
    if UI.OnWhisperResult then UI.OnWhisperResult(result) end
  end
end

-- Refresh mirrors the C++ snapshot into the cached UI state and dispatches new results.
function UI.Refresh()
  local st = UI.ReadState()
  local active = UI.IsActiveState(st)
  if not active then
    if UI.initialized and UI.OnDeactivate then UI.OnDeactivate(st) end
    if UI.compatInstalled then
      UI.compatInstalled = false
      if type(UI.RestoreCompat) == "function" then pcall(UI.RestoreCompat) end
    end
    UI.lastSeq = nil
    UI.S = nil
    return
  end
  local wasActive = UI.isActiveFlag == true
  UI.S = st
  if not wasActive then
    UI.isActiveFlag = true
    UI.lastSeq = nil
    if UI.initialized and UI.OnBecameActive then UI.OnBecameActive(st) end
  end
  if not UI.compatInstalled then
    UI.compatInstalled = true
    if type(UI.InstallCompat) == "function" then pcall(UI.InstallCompat) end
  end
  local result = st.result
  local seq = 0
  if type(result) == "table" then seq = tonumber(result.seq) or 0 end
  if UI.lastSeq == nil then
    UI.lastSeq = seq
  elseif seq > UI.lastSeq then
    UI.lastSeq = seq
    if type(result) == "table" and (tonumber(result.kind) or 0) ~= 0 then UI.ApplyResult(result) end
  end
  if UI.initialized and UI.Render then UI.Render(st) end
end

local eventFrame = CreateFrame("Frame")
UI.eventFrame = eventFrame
eventFrame:RegisterEvent("ADDON_LOADED")
eventFrame:RegisterEvent("PLAYER_LOGIN")
eventFrame:RegisterEvent("COA_REALID_STATE")
eventFrame:RegisterEvent("COA_REALID_RESULT")
eventFrame:RegisterEvent("COA_REALID_WHISPER")
eventFrame:SetScript("OnEvent", function(_, event, ...)
  if event == "ADDON_LOADED" then
    local name = ...
    if name ~= ADDON_NAME then return end
    if UI.Init then UI.Init() end
    UI.Refresh()
  elseif event == "PLAYER_LOGIN" then
    UI.Refresh()
  elseif event == "COA_REALID_STATE" or event == "COA_REALID_RESULT" then
    UI.Refresh()
  elseif event == "COA_REALID_WHISPER" then
    if UI.OnWhisperEvent then UI.OnWhisperEvent(...) end
  end
end)
