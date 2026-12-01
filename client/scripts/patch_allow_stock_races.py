"""Allow the stock races again in the creation list; only non-ported races stay hidden.

The first version whitelisted only the 20 ported races, which also hid Human..Draenei. The
allow-set is now the stock races plus the ported ones, keyed by the name the client shows
(stock names are the client's English ones; the ported races were renamed to Chinese).
"""
from pathlib import Path

LUA = Path(r"D:\DSH-source\CoA-Client\.tmp-mpq-test\p1-stage\Interface\GlueXML\CharacterCreate.lua")
MARKER = b"-- COA_STOCK_RACES_ALLOWED"

STOCK = (b"-- COA_STOCK_RACES_ALLOWED: the stock playable races 1-11 (race 9 goblin is not playable).\n"
         b"\t[\"Human\"] = true, [\"Orc\"] = true, [\"Dwarf\"] = true, [\"Night Elf\"] = true,\n"
         b"\t[\"Undead\"] = true, [\"Tauren\"] = true, [\"Gnome\"] = true, [\"Troll\"] = true,\n"
         b"\t[\"Blood Elf\"] = true, [\"Draenei\"] = true,\n")

ANCHOR = b'["Darkfallen"] = true, ["Gilgoblin"] = true,\n}'


def main():
    data = LUA.read_bytes()
    if MARKER in data:
        print("already patched")
        return 0
    if data.count(ANCHOR) != 1:
        raise SystemExit(f"allowlist anchor count {data.count(ANCHOR)}")
    data = data.replace(ANCHOR, b'["Darkfallen"] = true, ["Gilgoblin"] = true,\n' + STOCK + b"}")
    LUA.write_bytes(data)
    check = LUA.read_bytes()
    for needle in (MARKER, b'["Human"] = true', b'["Blood Elf"] = true', b'["Draenei"] = true'):
        if needle not in check:
            raise SystemExit(f"verification failed for {needle!r}")
    print(f"patched {LUA} ({len(check)} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
