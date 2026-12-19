-- CoARealIDUI UI: Real ID sub-tab, panel, row/card pools and the compose strip.
local UI = CoARealIDUI
local L = UI.TEXT
local C = UI.COLORS

UI.rowById = {}
UI.rowPool = {}
UI.cardById = {}
UI.cardPool = {}
UI.inviteResults = {}

function UI.SetEditText(edit, text)
  edit._setting = true
  edit:SetText(text or "")
  edit._setting = nil
end

function UI.UpdatePlaceholder(edit, ph)
  ph = ph or edit.placeholder
  if not ph then return end
  local text = edit:GetText() or ""
  if text ~= "" or edit._focused then ph:Hide() else ph:Show() end
end

function UI.CreateComposeEscape()
  local f = CreateFrame("Frame", "RealIDComposeEscapeFrame", UIParent)
  f:SetSize(1, 1)
  f:SetPoint("TOPLEFT", UIParent, "TOPLEFT", -100, 100)
  f:Hide()
  f:SetScript("OnHide", function()
    if not UI._suppressEscapeHide and UI.composeId then UI.CloseCompose() end
  end)
  UI.composeEscape = f
  UI.SetEscapeEnabled("RealIDComposeEscapeFrame", true)
end

-- ---------- header / scroll / empty / footer ----------

function UI.CreateHeader(panel)
  local header = CreateFrame("Frame", "RealIDHeader", panel)
  header:SetSize(302, 20)
  header:SetPoint("TOPLEFT", panel, "TOPLEFT", 0, 0)
  UI.headerFrame = header
  local title = header:CreateFontString(nil, "OVERLAY", "GameFontNormal")
  title:SetPoint("TOPLEFT", header, "TOPLEFT", 0, -2)
  title:SetText(L.TITLE)
  title:SetTextColor(C.GOLD[1], C.GOLD[2], C.GOLD[3])
  UI.headerTitle = title
  local count = header:CreateFontString(nil, "OVERLAY", "FriendsFont_Small")
  count:SetPoint("LEFT", title, "RIGHT", 6, 0)
  count:SetTextColor(C.SECONDARY[1], C.SECONDARY[2], C.SECONDARY[3])
  UI.headerCount = count
  local addBtn = CreateFrame("Button", "RealIDAddButton", header, "UIPanelButtonTemplate2")
  addBtn:SetSize(72, 20)
  addBtn:SetPoint("TOPLEFT", header, "TOPLEFT", 230, 0)
  addBtn:SetText(L.ADD)
  addBtn:SetScript("OnClick", function() UI.OpenAddDialog() end)
  UI.addButton = addBtn
end

function UI.CreateScroll(panel)
  local scroll = CreateFrame("ScrollFrame", "RealIDScroll", panel, "UIPanelScrollFrameTemplate")
  scroll:SetSize(302, 222)
  scroll:SetPoint("TOPLEFT", panel, "TOPLEFT", 0, -24)
  scroll:SetVerticalScroll(0)
  scroll:SetHorizontalScroll(0)
  if scroll.EnableMouseWheel then scroll:EnableMouseWheel(true) end
  local hasWheel = scroll.GetScript and scroll:GetScript("OnMouseWheel") ~= nil
  if not hasWheel then
    scroll:SetScript("OnMouseWheel", function(self, delta)
      local cur = self:GetVerticalScroll() or 0
      local maxScroll = 0
      if self.GetVerticalScrollRange then maxScroll = self:GetVerticalScrollRange() or 0 end
      cur = cur - (delta or 0) * 44
      if cur < 0 then cur = 0 end
      if cur > maxScroll then cur = maxScroll end
      self:SetVerticalScroll(cur)
    end)
  end
  UI.scroll = scroll
  local child = CreateFrame("Frame", nil, scroll)
  child:SetSize(286, 222)
  child:SetPoint("TOPLEFT", scroll, "TOPLEFT", 0, 0)
  scroll:SetScrollChild(child)
  UI.scrollChild = child
  local invitesTitle = child:CreateFontString(nil, "OVERLAY", "GameFontNormal")
  invitesTitle:SetPoint("TOPLEFT", child, "TOPLEFT", 4, 0)
  invitesTitle:SetTextColor(C.GOLD[1], C.GOLD[2], C.GOLD[3])
  invitesTitle:Hide()
  UI.invitesTitle = invitesTitle
  local loading = scroll:CreateFontString(nil, "OVERLAY", "FriendsFont_Small")
  loading:SetPoint("CENTER", scroll, "CENTER", 0, 0)
  loading:SetText(L.LOADING)
  loading:SetTextColor(C.FAINT[1], C.FAINT[2], C.FAINT[3])
  loading:Hide()
  UI.loadingFS = loading
  local empty = CreateFrame("Frame", nil, panel)
  empty:SetSize(302, 140)
  empty:SetPoint("TOP", scroll, "TOP", 0, -44)
  empty:Hide()
  UI.emptyFrame = empty
  local et = empty:CreateFontString(nil, "OVERLAY", "FriendsFont_Normal")
  et:SetPoint("TOP", empty, "TOP", 0, 0)
  et:SetText(L.EMPTY_TITLE)
  et:SetTextColor(1, 1, 1)
  local eh = empty:CreateFontString(nil, "OVERLAY", "FriendsFont_Small")
  eh:SetPoint("TOP", et, "BOTTOM", 0, -6)
  eh:SetText(L.EMPTY_HINT)
  eh:SetTextColor(C.SECONDARY[1], C.SECONDARY[2], C.SECONDARY[3])
  local eb = CreateFrame("Button", "RealIDEmptyAddButton", empty, "UIPanelButtonTemplate2")
  eb:SetSize(120, 22)
  eb:SetPoint("TOP", eh, "BOTTOM", 0, -6)
  eb:SetText(L.EMPTY_BTN)
  eb:SetScript("OnClick", function() UI.OpenAddDialog() end)
  UI.emptyAddButton = eb
