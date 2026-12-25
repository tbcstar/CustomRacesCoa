#!/usr/bin/env python3
"""r43: early-Lua nil guard for the two shapeshift texture loops in UIParent.lua.

Reads the stock Interface\\FrameXML\\UIParent.lua from Data\\patch-B.MPQ, wraps the
ShapeshiftButtonN.NormalTexture SetWidth/SetHeight pairs (50 and 64 branches) in a
nil guard, and adds the result to Data\\patch-ZZZZZ.mpq (last patch archive loaded).
CoA32.exe / CoA64.exe stay untouched; on 64-bit all 12 buttons exist, so the guard
is always true and behaviour is unchanged."""
import argparse
import ctypes as c
import difflib
import hashlib
import shutil
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[4]
sys.path.insert(0, str(REPO / "client" / "scripts"))
from mpq_tool import load, H, U, DEFAULT_STORM  # noqa: E402

GAME = Path(r"D:\Game\ascension-live - 副本")
PATCH_B = GAME / "Data" / "patch-B.MPQ"
PATCH_Z = GAME / "Data" / "patch-ZZZZZ.mpq"
TASK = Path(__file__).resolve().parents[1]
ARTIFACTS = TASK / "artifacts"
BACKUP_DIR = GAME / "_addon-backups" / "20261225-r43-shapeshift-lua"
BACKUP = BACKUP_DIR / "patch-ZZZZZ.mpq.bak"
NAME = r"Interface\FrameXML\UIParent.lua"
ORIG_SHA = "9004412f464a6622265f45d95cd1e0ff3834ecf61c90d5eac3636bd30e9cf399"

OLD50 = ('\t\t\t\t_G["ShapeshiftButton"..i.."NormalTexture"]:SetWidth(50);\n'
         '\t\t\t\t_G["ShapeshiftButton"..i.."NormalTexture"]:SetHeight(50);\n')
NEW50 = ('\t\t\t\tlocal normalTexture = _G["ShapeshiftButton"..i.."NormalTexture"];\n'
         '\t\t\t\t-- CoA r43: 32-bit counts every rank; buttons exist only up to 12.\n'
         '\t\t\t\tif ( normalTexture ) then\n'
         '\t\t\t\t\tnormalTexture:SetWidth(50);\n'
         '\t\t\t\t\tnormalTexture:SetHeight(50);\n'
         '\t\t\t\tend\n')
OLD64 = ('\t\t\t\t_G["ShapeshiftButton"..i.."NormalTexture"]:SetWidth(64);\n'
         '\t\t\t\t_G["ShapeshiftButton"..i.."NormalTexture"]:SetHeight(64);\n')
NEW64 = ('\t\t\t\tlocal normalTexture = _G["ShapeshiftButton"..i.."NormalTexture"];\n'
         '\t\t\t\t-- CoA r43: 32-bit counts every rank; buttons exist only up to 12.\n'
         '\t\t\t\tif ( normalTexture ) then\n'
         '\t\t\t\t\tnormalTexture:SetWidth(64);\n'
         '\t\t\t\t\tnormalTexture:SetHeight(64);\n'
         '\t\t\t\tend\n')


def extract(storm, archive, name):
    h = H()
    if not storm.SFileOpenArchive(str(archive).encode("mbcs"), 0, 0x100, c.byref(h)):
        raise RuntimeError("cannot open " + str(archive))
    try:
        fh = H()
        if not storm.SFileOpenFileEx(h, name.encode("mbcs"), 0, c.byref(fh)):
            return None
        try:
            size = storm.SFileGetFileSize(fh, None)
            buf = c.create_string_buffer(size)
            rd = U()
            if not storm.SFileReadFile(fh, buf, size, c.byref(rd), None):
                raise RuntimeError("read failed " + name)
            return buf.raw[: rd.value]
        finally:
            storm.SFileCloseFile(fh)
    finally:
        storm.SFileCloseArchive(h)


