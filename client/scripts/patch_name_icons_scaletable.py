"""Chinese-name icons, 地精 rename in the race whitelist, and a working char-select preview scale.

1. The icon table is keyed by the race *display* name; after the ChrRaces rename those names are
   Chinese, so every custom race fell back to the default round icon. Add the Chinese keys.
2. race 105 is renamed 地精 in the whitelist too.
3. The character-select preview is a ``<ModelFFX>``; ``SetModelScale`` is pcall'ed on it, and when
   the method is missing the model returned by ``GetModel`` is tried instead. The scale table is
   calibrated from the models' real heights (Human 1.25, Tauren 1.66 model units):
   Highmountain 3.29/2.54, Pandaren 2.52, Lightforged 2.20, Worgen 1.51/1.88.
"""
from pathlib import Path

CREATE = Path(r"D:\DSH-source\CoA-Client\.tmp-mpq-test\p1-stage\Interface\GlueXML\CharacterCreate.lua")
SELECT = Path(r"D:\DSH-source\CoA-Client\.tmp-mpq-test\p1-stage\Interface\GlueXML\CharacterSelect.lua")
MARKER = b"-- COA_ICONS_ZH_AND_SELECT_SCALE"
SELECT_START = b"-- COA_CHAR_SELECT_MODEL_SCALE"

CREATE_APPEND = """-- CoA: the custom races are renamed in ChrRaces (Chinese names), so the icon table needs the
-- displayed names as keys too; otherwise every custom race falls back to the default round icon.
if CHAR_CREATE_EXTRA_RACE_ICONS then
	CHAR_CREATE_EXTRA_RACE_ICONS["赞达拉巨魔"] = "Interface\\\\Icons\\\\CoA_Race_ZandalariTroll"
	CHAR_CREATE_EXTRA_RACE_ICONS["狼人"] = "Interface\\\\Icons\\\\CoA_Race_Worgen"
	CHAR_CREATE_EXTRA_RACE_ICONS["高等精灵"] = "Interface\\\\Icons\\\\CoA_Race_HighElf"
	CHAR_CREATE_EXTRA_RACE_ICONS["熊猫人"] = "Interface\\\\Icons\\\\CoA_Race_Pandaren"
	CHAR_CREATE_EXTRA_RACE_ICONS["黑铁矮人"] = "Interface\\\\Icons\\\\CoA_Race_DarkIronDwarf"
	CHAR_CREATE_EXTRA_RACE_ICONS["玛格汉兽人"] = "Interface\\\\Icons\\\\CoA_Race_MagHarOrc"
	CHAR_CREATE_EXTRA_RACE_ICONS["虚空精灵"] = "Interface\\\\Icons\\\\CoA_Race_VoidElf"
	CHAR_CREATE_EXTRA_RACE_ICONS["光铸德莱尼"] = "Interface\\\\Icons\\\\CoA_Race_LightforgedDraenei"
	CHAR_CREATE_EXTRA_RACE_ICONS["夜之子"] = "Interface\\\\Icons\\\\CoA_Race_Nightborne"
	CHAR_CREATE_EXTRA_RACE_ICONS["至高岭牛头人"] = "Interface\\\\Icons\\\\CoA_Race_HighmountainTauren"
	CHAR_CREATE_EXTRA_RACE_ICONS["机械侏儒"] = "Interface\\\\Icons\\\\CoA_Race_Mechagnome"
	CHAR_CREATE_EXTRA_RACE_ICONS["土灵"] = "Interface\\\\Icons\\\\CoA_Race_Earthen"
	CHAR_CREATE_EXTRA_RACE_ICONS["哈拉尼尔"] = "Interface\\\\Icons\\\\CoA_Race_Haranir"
	CHAR_CREATE_EXTRA_RACE_ICONS["狐人"] = "Interface\\\\Icons\\\\CoA_Race_Vulpera"
	CHAR_CREATE_EXTRA_RACE_ICONS["暗堕者"] = "Interface\\\\Icons\\\\CoA_Race_Darkfallen"
	CHAR_CREATE_EXTRA_RACE_ICONS["地精"] = "Interface\\\\Icons\\\\CoA_Race_Unshackled"
end
-- COA_ICONS_ZH_AND_SELECT_SCALE
"""

SELECT_APPEND = """-- COA_CHAR_SELECT_MODEL_SCALE ---------------------------------------------------------------
-- CoA: 角色选择界面预览模型的缩放（只影响这个界面，不改游戏内角色大小）。1.0 = 引擎默认。
-- 数值按模型真实高度标定（人类 1.25、牛头人 1.66 模型单位）：至高岭 3.29/2.54、熊猫人 2.52、
-- 光铸德莱尼 2.20、狼人 1.51/1.88、赞达拉 1.45/1.92。还大就往下调 0.05~0.1，太小就往上调。
COA_CHAR_SELECT_MODEL_SCALE = {
	[13] = 0.75,
	[66] = 0.55,
	[20] = 0.70,
	[62] = 0.80,
	[12] = 0.85,
}
do
	local reporter = CreateFrame("Frame")
	reporter:Show()
	local elapsed, applied = 0, {}
	reporter:SetScript("OnUpdate", function(self, delta)
		elapsed = elapsed + delta
		if elapsed < 0.5 then
			return
		end
		elapsed = 0
		if not (CharacterSelect and CharacterSelect:IsShown()) then
			return
		end
		local ok, _, race = pcall(GetCharacterInfo, CharacterSelect.selectedCharacterId or 0)
		local k = ok and race and COA_CHAR_SELECT_MODEL_SCALE[race]
		if not k or k == 1 then
			return
		end
		local done = false
		pcall(function()
			if CharacterSelect.SetModelScale then
				CharacterSelect:SetModelScale(k)
				done = true
			end
		end)
		if not done then
			pcall(function()
				local model = CharacterSelect.GetModel and CharacterSelect:GetModel()
				if model and model.SetModelScale then
					model:SetModelScale(k)
					done = true
				end
			end)
		end
		if done and not applied[race] then
			applied[race] = true
			if message then
				message("CoA: 角色选择预览缩放 " .. race .. " -> " .. k)
			end
		end
	end)
end
-- CHAR_SELECT_WORGEN_SCALE_END
"""


def main():
    create = CREATE.read_bytes()
    if MARKER in create:
        print("CharacterCreate already patched")
    else:
        create = create.replace("吉尔哥布林".encode("utf-8"), "地精".encode("utf-8"))
        CREATE.write_bytes(create + CREATE_APPEND.encode("utf-8"))
        print("CharacterCreate patched")

    # rebuild the select file from its pristine part: drop any previous CoA block, append the new one
    select = SELECT.read_bytes()
    start = select.find(SELECT_START)
    if start >= 0:
        select = select[:start]
    select = select.rstrip() + b"\n\n" + SELECT_APPEND.encode("utf-8")
    SELECT.write_bytes(select)

    check = CREATE.read_bytes()
    for needle in ("地精", "COA_ICONS_ZH_AND_SELECT_SCALE", "狼人"):
        if needle.encode("utf-8") not in check:
            raise SystemExit(f"CharacterCreate verification failed for {needle!r}")
    check = SELECT.read_bytes()
    for needle in ("COA_CHAR_SELECT_MODEL_SCALE", "[66] = 0.55", "SetModelScale", "message("):
        if needle.encode("utf-8") not in check:
            raise SystemExit(f"CharacterSelect verification failed for {needle!r}")
    print(f"select file now {len(check)} bytes")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
