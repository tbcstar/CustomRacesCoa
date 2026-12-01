#!/usr/bin/env python3
"""Build the minimal P1 race patch MPQ from the staged pack files.

Skips the staged (listfile) and lets StormLib write one from the added names.
"""
import ctypes as c
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from mpq_tool import H, U, load  # noqa: E402

STORM = Path(r"D:\DSH-source\CoA-Client\build-stormlib\Release\StormLib.dll")
STAGE = Path(r"D:\DSH-source\CoA-Client\.tmp-mpq-test\p1-stage")
OUT = Path(sys.argv[1] if len(sys.argv) > 1 else r"D:\DSH-source\CoA-Client\test-client-coa64\Data\patch-ZZZZZZ.MPQ")


def main():
    storm = load(STORM)
    if OUT.exists():
        OUT.unlink()
    h = H()
    if not storm.SFileCreateArchive(str(OUT).encode("mbcs"), 0, 4096, c.byref(h)):
        print("create failed")
        return 1
    names = []
    total = 0
    try:
        for path in sorted(STAGE.rglob("*")):
            if not path.is_file() or path.name.startswith("("):
                continue
            rel = path.relative_to(STAGE).as_posix().replace("/", "\\")
            data = path.read_bytes()
            fh = H()
            if not storm.SFileCreateFile(h, rel.encode("mbcs"), 0, len(data), 0, 0x00080000, c.byref(fh)):
                print(f"cannot add {rel}")
                return 1
            if data and not storm.SFileWriteFile(fh, data, len(data), 0x02):
                print(f"write failed {rel}")
                return 1
            if not storm.SFileFinishFile(fh):
                print(f"finish failed {rel}")
                return 1
            names.append(rel)
            total += len(data)
        tmp = OUT.with_suffix(".listfile.txt")
        tmp.write_text("\r\n".join(names) + "\r\n", encoding="ascii")
        storm.SFileAddListFile(h, str(tmp).encode("mbcs"))
        tmp.unlink()
        storm.SFileFlushArchive(h)
    finally:
        storm.SFileCloseArchive(h)
    print(f"created {OUT} with {len(names)} file(s), {total / 1024 / 1024:.1f} MB of data")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
