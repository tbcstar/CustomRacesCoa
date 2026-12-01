#!/usr/bin/env python3
"""Extract the P1 race files listed by scan_race_mpqs.py into a staging folder.

Keeps the archive-relative path (backslashes become directories) and reports sizes.
"""
import ctypes as c
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from mpq_tool import H, U, load  # noqa: E402

PACK = Path(r"D:\DSH-source\CoA Custom Races\CoA-Custom\files\client")
STORM = Path(r"D:\DSH-source\CoA-Client\build-stormlib\Release\StormLib.dll")
SCAN = Path(r"D:\DSH-source\CoA-Client\.tmp-mpq-test\race-scan.json")
STAGE = Path(r"D:\DSH-source\CoA-Client\.tmp-mpq-test\p1-stage")


def read_file(storm, h, name: bytes):
    fh = H()
    if not storm.SFileOpenFileEx(h, name, 0, c.byref(fh)):
        return None
    try:
        size = storm.SFileGetFileSize(fh, None)
        buf = c.create_string_buffer(size)
        read = U()
        if not storm.SFileReadFile(fh, buf, size, c.byref(read), None):
            return None
        return buf.raw[: read.value]
    finally:
        storm.SFileCloseFile(fh)


def main():
    storm = load(STORM)
    scan = json.loads(SCAN.read_text(encoding="utf-8"))
    total = 0
    copied = 0
    for archive, info in scan.items():
        hits = info.get("hits") or []
        if not hits:
            continue
        h = H()
        arc = PACK / archive
        if not storm.SFileOpenArchive(str(arc).encode("mbcs"), 0, 0, c.byref(h)):
            print(f"open failed: {archive}")
            continue
        try:
            for name in hits:
                data = read_file(storm, h, name.encode("mbcs"))
                if data is None:
                    print(f"  miss: {archive}:{name}")
                    continue
                rel = Path(name.replace("\\", "/"))
                dst = STAGE / rel
                dst.parent.mkdir(parents=True, exist_ok=True)
                dst.write_bytes(data)
                total += len(data)
                copied += 1
        finally:
            storm.SFileCloseArchive(h)
        print(f"{archive}: extracted {len(hits)} file(s)")
    print(f"staged {copied} file(s), {total / 1024 / 1024:.1f} MB in {STAGE}")


if __name__ == "__main__":
    main()
