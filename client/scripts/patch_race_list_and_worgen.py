"""Keep only the ported races in the staged CharacterCreate.lua, and tune the Worgen preview.

The pack's GlueXML lists every race its ChrRaces carries. Only the races this server provides
may be offered, so the race buttons are filtered by display name (the same names the Chinese
ChrRaces now carries, with the English ones as a fallback), the layout packs the remaining ones
and a hidden preselection is moved to the first usable race.

The Worgen preview is clipped because the race uses the tall Cataclysm Worgen model
(CreatureModelData height 18 against 12 for a human) while the creation camera frames a stock
body; the pack already has CHAR_CREATE_BIG_RACES for exactly this (Vrykul = 1.8), so Worgen is
added next to it.

Idempotent: the marker line stops a second run.
"""
import sys
from pathlib import Path

LUA = Path(r"D:\DSH-source\CoA-Client\.tmp-mpq-test\p1-stage\Interface\GlueXML\CharacterCreate.lua")

MARKER = b"-- CHAR_CREATE_PORTED_RACES_ONLY"

HEADER = b"""-- CoA server: only the races this server provides are offered; the rest stay hidden.
local COA_PORTED_RACE_NAMES = {
\t[%s] = true, [%s] = true, [%s] = true, [%s] = true,
\t[%s] = true, [%s] = true, [%s] = true, [%s] = true,
\t[%s] = true, [%s] = true, [%s] = true, [%s] = true,
\t[%s] = true, [%s] = true, [%s] = true, [%s] = true,
\t[%s] = true, [%s] = true, [%s] = true, [%s] = true,
\t[%s] = true, [%s] = true, [%s] = true, [%s] = true,
\t[%s] = true, [%s] = true, [%s] = true, [%s] = true,
\t[%s] = true, [%s] = true, [%s] = true, [%s] = true,
}

""" % tuple(
    b'"' + name.encode("utf-8") + b'"'
    for name in (
        "赞达拉巨魔", "狼人", "高等精灵", "熊猫人",
        "黑铁矮人", "玛格汉兽人", "虚空精灵", "光铸德莱尼",
        "夜之子", "至高岭牛头人", "机械侏儒", "土灵",
        "哈拉尼尔", "狐人", "暗堕者", "吉尔哥布林",
        "Zandalari Troll", "Worgen", "High Elf", "Pandaren",
        "Dark Iron Dwarf", "Mag'har Orc", "Void Elf", "Lightforged Draenei",
        "Nightborne", "Highmountain Tauren", "Mechagnome", "Earthen",
        "Haranir", "Vulpera", "Darkfallen", "Gilgoblin",
    )
)

LAYOUT = b"""function CharacterCreate_LayoutRaceButtons(numRaces)
\tlocal perColumn, columnWidth, rowHeight, scale = 10, 150, 45, 0.7
\tlocal count = { Alliance = 0, Horde = 0 }
\tfor i = 1, numRaces do
\t\tlocal button = _G["CharCreateRaceButton"..i]
\t\tif button and button.coaAllowed then
\t\t\tlocal faction = button.coaFaction or "Alliance"
\t\t\tlocal k = count[faction]
\t\t\tcount[faction] = k + 1
\t\t\tlocal column, row = math.floor(k / perColumn), k % perColumn
\t\t\tbutton:SetScale(scale)
\t\t\tbutton:ClearAllPoints()
\t\t\tif faction == "Alliance" then
\t\t\t\tbutton:SetPoint("TOPLEFT", CharCreateRaceButtonsFrame, "TOPLEFT", (28 + column * columnWidth) / scale, (-62 - row * rowHeight) / scale)
\t\t\telse
\t\t\t\tbutton:SetPoint("TOPRIGHT", CharCreateRaceButtonsFrame, "TOPRIGHT", (-28 - column * columnWidth) / scale, (-62 - row * rowHeight) / scale)
\t\t\tend
\t\t\tbutton:SetFaction(faction)
\t\t\tbutton:Show()
\t\tend
\tend
end
"""