end

function UI.CreateFooter(panel)
  local footer = CreateFrame("Frame", "RealIDFooter", panel)
  footer:SetSize(302, 48)
  footer:SetPoint("TOPLEFT", panel, "TOPLEFT", 0, -250)
  UI.footer = footer
  local hint = footer:CreateFontString(nil, "OVERLAY", "FriendsFont_Small")
  hint:SetPoint("TOPLEFT", footer, "TOPLEFT", 0, -2)
  hint:SetText(L.FOOTER_HINT)
  hint:SetTextColor(C.FAINT[1], C.FAINT[2], C.FAINT[3])
  UI.footerHint = hint
  local actions = CreateFrame("Frame", nil, footer)
  actions:SetAllPoints(footer)
  actions:Hide()
  UI.actions = actions
  local name = actions:CreateFontString(nil, "OVERLAY", "FriendsFont_Normal")
  name:SetPoint("TOPLEFT", actions, "TOPLEFT", 0, 0)
  name:SetJustifyH("LEFT")
  UI.actionName = name
  local wb = CreateFrame("Button", "RealIDWhisperButton", actions, "UIPanelButtonTemplate2")
  wb:SetSize(44, 20)
  wb:SetPoint("TOPLEFT", actions, "TOPLEFT", 158, 0)
  wb:SetText(L.ACT_WHISPER)
  wb:SetScript("OnClick", function() if UI.selectedId then UI.OpenCompose(UI.selectedId) end end)
  local nb = CreateFrame("Button", "RealIDNoteButton", actions, "UIPanelButtonTemplate2")
  nb:SetSize(44, 20)
  nb:SetPoint("TOPLEFT", actions, "TOPLEFT", 206, 0)
  nb:SetText(L.ACT_NOTE)
  nb:SetScript("OnClick", function() if UI.selectedId then UI.OpenNoteDialog(UI.selectedId) end end)
  local db = CreateFrame("Button", "RealIDDeleteButton", actions, "UIPanelButtonTemplate2")
  db:SetSize(44, 20)
  db:SetPoint("TOPLEFT", actions, "TOPLEFT", 254, 0)
  db:SetText(L.ACT_DELETE)
  db:SetScript("OnClick", function() if UI.selectedId then UI.OpenRemovePopup(UI.selectedId) end end)
  UI.actionButtons = { wb, nb, db }
  local compose = CreateFrame("Frame", nil, footer)
  compose:SetAllPoints(footer)
  compose:Hide()
  UI.compose = compose
  local title = compose:CreateFontString(nil, "OVERLAY", "FriendsFont_Small")
  title:SetPoint("TOPLEFT", compose, "TOPLEFT", 0, 0)
  title:SetTextColor(1, 1, 1)
  UI.composeTitle = title
  local counter = compose:CreateFontString(nil, "OVERLAY", "FriendsFont_Small")
  counter:SetPoint("TOPRIGHT", compose, "TOPRIGHT", 0, 0)
  counter:SetJustifyH("RIGHT")
  counter:SetTextColor(C.FAINT[1], C.FAINT[2], C.FAINT[3])
  UI.composeCounter = counter
  local edit = CreateFrame("EditBox", "RealIDComposeEditBox", compose, "InputBoxTemplate")
  edit:SetSize(210, 20)
  edit:SetPoint("TOPLEFT", compose, "TOPLEFT", 0, -18)
  edit:SetAutoFocus(false)
  edit:SetTextInsets(6, 6, 0, 0)
  edit:SetScript("OnTextChanged", function(self) UI.OnComposeTextChanged(self) end)
  edit:SetScript("OnEnterPressed", function() UI.ComposeSubmit() end)
  edit:SetScript("OnEscapePressed", function() UI.CloseCompose() end)
  edit:SetScript("OnEditFocusGained", function(self) self._focused = true; UI.UpdatePlaceholder(self) end)
  edit:SetScript("OnEditFocusLost", function(self) self._focused = false; UI.UpdatePlaceholder(self) end)
  UI.composeEdit = edit
  local ph = edit:CreateFontString(nil, "OVERLAY", "FriendsFont_Small")
  ph:SetPoint("LEFT", edit, "LEFT", 8, 0)
  ph:SetText(L.COMPOSE_HINT)
  ph:SetTextColor(C.FAINT[1], C.FAINT[2], C.FAINT[3])
  UI.composePlaceholder = ph
  edit.placeholder = ph
  local send = CreateFrame("Button", "RealIDComposeSendButton", compose, "UIPanelButtonTemplate2")
  send:SetSize(48, 20)
  send:SetPoint("TOPLEFT", compose, "TOPLEFT", 214, -18)
  send:SetText(L.SEND)
  send:SetScript("OnClick", function() UI.ComposeSubmit() end)
  send:Disable()
  UI.composeSend = send
  local close = CreateFrame("Button", "RealIDComposeCloseButton", compose, "UIPanelButtonTemplate2")
  close:SetSize(36, 20)
  close:SetPoint("TOPLEFT", compose, "TOPLEFT", 266, -18)
  close:SetText(L.CLOSE)
  close:SetScript("OnClick", function() UI.CloseCompose() end)
  UI.composeClose = close
  UI.composeCounter:SetFormattedText(L.COUNTER_255, 0)
end

-- ---------- rows ----------

