#!/usr/bin/env python3
"""Build the cumulative CoA Custom race patch MPQ from the staging directory.

The patch is rebuilt from ``.tmp-mpq-test/p1-stage`` (race models, textures, the character
creation DBCs, CharacterCreate.lua and the race-selection icons) so every batch ships the same
cumulative patch. Skips the staged ``(listfile)`` and lets StormLib write one from the names.

  py -3.12 make_race_patch.py [out.mpq] [--stage DIR]
"""
import argparse
import ctypes as c
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from mpq_tool import H, U, load  # noqa: E402

STORM = Path(r"D:\DSH-source\CoA-Client\build-stormlib\Release\StormLib.dll")
DEFAULT_STAGE = Path(r"D:\DSH-source\CoA-Client\.tmp-mpq-test\p1-stage")
DEFAULT_OUT = Path(r"D:\DSH-source\CoA-Client\test-client-coa64\Data\patch-ZZZZZZZZ.MPQ")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out", nargs="?", type=Path, default=DEFAULT_OUT)
    ap.add_argument("--stage", type=Path, default=DEFAULT_STAGE)
    args = ap.parse_args()
    if not args.stage.is_dir():
        raise SystemExit(f"no staging directory: {args.stage}")

    storm = load(STORM)
    if args.out.exists():
        args.out.unlink()
    h = H()
    if not storm.SFileCreateArchive(str(args.out).encode("mbcs"), 0, 4096, c.byref(h)):
        print("create failed")
        return 1
    names = []
    total = 0
    try:
        for path in sorted(args.stage.rglob("*")):
            if not path.is_file() or path.name.startswith("("):
                continue
            rel = path.relative_to(args.stage).as_posix().replace("/", "\\")
            data = path.read_bytes()
            fh = H()
            if not storm.SFileCreateFile(h, rel.encode("mbcs"), 0, len(data), 0, 0x00080000,
                                         c.byref(fh)):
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
        tmp = args.out.with_suffix(".listfile.txt")
        tmp.write_text("\r\n".join(names) + "\r\n", encoding="ascii")
        storm.SFileAddListFile(h, str(tmp).encode("mbcs"))
        tmp.unlink()
        storm.SFileFlushArchive(h)
    finally:
        storm.SFileCloseArchive(h)
    print(f"created {args.out} with {len(names)} file(s), {total / 1024 / 1024:.1f} MB of data")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
