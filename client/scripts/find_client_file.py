#!/usr/bin/env python3
"""Report which archives of a client Data directory carry a given file.

Uses the 3.3.5a load order (case-insensitive name order, later wins) so the last row of
the output is the file the client actually reads. Read-only.

  py -3.12 find_client_file.py --data <Data> --name "DBFilesClient\\ChrRaces.dbc"
"""
import argparse
import ctypes as c
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from mpq_tool import H, U, load  # noqa: E402

STORM = Path(r"D:\DSH-source\CoA-Client\build-stormlib\Release\StormLib.dll")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--data", type=Path, required=True)
    ap.add_argument("--name", required=True)
    args = ap.parse_args()
    storm = load(STORM)
    archives = sorted((p for p in args.data.iterdir() if p.suffix.lower() in (".mpq", ".mpq2")),
                      key=lambda p: p.name.lower())
    found = []
    for arc in archives:
        h = H()
        if not storm.SFileOpenArchive(str(arc).encode("mbcs"), 0, 0, c.byref(h)):
            print(f"{arc.name}: open failed")
            continue
        try:
            fh = H()
            if storm.SFileOpenFileEx(h, args.name.encode("mbcs"), 0, c.byref(fh)):
                session = U()
                size = storm.SFileGetFileSize(fh, c.byref(session))
                storm.SFileCloseFile(fh)
                found.append((arc.name, size))
                print(f"{arc.name}: {args.name} ({size} bytes)")
        finally:
            storm.SFileCloseArchive(h)
    print(f"{len(found)} archive(s) carry {args.name}; the client reads the last one")
    if found:
        print(f"effective: {found[-1][0]}")


if __name__ == "__main__":
    main()
