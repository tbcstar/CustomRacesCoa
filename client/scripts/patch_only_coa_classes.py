"""Restrict the staged CharacterCreate.lua to the CoA custom classes.

The staged GlueXML is the package's patch-T version with the classic-classes patch: it forces
``CanCreateClass`` true for the stock Wrath class ids and sets ``CanCreateWCR`` true so the
"Classic Classes" toggle appears. This script removes that bypass, keeps the client on the CoA
class list and hides the toggle button.

Idempotent: it refuses to run twice and verifies each replacement by reading the file back.
"""
from pathlib import Path

LUA = Path(r"D:\DSH-source\CoA-Client\.tmp-mpq-test\p1-stage\Interface\GlueXML\CharacterCreate.lua")

OLD_IDS = (b"local VANILLA_CLASS_IDS = {[1]=true,[2]=true,[3]=true,[4]=true,[5]=true,[6]=true,"
           b"[7]=true,[8]=true,[9]=true,[11]=true}")
NEW_IDS = (b"-- CoA server: only the custom classes are offered; the stock Wrath ids stay uncreatable.\n"
           b"local VANILLA_CLASS_IDS = {}")

OLD_WCR = b"C_CharacterCreate.CanCreateWCR = function() return true end"
NEW_WCR = b"C_CharacterCreate.CanCreateWCR = function() return false end"

OLD_CALL = b"\nCharacterCreate_EnableVanillaClasses()\n"
NEW_CALL = (b"\nCharacterCreate_EnableVanillaClasses()\n"
            b"-- CoA server: no classic class list, so the swap button never appears.\n"
            b"if CharCreateSwapClassesButton then CharCreateSwapClassesButton:Hide() end\n")


def main():
    data = LUA.read_bytes()
    if b"CHAR_CREATE_ONLY_CUSTOM_CLASSES" in data:
        print("already patched")
        return 0
    for old, new in ((OLD_IDS, NEW_IDS), (OLD_WCR, NEW_WCR)):
        if data.count(old) != 1:
            raise SystemExit(f"anchor not unique: {old[:40]!r} (count {data.count(old)})")
        data = data.replace(old, new)
    if data.count(OLD_CALL) != 1:
        raise SystemExit(f"call-site anchor not unique (count {data.count(OLD_CALL)})")
    data = data.replace(OLD_CALL, NEW_CALL + b"-- CHAR_CREATE_ONLY_CUSTOM_CLASSES\n", 1)
    LUA.write_bytes(data)

    check = LUA.read_bytes()
    for needle in (b"local VANILLA_CLASS_IDS = {}", b"CanCreateWCR = function() return false end",
                   b"CharCreateSwapClassesButton:Hide()"):
        if needle not in check:
            raise SystemExit(f"verification failed for {needle!r}")
    print(f"patched {LUA} ({len(check)} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
