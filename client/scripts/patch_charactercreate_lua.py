"""Add the Unshackled (race 105) icon lookups to the staged CharacterCreate.lua.

The staged GlueXML is the package's patch-T version: it maps every extra race name to its
CoA_Race_* icon, but 105 arrived in a later package patch. Two lines are appended inside the
same table block, one per name the client may report (the ChrRaces display name is Gilgoblin,
its client file string is Unshackled). Nothing else in the file changes.
"""
from pathlib import Path

LUA = Path(r"D:\DSH-source\CoA-Client\.tmp-mpq-test\p1-stage\Interface\GlueXML\CharacterCreate.lua")
ANCHOR = b'CHAR_CREATE_EXTRA_RACE_ICONS["Zandalari Troll"]'
LINES = [
    b'\tCHAR_CREATE_EXTRA_RACE_ICONS["Unshackled"] = "Interface\\\\Icons\\\\CoA_Race_Unshackled"\n',
    b'\tCHAR_CREATE_EXTRA_RACE_ICONS["Gilgoblin"] = "Interface\\\\Icons\\\\CoA_Race_Unshackled"\n',
]


def main():
    data = LUA.read_bytes()
    if b'"Unshackled"' in data:
        print("already patched")
        return 0
    position = data.find(ANCHOR)
    if position < 0:
        raise SystemExit("anchor line not found")
    end = data.find(b"\n", position)
    if end < 0:
        raise SystemExit("anchor line has no end")
    patched = data[: end + 1] + b"".join(LINES) + data[end + 1:]
    LUA.write_bytes(patched)
    print(f"inserted {len(LINES)} line(s) after byte {end}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
