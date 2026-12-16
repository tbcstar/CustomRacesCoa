#!/usr/bin/env python3
"""Check race-selection icons for the ported CoA Custom races against a client Data dir.

For every requested race id this resolves, in 3.3.5a load order (case-insensitive name order,
later archive wins):

* the effective ``DBFilesClient\\ChrRaces.dbc`` row: the client file string and display name,
* the effective ``DBFilesClient\\CharBaseInfo.dbc``: how many classes the race offers,
* the effective ``Interface\\GlueXML\\CharacterCreate.lua``: the ``CHAR_CREATE_EXTRA_RACE_ICONS``
  entry for that name,
* whether the mapped ``Interface\\Icons\\CoA_Race_*.blp`` exists in any installed archive.

A race is "icon ok" only when the lua maps its name and the BLP is readable.

  py -3.12 check_race_icons.py --data test-client-coa64/Data --races 13,48,49,59,62,63
"""
import argparse
import ctypes as c
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from mpq_tool import H, U, load  # noqa: E402

STORM = Path(r"D:\DSH-source\CoA-Client\build-stormlib\Release\StormLib.dll")


def archives(data: Path):
    return sorted((p for p in data.iterdir() if p.suffix.lower() in (".mpq", ".mpq2")),
                  key=lambda p: p.name.lower())


def read_file(storm, archive: Path, name: str):
    h = H()
    if not storm.SFileOpenArchive(str(archive).encode("mbcs"), 0, 0, c.byref(h)):
        return None
    try:
        fh = H()
        if not storm.SFileOpenFileEx(h, name.encode("mbcs"), 0, c.byref(fh)):
            return None
        try:
            size = storm.SFileGetFileSize(fh, None)
            if size == 0 or size > 64 * 1024 * 1024:
                return None
            buf = c.create_string_buffer(size)
            read = U()
            if not storm.SFileReadFile(fh, buf, size, c.byref(read), None):
                return None
            return buf.raw[: read.value]
        finally:
            storm.SFileCloseFile(fh)
    finally:
        storm.SFileCloseArchive(h)


def read_small(storm, archive: Path, names):
    """Read the requested files from one archive in a single open; missing names are omitted."""
    h = H()
    if not storm.SFileOpenArchive(str(archive).encode("mbcs"), 0, 0, c.byref(h)):
        return {}
    found = {}
    try:
        for name in names:
            fh = H()
            if not storm.SFileOpenFileEx(h, name.encode("mbcs"), 0, c.byref(fh)):
                continue
            try:
                size = storm.SFileGetFileSize(fh, None)
                if size == 0 or size > 64 * 1024 * 1024:
                    continue
                buf = c.create_string_buffer(size)
                read = U()
                if storm.SFileReadFile(fh, buf, size, c.byref(read), None):
                    found[name] = buf.raw[: read.value]
            finally:
                storm.SFileCloseFile(fh)
    finally:
        storm.SFileCloseArchive(h)
    return found


def locate_all(storm, data: Path, names):
    """One pass over the Data dir: which archives carry which of ``names`` (last wins)."""
    hits = {name: [] for name in names}
    for archive in archives(data):
        for name, blob in read_small(storm, archive, names).items():
            hits[name].append((archive.name, blob))
    return hits


def parse_chrraces(blob):
    magic, records, fields, record_size, _ = struct.unpack_from("<4sIIII", blob, 0)
    if magic != b"WDBC":
        raise SystemExit("ChrRaces.dbc is not a WDBC file")
    string_base = 20 + records * record_size

    def string(offset):
        end = blob.find(b"\0", string_base + offset)
        return blob[string_base + offset:end].decode("utf-8", "replace")

    races = {}
    for row in range(records):
        values = struct.unpack_from("<%dI" % fields, blob, 20 + row * record_size)
        file_string = string(values[11]) if values[11] else ""
        name = string(values[14]) if values[14] else ""
        races[values[0]] = (file_string, name)
    return races


def parse_char_base_info(blob):
    magic, records, fields, record_size, _ = struct.unpack_from("<4sIIII", blob, 0)
    classes = {}
    for row in range(records):
        race = blob[20 + row * record_size]
        classes.setdefault(race, []).append(blob[20 + row * record_size + 1])
    return classes


def parse_icon_table(lua: bytes):
    text = lua.decode("utf-8", "replace")
    table = {}
    for match in re.finditer(r'CHAR_CREATE_EXTRA_RACE_ICONS\["([^"]+)"\]\s*=\s*"([^"]+)"', text):
        table[match.group(1)] = match.group(2).replace("\\\\", "\\")
    return table


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--data", type=Path, required=True)
    ap.add_argument("--races", required=True)
    args = ap.parse_args()
    races = [int(token) for token in args.races.split(",") if token.strip()]

    storm = load(STORM)
    key_names = ["DBFilesClient\\ChrRaces.dbc", "DBFilesClient\\CharBaseInfo.dbc",
                 "Interface\\GlueXML\\CharacterCreate.lua"]
    located = locate_all(storm, args.data, key_names)
    chrraces_hits = located[key_names[0]]
    base_hits = located[key_names[1]]
    lua_hits = located[key_names[2]]
    if not chrraces_hits or not base_hits or not lua_hits:
        raise SystemExit("missing ChrRaces/CharBaseInfo/CharacterCreate.lua in this Data dir")
    chrraces = parse_chrraces(chrraces_hits[-1][1])
    base = parse_char_base_info(base_hits[-1][1])
    icons = parse_icon_table(lua_hits[-1][1])

    wanted_icons = set()
    for race in races:
        entry = chrraces.get(race)
        if not entry:
            continue
        for name in entry:
            icon = icons.get(name)
            if icon:
                wanted_icons.add((icon + ".blp").replace("/", "\\"))
    icon_located = locate_all(storm, args.data, sorted(wanted_icons)) if wanted_icons else {}
    print(f"ChrRaces:    {chrraces_hits[-1][0]} ({len(chrraces)} rows)")
    print(f"CharBaseInfo:{base_hits[-1][0]}")
    print(f"lua:         {lua_hits[-1][0]} ({len(icons)} icon entries)")
    print()
    bad = 0
    for race in races:
        entry = chrraces.get(race)
        if not entry:
            print(f"{race:>4}  MISSING from ChrRaces")
            bad += 1
            continue
        file_string, name = entry
        icon = icons.get(name) or icons.get(file_string)
        if not icon:
            print(f"{race:>4}  {name:<24} no lua icon entry")
            bad += 1
            continue
        where = [archive for archive, _ in icon_located.get((icon + ".blp").replace("/", "\\"), [])]
        status = "ok" if where else "BLP MISSING"
        if not where:
            bad += 1
        print(f"{race:>4}  {name:<24} classes={len(base.get(race, [])):<3} icon={icon:<48} "
              f"{status}" + (f" [{where[-1]}]" if where else ""))
    print()
    print(f"{len(races) - bad}/{len(races)} race icon(s) usable")
    return 0 if bad == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
