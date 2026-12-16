"""Tune the character-select preview scale: Highmountain smaller, Worgen back to engine default range.

User feedback: Highmountain still overflows at 0.55, Worgen looked double-shrunk at 0.75. The applier
now applies only when the selected character/race changes (so a multiplicative engine scale cannot
compound), and the table is recalibrated.
"""
from pathlib import Path

SELECT = Path(r"D:\DSH-source\CoA-Client\.tmp-mpq-test\p1-stage\Interface\GlueXML\CharacterSelect.lua")
SELECT_START = b"-- COA_CHAR_SELECT_MODEL_SCALE"

BLOCK = """-- COA_CHAR_SELECT_MODEL_SCALE ---------------------------------------------------------------
-- CoA: 角色选择界面预览模型的缩放（只影响这个界面，不改游戏内角色大小）。1.0 = 引擎默认。
-- 每次「切换到某个角色」只设置一次，避免引擎把缩放再乘一遍（之前狼人被缩了两次就是这个）。
-- 微调：改数值（±0.05）→ 重打补丁；还大就减小，太小就改大；想完全用引擎默认就把该行删掉。
COA_CHAR_SELECT_MODEL_SCALE = {
	[13] = 0.90,   -- 狼人（0.75 实测偏小；再小就别调，直接删掉这行用引擎默认）
	[66] = 0.45,   -- 至高岭牛头人（0.55 仍超出屏幕）
	[20] = 0.70,   -- 熊猫人（男 2.52 模型单位）
	[62] = 0.80,   -- 光铸德莱尼（男 2.20）
	[12] = 0.85,   -- 赞达拉巨魔（女 1.92）
}
do
	local lastKey
	local elapsed = 0
	local ticker = CreateFrame("Frame")
	ticker:Show()
	ticker:SetScript("OnUpdate", function(self, delta)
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
		local key = tostring(race) .. ":" .. tostring(CharacterSelect.selectedCharacterId or 0)
		if key == lastKey then
			return
		end
		lastKey = key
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
		if done and message then
			message("CoA: 角色选择预览缩放 " .. key .. " -> " .. k)
		end
	end)
end
-- CHAR_SELECT_WORGEN_SCALE_END
"""


def main():
    data = SELECT.read_bytes()
    start = data.find(SELECT_START)
    if start >= 0:
        data = data[:start]
    data = data.rstrip() + b"\n\n" + BLOCK.encode("utf-8")
    SELECT.write_bytes(data)
    check = SELECT.read_bytes()
    for needle in ("[66] = 0.45", "[13] = 0.90", "lastKey", "SetModelScale"):
        if needle.encode("utf-8") not in check:
            raise SystemExit(f"verification failed for {needle!r}")
    print(f"CharacterSelect.lua now {len(check)} bytes")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
