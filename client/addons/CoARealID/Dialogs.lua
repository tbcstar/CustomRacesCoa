-- CoARealIDUI dialogs: add friend, edit note, remove confirmation (top-level, stock-styled).
local UI = CoARealIDUI
local L = UI.TEXT
local C = UI.COLORS

local function getButtonFontString(btn)
  if btn.GetFontString then
    local ok, fs = pcall(btn.GetFontString, btn)
    if ok and fs then return fs end
  end
  local n = btn:GetName()
  if n and _G[n .. "Text"] then return _G[n .. "Text"] end
  local regions = { btn:GetRegions() }
  for i = 1, #regions do
    if regions[i] and regions[i].GetText then return regions[i] end
  end
  return nil
end

local function createDialogShell(name, width, height, titleText)
  local frame = CreateFrame("Frame", name, UIParent)
  frame:SetSize(width, height)
  frame:SetPoint("CENTER", UIParent, "CENTER", 0, 0)
  frame:SetFrameStrata("DIALOG")
  frame:EnableMouse(true)
  frame:Hide()
  local bg = frame:CreateTexture(nil, "BACKGROUND")
  bg:SetTexture("Interface\\DialogFrame\\UI-DialogBox-Background")
  bg:SetPoint("TOPLEFT", frame, "TOPLEFT", 4, -4)
  bg:SetPoint("BOTTOMRIGHT", frame, "BOTTOMRIGHT", -4, 4)
  local border = frame:CreateTexture(nil, "BORDER")
  border:SetTexture("Interface\\DialogFrame\\UI-DialogBox-Border")
  border:SetPoint("TOPLEFT", frame, "TOPLEFT", -11, 11)
  border:SetPoint("BOTTOMRIGHT", frame, "BOTTOMRIGHT", 12, -12)
  local title = frame:CreateFontString(nil, "OVERLAY", "GameFontNormalLarge")
  title:SetPoint("TOP", frame, "TOP", 0, -14)
  title:SetText(titleText or "")
  local close = CreateFrame("Button", name .. "CloseButton", frame, "UIPanelCloseButton")
  close:SetPoint("TOPRIGHT", frame, "TOPRIGHT", 2, 2)
  close:SetScript("OnClick", function() if frame.OnCloseClick then frame.OnCloseClick() end end)
  frame.closeBtn = close
  frame:SetScript("OnShow", function()
    UI.SetEscapeEnabled(frame:GetName(), true)
  end)
  return frame
end

local function attachEdit(edit, owner, placeholderText, maxLen, counterFS, counterFmt)
  edit:SetAutoFocus(false)
  edit:SetTextInsets(6, 6, 0, 0)
  edit:SetScript("OnEditFocusGained", function(self)
    self._focused = true
    UI.UpdatePlaceholder(self)
  end)
  edit:SetScript("OnEditFocusLost", function(self)
    self._focused = false
    UI.UpdatePlaceholder(self)
  end)
  edit:SetScript("OnTextChanged", function(self)
    if self._setting then return end
    if self._owner and self._owner.locked then
      local locked = self._lockedText or ""
      if (self:GetText() or "") ~= locked then UI.SetEditText(self, locked) end
      return
    end
    local text = self:GetText() or ""
    if maxLen then
      local limited, n = UI.Limit(text, maxLen)
      if limited ~= text then
        UI.SetEditText(self, limited)
        text = limited
      end
      if counterFS then counterFS:SetFormattedText(counterFmt, n or UI.Count(text)) end
    end
    UI.UpdatePlaceholder(self)
  end)
  edit:SetScript("OnEnterPressed", function(self)
    if self._owner and self._owner.locked then return end
    if self._onEnter then self._onEnter() end
  end)
  edit:SetScript("OnTabPressed", function(self)
    if self._owner and self._owner.locked then return end
    if self._onTab then self._onTab() end
  end)
  if placeholderText then
    local ph = edit:CreateFontString(nil, "OVERLAY", "FriendsFont_Small")
    ph:SetPoint("LEFT", edit, "LEFT", 8, 0)
    ph:SetText(placeholderText)
    ph:SetTextColor(C.FAINT[1], C.FAINT[2], C.FAINT[3])
    edit.placeholder = ph
  end
