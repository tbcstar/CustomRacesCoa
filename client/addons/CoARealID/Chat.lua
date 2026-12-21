-- CoARealID chat lines: only server-provided text is shown; local echo is never synthesized.
local UI = CoARealIDUI
local L = UI.TEXT

local PREFIX = "|cff82c5ff" .. L.CHAT_TAG .. "|r "

-- The native bridge re-injects whispers as stock CHAT_MSG_BN_WHISPER; rendering here too doubles them.
local function BridgeActive()
  if type(CoARealID) ~= "table" then return false end
  local fn = CoARealID.NativeBridgeActive
  if type(fn) ~= "function" then return false end
  local ok, active = pcall(fn)
  return ok and active == true
end

local function post(message)
  local frame = DEFAULT_CHAT_FRAME
  if frame and frame.AddMessage then
    frame:AddMessage(PREFIX .. message)
  elseif type(print) == "function" then
    print(L.CHAT_TAG, message)
  end
end

-- COA_REALID_WHISPER(presenceId, direction, text): direction 1 is the sender's own echo.
function UI.OnWhisperEvent(presenceId, direction, text)
  if BridgeActive() then return end
  local st = UI.S or UI.GetState()
  local name = UI.ContactName(st, presenceId)
  local body = UI.Escape(text or "")
  local dir = tonumber(direction) or 0
  if dir == 1 then
    post(L.CHAT_OUT:format(name, body))
  else
    post(L.CHAT_IN:format(name, body))
  end
end

-- Whisper failure result (kind 3): truncated snippet is cut on raw text before escaping.
function UI.OnWhisperResult(result)
  if type(result) ~= "table" then return end
  local code = tonumber(result.code) or 0
  local id = tonumber(result.targetId) or 0
  local copy = UI.RESULTS[code] or tostring(code)
  local st = UI.S or UI.GetState()
  local name = UI.ContactName(st, id)
  local raw = tostring(result.text or "")
  local snippetRaw = raw
  if UI.Count(raw) > 20 then
    local limited = UI.Limit(raw, 20)
    snippetRaw = tostring(limited or "") .. "…"
  end
  local snippet = UI.Escape(snippetRaw)
  post(L.CHAT_FAIL:format(name, snippet, copy))
end