local function updateRowHighlight(row)
  local selected = UI.selectedId ~= nil and row.presenceId ~= nil and UI.selectedId == row.presenceId
  local alpha = 0
  if not row.pending then
    if row.pressed then
      alpha = 1.0
    elseif row.hovered then
      alpha = selected and 0.75 or 0.45
    elseif selected then
      alpha = 0.55
    end
  end
  row.highlight:SetAlpha(alpha)
  if selected and not row.pending then row.stripe:Show() else row.stripe:Hide() end
end
UI.UpdateRowHighlight = updateRowHighlight

function UI.AddFriendTooltipLines(tip, f)
  tip:ClearLines()
  tip:AddLine(UI.Escape(f.displayName or ""), 1, 1, 1, true)
  local note = tostring(f.note or "")
  if note ~= "" then
    tip:AddLine(UI.Escape(note), C.SECONDARY[1], C.SECONDARY[2], C.SECONDARY[3], true)
  end
  if f.online == true then
    local cn = tostring(f.charName or "")
    if cn ~= "" then tip:AddLine(UI.Escape(cn), 1, 1, 1, true) end
    local line2 = string.format(L.LEVEL, tonumber(f.level) or 0) .. " " .. UI.RaceName(f.raceId) .. " " .. UI.ClassName(f.classId)
    tip:AddLine(UI.Escape(line2), 1, 1, 1, true)
    tip:AddLine(UI.Escape(UI.ZoneName(f.zoneId)), 1, 1, 1, true)
    local tc = UI.TeamColor(f.team)
    tip:AddLine(UI.Escape(UI.TeamName(f.team)), tc[1], tc[2], tc[3], true)
  end
end

function UI.ShowFriendTooltip(row)
  local f = row.friend
  if not f or not GameTooltip then return end
  GameTooltip:SetOwner(row, "ANCHOR_RIGHT")
  UI.AddFriendTooltipLines(GameTooltip, f)
  GameTooltip:Show()
end

function UI.CreateFriendRow()
  UI.rowSeq = (UI.rowSeq or 0) + 1
  local row = CreateFrame("Button", "RealIDFriendRow" .. UI.rowSeq, UI.scrollChild)
  row:SetSize(286, 44)
  row:RegisterForClicks("LeftButtonUp")
  local bg = row:CreateTexture(nil, "BACKGROUND")
  bg:SetTexture("Interface\\Buttons\\WHITE8X8")
  bg:SetAllPoints(row)
  bg:SetVertexColor(C.ROW_BG[1], C.ROW_BG[2], C.ROW_BG[3], C.ROW_BG[4])
  row.bg = bg
  local hl = row:CreateTexture(nil, "BORDER")
  hl:SetTexture("Interface\\QuestLog\\UI-QuestLogTitleHighlight")
  hl:SetBlendMode("ADD")
  hl:SetAllPoints(row)
  hl:SetVertexColor(C.HIGHLIGHT[1], C.HIGHLIGHT[2], C.HIGHLIGHT[3])
  hl:SetAlpha(0)
  row.highlight = hl
  local stripe = row:CreateTexture(nil, "OVERLAY")
  stripe:SetTexture("Interface\\Buttons\\WHITE8X8")
  stripe:SetSize(2, 44)
  stripe:SetPoint("TOPLEFT", row, "TOPLEFT", 0, 0)
  stripe:SetVertexColor(C.BNET[1], C.BNET[2], C.BNET[3])
  stripe:Hide()
  row.stripe = stripe
  local name = row:CreateFontString(nil, "ARTWORK", "FriendsFont_Normal")
  name:SetPoint("TOPLEFT", row, "TOPLEFT", 8, -3)
  name:SetJustifyH("LEFT")
  row.nameFS = name
  local marker = row:CreateFontString(nil, "ARTWORK", "FriendsFont_Small")
  marker:SetPoint("TOPRIGHT", row, "TOPRIGHT", -6, -4)
  marker:SetJustifyH("RIGHT")
  row.markerFS = marker
  local role = row:CreateFontString(nil, "ARTWORK", "FriendsFont_Small")
  role:SetPoint("TOPLEFT", row, "TOPLEFT", 8, -17)
  role:SetJustifyH("LEFT")
  row.roleFS = role
  local team = row:CreateFontString(nil, "ARTWORK", "FriendsFont_Small")
  team:SetPoint("LEFT", role, "RIGHT", 0, 0)
  team:SetJustifyH("LEFT")
  row.teamFS = team
  local note = row:CreateFontString(nil, "ARTWORK", "FriendsFont_Small")
  note:SetPoint("TOPLEFT", row, "TOPLEFT", 8, -30)
  note:SetJustifyH("LEFT")
  row.noteFS = note
  row:SetScript("OnEnter", function(self)
    self.hovered = true
    updateRowHighlight(self)
    UI.ShowFriendTooltip(self)
  end)
  row:SetScript("OnLeave", function(self)
    self.hovered = false
    self.pressed = false
    updateRowHighlight(self)
    if GameTooltip then GameTooltip:Hide() end
  end)
  row:SetScript("OnMouseDown", function(self, button)
    if button == "LeftButton" and not self.pending then
      self.pressed = true
      updateRowHighlight(self)
    end
  end)
  row:SetScript("OnMouseUp", function(self)
    if self.pressed then
      self.pressed = false
      updateRowHighlight(self)
    end
  end)
  row:SetScript("OnClick", function(self, button)
    if button ~= "LeftButton" or self.pending or not self.presenceId then return end
    UI.SelectFriend(self.presenceId)
  end)
  row:SetScript("OnHide", function(self) self.hovered = false; self.pressed = false end)
  row.pending = false
  return row
end

function UI.ReleaseFriendRow(row)
  row.presenceId = nil
  row.friend = nil
  row.pending = false
  row.hovered = false
  row.pressed = false
  row:Hide()
  row:ClearAllPoints()
end

