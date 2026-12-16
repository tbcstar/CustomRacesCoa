#!/usr/bin/env python3
"""Read a 3.3.5 ChrRaces.dbc and print the race id, faction and display names.

Only the leading, stable columns are decoded (id, flags, faction, exploration, the two
display ids, the two client strings and the three localized name blocks). The trailing
unnamed block is skipped, so the file is read as ``recordsize`` bytes per row and the
known columns are taken from the front.

  py -3.12 read_chrraces.py --dbc <ChrRaces.dbc> [--races 49,48,59]
"""
import argparse
import struct
from pathlib import Path

HEADER = 20


def load(path: Path):
    data = path.read_bytes()
    magic, records, fields, recordsize, stringblock = struct.unpack_from("<4sIIII", data, 0)
    if magic != b"WDBC":
        raise SystemExit(f"not a WDBC file: {path}")
    if recordsize != fields * 4:
        raise SystemExit(f"unexpected record layout: {fields} fields, {recordsize} bytes")
    return data, records, fields, recordsize, stringblock


def cstring(data, offset):
    end = data.find(b"\0", offset)
    if end < 0:
        end = len(data)
    return data[offset:end].decode("utf-8", "replace")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--dbc", type=Path, required=True)
    ap.add_argument("--races", default="")
    args = ap.parse_args()
    data, records, fields, recordsize, stringblock = load(args.dbc)
    wanted = {int(x) for x in args.races.split(",") if x.strip()}
    print(f"{args.dbc.name}: {records} rows, {fields} fields, {recordsize} bytes/row")
    for row in range(records):
        base = HEADER + row * recordsize
        race = struct.unpack_from("<I", data, base)[0]
        if wanted and race not in wanted:
            continue
        values = struct.unpack_from(f"<{fields}I", data, base)
        faction = values[2]
        prefix = cstring(data, stringblock + values[6])
        client = cstring(data, stringblock + values[7])
        name = cstring(data, stringblock + values[8])
        name_f = cstring(data, stringblock + values[16])
        name_m = cstring(data, stringblock + values[24])
        print(f"  {race:>3}  faction={faction:<3} prefix={prefix!r:<12} file={client!r:<18} "
              f"name={name!r} male={name_m!r} female={name_f!r}")


if __name__ == "__main__":
    main()