end

-- ---------- add dialog ----------

function UI.ResetAddDialog(d)
  d.resultCode = nil
  d.locked = false
  d.pendingShown = false
  d.applyFocusAfterUnlock = nil
  d.targetEdit._lockedText = ""
  d.noteEdit._lockedText = ""
  UI.SetEditText(d.targetEdit, "")
  UI.SetEditText(d.noteEdit, "")
  d.targetEdit:EnableMouse(true)
  d.noteEdit:EnableMouse(true)
  d.sendBtn:Enable()
  d.cancelBtn:Enable()
  d.closeBtn:Enable()
  d.noteCounter:SetFormattedText(L.COUNTER_127, 0)
  d.resultFS:SetText("")
  d.resultFS:Hide()
  UI.UpdatePlaceholder(d.targetEdit)
  UI.UpdatePlaceholder(d.noteEdit)
  pcall(d.targetEdit.ClearFocus, d.targetEdit)
  pcall(d.noteEdit.ClearFocus, d.noteEdit)
  UI.SetEscapeEnabled("RealIDAddFrame", true)
end

function UI.CreateAddDialog()
  local f = createDialogShell("RealIDAddFrame", 420, 268, L.ADD_TITLE)
  local d = { frame = f, locked = false, pendingShown = false, resultCode = nil }
  UI.addDialog = d
  f.OnCloseClick = function() if not d.locked then f:Hide() end end

  local ownLabel = f:CreateFontString(nil, "OVERLAY", "GameFontNormal")
  ownLabel:SetPoint("TOPLEFT", f, "TOPLEFT", 42, -48)
  ownLabel:SetText(L.OWN_ID)
  local ownEdit = CreateFrame("EditBox", "RealIDAddOwnIDEditBox", f, "InputBoxTemplate")
  ownEdit:SetSize(140, 20)
  ownEdit:SetPoint("TOPLEFT", f, "TOPLEFT", 118, -44)
  ownEdit:SetAutoFocus(false)
  ownEdit:SetTextInsets(6, 6, 0, 0)
  ownEdit:SetScript("OnChar", function() end)
  d.ownEdit = ownEdit
  local ownHint = f:CreateFontString(nil, "OVERLAY", "FriendsFont_Small")
  ownHint:SetPoint("TOPLEFT", f, "TOPLEFT", 42, -72)
  ownHint:SetText(L.OWN_ID_HINT)
  ownHint:SetTextColor(C.FAINT[1], C.FAINT[2], C.FAINT[3])

  local targetLabel = f:CreateFontString(nil, "OVERLAY", "GameFontNormal")
  targetLabel:SetPoint("TOPLEFT", f, "TOPLEFT", 42, -94)
  targetLabel:SetText(L.TARGET_LABEL)
  local targetEdit = CreateFrame("EditBox", "RealIDAddTargetEditBox", f, "InputBoxTemplate")
  targetEdit:SetSize(336, 20)
  targetEdit:SetPoint("TOPLEFT", f, "TOPLEFT", 42, -110)
  targetEdit._owner = d
  attachEdit(targetEdit, d, L.TARGET_HINT, nil, nil, nil)
  d.targetEdit = targetEdit

  local noteLabel = f:CreateFontString(nil, "OVERLAY", "GameFontNormal")
  noteLabel:SetPoint("TOPLEFT", f, "TOPLEFT", 42, -152)
  noteLabel:SetText(L.NOTE_OPT_LABEL)
  local noteCounter = f:CreateFontString(nil, "OVERLAY", "FriendsFont_Small")
  noteCounter:SetPoint("TOPRIGHT", f, "TOPRIGHT", -42, -152)
  noteCounter:SetJustifyH("RIGHT")
  noteCounter:SetTextColor(C.SECONDARY[1], C.SECONDARY[2], C.SECONDARY[3])
  noteCounter:SetFormattedText(L.COUNTER_127, 0)
  d.noteCounter = noteCounter
  local noteEdit = CreateFrame("EditBox", "RealIDAddNoteEditBox", f, "InputBoxTemplate")
  noteEdit:SetSize(336, 20)
  noteEdit:SetPoint("TOPLEFT", f, "TOPLEFT", 42, -170)
  noteEdit._owner = d
  attachEdit(noteEdit, d, L.NOTE_OPT_HINT, 127, noteCounter, L.COUNTER_127)
  d.noteEdit = noteEdit

  targetEdit._onEnter = function() UI.AddSubmit() end
  noteEdit._onEnter = function() UI.AddSubmit() end
  targetEdit._onTab = function() if not d.locked then noteEdit:SetFocus() end end
  noteEdit._onTab = function() if not d.locked then targetEdit:SetFocus() end end

  local resultFS = f:CreateFontString(nil, "OVERLAY", "FriendsFont_Small")
  resultFS:SetPoint("TOP", f, "TOP", 0, -197)
  resultFS:SetWidth(336)
  resultFS:SetJustifyH("CENTER")
  resultFS:SetText("")
  resultFS:Hide()
  d.resultFS = resultFS

  local send = CreateFrame("Button", "RealIDAddSendButton", f, "UIPanelButtonTemplate2")
  send:SetSize(100, 22)
  send:SetPoint("TOPLEFT", f, "TOPLEFT", 120, -222)
  send:SetText(L.SEND_INVITE)
  send:SetScript("OnClick", function() UI.AddSubmit() end)
  d.sendBtn = send
  local cancel = CreateFrame("Button", "RealIDAddCancelButton", f, "UIPanelButtonTemplate2")
  cancel:SetSize(72, 22)
  cancel:SetPoint("TOPLEFT", f, "TOPLEFT", 228, -222)
  cancel:SetText(L.CANCEL)
  cancel:SetScript("OnClick", function() if not d.locked then f:Hide() end end)
  d.cancelBtn = cancel
  d.closeBtn = f.closeBtn
  f:SetScript("OnHide", function() UI.ResetAddDialog(d) end)
  UI.SetEscapeEnabled("RealIDAddFrame", true)
