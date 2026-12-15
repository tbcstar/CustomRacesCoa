"""Build waystone.ico from the verified icon set (dist-new/icon-verify-20261204a).

This is the ONLY source of the CoA64 window/exe icon. Run before every 64-bit
client build, or let CMake regenerate it at configure time:
    py -3.12 scripts/make_waystone_icon.py --out src/customracescoa/waystone.ico
Use --check to verify an existing .ico embeds exactly these frames.
"""
from __future__ import annotations
import argparse, hashlib, struct, sys
from pathlib import Path

VERIFY_DIR = Path(__file__).resolve().parent.parent / "dist-new" / "icon-verify-20261204a"
SIZES = (16, 24, 32, 48, 64, 128, 256)

def load_frames(verify_dir: Path) -> list[tuple[int, bytes]]:
    frames = []
    for s in SIZES:
        p = verify_dir / f"size-{s:03d}.png"
        data = p.read_bytes()
        if data[:8] != b"\x89PNG\r\n\x1a\n":
            raise SystemExit(f"not a PNG: {p}")
        w, h = struct.unpack(">II", data[16:24])
        if (w, h) != (s, s):
            raise SystemExit(f"{p.name}: expected {s}x{s}, got {w}x{h}")
        frames.append((s, data))
    return frames

def build_ico(frames: list[tuple[int, bytes]]) -> bytes:
    header = struct.pack("<HHH", 0, 1, len(frames))
    offset = 6 + 16 * len(frames)
    entries, blobs = [], []
    for s, data in frames:
        b = 0 if s >= 256 else s
        entries.append(struct.pack("<BBBBHHII", b, b, 0, 0, 1, 32, len(data), offset))
        blobs.append(data)
        offset += len(data)
    return header + b"".join(entries) + b"".join(blobs)

def ico_frames(ico: bytes) -> list[tuple[int, bytes]]:
    _, typ, cnt = struct.unpack_from("<HHH", ico, 0)
    if typ != 1:
        raise SystemExit("not an .ico")
    out = []
    for i in range(cnt):
        w, h, _, _, _, _, sz, off = struct.unpack_from("<BBBBHHII", ico, 6 + i * 16)
        out.append((w or 256, ico[off:off + sz]))
    return out

def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--verify-dir", type=Path, default=VERIFY_DIR)
    ap.add_argument("--out", type=Path, default=Path(__file__).resolve().parent.parent / "src" / "customracescoa" / "waystone.ico")
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    frames = load_frames(a.verify_dir)
    want = build_ico(frames)
    if a.check:
        cur = a.out.read_bytes() if a.out.exists() else b""
        if cur != want:
            print(f"MISMATCH: {a.out} is not built from {a.verify_dir}", file=sys.stderr)
            return 1
        print(f"OK: {a.out} == ICO built from {a.verify_dir} ({len(want)} bytes)")
        return 0
    a.out.write_bytes(want)
    print(f"wrote {a.out} ({len(want)} bytes) sha256={hashlib.sha256(want).hexdigest()}")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
