"""Hardlink the author's per-race model patches into the test client Data directory.

Hardlinks share the bytes with the pack on the same volume, so this costs no extra disk and
never modifies the pack. Load order: the stock/author names sort before our own
patch-ZZZZZZZZ.MPQ, which therefore stays the last (highest priority) archive.
"""
import os
import sys
from pathlib import Path

PACK = Path(r"D:\DSH-source\CoA Custom Races\CoA-Custom\files\client")
DATA = Path(r"D:\DSH-source\CoA-Client\test-client-coa64\Data")
NAMES = [
    "patch-ZE1.MPQ", "patch-ZE2.MPQ", "patch-ZE3.MPQ", "patch-ZE9.MPQ",
    "patch-ZEA.MPQ", "patch-ZES.MPQ", "patch-ZHA.MPQ", "patch-ZHM.MPQ",
    "patch-ZM.MPQ", "patch-ZVU.MPQ", "patch-ZZT.MPQ", "patch-ZZE.MPQ",
    "patch-ZZR.MPQ", "patch-ZZZ.MPQ", "patch-ZZZA.MPQ", "patch-ZZZC.MPQ",
    "patch-ZZZZZC.MPQ", "patch-ZZZZZZG.MPQ",
    # HD retail material set (about 4.1 GB): the CharSections rows reference HD skin/hair textures
    # that the non-HD archives do not carry. These names sort before our patch-ZZZZZZZZ.MPQ, so our
    # ChrRaces/CharBaseInfo/GlueXML still load last.
    "patch-retail-001.mpq", "patch-retail-002.mpq", "patch-retail-003.mpq",
    "patch-retail-004.mpq", "patch-retail-005.mpq",
]


def main():
    total = 0
    for name in NAMES:
        source = PACK / name
        target = DATA / name
        if not source.is_file():
            print(f"MISSING SOURCE {name}")
            continue
        if target.exists():
            print(f"already present {name}")
            total += target.stat().st_size
            continue
        os.link(source, target)
        size = target.stat().st_size
        total += size
        print(f"linked {name} ({size:,} B)")
    print(f"{len(NAMES)} archive(s), {total:,} B ({total / 1024 ** 3:.2f} GB) visible in Data")


if __name__ == "__main__":
    raise SystemExit(main())
