#!/usr/bin/env python3
"""Add one race's rows to an installed client DBC without changing the existing rows.

The test client's effective ChrRaces.dbc (79 rows) is the package's patch-T version: it already
carries every race we port except Gilgoblin 105, which arrived in a later package patch.
Replacing the whole table would also expose races we do not port, so only the requested race is
appended, taken from the newer package DBC.

A ChrRaces row stores its strings as offsets into the file's string block, and the two files
have different blocks. This tool therefore rebuilds the block once, with offset 0 reserved for
the empty string, and rewrites every string field of every row (existing rows included) so that
each row still decodes to exactly the text it had before. Which fields are string offsets is
decided from the two files on the races they share: a string offset moves when the block is
rebuilt, a numeric field does not, and only fields that also decode to printable text are
treated as strings. After writing, both invariants are re-checked on the new bytes; a mismatch
aborts instead of writing.

  py -3.12 add_race_dbc_rows.py --kind chrraces --race 105 \
      --target .tmp-mpq-test/p1-stage/DBFilesClient/ChrRaces.dbc \
      --source .tmp-mpq-test/ext/ChrRaces-newest.dbc
"""
import argparse
import struct
from pathlib import Path

HEADER = 20
EMPTY_OFFSET = 0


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
        start = HEADER + index * self.record_size
        raw = self.data[start:start + self.record_size]
        if self.record_size == self.fields * 4:
            return list(struct.unpack_from("<%dI" % self.fields, raw, 0))
        return list(raw)

    def rows(self):
        return [self.row(index) for index in range(self.records)]

    def text(self, offset):
        """The string at ``offset``; offset 0 is the DBC empty string by convention."""
        if offset == 0:
            return ""
        end = self.block.find(b"\0", offset)
        if end < 0:
            raise SystemExit(f"string at {offset} is not terminated")
        try:
            return self.block[offset:end].decode("utf-8")
        except UnicodeDecodeError:
            raise SystemExit(f"string at {offset} is not utf-8")


def build(fields, rows, block: bytes, record_size=None) -> bytes:
    record_size = record_size or fields * 4
    header = struct.pack("<4sIIII", b"WDBC", len(rows), fields, record_size, len(block))
    if record_size == fields * 4:
        body = b"".join(struct.pack("<%dI" % fields, *row) for row in rows)
    else:
        body = b"".join(bytes(row) for row in rows)
    return header + body + block


def string_fields(source: Dbc, target: Dbc):
    """Fields that hold string-block offsets, judged from the races both files share."""
    shared = sorted(set(row[0] for row in source.rows()) & set(row[0] for row in target.rows()))
    source_rows = {row[0]: row for row in source.rows()}
    target_rows = {row[0]: row for row in target.rows()}
    movable = []
    for index in range(source.fields):
        if index == 0:
            continue
        moved = 0
        printable = True
        for race in shared:
            src = source_rows[race][index]
            tgt = target_rows[race][index]
            if src != tgt:
                moved += 1
            try:
                source.text(src)
                target.text(tgt)
            except SystemExit:
                printable = False
                break
        if shared and moved > len(shared) * 0.5 and printable:
            movable.append(index)
    return movable


def rebuild(rows, movable, lookup, fields):
    block = bytearray(b"\0")
    offsets = {"": EMPTY_OFFSET}

    def offset(text):
        if text not in offsets:
            offsets[text] = len(block)
            block.extend(text.encode("utf-8") + b"\0")
        return offsets[text]

    out = []
    for row in rows:
        new = list(row)
        for index in movable:
            new[index] = offset(lookup(row))
        out.append(new)
    return out, bytes(block)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--kind", choices=("chrraces", "charbaseinfo"), required=True)
    ap.add_argument("--race", type=int, required=True)
    ap.add_argument("--target", type=Path, required=True)
    ap.add_argument("--source", type=Path, required=True)
    args = ap.parse_args()

    target = Dbc(args.target.read_bytes())
    source = Dbc(args.source.read_bytes())
    target_rows = target.rows()
    source_rows = source.rows()
    if any(row[0] == args.race for row in target_rows):
        print(f"race {args.race} already present")
        return 0

    if args.kind == "charbaseinfo":
        if target.record_size != 2:
            raise SystemExit("CharBaseInfo records are not 2 bytes")
        added = [row for row in source_rows if row[0] == args.race]
        # The file is grouped by the patch that added a race, not sorted, so append and keep the
        # existing rows byte-identical; the client builds a lookup table from the pairs.
        merged = target_rows + added
        rebuilt = build(target.fields, merged, target.block, target.record_size)
        check = Dbc(rebuilt)
        if check.rows()[: target.records] != target_rows:
            raise SystemExit("existing rows changed; refusing to write")
        if check.rows()[target.records:] != added:
            raise SystemExit("added rows do not round-trip; refusing to write")
        args.target.write_bytes(rebuilt)
        print(f"{args.target.name}: {target.records} -> {check.records} rows "
              f"(+{len(added)} for race {args.race})")
        return 0

    movable = string_fields(source, target)
    print(f"string fields: {movable}")
    source_row = next(row for row in source_rows if row[0] == args.race)
    before = {row[0]: {index: target.text(row[index]) for index in movable}
              for row in target_rows}

    # The added row keeps the source values verbatim, so the new block starts as the source
    # block and every offset of that row still points at its own text. The existing rows get
    # their strings looked up (or appended) in that block.
    new_block = bytearray(source.block)
    offsets = {"": EMPTY_OFFSET}

    def offset(text):
        if not text:
            return EMPTY_OFFSET
        if text in offsets:
            return offsets[text]
        found = new_block.find(text.encode("utf-8") + b"\0")
        if found < 0:
            found = len(new_block)
            new_block.extend(text.encode("utf-8") + b"\0")
        offsets[text] = found
        return found

    merged_rows = []
    for row in target_rows:
        new = list(row)
        for index in movable:
            new[index] = offset(target.text(row[index]))
        merged_rows.append(new)
    merged_rows.append(list(source_row))
    merged_rows.sort(key=lambda row: row[0])

    rebuilt = build(target.fields, merged_rows, bytes(new_block), target.record_size)
    check = Dbc(rebuilt)
    for row in check.rows():
        if row[0] == args.race:
            continue
        expected = before.get(row[0])
        if expected is None:
            raise SystemExit(f"unexpected row {row[0]}")
        for index in movable:
            got = check.text(row[index])
            if got != expected[index]:
                raise SystemExit(f"race {row[0]} field {index} changed {expected[index]!r} -> "
                                 f"{got!r}; refusing to write")
    added_check = next(row for row in check.rows() if row[0] == args.race)
    if added_check != list(source_row):
        raise SystemExit("added row does not match the source row; refusing to write")
    print(f"  race {args.race}: file string {check.text(added_check[11])!r}, "
          f"display name {check.text(added_check[14])!r}")
    args.target.write_bytes(rebuilt)
    print(f"{args.target.name}: {target.records} -> {check.records} rows; "
          f"string block {target.block_size} -> {len(new_block)} bytes")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
