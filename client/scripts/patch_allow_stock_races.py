"""Allow the stock races again in the creation list; only non-ported races stay hidden.

The allow-set is the stock races plus the ported ones, keyed by the name the client shows
(``GetAvailableRaces`` returns the ``ChrRaces.dbc`` name for the client locale). The stock races
are renamed to Chinese in the same DBC, so the block carries both spellings: the English one keeps
working if an older/other ChrRaces.dbc wins, the Chinese one matches the renamed table.
"""
from pathlib import Path

LUA = Path(r"D:\DSH-source\CoA-Client\.tmp-mpq-test\p1-stage\Interface\GlueXML\CharacterCreate.lua")
MARKER = b"-- COA_STOCK_RACES_ALLOWED"
ZH_MARKER = b"-- COA_STOCK_RACE_NAMES_ZH"

STOCK = (b"-- COA_STOCK_RACES_ALLOWED: the stock playable races 1-11 (race 9 goblin is not playable).\n"
         b"\t[\"Human\"] = true, [\"Orc\"] = true, [\"Dwarf\"] = true, [\"Night Elf\"] = true,\n"
         b"\t[\"Undead\"] = true, [\"Tauren\"] = true, [\"Gnome\"] = true, [\"Troll\"] = true,\n"
         b"\t[\"Blood Elf\"] = true, [\"Draenei\"] = true,\n")

# Same ten races after set_race_names.py renamed them in ChrRaces.dbc.
STOCK_ZH = ("-- COA_STOCK_RACE_NAMES_ZH: stock races as renamed in ChrRaces.dbc.\n"
            "\t[\"人类\"] = true, [\"兽人\"] = true, [\"矮人\"] = true, [\"暗夜精灵\"] = true,\n"
            "\t[\"亡灵\"] = true, [\"牛头人\"] = true, [\"侏儒\"] = true, [\"巨魔\"] = true,\n"
            "\t[\"血精灵\"] = true, [\"德莱尼\"] = true,\n").encode("utf-8")

ANCHOR = b'["Darkfallen"] = true, ["Gilgoblin"] = true,\n}'


def main():
    data = LUA.read_bytes()
    if MARKER not in data:
        if data.count(ANCHOR) != 1:
            raise SystemExit(f"allowlist anchor count {data.count(ANCHOR)}")
        data = data.replace(ANCHOR, b'["Darkfallen"] = true, ["Gilgoblin"] = true,\n' + STOCK + b"}")
    if ZH_MARKER in data:
        print("already patched")
        return 0

    # Append the Chinese block right after the English one (inside the same table).
    anchor = b'["Blood Elf"] = true, ["Draenei"] = true,\n'
    if data.count(anchor) != 1:
        raise SystemExit(f"stock block anchor count {data.count(anchor)}")
    data = data.replace(anchor, anchor + STOCK_ZH)

    LUA.write_bytes(data)
    check = LUA.read_bytes()
    for needle in (MARKER, ZH_MARKER, b'["Human"] = true', b'["Draenei"] = true',
                   "[\"人类\"] = true".encode("utf-8"), "[\"德莱尼\"] = true".encode("utf-8")):
        if needle not in check:
            raise SystemExit(f"verification failed for {needle!r}")
    print(f"patched {LUA} ({len(check)} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
