#!/usr/bin/env python3
"""Small StormLib-based MPQ helper for the CoA client test patches.

Uses our x64 build of StormLib (build-stormlib/Release/StormLib.dll); override with --stormlib.
Read-only for existing archives; `create` builds a new archive from a directory.

  py -3.12 mpq_tool.py list    --archive <mpq> [--filter text]
  py -3.12 mpq_tool.py find    --archive <mpq> [--name "Character\\..."]
  py -3.12 mpq_tool.py extract --archive <mpq> --name "DBFilesClient\\ChrRaces.dbc" --out <file>
  py -3.12 mpq_tool.py create  --archive <new.mpq> --dir <folder> [--max-files 4096]
"""
from __future__ import annotations

import argparse
import ctypes as c
import sys
from pathlib import Path

DEFAULT_STORM = Path(r"D:\DSH-source\CoA-Client\build-stormlib\Release\StormLib.dll")

H, U = c.c_void_p, c.c_uint32
# StormLib opens an archive read/write when no flags are given, which fails while the game has the
# file open; read-only operations ask for MPQ_OPEN_READ_ONLY instead.
MPQ_OPEN_READ_ONLY = 0x00000100


class FindData(c.Structure):
    _fields_ = [
        ("cFileName", c.c_char * 260),
        ("szPlainName", c.c_char_p),
        ("dwHashIndex", U),
        ("dwBlockIndex", U),
        ("dwFileSize", U),
        ("dwFileFlags", U),
        ("dwCompSize", U),
        ("dwFileTimeLo", U),
        ("dwFileTimeHi", U),
        ("lcLocale", U),
        ("dwCrc32", U),
        ("dwDataOffset", U),
    ]


def load(path: Path):
    storm = c.WinDLL(str(path), use_last_error=True)
    sigs = [
        ("SFileOpenArchive", [c.c_char_p, U, U, c.POINTER(H)], c.c_bool),
        ("SFileCloseArchive", [H], c.c_bool),
        ("SFileFindFirstFile", [H, c.c_char_p, c.POINTER(FindData), c.c_char_p], H),
        ("SFileFindNextFile", [H, c.POINTER(FindData)], c.c_bool),
        ("SFileFindClose", [H], c.c_bool),
        ("SFileOpenFileEx", [H, c.c_char_p, U, c.POINTER(H)], c.c_bool),
        ("SFileGetFileSize", [H, c.POINTER(U)], U),
        ("SFileReadFile", [H, c.c_void_p, U, c.POINTER(U), H], c.c_bool),
        ("SFileCloseFile", [H], c.c_bool),
        ("SFileCreateArchive", [c.c_char_p, U, U, c.POINTER(H)], c.c_bool),
        ("SFileCreateFile", [H, c.c_char_p, c.c_uint64, U, U, U, c.POINTER(H)], c.c_bool),
        ("SFileWriteFile", [H, c.c_void_p, U, U], c.c_bool),
        ("SFileFinishFile", [H], c.c_bool),
        ("SFileAddListFile", [H, c.c_char_p], c.c_uint32),
        ("SFileFlushArchive", [H], c.c_bool),
    ]
    for name, args, res in sigs:
        fn = getattr(storm, name)
        fn.argtypes = args
        fn.restype = res
    return storm


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--stormlib", type=Path, default=DEFAULT_STORM)
    sub = ap.add_subparsers(dest="cmd", required=True)

    for name in ("list", "find", "extract"):
        p = sub.add_parser(name)
        p.add_argument("--archive", type=Path, required=True)
        p.add_argument("--filter", default="")
        p.add_argument("--name", default="")
        p.add_argument("--out", type=Path)

    p = sub.add_parser("create")
    p.add_argument("--archive", type=Path, required=True)
    p.add_argument("--dir", type=Path, required=True)
    p.add_argument("--max-files", type=int, default=4096)

    args = ap.parse_args(argv)
    storm = load(args.stormlib)
    if args.cmd == "create":
        return create(storm, args)

    h = H()
    if not storm.SFileOpenArchive(str(args.archive).encode("mbcs"), 0, MPQ_OPEN_READ_ONLY, c.byref(h)):
        print(f"cannot open {args.archive}")
        return 1
    try:
        return read_cmd(storm, h, args)
    finally:
        storm.SFileCloseArchive(h)


def read_cmd(storm, h, args):
    if args.cmd == "extract":
        fh = H()
        if not storm.SFileOpenFileEx(h, args.name.encode("mbcs"), 0, c.byref(fh)):
            print(f"not found: {args.name}")
            return 1
        try:
            size = storm.SFileGetFileSize(fh, None)
            buf = c.create_string_buffer(size)
            read = U()
            if not storm.SFileReadFile(fh, buf, size, c.byref(read), None):
                print("read failed")
                return 1
            args.out.parent.mkdir(parents=True, exist_ok=True)
            args.out.write_bytes(buf.raw[: read.value])
            print(f"wrote {args.out} ({read.value} bytes)")
            return 0
        finally:
            storm.SFileCloseFile(fh)

    pattern = (args.name or "*").encode("mbcs")
    fd = FindData()
    found = storm.SFileFindFirstFile(h, pattern, c.byref(fd), None)
    if not found:
        print("no matches")
        return 0
    count = 0
    try:
        while True:
            name = fd.cFileName.decode(errors="replace")
            if args.filter.lower() in name.lower():
                print(f"{fd.dwFileSize:>10}  {name}")
                count += 1
            if not storm.SFileFindNextFile(found, c.byref(fd)):
                break
    finally:
        storm.SFileFindClose(found)
    print(f"# {count} match(es)")
    return 0


def create(storm, args):
    if args.archive.exists():
        print(f"refusing to overwrite {args.archive}")
        return 1
    args.archive.parent.mkdir(parents=True, exist_ok=True)
    h = H()
    if not storm.SFileCreateArchive(str(args.archive).encode("mbcs"), 0, args.max_files, c.byref(h)):
        print("cannot create archive")
        return 1
    names = []
    try:
        for path in sorted(args.dir.rglob("*")):
            if not path.is_file() or path.name.startswith("("):
                continue
            rel = path.relative_to(args.dir).as_posix().replace("/", "\\")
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
        tmp = args.archive.with_suffix(".listfile.txt")
        tmp.write_text("\r\n".join(names) + "\r\n", encoding="ascii")
        storm.SFileAddListFile(h, str(tmp).encode("mbcs"))
        tmp.unlink(missing_ok=True)
        storm.SFileFlushArchive(h)
        print(f"created {args.archive} with {len(names)} file(s)")
        return 0
    finally:
        storm.SFileCloseArchive(h)


if __name__ == "__main__":
    raise SystemExit(main())
