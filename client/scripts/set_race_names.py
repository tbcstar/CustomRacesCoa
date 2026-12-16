#!/usr/bin/env python3
"""Rename the CoA custom races in a ChrRaces.dbc to Chinese, leaving every other row alone.

The client shows the race button text from ``ChrRaces.dbc``'s name fields, so a Chinese name
has to live in the DBC rather than in the GlueXML (the same table is also what the server reads
for its race names, which keeps both sides consistent). The pack ships the custom races with
their English names in the ``enUS`` slot of each name block; this tool re-points those three
slots (Name, NameFemale, NameMale) at newly appended UTF-8 strings.

Only the listed race ids are touched. The string block is kept as a prefix so every other row's
offsets stay valid, and the result is re-parsed before it is written: an existing row that no
longer decodes to the same text, or a renamed row that does not read back, aborts the write.

  py -3.12 set_race_names.py --dbc <ChrRaces.dbc> --out <ChrRaces-zh.dbc>
"""
import argparse
import struct
import sys
from pathlib import Path

HEADER = 20
# enUS slot of the Name / NameFemale / NameMale blocks.
NAME_FIELDS = (14, 31, 48)
NAMES = {
    # Stock playable races 1-11. They were hidden until the creation list whitelisted them again;
    # the client shows the ChrRaces.dbc name, so they need the Chinese name in the enUS slot too,
    # otherwise they appear as Human/Orc/... next to the Chinese custom races. (Race 9 goblin stays
    # hidden and is not renamed: race 105 already carries the goblin-variant name.)
    1: "人类",
    2: "兽人",
    3: "矮人",
    4: "暗夜精灵",
    5: "亡灵",
    6: "牛头人",
    7: "侏儒",
    8: "巨魔",
    10: "血精灵",
    11: "德莱尼",
    12: "赞达拉巨魔",
    13: "狼人",
    14: "高等精灵",
    20: "熊猫人",
    29: "熊猫人",
    48: "黑铁矮人",
    49: "玛格汉兽人",
    59: "虚空精灵",
    62: "光铸德莱尼",
    63: "夜之子",
    66: "至高岭牛头人",
    67: "机械侏儒",
    68: "土灵",
    69: "土灵",
    70: "哈拉尼尔",
    71: "哈拉尼尔",
    74: "狐人",
    80: "暗堕者",
    81: "暗堕者",
    105: "地精",
}


class Dbc:
    def __init__(self, data: bytes):
        magic, self.records, self.fields, self.record_size, self.block_size = \
            struct.unpack_from("<4sIIII", data, 0)
        if magic != b"WDBC":
            raise SystemExit("not a WDBC file")
        self.data = data
        self.block = data[HEADER + self.records * self.record_size:
                         HEADER + self.records * self.record_size + self.block_size]

    def row(self, index):
        return list(struct.unpack_from("<%dI" % self.fields,
                                       self.data, HEADER + index * self.record_size))

    def rows(self):
        return [self.row(index) for index in range(self.records)]

    def text(self, offset):
        if offset == 0:
            return ""
        end = self.block.find(b"\0", offset)
        if end < 0:
            raise SystemExit(f"string at {offset} is not terminated")
        return self.block[offset:end].decode("utf-8")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--dbc", type=Path, required=True)
    ap.add_argument("--out", type=Path, required=True)
    args = ap.parse_args()

    source = Dbc(args.dbc.read_bytes())
    rows = source.rows()
    by_id = {row[0]: index for index, row in enumerate(rows)}
    missing = [race for race in NAMES if race not in by_id]
    if missing:
        raise SystemExit(f"races not in {args.dbc.name}: {missing}")

    block = bytearray(source.block)

    def offset(text):
        found = block.find(text.encode("utf-8") + b"\0")
        if found >= 0:
            return found
        found = len(block)
        block.extend(text.encode("utf-8") + b"\0")
        return found

    before = {row[0]: {index: source.text(row[index]) for index in NAME_FIELDS} for row in rows}
    for race, name in NAMES.items():
        row = rows[by_id[race]]
        for index in NAME_FIELDS:
            row[index] = offset(name)

    record_size = source.fields * 4
    header = struct.pack("<4sIIII", b"WDBC", len(rows), source.fields, record_size, len(block))
    body = b"".join(struct.pack("<%dI" % source.fields, *row) for row in rows)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_bytes(header + body + bytes(block))

    check = Dbc(args.out.read_bytes())
    for row in check.rows():
        if row[0] in NAMES:
            want = NAMES[row[0]]
            for index in NAME_FIELDS:
                if check.text(row[index]) != want:
                    raise SystemExit(f"race {row[0]} field {index} did not read back")
        else:
            for index in NAME_FIELDS:
                if check.text(row[index]) != before[row[0]][index]:
                    raise SystemExit(f"race {row[0]} field {index} changed")
    print(f"wrote {args.out}: {len(NAMES)} race(s) renamed, "
          f"{check.records} rows, string block {source.block_size} -> {len(block)} bytes")
    for race in sorted(NAMES):
        print(f"  {race:>4}  {before[race][14]!r} -> {NAMES[race]!r}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