end

function UI.OpenAddDialog()
  local d = UI.addDialog
  if not d or not UI.IsActive() then return end
  if UI.S and UI.S.pending and UI.S.pending.invite then return end
  if d.frame:IsShown() then
    if not d.locked then pcall(d.targetEdit.SetFocus, d.targetEdit) end
    return
  end
  UI.CloseNoteDialog()
  UI.CloseRemovePopup()
  if UI.composeId then UI.CloseComposeInternal() end
  d.resultCode = nil
  d.locked = false
  d.pendingShown = false
  UI.SetEditText(d.targetEdit, "")
  UI.SetEditText(d.noteEdit, "")
  d.noteCounter:SetFormattedText(L.COUNTER_127, 0)
  d.resultFS:SetText("")
  d.ownEdit:SetText(tostring((UI.S and UI.S.ownAccountId) or 0))
  d.frame:Show()
  UI.SetEscapeEnabled("RealIDAddFrame", true)
  UI.RenderAddDialog(UI.S)
  pcall(d.targetEdit.SetFocus, d.targetEdit)
end

function UI.CloseAddDialog()
  if UI.addDialog then UI.addDialog.frame:Hide() end
end
UI.HideAddDialog = UI.CloseAddDialog

function UI.OnAddResult(result)
  local d = UI.addDialog
  if not d or not d.frame:IsShown() then return end
  local code = tonumber(result.code) or 0
  d.resultCode = code
  if code == 0 then
    d.locked = false
    UI.SetEditText(d.targetEdit, "")
    UI.SetEditText(d.noteEdit, "")
    d.noteCounter:SetFormattedText(L.COUNTER_127, 0)
    UI.UpdatePlaceholder(d.targetEdit)
    UI.UpdatePlaceholder(d.noteEdit)
    d.applyFocusAfterUnlock = true
  end
end