function UI.UpdateRow(row, f, pending)
  local online = f.online == true
  UI.FitText(row.nameFS, f.displayName or "", 196)
  if online then
    local tc = UI.TeamColor(f.team)
    row.nameFS:SetTextColor(tc[1], tc[2], tc[3])
  else
    row.nameFS:SetTextColor(C.OFFLINE[1], C.OFFLINE[2], C.OFFLINE[3])
  end
  local marker = ""
  local mr, mg, mb = C.SECONDARY[1], C.SECONDARY[2], C.SECONDARY[3]
  if pending then
    marker = L.DELETING
  elseif online then
    local afk = f.afk == true
    local dnd = f.dnd == true
    if afk and dnd then marker = L.BOTH elseif afk then marker = L.AFK elseif dnd then marker = L.DND end
    if marker ~= "" then mr, mg, mb = C.AMBER[1], C.AMBER[2], C.AMBER[3] end
  end
  row.markerFS:SetText(marker)
  row.markerFS:SetTextColor(mr, mg, mb)
  if online then
    row.roleFS:Show()
    row.teamFS:Show()
    row.roleFS:SetTextColor(C.SECONDARY[1], C.SECONDARY[2], C.SECONDARY[3])
    local tc = UI.TeamColor(f.team)
    row.teamFS:SetTextColor(tc[1], tc[2], tc[3])
    local parts = {}
    local cn = tostring(f.charName or "")
    if cn ~= "" then parts[#parts + 1] = cn end
    parts[#parts + 1] = string.format(L.LEVEL, tonumber(f.level) or 0)
    parts[#parts + 1] = UI.RaceName(f.raceId) .. UI.ClassName(f.classId)
    parts[#parts + 1] = UI.ZoneName(f.zoneId)
    local rawRole = table.concat(parts, " · ") .. " · "
    row.teamFS:SetText(UI.TeamName(f.team))
    local teamWidth = row.teamFS:GetStringWidth() or 0
    local avail = 270 - teamWidth
    if avail < 40 then avail = 40 end
    UI.FitText(row.roleFS, rawRole, avail)
  else
    row.roleFS:Hide()
    row.teamFS:Hide()
  end
  local rawNote = tostring(f.note or "")
  if rawNote ~= "" then
    row.noteFS:Show()
    row.noteFS:SetTextColor(C.FAINT[1], C.FAINT[2], C.FAINT[3])
    UI.FitText(row.noteFS, L.NOTE_PREFIX:format(rawNote), 270)
  else
    row.noteFS:Hide()
    row.noteFS:SetText("")
  end
end

-- ---------- invite cards ----------

function UI.ShowInviteTooltip(card)
  local inv = card.invite
  if not inv or not GameTooltip then return end
  GameTooltip:SetOwner(card, "ANCHOR_RIGHT")
  GameTooltip:ClearLines()
  GameTooltip:AddLine(UI.Escape(inv.displayName or ""), 1, 1, 1, true)
  local note = tostring(inv.note or "")
  if note ~= "" then
    GameTooltip:AddLine(UI.Escape(note), C.SECONDARY[1], C.SECONDARY[2], C.SECONDARY[3], true)
  end
  GameTooltip:Show()
end

function UI.CreateInviteCard()
  UI.cardSeq = (UI.cardSeq or 0) + 1
  local card = CreateFrame("Frame", "RealIDInviteCard" .. UI.cardSeq, UI.scrollChild)
  card:SetSize(286, 52)
  card:EnableMouse(true)
  local bg = card:CreateTexture(nil, "BACKGROUND")
  bg:SetTexture("Interface\\Buttons\\WHITE8X8")
  bg:SetAllPoints(card)
  bg:SetVertexColor(C.CARD_BG[1], C.CARD_BG[2], C.CARD_BG[3], C.CARD_BG[4])
  card.bg = bg
  local function newBorder()
    local t = card:CreateTexture(nil, "BORDER")
    t:SetTexture("Interface\\Buttons\\WHITE8X8")
    t:SetVertexColor(C.CARD_BORDER[1], C.CARD_BORDER[2], C.CARD_BORDER[3], C.CARD_BORDER[4])
    return t
  end
  local top = newBorder()
  top:SetPoint("TOPLEFT", card, "TOPLEFT", 0, 0)
  top:SetPoint("TOPRIGHT", card, "TOPRIGHT", 0, 0)
  top:SetHeight(1)
  local bottom = newBorder()
  bottom:SetPoint("BOTTOMLEFT", card, "BOTTOMLEFT", 0, 0)
  bottom:SetPoint("BOTTOMRIGHT", card, "BOTTOMRIGHT", 0, 0)
  bottom:SetHeight(1)
  local left = newBorder()
  left:SetPoint("TOPLEFT", card, "TOPLEFT", 0, 0)
  left:SetPoint("BOTTOMLEFT", card, "BOTTOMLEFT", 0, 0)
  left:SetWidth(1)
  local right = newBorder()
  right:SetPoint("TOPRIGHT", card, "TOPRIGHT", 0, 0)
  right:SetPoint("BOTTOMRIGHT", card, "BOTTOMRIGHT", 0, 0)
  right:SetWidth(1)
  local name = card:CreateFontString(nil, "ARTWORK", "FriendsFont_Normal")
  name:SetPoint("TOPLEFT", card, "TOPLEFT", 8, -6)
  name:SetJustifyH("LEFT")
  name:SetTextColor(1, 1, 1)
  card.nameFS = name
  local time = card:CreateFontString(nil, "ARTWORK", "FriendsFont_Small")
  time:SetPoint("TOPRIGHT", card, "TOPRIGHT", -60, -7)
  time:SetJustifyH("RIGHT")
  time:SetTextColor(C.SECONDARY[1], C.SECONDARY[2], C.SECONDARY[3])
  card.timeFS = time
  local note = card:CreateFontString(nil, "ARTWORK", "FriendsFont_Small")
  note:SetPoint("TOPLEFT", card, "TOPLEFT", 8, -24)
  note:SetWidth(218)
  note:SetJustifyH("LEFT")
  note:SetTextColor(C.SECONDARY[1], C.SECONDARY[2], C.SECONDARY[3])
  note:Hide()
  card.noteFS = note
  local result = card:CreateFontString(nil, "ARTWORK", "FriendsFont_Small")
  result:SetPoint("TOPLEFT", card, "TOPLEFT", 8, -24)
  result:SetWidth(218)
  result:SetJustifyH("LEFT")
  result:Hide()
  card.resultFS = result
  local accept = CreateFrame("Button", nil, card, "UIPanelButtonTemplate2")
  accept:SetSize(44, 20)
  accept:SetPoint("TOPLEFT", card, "TOPLEFT", 234, -6)
  accept:SetText(L.ACCEPT)
  accept:SetScript("OnClick", function()
    if card.inviteId and not card.pending then UI.OnInviteClick(card.inviteId, true) end
  end)
  card.acceptBtn = accept
  local decline = CreateFrame("Button", nil, card, "UIPanelButtonTemplate2")
  decline:SetSize(44, 20)
  decline:SetPoint("TOPLEFT", card, "TOPLEFT", 234, -28)
  decline:SetText(L.DECLINE)
  decline:SetScript("OnClick", function()
    if card.inviteId and not card.pending then UI.OnInviteClick(card.inviteId, false) end
  end)
  card.declineBtn = decline
  card:SetScript("OnEnter", function(self) UI.ShowInviteTooltip(self) end)
  card:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
  card.pending = false
  return card
end

function UI.RenderInviteCard(card, inv, st, pending)
  card.invite = inv
  card.inviteId = tonumber(inv.inviteId) or 0
  card.pending = pending and true or false
  UI.FitText(card.nameFS, inv.displayName or "", 126)
  card.timeFS:SetText(UI.FormatTime(inv.sentTime))
  local rawNote = tostring(inv.note or "")
  local hasNote = rawNote ~= ""
  local noteH = 0
  if hasNote then
    card.noteFS:SetWidth(218)
    card.noteFS:SetHeight(0)
    card.noteFS:SetText(UI.Escape(rawNote))
    noteH = card.noteFS:GetHeight() or 0
    if noteH <= 0 then noteH = 11 end
    card.noteFS:Show()
  else
    card.noteFS:SetText("")
    card.noteFS:Hide()
  end
  local resultText
  local isError = false
  if pending then
    resultText = L.PROCESSING
  else
    local code = UI.inviteResults[card.inviteId]
    if code ~= nil then resultText = UI.RESULTS[code] or ""; isError = true end
  end
  local hasResult = resultText ~= nil and resultText ~= ""
  if hasResult then
    local resultY = 24 + (hasNote and (noteH + 2) or 0)
    card.resultFS:SetPoint("TOPLEFT", card, "TOPLEFT", 8, -resultY)
    card.resultFS:SetText(resultText)
    if isError then
      card.resultFS:SetTextColor(C.ERROR[1], C.ERROR[2], C.ERROR[3])
    else
      card.resultFS:SetTextColor(C.FAINT[1], C.FAINT[2], C.FAINT[3])
    end
    card.resultFS:Show()
  else
    card.resultFS:SetText("")
    card.resultFS:Hide()
  end
  local height = 6 + 16
  if hasNote then height = height + 2 + noteH end
  if hasResult then height = height + 2 + 14 end
  height = height + 6
  if height < 52 then height = 52 end
  card:SetSize(286, height)
  if card.pending then
    card.acceptBtn:Disable()
    card.declineBtn:Disable()
  else
    card.acceptBtn:Enable()
    card.declineBtn:Enable()
  end
  return height
end

-- ---------- header/list/footer rendering ----------

function UI.RenderHeader(st)
  local n = 0
  if type(st.friends) == "table" then n = #st.friends end
  UI.headerCount:SetFormattedText(L.COUNT, n)
end

function UI.RenderList(st)
  local scroll = UI.scroll
  local child = UI.scrollChild
  local friends = st.friends or {}
  local invites = st.invites or {}
  local y = 0
  local inviteSeen = {}
  if #invites > 0 then
    UI.invitesTitle:Show()
    UI.invitesTitle:SetFormattedText(L.INVITES, #invites)
    UI.invitesTitle:ClearAllPoints()
    UI.invitesTitle:SetPoint("TOPLEFT", child, "TOPLEFT", 4, 0)
    y = 20
    for i = 1, #invites do
      local inv = invites[i]
      local id = tonumber(inv.inviteId) or 0
      inviteSeen[id] = true
      local card = UI.cardById[id]
      if not card then
        card = UI.cardPool[#UI.cardPool]
        if card then table.remove(UI.cardPool) else card = UI.CreateInviteCard() end
        UI.cardById[id] = card
      end
      local pending = (st.pending and st.pending.respond and st.pending.respond[id]) and true or false
      local h = UI.RenderInviteCard(card, inv, st, pending)
      card:ClearAllPoints()
      card:SetPoint("TOPLEFT", child, "TOPLEFT", 0, -y)
      card:Show()
      y = y + h + 4
    end
  else
    UI.invitesTitle:Hide()
  end
  for id, card in pairs(UI.cardById) do
    if not inviteSeen[id] then
      card:Hide()
      card.invite = nil
      card.inviteId = nil
      card.pending = false
      UI.cardById[id] = nil
      table.insert(UI.cardPool, card)
    end
  end
  for id in pairs(UI.inviteResults) do
    if not inviteSeen[id] then UI.inviteResults[id] = nil end
  end
  local rowSeen = {}
  for i = 1, #friends do
    local f = friends[i]
    local id = tonumber(f.presenceId) or 0
    rowSeen[id] = true
    local row = UI.rowById[id]
    if not row then
      row = UI.rowPool[#UI.rowPool]
      if row then table.remove(UI.rowPool) else row = UI.CreateFriendRow() end
      UI.rowById[id] = row
    end
    row.presenceId = id
    row.friend = f
    local pending = (st.pending and st.pending.remove and st.pending.remove[id]) and true or false
    if pending then
      row.hovered = false
      row.pressed = false
    end
    row.pending = pending and true or false
    row:SetAlpha(row.pending and 0.5 or 1)
    row:ClearAllPoints()
    row:SetPoint("TOPLEFT", child, "TOPLEFT", 0, -y)
    UI.UpdateRow(row, f, row.pending)
    updateRowHighlight(row)
    row:Show()
    y = y + 44
  end
  for id, row in pairs(UI.rowById) do
    if not rowSeen[id] then
      UI.ReleaseFriendRow(row)
      UI.rowById[id] = nil
      table.insert(UI.rowPool, row)
    end
  end
  local contentH = y
  if contentH < 222 then contentH = 222 end
  child:SetSize(286, contentH)
  if scroll.UpdateScrollChildRect then pcall(scroll.UpdateScrollChildRect, scroll) end
  if scroll.GetVerticalScrollRange then
    local ok, range = pcall(scroll.GetVerticalScrollRange, scroll)
    if ok and type(range) == "number" then
      local cur = scroll:GetVerticalScroll() or 0
      if cur > range then scroll:SetVerticalScroll(range) end
    end
  end
  local hasAny = (#friends > 0) or (#invites > 0)
  if st.listLoaded == true then UI.loadingFS:Hide() else UI.loadingFS:Show() end
  if st.listLoaded == true and not hasAny then UI.emptyFrame:Show() else UI.emptyFrame:Hide() end
end

function UI.ValidateSelection(st)
  if UI.selectedId and not UI.GetFriend(st, UI.selectedId) then
    UI.selectedId = nil
    if UI.composeId then UI.CloseComposeInternal() end
  end
  if UI.composeId and not UI.GetFriend(st, UI.composeId) then
    UI.CloseComposeInternal()
  end
end

function UI.RenderFooter(st)
  local composeFriend = UI.composeId and UI.GetFriend(st, UI.composeId) or nil
  local friend = UI.selectedId and UI.GetFriend(st, UI.selectedId) or nil
  if UI.composeId and composeFriend then
    UI.footerHint:Hide()
    UI.actions:Hide()
    UI.compose:Show()
    UI.FitText(UI.composeTitle, L.COMPOSE_TITLE:format(composeFriend.displayName or ""), 200)
    UI.UpdateComposeCounter()
    UI.UpdatePlaceholder(UI.composeEdit)
  elseif friend then
    UI.footerHint:Hide()
    UI.compose:Hide()
    UI.actions:Show()
    UI.FitText(UI.actionName, friend.displayName or "", 150)
    if friend.online == true then
      local tc = UI.TeamColor(friend.team)
      UI.actionName:SetTextColor(tc[1], tc[2], tc[3])
    else
      UI.actionName:SetTextColor(C.OFFLINE[1], C.OFFLINE[2], C.OFFLINE[3])
    end
  else
    UI.actions:Hide()
    UI.compose:Hide()
    UI.footerHint:Show()
  end
end

function UI.Render(st)
  if not UI.initialized or not st then return end
  if not UI.IsActiveState(st) then return end
  UI.ValidateSelection(st)
  if UI.tab then UI.tab:Show() end
  UI.RepositionTab()
  UI.RenderHeader(st)
  UI.RenderList(st)
  UI.RenderFooter(st)
  if st.listLoaded == true and not UI.lastListLoaded then
    if UI.scroll then UI.scroll:SetVerticalScroll(0) end
  end
  UI.lastListLoaded = (st.listLoaded == true)
  if UI.RenderDialogs then UI.RenderDialogs(st) end
end

function UI.Redraw()
  if UI.S then UI.Render(UI.S) end
end

-- ---------- selection / compose / invite actions ----------

function UI.SelectFriend(presenceId)
  local id = tonumber(presenceId)
  if not id or not UI.S then return end
  if not UI.GetFriend(UI.S, id) then return end
  if UI.selectedId == id then return end
  if UI.composeId then UI.CloseComposeInternal() end
  UI.selectedId = id
  UI.Redraw()
end

function UI.SelectFriendByIndex(index)
  local st = UI.S
  if not st or type(st.friends) ~= "table" then return nil end
  local f = st.friends[tonumber(index) or 0]
  if not f then return nil end
  UI.SelectFriend(f.presenceId)
  return tonumber(f.presenceId)
end

function UI.ClearSelection()
  UI.selectedId = nil
  if UI.composeId then UI.CloseComposeInternal() end
end

function UI.UpdateComposeCounter()
  local edit = UI.composeEdit
  if not edit then return end
  local text = edit:GetText() or ""
  UI.composeCounter:SetFormattedText(L.COUNTER_255, UI.Count(text))
  if text == "" then UI.composeSend:Disable() else UI.composeSend:Enable() end
end

function UI.OnComposeTextChanged(edit)
  if edit._setting then return end
  local text = edit:GetText() or ""
  local limited = UI.Limit(text, 255)
  if limited ~= text then
    UI.SetEditText(edit, limited)
    text = limited
  end
  UI.UpdateComposeCounter()
  UI.UpdatePlaceholder(edit)
end

function UI.OpenCompose(presenceId)
  local id = tonumber(presenceId)
  if not id or not UI.S then return end
  if not UI.GetFriend(UI.S, id) then return end
  if UI.addDialog and UI.addDialog.frame:IsShown() and UI.addDialog.pendingShown then return end
  UI.CloseAllDialogs()
  UI.composeId = id
  UI.selectedId = id
  UI.SetEditText(UI.composeEdit, "")
  UI.composeEdit._focused = false
  UI.UpdateComposeCounter()
  UI.UpdatePlaceholder(UI.composeEdit)
  if UI.composeEscape then UI.composeEscape:Show() end
  UI.Redraw()
  pcall(UI.composeEdit.SetFocus, UI.composeEdit)
end

function UI.CloseComposeInternal()
  UI.composeId = nil
  if UI.composeEscape and UI.composeEscape:IsShown() then
    UI._suppressEscapeHide = true
    UI.composeEscape:Hide()
    UI._suppressEscapeHide = false
  end
  if UI.composeEdit then
    pcall(UI.composeEdit.ClearFocus, UI.composeEdit)
    UI.composeEdit._focused = false
    UI.SetEditText(UI.composeEdit, "")
    UI.UpdateComposeCounter()
    UI.UpdatePlaceholder(UI.composeEdit)
  end
  if UI.compose then UI.compose:Hide() end
end

function UI.CloseCompose()
  UI.CloseComposeInternal()
  UI.Redraw()
end

function UI.ComposeSubmit()
  if not UI.composeId or not UI.IsActive() then return end
  local f = UI.GetFriend(UI.S, UI.composeId)
  if not f then UI.CloseCompose(); return end
  local edit = UI.composeEdit
  local text = edit:GetText() or ""
  if text == "" then return end
  local limited = UI.Limit(text, 255)
  if limited == "" then return end
  local ok, sent = pcall(CoARealID.Whisper, UI.composeId, limited)
  if ok and sent then
    UI.SetEditText(edit, "")
    UI.UpdateComposeCounter()
    UI.UpdatePlaceholder(edit)
    pcall(edit.SetFocus, edit)
    UI.Redraw()
  else
    UI.Refresh()
  end
end

function UI.OnInviteClick(inviteId, accept)
  if not UI.S then return end
  local id = tonumber(inviteId)
  if not id or not UI.GetInvite(UI.S, id) then return end
  local pending = UI.S.pending and UI.S.pending.respond and UI.S.pending.respond[id]
  if pending then return end
  UI.inviteResults[id] = nil
  local fn = accept and CoARealID.AcceptInvite or CoARealID.DeclineInvite
  if type(fn) == "function" then pcall(fn, id) end
  UI.Refresh()
end

-- kind 2 results land on the invite card; the invite row must still be present.
function UI.OnRespondResult(result)
  local id = tonumber(result.targetId) or 0
  local code = tonumber(result.code) or 0
  if UI.S and UI.GetInvite(UI.S, id) then UI.inviteResults[id] = code end
end

-- ---------- frame wiring / visibility ----------

function UI.CreatePanel()
  local parent = FriendsFrame
  if not parent then return false end
  local header = _G.FriendsTabHeader
  if not header then
    local kids = { parent:GetChildren() }
    for i = 1, #kids do
      local n = kids[i]:GetName()
      if n and string.find(n, "TabHeader", 1, true) then header = kids[i]; break end
    end
  end
  UI.header = header
  -- Stock owns Tab1..TabN; a guessed id would overwrite one of them, so append after the highest that exists.
  local stockTabs = 0
  local headerName = header and header:GetName()
  if headerName then
    for i = 1, 10 do
      if _G[headerName .. "Tab" .. i] then stockTabs = i end
    end
  end
  UI.tabId = stockTabs + 1
  local tab = CreateFrame("Button", "RealIDTab", header or parent, "TabButtonTemplate")
  UI.tab = tab
  tab:SetID(UI.tabId)
  tab:SetText(L.TAB)
  if PanelTemplates_TabResize then PanelTemplates_TabResize(tab, 0) end
  local hl = _G["RealIDTabHighlightTexture"]
  if hl and tab.GetTextWidth then
    local ok, w = pcall(tab.GetTextWidth, tab)
    if ok and type(w) == "number" then hl:SetWidth(w + 31) end
  end
  if header then
    local hn = header:GetName()
    if hn then _G[hn .. "Tab" .. UI.tabId] = tab end
    if PanelTemplates_SetNumTabs then PanelTemplates_SetNumTabs(header, UI.tabId) end
    tab:SetPoint("LEFT", _G.FriendsTabHeaderTab1 or header, "RIGHT", 0, 0)
  else
    tab:SetPoint("TOPLEFT", parent, "TOPLEFT", 30, -64)
  end
  tab:SetScript("OnClick", function() UI.OnTabClick() end)
  tab:Hide()
  local panel = CreateFrame("Frame", "RealIDPanel", parent)
  panel:SetSize(302, 307)
  panel:SetPoint("TOPLEFT", parent, "TOPLEFT", 21, -100)
  panel:Hide()
  UI.panel = panel
  UI.CreateHeader(panel)
  UI.CreateScroll(panel)
  UI.CreateFooter(panel)
  UI.CreateComposeEscape()
  parent:HookScript("OnHide", function() UI.OnFriendsFrameHide() end)
  return true
end

function UI.RepositionTab()
  if not UI.tab then return end
  if UI.header then
    local hn = UI.header:GetName()
    if not hn then return end
    local anchor
    for i = (UI.tabId or 1) - 1, 1, -1 do
      local t = _G[hn .. "Tab" .. i]
      if t and t:IsShown() then anchor = t; break end
    end
    if anchor then
      UI.tab:ClearAllPoints()
      UI.tab:SetPoint("LEFT", anchor, "RIGHT", 0, 0)
    end
  end
end

function UI.IsRealIDShown()
  if not UI.IsActiveState(UI.S) then return false end
  if not FriendsFrame or FriendsFrame.selectedTab ~= 1 then return false end
  if UI.header then return UI.header.selectedTab == UI.tabId end
  return UI.standaloneSelected == true
end

function UI.ShowRealIDView()
  if not UI.initialized then return end
  if not UI.IsRealIDShown() then return end
  if UI.header then UI.header:Show() end
  if type(FRIENDSFRAME_SUBFRAMES) == "table" then
    for i = 1, #FRIENDSFRAME_SUBFRAMES do
      local f = _G[FRIENDSFRAME_SUBFRAMES[i]]
      if f then f:Hide() end
    end
  end
  if FriendsFrameTitleText then FriendsFrameTitleText:SetText(L.TITLE) end
  if FriendsFrameTopLeft then FriendsFrameTopLeft:SetTexture("Interface\\FriendsFrame\\UI-FriendsFrame-TopLeft-bnet") end
  if FriendsFrameTopRight then FriendsFrameTopRight:SetTexture("Interface\\FriendsFrame\\UI-FriendsFrame-TopRight-bnet") end
  if FriendsFrameBottomLeft then FriendsFrameBottomLeft:SetTexture("Interface\\FriendsFrame\\UI-FriendsFrameMute-BotLeft-bnet") end
  if FriendsFrameBottomRight then FriendsFrameBottomRight:SetTexture("Interface\\FriendsFrame\\UI-FriendsFrameMute-BotRight-bnet") end
  UI.panel:Show()
  UI._viewShown = true
  UI.RepositionTab()
  UI.Redraw()
end

function UI.OnTabClick()
  if not UI.IsActive() then return end
  if UI.header then
    if PanelTemplates_Tab_OnClick then
      PanelTemplates_Tab_OnClick(UI.tab, UI.header)
    else
      UI.header.selectedTab = UI.tabId
      if PanelTemplates_UpdateTabs then PanelTemplates_UpdateTabs(UI.header) end
    end
  else
    UI.standaloneSelected = not UI.standaloneSelected
  end
  if _G.FriendsFrame_Update then _G.FriendsFrame_Update() end
  if PlaySound then pcall(PlaySound, "igMainMenuOptionCheckBoxOn") end
end

function UI.OnLeaveRealID()
  if not UI.initialized then return end
  UI._viewShown = false
  if UI.panel then UI.panel:Hide() end
  UI.CloseAllDialogs()
  UI.ClearSelection()
end

function UI.OnFriendsFrameHide()
  if not UI.initialized then return end
  UI._viewShown = false
  if UI.panel then UI.panel:Hide() end
  UI.CloseAllDialogs()
  UI.ClearSelection()
end

function UI.OnBecameActive(st)
  if not UI.initialized then return end
  UI.CloseAllDialogs()
  UI.selectedId = nil
  UI.CloseComposeInternal()
  UI.inviteResults = {}
  UI.lastListLoaded = nil
  if UI.scroll then UI.scroll:SetVerticalScroll(0) end
  if UI.tab then UI.tab:Show() end
  UI.RepositionTab()
end

function UI.OnDeactivate(st)
  if not UI.initialized then
    UI.isActiveFlag = false
    return
  end
  UI._viewShown = false
  if UI.panel then UI.panel:Hide() end
  if UI.header and UI.header.selectedTab == UI.tabId then
    if PanelTemplates_SetTab then
      PanelTemplates_SetTab(UI.header, 1)
    elseif PanelTemplates_UpdateTabs then
      UI.header.selectedTab = 1
      PanelTemplates_UpdateTabs(UI.header)
    else
      UI.header.selectedTab = 1
    end
    if FriendsFrame and FriendsFrame:IsShown() and _G.FriendsFrame_Update then _G.FriendsFrame_Update() end
  end
  UI.standaloneSelected = false
  UI.CloseAllDialogs()
  UI.selectedId = nil
  UI.CloseComposeInternal()
  UI.inviteResults = {}
  for id, row in pairs(UI.rowById) do
    UI.ReleaseFriendRow(row)
    UI.rowById[id] = nil
    table.insert(UI.rowPool, row)
  end
  for id, card in pairs(UI.cardById) do
    card:Hide()
    card.invite = nil
    card.inviteId = nil
    card.pending = false
    UI.cardById[id] = nil
    table.insert(UI.cardPool, card)
  end
  if UI.tab then UI.tab:Hide() end
  if UI.invitesTitle then UI.invitesTitle:Hide() end
  if UI.loadingFS then UI.loadingFS:Hide() end
  if UI.emptyFrame then UI.emptyFrame:Hide() end
  if UI.actions then UI.actions:Hide() end
  if UI.compose then UI.compose:Hide() end
  if UI.footerHint then UI.footerHint:Show() end
  if UI.scroll then UI.scroll:SetVerticalScroll(0) end
  UI.lastListLoaded = nil
  UI.isActiveFlag = false
  UI._viewShown = false
end

function UI.PatchFriendsFrame()
  UI._origFriendsUpdate = _G.FriendsFrame_Update
  if type(UI._origFriendsUpdate) ~= "function" then return end
  _G.FriendsFrame_Update = function(...)
    if UI.IsRealIDShown() then
      UI.ShowRealIDView()
      return
    end
    UI._origFriendsUpdate(...)
    if UI._viewShown then
      UI._viewShown = false
      if UI.panel then UI.panel:Hide() end
      UI.OnLeaveRealID()
    end
  end
end

function UI.Init()
  if UI.initialized then return end
  if not UI.CreatePanel() then return end
  UI.initialized = true
  UI.PatchFriendsFrame()
  if UI.CreateDialogs then UI.CreateDialogs() end
end
