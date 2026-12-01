#!/usr/bin/env python3
"""Scan every CoA Custom client patch archive listfile and dump the matching entries.

The pack ships ~100 multi-GB patch MPQs; the only cheap way to find a file is to read
each archive's (listfile) and filter the names. Results go to JSON so later steps can
pick per-race assets without re-scanning.

  py -3.12 scan_pack_listfiles.py [--pattern "CoA_Race|raceicon"] [--out .tmp-mpq-test/scan.json]
"""
import argparse
import ctypes as c
import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from mpq_tool import H, U, load  # noqa: E402

PACK = Path(r"D:\DSH-source\CoA Custom Races\CoA-Custom\files\client")
STORM = Path(r"D:\DSH-source\CoA-Client\build-stormlib\Release\StormLib.dll")


def read_file(storm, h, name: bytes):
    fh = H()
    if not storm.SFileOpenFileEx(h, name, 0, c.byref(fh)):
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


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--pattern", default="CoA_Race|raceicon|CharacterCreate")
    ap.add_argument("--out", type=Path,
                    default=Path(r"D:\DSH-source\CoA-Client\.tmp-mpq-test\pack-scan.json"))
    args = ap.parse_args()
    rx = re.compile(args.pattern, re.IGNORECASE)

    storm = load(STORM)
    archives = sorted({p.name.lower(): p for p in PACK.iterdir()
                       if p.suffix.lower() == ".mpq"}.values(), key=lambda p: p.name.lower())
    result = {}
    for arc in archives:
        h = H()
        if not storm.SFileOpenArchive(str(arc).encode("mbcs"), 0, 0, c.byref(h)):
            result[arc.name] = {"error": "open failed"}
            continue
        try:
            data = read_file(storm, h, b"(listfile)")
            if not data:
                result[arc.name] = {"error": "no listfile"}
                continue
            names = [line.strip() for line in data.decode("utf-8", "replace").splitlines()
                     if line.strip()]
            hits = [n for n in names if rx.search(n)]
            result[arc.name] = {"entries": len(names), "hits": hits}
            print(f"{arc.name}: {len(names)} entries, {len(hits)} hits")
        finally:
            storm.SFileCloseArchive(h)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps(result, indent=1, ensure_ascii=False), encoding="utf-8")
    print(f"wrote {args.out}")


if __name__ == "__main__":
    main()
