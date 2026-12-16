#!/usr/bin/env python3
"""Reproduce the 32-bit Extensions.dll HWID digests for a captured tail.

Each component digest is

    digest = HMAC-SHA256(key, byte(kind) || identity_ascii)      # identity without NUL

The 32-byte key is embedded in the client: see `kHmacKey` in
`WoW/Source/WowServices/HwidTrailer.cpp`, reverse-engineered from the 32-bit
Extensions.dll .rdata (VA 0x106694C4, right after the "CHW1 " literal).
This script deliberately does NOT contain the key - pass it in:

    set HWID_KEY_HEX=<64 hex chars copied from kHmacKey>
    python repro_hwid.py --trailer tail.bin

    # or per run
    python repro_hwid.py --key-hex <64 hex> --trailer tail.bin

Without --trailer the script only prints the digests it derives; with it, the
values are compared component by component.

Identities default to the sample machine documented in
docs/client-hwid-phase2-alignment.md; override any of them with
--identity KIND=TEXT (repeatable) to check another machine.
"""

import argparse
import hashlib
import hmac
import os
import struct
import sys

# Sample identities (developed against one machine; see the doc for the rules).
SAMPLE = {
    1: "DAB963CE854EFD124D4D60CF84A91E48",
    2: "240943671803464",
    3: "0025_384B_41BA_8A1C.",
    4: "F05AA79D299414EC45E4917129667FEFCBEFEEB55E0C30C3B1D2A5D4CDED798D",
    5: "60CF84A91E48",
}

NAMES = {1: "SystemUuid", 2: "Baseboard", 3: "SystemDisk", 4: "Tpm", 5: "PrimaryMac"}


def digest(key, kind, identity):
    return hmac.new(key, bytes([kind]) + identity.encode("ascii"), hashlib.sha256).digest()


def parse_trailer(raw):
    """[ver][platform][count] + count*(kind+32) + [payloadLen LE16] + "CHW1"."""
    if len(raw) < 3 + 33 + 6 or raw[-4:] != b"CHW1":
        raise SystemExit("not an HWID tail: %d bytes, magic %r" % (len(raw), raw[-4:]))
    payload_len = struct.unpack("<H", raw[-6:-4])[0]
    body = raw[:-6]
    ver, platform, count = body[0], body[1], body[2]
    if payload_len != 3 + 33 * count or len(body) != payload_len:
        raise SystemExit("payload length mismatch: field=%d bytes=%d count=%d" % (payload_len, len(body), count))
    comps = {}
    for i in range(count):
        off = 3 + 33 * i
        comps[body[off]] = body[off + 1:off + 33]
    return ver, platform, comps


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--key-hex", help="32-byte key as hex; defaults to $HWID_KEY_HEX")
    ap.add_argument("--trailer", help="raw tail bytes captured from a login (no packet header)")
    ap.add_argument("--identity", action="append", default=[],
                    help="KIND=TEXT identity override, repeatable (1..5)")
    args = ap.parse_args(argv)

    key_hex = args.key_hex or os.environ.get("HWID_KEY_HEX", "")
    key_hex = key_hex.replace(" ", "").replace("0x", "")
    if len(key_hex) != 64:
        raise SystemExit("need a 32-byte key: pass --key-hex or set HWID_KEY_HEX (64 hex chars, from kHmacKey)")
    key = bytes.fromhex(key_hex)

    identities = dict(SAMPLE)
    for item in args.identity:
        kind_text, _, text = item.partition("=")
        kind = int(kind_text)
        if kind not in NAMES:
            raise SystemExit("unknown kind %r" % kind_text)
        identities[kind] = text

    comps = {}
    if args.trailer:
        raw = open(args.trailer, "rb").read()
        ver, platform, comps = parse_trailer(raw)
        print("trailer %s: %d bytes, ver=%d platform=%d count=%d" % (args.trailer, len(raw), ver, platform, len(comps)))

    print("\nkind name        identity                                                  digest")
    ok = True
    for kind in sorted(identities):
        text = identities[kind]
        calc = digest(key, kind, text)
        line = "%-4d %-11s %-46s %s" % (kind, NAMES[kind], text, calc.hex().upper())
        if comps:
            stored = comps.get(kind)
            if stored is None:
                line += "  MISSING in trailer"
                ok = False
            elif stored == calc:
                line += "  MATCH"
            else:
                line += "  MISMATCH trailer=%s" % stored.hex().upper()
                ok = False
        print(line)

    if comps:
        extra = sorted(set(comps) - set(identities))
        if extra:
            print("\nkinds present in the trailer but not compared: %s" % extra)
        print("\nall compared components match:", ok)
        return 0 if ok else 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))