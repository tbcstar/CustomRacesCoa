#!/usr/bin/env python3
"""Scan the CoA Custom client patch MPQs for P1 race assets.

Reads each archive's (listfile) and records the entries that belong to the P1 races
(High Elf, Zandalari Troll, Pandaren). Prints a per-archive summary and writes JSON.
"""
import ctypes as c
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from mpq_tool import FindData, H, U, load  # noqa: E402

PACK = Path(r"D:\DSH-source\CoA Custom Races\CoA-Custom\files\client")
STORM = Path(r"D:\DSH-source\CoA-Client\build-stormlib\Release\StormLib.dll")
KEYWORDS = ("zandalari", "pandaren", "highelf", "high elf", "high elf")


def read_file(storm, h, name: bytes):
    fh = H()
    if not storm.SFileOpenFileEx(h, name, 0, c.byref(fh)):
        return None
    try:
        size = storm.SFileGetFileSize(fh, None)
        if size == 0 or size > 32 * 1024 * 1024:
            return None
        buf = c.create_string_buffer(size)
        read = U()
        if not storm.SFileReadFile(fh, buf, size, c.byref(read), None):
            return None
        return buf.raw[: read.value]
    finally:
        storm.SFileCloseFile(fh)


def main():
    storm = load(STORM)
    result = {}
    archives = sorted(p for p in PACK.glob("*.mpq"))
    archives += sorted(p for p in PACK.glob("*.MPQ"))
    archives = sorted(set(archives), key=lambda p: p.name.lower())
    for arc in archives:
        h = H()
        if not storm.SFileOpenArchive(str(arc).encode("mbcs"), 0, 0, c.byref(h)):
            result[arc.name] = {"error": "open failed"}
            print(f"{arc.name}: open failed")
            continue
        try:
            data = read_file(storm, h, b"(listfile)")
            if not data:
                result[arc.name] = {"error": "no listfile"}
                print(f"{arc.name}: no listfile")
                continue
            names = [line.strip() for line in data.decode("utf-8", "replace").splitlines() if line.strip()]
            hits = [n for n in names if any(k in n.lower() for k in KEYWORDS)]
            result[arc.name] = {"entries": len(names), "hits": hits}
            if hits:
                print(f"{arc.name}: {len(names)} entries, {len(hits)} P1 hits")
                for n in hits[:6]:
                    print(f"    {n}")
            else:
                print(f"{arc.name}: {len(names)} entries, 0 hits")
        finally:
            storm.SFileCloseArchive(h)
    out = Path(r"D:\DSH-source\CoA-Client\.tmp-mpq-test\race-scan.json")
    out.write_text(json.dumps(result, indent=1, ensure_ascii=False), encoding="utf-8")
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
