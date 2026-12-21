-- AC-30 compat layer. Stock BN* globals are defined after COA_NATIVE natives, so
-- only Lua can shadow them; every override forwards straight to the C++ snapshot.
local UI = _G.CoARealIDUI
if type(UI) ~= "table" then return end

-- The C++ bridge owns BN* when installed; a second Lua producer would double every read.
local function BridgeActive()
  if type(CoARealID) ~= "table" then return false end
  local fn = CoARealID.NativeBridgeActive
  if type(fn) ~= "function" then return false end
  local ok, active = pcall(fn)
  return ok and active == true
end

local COMPAT_NAMES = {
  "BNGetNumFriends",
  "BNGetFriendInfo",
  "BNGetFriendInfoByID",
  "BNGetFriendInviteInfo",
  "BNSendFriendInvite",
  "BNAcceptFriendInvite",
  "BNDeclineFriendInvite",
  "BNRemoveFriend",
  "BNSetFriendNote",
  "BNSendWhisper",
  "BNIsFriend",
  "BNIsSelf",
  "BNSetSelectedFriend",
  "BNGetNumFriendToons",
  "BNGetToonInfo",
  "GetRealIdAccountID",
}

local saved = {}
local applied = false

local function State()
  if type(CoARealID) ~= "table" or type(CoARealID.GetState) ~= "function" then return nil end
  local ok, st = pcall(CoARealID.GetState)
  if ok and type(st) == "table" then return st end
  return nil
end

local function Call(name, ...)
  if type(CoARealID) ~= "table" then return nil end
  local fn = CoARealID[name]
  if type(fn) ~= "function" then return nil end
  local ok, value = pcall(fn, ...)
  if ok then return value end
  return nil
end

local function Friends(st)
  if st and type(st.friends) == "table" then return st.friends end
  return {}
end

local function FindFriend(st, presenceId)
  local id = tonumber(presenceId)
  if not id then return nil end
  local friends = Friends(st)
  for i = 1, #friends do
    local f = friends[i]
    if f and tonumber(f.presenceId) == id then return f end
  end
  return nil
end

local function FriendAt(st, index)
  local i = tonumber(index)
  if not i then return nil end
  return Friends(st)[i]
end

-- Names below are the only public surface; C++ keeps the state, these never cache it.
local overrides = {}

overrides.GetRealIdAccountID = function()
  local st = State()
  if st and st.enabled == true then return tonumber(st.ownAccountId) or 0 end
  return 0
end

overrides.BNGetNumFriends = function()
  local st = State()
  local friends = Friends(st)
  local online = 0
  for i = 1, #friends do
    if friends[i] and friends[i].online == true then online = online + 1 end
  end
  return #friends, online
end

overrides.BNGetFriendInfo = function(index)
  local st = State()
  if not st then return nil end
  return FriendAt(st, index)
end

overrides.BNGetFriendInfoByID = function(presenceId)
  local st = State()
  if not st then return nil end
  return FindFriend(st, presenceId)
end

overrides.BNGetFriendInviteInfo = function(index)
  local st = State()
  if not st or type(st.invites) ~= "table" then return nil end
  local i = tonumber(index)
  if not i then return nil end
  return st.invites[i]
end

overrides.BNSendFriendInvite = function(text, noteText)
  return Call("Invite", tostring(text or ""), tostring(noteText or "")) == 0
end

overrides.BNAcceptFriendInvite = function(inviteId)
  local id = tonumber(inviteId)
  if not id then return false end
  return Call("AcceptInvite", id) == true
end

overrides.BNDeclineFriendInvite = function(inviteId)
  local id = tonumber(inviteId)
  if not id then return false end
  return Call("DeclineInvite", id) == true
end

overrides.BNRemoveFriend = function(presenceId)
  local id = tonumber(presenceId)
  if not id then return false end
  return Call("RemoveFriend", id) == true
end

overrides.BNSetFriendNote = function(presenceId, noteText)
  local id = tonumber(presenceId)
  if not id then return false end
  local text = tostring(noteText or "")
  if Call("SetNote", id, text) == true then return true end
  -- Same note is "already there": C++ sends no packet, stock contract still true.
  local st = State()
  local f = st and FindFriend(st, id)
  if not f then return false end
  local limited = Call("LimitText", text, 127)
  if type(limited) ~= "string" then limited = text end
  return (f.note or "") == limited
end

overrides.BNSendWhisper = function(presenceId, text)
  local id = tonumber(presenceId)
  if not id then return false end
  return Call("Whisper", id, tostring(text or "")) == true
end

overrides.BNIsFriend = function(presenceId)
  local st = State()
  return st ~= nil and FindFriend(st, presenceId) ~= nil
end

overrides.BNIsSelf = function(_presenceId)
  return false
end

overrides.BNSetSelectedFriend = function(index)
  local st = State()
  local f = st and FriendAt(st, index)
  if not f then return nil end
  local id = tonumber(f.presenceId)
  if type(UI.SelectFriend) == "function" then pcall(UI.SelectFriend, id) end
  return id
end

overrides.BNGetNumFriendToons = function(friendIndex)
  local st = State()
  local f = st and FriendAt(st, friendIndex)
  if not f then return 0 end
  if f.online == true then return 1 end
  return 0
end

overrides.BNGetToonInfo = function(friendIndex, toonIndex)
  local st = State()
  if not st then return nil end
  local f
  if toonIndex ~= nil then
    if tonumber(toonIndex) ~= 1 then return nil end
    f = FriendAt(st, friendIndex)
  else
    -- Single-argument form is presenceId (stock scripts call both shapes).
    f = FindFriend(st, friendIndex)
  end
  if not f or f.online ~= true then return nil end
  return {
    guid = f.guid,
    name = f.charName,
    level = f.level,
    classId = f.classId,
    raceId = f.raceId,
    zoneId = f.zoneId,
    team = f.team,
  }
end

function UI.InstallCompat()
  if BridgeActive() then return end
  if type(CoARealID) ~= "table" then return end
  if applied then
    -- A late stock re-registration would steal the names back; reclaim only those.
    for i = 1, #COMPAT_NAMES do
      local name = COMPAT_NAMES[i]
      if rawget(_G, name) ~= overrides[name] then
        saved[name] = rawget(_G, name)
        rawset(_G, name, overrides[name])
      end
    end
    return
  end
  saved = {}
  for i = 1, #COMPAT_NAMES do
    local name = COMPAT_NAMES[i]
    saved[name] = rawget(_G, name)
    rawset(_G, name, overrides[name])
  end
  applied = true
end

function UI.RestoreCompat()
  if not applied then return end
  for i = 1, #COMPAT_NAMES do
    local name = COMPAT_NAMES[i]
    -- Restore only names we still own; a newer stock definition stays in place.
    if rawget(_G, name) == overrides[name] then
      rawset(_G, name, saved[name])
    end
  end
  saved = {}
  applied = false
end

-- Rollback hooks: name both for callers that drop compat wholesale or query it.
function UI.RemoveCompat()
  return UI.RestoreCompat()
end

function UI.CompatActive()
  return applied == true and not BridgeActive()
end
