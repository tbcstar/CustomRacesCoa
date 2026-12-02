"""Make the creation-camera distance for oversized races actually work, and tunable.

The pack's ``CHAR_CREATE_BIG_RACES`` block created a frame and set its OnUpdate script but never
called ``:Show()``. OnUpdate only runs for a shown frame, so the camera correction never ran and
raising the factor changed nothing. This rewrites the block to

* show the frame, so the deferred correction really fires,
* reset the camera before scaling, so repeated race/sex changes cannot compound the factor,
* read the factor from ``COA_CHAR_CREATE_RACE_ZOOM`` near the top of the file, where the value can
  be nudged by 0.1 and turned into a new patch.

Worgen starts at 1.2: the race uses the tall Cataclysm Worgen model (CreatureModelData height 18
against 12 for a human) and the creation camera frames a stock body. 2.0 was visibly too far
(the model took 39% of the screen height in a 2351x1356 shot; the author client shows ~60%).

Idempotent through the ``COA_CHAR_CREATE_RACE_ZOOM`` marker.
"""
import re
from pathlib import Path

LUA = Path(r"D:\DSH-source\CoA-Client\.tmp-mpq-test\p1-stage\Interface\GlueXML\CharacterCreate.lua")

MARKER = "COA_CHAR_CREATE_RACE_ZOOM"

TUNING = """-- COA_CHAR_CREATE_RACE_ZOOM ---------------------------------------------------------------
-- CoA: 建号/自定义界面相机拉远倍数。1.0 = 原版取景；数值越大，角色在预览框里越小。
-- 改完重打补丁即可（只影响这个界面，不动模型本身）。每 +0.2 约再拉远一档。
COA_CHAR_CREATE_RACE_ZOOM = {
\t["Vrykul"] = 1.8,   -- 包内原来的值，保留
}
-- --------------------------------------------------------------------------------------------

"""

NEW_BLOCK = """-- Local server: camera for oversized races.
-- 倍数表 COA_CHAR_CREATE_RACE_ZOOM 在文件开头定义。OnUpdate 只在显示中的 frame 上触发，所以这里必须
-- :Show()；每次先 ResetCameraPosition 再乘倍数，避免换几次种族后越调越远。
do
\tlocal f = CreateFrame("Frame")
\tf:Show()
\tlocal pending
\tf:SetScript("OnUpdate", function(self, elapsed)
\t\tif not pending then return end
\t\tpending = pending - elapsed
\t\tif pending > 0 then return end
\t\tpending = nil
\t\tlocal ok, _, fileString = pcall(GetNameForRace)
\t\tlocal k = ok and fileString and COA_CHAR_CREATE_RACE_ZOOM and COA_CHAR_CREATE_RACE_ZOOM[fileString]
\t\tif k and k ~= 1 and C_CharacterCreate and C_CharacterCreate.GetCameraPosition then
\t\t\tpcall(function()
\t\t\t\tif C_CharacterCreate.ResetCameraPosition then
\t\t\t\t\tC_CharacterCreate.ResetCameraPosition()
\t\t\t\tend
\t\t\t\tlocal x, y, z = C_CharacterCreate.GetCameraPosition()
\t\t\t\tC_CharacterCreate.SetCameraPosition(x * k, y * k, z * (1 + (k - 1) * 0.6))
\t\t\tend)
\t\tend
\tend)
\tlocal old = SetCharacterRace
\tfunction SetCharacterRace(...)
\t\tlocal a, b, c, d, e = old(...)
\t\tpending = 0.6
\t\treturn a, b, c, d, e
\tend
end

"""


def main():
    data = LUA.read_bytes()
    if MARKER.encode("utf-8") in data:
        # already rewritten: Worgen must keep the engine default camera, so drop any override line
        new = re.sub(rb'\t\["Worgen"\] = [0-9.]+[^\n]*\n', b"", data)
        if re.search(rb'\["Worgen"\] = [0-9.]+', new):
            raise SystemExit("Worgen override still present after cleanup")
        LUA.write_bytes(new)
        print(f"already patched, Worgen override removed ({len(new)} bytes)")
        return 0

    start = data.find(b"-- Local server: camera for oversized races")
    end = data.find(b"-- Local server: Undead Gnome", start)
    if start < 0 or end < 0:
        raise SystemExit(f"big-race block markers not found ({start}, {end})")
    data = data[:start] + NEW_BLOCK.encode("utf-8") + data[end:]

    anchor = b"function CharacterCreate_LayoutRaceButtons(numRaces)"
    if data.count(anchor) != 1:
        raise SystemExit(f"tuning insertion anchor count {data.count(anchor)}")
    data = data.replace(anchor, TUNING.encode("utf-8") + anchor, 1)
    LUA.write_bytes(data)

    check = LUA.read_bytes()
    for needle in (MARKER, '["Vrykul"] = 1.8', "f:Show()", "ResetCameraPosition"):
        if needle.encode("utf-8") not in check:
            raise SystemExit(f"verification failed for {needle!r}")
    if re.search(rb'\["Worgen"\] = [0-9.]+', check):
        raise SystemExit("Worgen override must not be emitted")
    if b"CHAR_CREATE_BIG_RACES" in check:
        raise SystemExit("old CHAR_CREATE_BIG_RACES block still present")
    print(f"patched {LUA} ({len(check)} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
