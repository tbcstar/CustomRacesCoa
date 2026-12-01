"""Ship the effective CharacterSelect.lua with a per-race preview model scale for Worgen.

The character-select preview is rendered by an engine scene: the Glue only calls
``CharacterSelect:AdvanceTime()``, there is no per-race camera API there (unlike the creation
screen). The Model frame does expose ``SetModelScale``/``GetModelScale`` (present in the client
bindings), so the preview can be shrunk per race from Lua.

The file itself is the archive's own copy (patch-T, the last one the client loads) with a block
appended; its original bytes are untouched. The scale table is tunable: 1.0 is the engine default,
smaller values shrink the preview. This affects the character-select screen only, not the
in-game character size.

Idempotent through the COA_CHAR_SELECT_MODEL_SCALE marker.
"""
from pathlib import Path

STAGE = Path(r"D:\DSH-source\CoA-Client\.tmp-mpq-test\p1-stage\Interface\GlueXML\CharacterSelect.lua")
MARKER = "COA_CHAR_SELECT_MODEL_SCALE"

APPEND = """-- COA_CHAR_SELECT_MODEL_SCALE ---------------------------------------------------------------
-- CoA: 角色选择界面预览模型的缩放（只影响这个界面，不改游戏内角色大小）。1.0 = 引擎默认。
-- 狼人模型偏大，这里给 0.75；还大就 0.65，太小就 0.85。改完重打补丁即可。
COA_CHAR_SELECT_MODEL_SCALE = {
\t[13] = 0.75,
}
do
\tlocal function ApplyPreviewScale(frame)
\t\tlocal k = COA_CHAR_SELECT_MODEL_SCALE[13]
\t\tlocal okInfo, _, race = pcall(GetCharacterInfo, CharacterSelect.selectedCharacterId or 0)
\t\tif okInfo and race then
\t\t\tk = COA_CHAR_SELECT_MODEL_SCALE[race] or 1.0
\t\tend
\t\tif k and k ~= 1.0 and frame and frame.SetModelScale then
\t\t\tpcall(function() frame:SetModelScale(k) end)
\t\tend
\tend
\tlocal baseUpdate = CharacterSelect_UpdateModel
\tfunction CharacterSelect_UpdateModel(self, ...)
\t\tlocal result = baseUpdate(self, ...)
\t\tApplyPreviewScale(self)
\t\treturn result
\tend
\tlocal baseOnShow = CharacterSelect_OnShow
\tif baseOnShow then
\t\tfunction CharacterSelect_OnShow(self, ...)
\t\t\tlocal result = baseOnShow(self, ...)
\t\t\tApplyPreviewScale(self)
\t\t\treturn result
\t\tend
\tend
end
-- CHAR_SELECT_WORGEN_SCALE_END
"""


def main():
    data = STAGE.read_bytes()
    if MARKER.encode("utf-8") in data:
        print("already patched")
        return 0
    STAGE.write_bytes(data + APPEND.encode("utf-8"))
    check = STAGE.read_bytes()
    if not check.startswith(data):
        raise SystemExit("original bytes changed")
    for needle in (MARKER, "[13] = 0.75", "SetModelScale"):
        if needle.encode("utf-8") not in check:
            raise SystemExit(f"verification failed for {needle!r}")
    print(f"appended to {STAGE}: {len(data)} -> {len(check)} bytes")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