ENUMERATE = b"""function CharacterCreateEnumerateRaces(...)
\tCharacterCreate.numRaces = select("#", ...)/3;
\tif ( CharacterCreate.numRaces > MAX_RACES ) then
\t\tmessage("Too many races!  Update MAX_RACES");
\t\treturn;
\tend
\tlocal button, gender;
\tlocal index = 1;
\tlocal selectedSex = GetSelectedSex();
\tif ( selectedSex == SEX_MALE ) then
\t\tgender = "MALE";
\telse
\t\tgender = "FEMALE";
\tend

\tfor i=1, select("#", ...), 3 do
\t\tlocal raceName, raceEnglishName, enabled = select(i, ...)
\t\tenabled = toboolean(enabled)
\t\traceEnglishName = raceEnglishName:upper()
\t\tbutton = _G["CharCreateRaceButton"..index]
\t\tlocal okFaction, _, buttonFaction = pcall(GetFactionForRace, index)
\t\tCharacterCreate_AliasExtraRacials(okFaction and buttonFaction or "Alliance")
\t\tbutton.coaAllowed = COA_PORTED_RACE_NAMES[raceName] and true or false
\t\tbutton.coaFaction = okFaction and buttonFaction or "Alliance"
\t\tif not button.coaAllowed then
\t\t\tbutton:Hide()
\t\tend

\t\tbutton:SetRace(raceName, raceEnglishName, gender, enabled)
\t\tindex = index + 1
\tend

\tfor i = CharacterCreate.numRaces + 1, MAX_RACES, 1 do
\t\t_G["CharCreateRaceButton"..i]:Hide()
\tend
\tlocal selected = _G["CharCreateRaceButton"..(CharacterCreate.selectedRace or 0)]
\tif not (selected and selected.coaAllowed) then
\t\tfor i = 1, CharacterCreate.numRaces do
\t\t\tlocal candidate = _G["CharCreateRaceButton"..i]
\t\t\tif candidate and candidate.coaAllowed and candidate:IsEnabled() then
\t\t\t\tSetCharacterRace(i)
\t\t\t\tbreak
\t\t\tend
\t\tend
\tend
\tCharacterCreate_LayoutRaceButtons(CharacterCreate.numRaces)
end
"""


def replace_block(data: bytes, start_marker: bytes, end_marker: bytes, replacement: bytes) -> bytes:
    start = data.find(start_marker)
    if start < 0:
        raise SystemExit(f"start marker not found: {start_marker[:40]!r}")
    end = data.find(end_marker, start)
    if end < 0:
        raise SystemExit(f"end marker not found after {start_marker[:40]!r}")
    return data[:start] + replacement + data[end:]


def main():
    data = LUA.read_bytes()
    if MARKER in data:
        print("already patched")
        return 0

    data = replace_block(data, b"function CharacterCreate_LayoutRaceButtons(numRaces)",
                         b"MAX_CLASSES_PER_RACE = 32;", HEADER + LAYOUT + b"\n")
    data = replace_block(data, b"function CharacterCreateEnumerateRaces(...)",
                         b"function CharacterCreate_ShowRegularClasses(self)", ENUMERATE + b"\n")
    old_big = b'CHAR_CREATE_BIG_RACES = { ["Vrykul"] = 1.8 }'
    if data.count(old_big) != 1:
        raise SystemExit(f"camera table anchor count {data.count(old_big)}")
    data = data.replace(old_big, b'CHAR_CREATE_BIG_RACES = { ["Vrykul"] = 1.8, ["Worgen"] = 1.5 }')
    data += MARKER + b"\n"
    LUA.write_bytes(data)

    check = LUA.read_bytes()
    for needle in (b"COA_PORTED_RACE_NAMES", b"button.coaAllowed", b'["Worgen"] = 1.5',
                   "狼人".encode("utf-8"), MARKER):
        if needle not in check:
            raise SystemExit(f"verification failed for {needle!r}")
    print(f"patched {LUA} ({len(check)} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