function UI.RenderAddDialog(st)
  local d = UI.addDialog
  if not d or not d.frame:IsShown() or not st then return end
  local pending = (st.pending and st.pending.invite) and true or false
  if pending ~= d.pendingShown then
    d.pendingShown = pending
    if pending then
      d.locked = true
      d.targetEdit._lockedText = d.targetEdit:GetText() or ""
      d.noteEdit._lockedText = d.noteEdit:GetText() or ""
      d.targetEdit:EnableMouse(false)
      d.noteEdit:EnableMouse(false)
      pcall(d.targetEdit.ClearFocus, d.targetEdit)
      pcall(d.noteEdit.ClearFocus, d.noteEdit)
      d.sendBtn:Disable()
      d.cancelBtn:Disable()
      d.closeBtn:Disable()
      UI.SetEscapeEnabled("RealIDAddFrame", false)
    else
      d.locked = false
      d.targetEdit:EnableMouse(true)
      d.noteEdit:EnableMouse(true)
      d.sendBtn:Enable()
      d.cancelBtn:Enable()
      d.closeBtn:Enable()
      UI.SetEscapeEnabled("RealIDAddFrame", true)
      if d.applyFocusAfterUnlock then
        d.applyFocusAfterUnlock = nil
        pcall(d.targetEdit.SetFocus, d.targetEdit)
      end
    end
  end
  local text = ""
  local col = C.ERROR
  if pending then
    text = L.SENDING
    col = C.FAINT
  elseif d.resultCode ~= nil then
    text = UI.RESULTS[d.resultCode] or ""
    if d.resultCode == 0 then col = C.SUCCESS else col = C.ERROR end
  end
  if text ~= "" then
    d.resultFS:SetText(text)
    d.resultFS:SetTextColor(col[1], col[2], col[3])
    d.resultFS:Show()
  else
    d.resultFS:SetText("")
    d.resultFS:Hide()
  end
  local own = tostring(st.ownAccountId or 0)
  if (d.ownEdit:GetText() or "") ~= own then d.ownEdit:SetText(own) end
end

function UI.AddSubmit()
  local d = UI.addDialog
  if not d or not d.frame:IsShown() then return end
  if d.locked then return end
  if UI.S and UI.S.pending and UI.S.pending.invite then return end
  local target = d.targetEdit:GetText() or ""
  local note = d.noteEdit:GetText() or ""
  local valid = false
  if CoARealID and type(CoARealID.ValidateTarget) == "function" then
    local ok, v = pcall(CoARealID.ValidateTarget, target)
    valid = ok and v == true
  end
  if not valid then
    d.resultCode = 1
    UI.RenderAddDialog(UI.S)
    pcall(d.targetEdit.SetFocus, d.targetEdit)
    return
  end
  local limited = UI.Limit(note, 127)
  d.resultCode = nil
  local res = 2
  if CoARealID and type(CoARealID.Invite) == "function" then
    local ok, r = pcall(CoARealID.Invite, target, limited)
    if ok then res = tonumber(r) or 0 end
  end
  if res == 1 then
    d.resultCode = 1
    UI.Refresh()
    if d.frame:IsShown() and not d.locked then pcall(d.targetEdit.SetFocus, d.targetEdit) end
  else
    UI.Refresh()
  end
end

-- ---------- note dialog ----------