def add_file(storm, archive, name, data):
    h = H()
    if not storm.SFileOpenArchive(str(archive).encode("mbcs"), 0, 0, c.byref(h)):
        raise RuntimeError("cannot open archive for write: " + str(archive))
    try:
        fh = H()
        if not storm.SFileCreateFile(h, name.encode("mbcs"), 0, len(data), 0, 0x00080000, c.byref(fh)):
            raise RuntimeError("SFileCreateFile failed for " + name)
        if not storm.SFileWriteFile(fh, data, len(data), 0x02):
            raise RuntimeError("SFileWriteFile failed")
        if not storm.SFileFinishFile(fh):
            raise RuntimeError("SFileFinishFile failed")
        if not storm.SFileFlushArchive(h):
            raise RuntimeError("SFileFlushArchive failed")
    finally:
        storm.SFileCloseArchive(h)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--apply", action="store_true", help="also write the member into patch-ZZZZZ.mpq")
    args = ap.parse_args()
    storm = load(DEFAULT_STORM)
    orig = extract(storm, PATCH_B, NAME)
    if orig is None:
        raise SystemExit("UIParent.lua not found in patch-B.MPQ")
    if sha(orig) != ORIG_SHA:
        raise SystemExit("patch-B UIParent.lua hash changed: " + sha(orig))
    text = orig.decode("latin-1")
    for old in (OLD50, OLD64):
        if text.count(old) != 1:
            raise SystemExit("expected exactly one occurrence of snippet, got %d" % text.count(old))
    patched_text = text.replace(OLD50, NEW50, 1).replace(OLD64, NEW64, 1)
    patched = patched_text.encode("latin-1")
    ARTIFACTS.mkdir(parents=True, exist_ok=True)
    (ARTIFACTS / "UIParent.patch-B.lua").write_bytes(orig)
    (ARTIFACTS / "UIParent.r43.lua").write_bytes(patched)
    diff = "".join(difflib.unified_diff(
        text.splitlines(keepends=True), patched_text.splitlines(keepends=True),
        fromfile="patch-B/Interface/FrameXML/UIParent.lua", tofile="r43/Interface/FrameXML/UIParent.lua", n=2))
    (ARTIFACTS / "r43.diff").write_text(diff, encoding="utf-8")
    print("orig  len=%d sha256=%s" % (len(orig), sha(orig)))
    print("patch len=%d sha256=%s" % (len(patched), sha(patched)))
    print(diff)
    if not args.apply:
        print("dry run: artifacts written, archive untouched")
        return
    existing = extract(storm, PATCH_Z, NAME)
    if existing is not None:
        if existing == patched:
            print("already applied: patch-ZZZZZ.mpq member == patched")
            return
        raise SystemExit("patch-ZZZZZ.mpq already has a different UIParent.lua; refusing to overwrite")
    BACKUP_DIR.mkdir(parents=True, exist_ok=True)
    if not BACKUP.exists():
        print("backing up 768 MB archive to", BACKUP)
        shutil.copyfile(PATCH_Z, BACKUP)
        if sha_file(BACKUP) != sha_file(PATCH_Z):
            raise SystemExit("backup hash mismatch; refusing to continue")
    else:
        print("backup exists:", BACKUP)
    before = PATCH_Z.stat().st_size
    print("archive before: size=%d sha256=%s" % (before, sha_file(PATCH_Z)))
    add_file(storm, PATCH_Z, NAME, patched)
    after = PATCH_Z.stat().st_size
    print("archive after : size=%d sha256=%s" % (after, sha_file(PATCH_Z)))
    readback = extract(storm, PATCH_Z, NAME)
    if readback != patched:
        raise SystemExit("readback mismatch after write")
    if sha(extract(storm, PATCH_B, NAME)) != ORIG_SHA:
        raise SystemExit("patch-B changed unexpectedly")
    if extract(storm, PATCH_Z, r"Interface\FrameXML\BonusActionBarFrame.lua") is None:
        raise SystemExit("BonusActionBarFrame.lua missing after write")
    print("verified: patch-ZZZZZ.mpq member == patched UIParent.lua (%d B), patch-B untouched" % len(readback))


def sha_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


if __name__ == "__main__":
    main()