function UI.CreateNoteDialog()
  local f = createDialogShell("RealIDNoteFrame", 400, 168, L.NOTE_TITLE)
  local d = { frame = f, friendId = nil }
  UI.noteDialog = d
  f.OnCloseClick = function() f:Hide() end
  local subtitle = f:CreateFontString(nil, "OVERLAY", "FriendsFont_Small")
  subtitle:SetPoint("TOP", f, "TOP", 0, -36)
  subtitle:SetTextColor(C.SECONDARY[1], C.SECONDARY[2], C.SECONDARY[3])
  d.subtitle = subtitle
  local label = f:CreateFontString(nil, "OVERLAY", "GameFontNormal")
  label:SetPoint("TOPLEFT", f, "TOPLEFT", 32, -52)
  label:SetText(L.NOTE_EDIT_LABEL)
  local counter = f:CreateFontString(nil, "OVERLAY", "FriendsFont_Small")
  counter:SetPoint("TOPRIGHT", f, "TOPRIGHT", -32, -52)
  counter:SetJustifyH("RIGHT")
  counter:SetTextColor(C.SECONDARY[1], C.SECONDARY[2], C.SECONDARY[3])
  counter:SetFormattedText(L.COUNTER_127, 0)
  d.counter = counter
  local edit = CreateFrame("EditBox", "RealIDNoteEditBox", f, "InputBoxTemplate")
  edit:SetSize(336, 20)
  edit:SetPoint("TOPLEFT", f, "TOPLEFT", 32, -68)
  attachEdit(edit, nil, L.NOTE_CLEAR_HINT, 127, counter, L.COUNTER_127)
  edit._onEnter = function() UI.NoteSubmit() end
  d.edit = edit
  local hint = f:CreateFontString(nil, "OVERLAY", "FriendsFont_Small")
  hint:SetPoint("TOPLEFT", f, "TOPLEFT", 32, -94)
  hint:SetText(L.NOTE_EDIT_HINT)
  hint:SetTextColor(C.FAINT[1], C.FAINT[2], C.FAINT[3])
  local save = CreateFrame("Button", "RealIDNoteSaveButton", f, "UIPanelButtonTemplate2")
  save:SetSize(88, 22)
  save:SetPoint("TOPLEFT", f, "TOPLEFT", 116, -116)
  save:SetText(L.SAVE)
  save:SetScript("OnClick", function() UI.NoteSubmit() end)
  local cancel = CreateFrame("Button", "RealIDNoteCancelButton", f, "UIPanelButtonTemplate2")
  cancel:SetSize(72, 22)
  cancel:SetPoint("TOPLEFT", f, "TOPLEFT", 212, -116)
  cancel:SetText(L.CANCEL)
  cancel:SetScript("OnClick", function() f:Hide() end)
  f:SetScript("OnHide", function()
    d.friendId = nil
    UI.SetEditText(edit, "")
    counter:SetFormattedText(L.COUNTER_127, 0)
    pcall(edit.ClearFocus, edit)
    edit._focused = false
    UI.UpdatePlaceholder(edit)
  end)
  UI.SetEscapeEnabled("RealIDNoteFrame", true)
end

function UI.OpenNoteDialog(presenceId)
  local d = UI.noteDialog
  if not d or not UI.S then return end
  if UI.S.pending and UI.S.pending.invite then return end
  local id = tonumber(presenceId)
  if not id then return end
  local f = UI.GetFriend(UI.S, id)
  if not f then return end
  UI.CloseAddDialog()
  UI.CloseRemovePopup()
  if UI.composeId then UI.CloseComposeInternal() end
  d.friendId = id
  d.subtitle:SetText(UI.Escape(L.NOTE_SUBTITLE:format(f.displayName or "")))
  UI.SetEditText(d.edit, f.note or "")
  d.counter:SetFormattedText(L.COUNTER_127, UI.Count(f.note or ""))
  UI.UpdatePlaceholder(d.edit)
  d.frame:Show()
  UI.SetEscapeEnabled("RealIDNoteFrame", true)
  pcall(d.edit.SetFocus, d.edit)
  pcall(d.edit.HighlightText, d.edit)
end

function UI.CloseNoteDialog()
  if UI.noteDialog then UI.noteDialog.frame:Hide() end
end
UI.HideNoteDialog = UI.CloseNoteDialog

function UI.NoteSubmit()
  local d = UI.noteDialog
  if not d or not d.frame:IsShown() or not d.friendId then return end
  local f = UI.GetFriend(UI.S, d.friendId)
  if not f then d.frame:Hide(); return end
  local limited = UI.Limit(d.edit:GetText() or "", 127)
  local current = f.note or ""
  if limited == current then
    d.frame:Hide()
    return
  end
  if CoARealID and type(CoARealID.SetNote) == "function" then
    pcall(CoARealID.SetNote, d.friendId, limited)
  end
  d.frame:Hide()
  UI.Redraw()
end

-- ---------- remove popup ----------

function UI.CreateRemovePopup()
  local f = createDialogShell("RealIDRemovePopup", 400, 156, L.DELETE_TITLE)
  local d = { frame = f, friendId = nil }
  UI.removePopup = d
  f.OnCloseClick = function() f:Hide() end
  local body = f:CreateFontString(nil, "OVERLAY", "FriendsFont_Small")
  body:SetPoint("TOP", f, "TOP", 0, -44)
  body:SetWidth(336)
  body:SetJustifyH("CENTER")
  body:SetTextColor(1, 1, 1)
  d.body = body
  local del = CreateFrame("Button", "RealIDRemoveConfirmButton", f, "UIPanelButtonTemplate2")
  del:SetSize(88, 22)
  del:SetPoint("TOPLEFT", f, "TOPLEFT", 108, -106)
  del:SetText(L.ACT_DELETE)
  local delText = getButtonFontString(del)
  if delText then delText:SetTextColor(C.ERROR[1], C.ERROR[2], C.ERROR[3]) end
  del:SetScript("OnClick", function() UI.RemoveConfirm() end)
  d.deleteBtn = del
  local cancel = CreateFrame("Button", "RealIDRemoveCancelButton", f, "UIPanelButtonTemplate2")
  cancel:SetSize(88, 22)
  cancel:SetPoint("TOPLEFT", f, "TOPLEFT", 204, -106)
  cancel:SetText(L.CANCEL)
  cancel:SetScript("OnClick", function() f:Hide() end)
  d.cancelBtn = cancel
  f:SetScript("OnShow", function()
    if cancel.LockHighlight then pcall(cancel.LockHighlight, cancel) end
    if cancel.SetFocus then pcall(cancel.SetFocus, cancel) end
  end)
  f:SetScript("OnHide", function()
    if cancel.UnlockHighlight then pcall(cancel.UnlockHighlight, cancel) end
    d.friendId = nil
  end)
  UI.SetEscapeEnabled("RealIDRemovePopup", true)
end

function UI.OpenRemovePopup(presenceId)
  local d = UI.removePopup
  if not d or not UI.S then return end
  if UI.S.pending and UI.S.pending.invite then return end
  local id = tonumber(presenceId)
  if not id then return end
  local f = UI.GetFriend(UI.S, id)
  if not f then return end
  UI.CloseAddDialog()
  UI.CloseNoteDialog()
  if UI.composeId then UI.CloseComposeInternal() end
  d.friendId = id
  d.body:SetText(UI.Escape(L.DELETE_BODY:format(f.displayName or "")))
  d.frame:Show()
  UI.SetEscapeEnabled("RealIDRemovePopup", true)
end

function UI.CloseRemovePopup()
  if UI.removePopup then UI.removePopup.frame:Hide() end
end
UI.HideRemovePopup = UI.CloseRemovePopup

function UI.RemoveConfirm()
  local d = UI.removePopup
  if not d or not d.frame:IsShown() or not d.friendId then return end
  local id = d.friendId
  d.frame:Hide()
  UI.selectedId = nil
  UI.CloseComposeInternal()
  if CoARealID and type(CoARealID.RemoveFriend) == "function" then
    pcall(CoARealID.RemoveFriend, id)
  end
  UI.Refresh()
end

-- ---------- shared dialog helpers ----------

function UI.CreateDialogs()
  UI.CreateAddDialog()
  UI.CreateNoteDialog()
  UI.CreateRemovePopup()
end

function UI.CloseAllDialogs()
  if UI.addDialog then UI.addDialog.frame:Hide() end
  if UI.noteDialog then UI.noteDialog.frame:Hide() end
  if UI.removePopup then UI.removePopup.frame:Hide() end
end

function UI.RenderNoteDialog(st)
  local d = UI.noteDialog
  if not d or not d.frame:IsShown() then return end
  local f = d.friendId and UI.GetFriend(st, d.friendId) or nil
  if not f then d.frame:Hide(); return end
  d.subtitle:SetText(UI.Escape(L.NOTE_SUBTITLE:format(f.displayName or "")))
end

function UI.RenderRemovePopup(st)
  local d = UI.removePopup
  if not d or not d.frame:IsShown() then return end
  local f = d.friendId and UI.GetFriend(st, d.friendId) or nil
  if not f then d.frame:Hide() end
end

function UI.RenderDialogs(st)
  if UI.addDialog and UI.addDialog.frame:IsShown() then UI.RenderAddDialog(st) end
  if UI.noteDialog and UI.noteDialog.frame:IsShown() then UI.RenderNoteDialog(st) end
  if UI.removePopup and UI.removePopup.frame:IsShown() then UI.RenderRemovePopup(st) end
end
