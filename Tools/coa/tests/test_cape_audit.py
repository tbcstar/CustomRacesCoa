#!/usr/bin/env python3
"""Synthetic M2/skin bytes for Tools/coa/audit_cape_chains.py: every Detect criterion is pinned."""
import json
import os
import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))
import audit_cape_chains as audit  # noqa: E402

BONE_STRIDE = 88
HEADER_MIN = 0x48
DEFAULT_Z = (2.0, 1.7, 1.4, 1.1, 0.8)


def build_m2(bones, num_profiles=1, version=274, lookup=None):
    bone_offset = HEADER_MIN
    size = bone_offset + BONE_STRIDE * len(bones)
    extra = b""
    lookup_offset = 0
    if lookup is not None:
        lookup_offset = size
        extra = struct.pack("<%dH" % len(lookup), *lookup)
        size += len(extra)
    buf = bytearray(size)
    buf[0:4] = b"MD20"
    struct.pack_into("<I", buf, 4, version)
    struct.pack_into("<II", buf, 0x2C, len(bones), bone_offset)
    struct.pack_into("<II", buf, 0x34, len(lookup) if lookup is not None else 0, lookup_offset)
    struct.pack_into("<I", buf, 0x44, num_profiles)
    for i, bone in enumerate(bones):
        base = bone_offset + i * BONE_STRIDE
        struct.pack_into("<II", buf, base, bone["boneId"], bone.get("flags", 0))
        parent = bone.get("parent", -1)
        struct.pack_into("<H", buf, base + 0x08, 0xFFFF if parent < 0 else parent)
        x, y, z = bone.get("pivot", (0.0, 0.0, 0.0))
        struct.pack_into("<3f", buf, base + 0x4C, x, y, z)
    if extra:
        buf[lookup_offset:lookup_offset + len(extra)] = extra
    return bytes(buf)


def build_skin(raw_ids):
    offset = 0x24
    buf = bytearray(offset + 48 * len(raw_ids))
    buf[0:4] = b"SKIN"
    struct.pack_into("<II", buf, 0x1C, len(raw_ids), offset)
    for i, raw in enumerate(raw_ids):
        struct.pack_into("<I", buf, offset + 48 * i, raw)
    return bytes(buf)


def make_bones(bone_count=12, indices=None, zs=None, ys=None, parents=None):
    if indices is None:
        indices = list(range(2, 7))
    zs = list(DEFAULT_Z if zs is None else zs)
    ys = list([0.0] * 5 if ys is None else ys)
    bones = [{"boneId": 4, "parent": -1, "pivot": (0.0, 0.0, 0.5)}]
    for i in range(1, bone_count):
        bones.append({"boneId": 300 + i, "parent": -1, "pivot": (0.0, 0.0, 0.0)})
    for k, idx in enumerate(indices):
        if parents is not None:
            parent = parents[k]
        else:
            parent = max(0, indices[0] - 1) if k == 0 else indices[k - 1]
        bones[idx] = {"boneId": 36 + k, "parent": parent, "pivot": (-0.4, ys[k], zs[k])}
    return bones


def detect(bones, **extra):
    model = {"boneCount": extra.pop("bone_count", len(bones)), "bones": bones}
    model.update(extra)
    return audit.detect_chain(model)


def next_f32(value):
    bits = struct.unpack("<I", struct.pack("<f", value))[0]
    return struct.unpack("<f", struct.pack("<I", bits + 1))[0]


class CapeDetectChainTest(unittest.TestCase):
    def test_good_chain_reports_keys_tips_spine_and_flare(self):
        v = detect(make_bones())
        self.assertTrue(v["eligible"])
        self.assertTrue(v["found"])
        self.assertIsNone(v["skip"])
        self.assertFalse(v["appended"])
        self.assertEqual(v["rest"], "flare")
        self.assertEqual([k["index"] for k in v["keys"]], [2, 3, 4, 5, 6])
        self.assertEqual([k["key"] for k in v["keys"]], [36, 37, 38, 39, 40])
        self.assertEqual([k["parent"] for k in v["keys"]], [1, 2, 3, 4, 5])
        self.assertEqual(v["keys"][0]["pivot"], [-0.4, 0.0, 2.0])
        for k in range(4):
            self.assertEqual(v["tips"][k], v["keys"][k + 1]["pivot"])
        self.assertAlmostEqual(v["tips"][4][2], struct.unpack("<f", struct.pack("<f", 0.8 - 0.27))[0], places=5)
        self.assertTrue(v["spine"]["found"])
        self.assertEqual(v["spine"]["index"], 0)

    def test_missing_key_skips(self):
        bones = make_bones()
        bones[4]["boneId"] = 999
        v = detect(bones)
        self.assertFalse(v["eligible"])
        self.assertEqual(v["skip"], "missing-key:38")
        self.assertEqual(v["missingKeys"], [38])
        self.assertFalse(v["checks"]["keysPresent"])
        self.assertIsNone(v["rest"])
        self.assertIsNone(v["spine"])

    def test_empty_or_tiny_model_skips_without_crash(self):
        v = detect([])
        self.assertFalse(v["eligible"])
        self.assertTrue(v["skip"].startswith("missing-key:"))
        self.assertFalse(audit.detect_chain(None)["eligible"])

    def test_parent_break_skips(self):
        bones = make_bones()
        bones[4]["parent"] = 0
        v = detect(bones)
        self.assertFalse(v["eligible"])
        self.assertEqual(v["skip"], "parent-order:k=2")
        self.assertTrue(v["checks"]["keysPresent"])
        self.assertFalse(v["checks"]["parentOrder"])

    def test_root_parent_range(self):
        bones = make_bones()
        bones[2]["parent"] = 12
        self.assertEqual(detect(bones)["skip"], "root-parent:12")
        bones[2]["parent"] = -1
        v = detect(bones)
        self.assertEqual(v["skip"], "root-parent:-1")
        self.assertFalse(v["checks"]["rootParent"])
        bones[2]["parent"] = 11
        v = detect(bones)
        self.assertTrue(v["eligible"])
        self.assertTrue(v["checks"]["rootParent"])

    def test_pivot_z_margin_is_strict(self):
        bones = make_bones(zs=[1.0, 0.95, 0.6, 0.4, 0.2])
        v = detect(bones)
        self.assertFalse(v["eligible"])
        self.assertEqual(v["skip"], "pivot-z:k=1")
        self.assertFalse(v["checks"]["pivotDescending"])
        bones = make_bones(zs=[1.0, 0.94, 0.6, 0.4, 0.2])
        self.assertTrue(detect(bones)["eligible"])

    def test_pivot_y_limit_is_inclusive_and_first_bone_exempt(self):
        bones = make_bones(ys=[0.0, 0.0, 0.1, 0.0, 0.0])
        self.assertTrue(detect(bones)["eligible"])
        bones = make_bones(ys=[0.0, 0.0, next_f32(0.1), 0.0, 0.0])
        v = detect(bones)
        self.assertFalse(v["eligible"])
        self.assertEqual(v["skip"], "pivot-y:k=2")
        self.assertFalse(v["checks"]["pivotY"])
        self.assertTrue(detect(make_bones(ys=[9.0, 0.0, 0.0, 0.0, 0.0]))["eligible"])
        self.assertTrue(detect(make_bones(ys=[0.0, -0.1, 0.1, -0.1, 0.1]))["eligible"])

    def test_first_duplicate_key_wins(self):
        bones = make_bones()
        bones[1]["boneId"] = 37
        bones[1]["parent"] = -1
        v = detect(bones)
        self.assertEqual(v["keys"][1]["index"], 1)
        self.assertEqual(v["skip"], "parent-order:k=1")
        self.assertFalse(v["eligible"])
        bones = make_bones()
        bones[10]["boneId"] = 37
        bones[10]["parent"] = 9
        v = detect(bones)
        self.assertEqual(v["keys"][1]["index"], 3)
        self.assertTrue(v["eligible"])

    def test_appended_only_for_contiguous_tail_chain(self):
        tail = make_bones(bone_count=12, indices=list(range(7, 12)))
        v = detect(tail)
        self.assertTrue(v["eligible"])
        self.assertTrue(v["appended"])
        self.assertEqual(v["rest"], "customFlare")
        longer = make_bones(bone_count=15, indices=list(range(7, 12)))
        v = detect(longer)
        self.assertTrue(v["eligible"])
        self.assertFalse(v["appended"])
        self.assertEqual(v["rest"], "flare")
        gap = make_bones(bone_count=13, indices=[7, 8, 9, 11, 12])
        v = detect(gap)
        self.assertTrue(v["eligible"])
        self.assertFalse(v["appended"])
        self.assertEqual(v["rest"], "flare")

    def test_geosets_are_recorded_never_gating(self):
        sk = audit.parse_skin(build_skin([0x00010000 | 1502, 0x7FFF0000 | 1507, 1501, 1511, 42]))
        self.assertTrue(sk["ok"])
        self.assertEqual(sk["geosets"], [1502, 1507, 1501, 1511, 42])
        v = detect(make_bones(), geosets=sk["geosets"])
        self.assertTrue(v["eligible"])
        self.assertEqual(v["geosets1502_1510"], [1502, 1507])
        v = detect(make_bones(), geosets=[1502, 1503, 1504, 1505, 1506, 1507, 1508, 1509, 1510])
        self.assertTrue(v["eligible"])
        self.assertEqual(len(v["geosets1502_1510"]), 9)
        self.assertEqual(detect(make_bones())["geosets1502_1510"], [])


class CapeParseTest(unittest.TestCase):
    def test_m2_layout_roundtrip_and_skin_profiles(self):
        m = audit.parse_m2(build_m2(make_bones(), num_profiles=2))
        self.assertTrue(m["ok"])
        self.assertEqual(m["magic"], "MD20")
        self.assertEqual(m["version"], 274)
        self.assertEqual(m["boneCount"], 12)
        self.assertEqual(m["numSkinProfiles"], 2)
        self.assertEqual(m["bones"][2]["boneId"], 36)
        self.assertEqual(m["bones"][2]["parent"], 1)
        self.assertAlmostEqual(m["bones"][5]["pivot"][2], 1.1, places=6)
        self.assertTrue(audit.detect_chain(m)["eligible"])

    def test_spine_lookup_precedence(self):
        lookup = [0] * 5
        lookup[4] = 3
        m = audit.parse_m2(build_m2(make_bones(), lookup=lookup))
        self.assertTrue(m["ok"])
        self.assertEqual(m["boneIndicesById"][4], 3)
        v = audit.detect_chain(m)
        self.assertTrue(v["eligible"])
        self.assertEqual(v["spine"]["index"], 3)
        v = audit.detect_chain({"boneCount": 12, "bones": make_bones()})
        self.assertEqual(v["spine"]["index"], 0)
        no_spine = make_bones()
        no_spine[0]["boneId"] = 777
        v = detect(no_spine)
        self.assertTrue(v["eligible"])
        self.assertFalse(v["spine"]["found"])

    def test_parse_m2_malformed_bytes_never_raise(self):
        self.assertFalse(audit.parse_m2(None)["ok"])
        self.assertFalse(audit.parse_m2(b"")["ok"])
        self.assertFalse(audit.parse_m2(b"XX")["ok"])
        bad = audit.parse_m2(b"XXXX" + b"\0" * 0x50)
        self.assertFalse(bad["ok"])
        self.assertTrue(bad["error"].startswith("bad-magic"))
        short = audit.parse_m2(b"MD20" + b"\0" * 10)
        self.assertFalse(short["ok"])
        self.assertTrue(short["error"].startswith("truncated-header"))
        good = build_m2(make_bones())
        cut = audit.parse_m2(good[:0x60])
        self.assertFalse(cut["ok"])
        self.assertIn("truncated-bones", cut["error"])
        truncated_bones = bytearray(good)
        struct.pack_into("<I", truncated_bones, 0x2C, 9999)
        room = audit.parse_m2(bytes(truncated_bones))
        self.assertFalse(room["ok"])
        self.assertIn("truncated", room["error"])
        zero = audit.parse_m2(b"MD20" + b"\0" * 0x44)
        self.assertEqual(zero["boneCount"], 0)
        self.assertFalse(audit.detect_chain(zero)["eligible"])

    def test_parse_skin_validation(self):
        self.assertFalse(audit.parse_skin(None)["ok"])
        self.assertFalse(audit.parse_skin(b"SKI")["ok"])
        self.assertFalse(audit.parse_skin(b"NOPE" + b"\0" * 0x30)["ok"])
        self.assertFalse(audit.parse_skin(b"SKIN" + b"\0" * 4)["ok"])
        empty = audit.parse_skin(build_skin([]))
        self.assertTrue(empty["ok"])
        self.assertEqual(empty["geosets"], [])
        good = bytearray(build_skin([1502]))
        struct.pack_into("<I", good, 0x1C, 5)
        struct.pack_into("<I", good, 0x20, 0x10000)
        broken = audit.parse_skin(bytes(good))
        self.assertFalse(broken["ok"])
        self.assertIn("truncated-sections", broken["error"])

    def test_skin_name_and_audit_model_roundtrip(self):
        self.assertEqual(audit.skin_name("custom/x/good.m2", 0), "custom/x/good00.skin")
        self.assertEqual(audit.skin_name("custom/x/good.m2", 11), "custom/x/good11.skin")
        calls = []

        def loader(i):
            calls.append(i)
            if i == 0:
                return build_skin([0x00010000 | 1502, 1507, 9])
            return None

        row = audit.audit_model("custom/x/good.m2", "loose:tmp", "loose",
                                build_m2(make_bones(), num_profiles=2), loader)
        self.assertEqual(calls, [0, 1])
        self.assertTrue(row["eligible"])
        self.assertEqual(row["source"], "loose")
        self.assertEqual(row["skinFiles"], ["custom/x/good00.skin"])
        self.assertEqual(row["skinNotes"], ["missing:custom/x/good01.skin"])
        self.assertEqual(row["geosets1502_1510"], [1502, 1507])
        self.assertFalse(row["appended"])
        self.assertEqual(row["rest"], "flare")
        self.assertEqual(len(row["keys"]), 5)
        self.assertTrue(row["spine"]["found"])

    def test_audit_model_truncated_m2_is_skipped_row(self):
        row = audit.audit_model("custom/x/bad.m2", "loose:tmp", "loose", b"MD20abc", lambda i: None)
        self.assertFalse(row["eligible"])
        self.assertTrue(row["skip"].startswith("parse-m2:"))
        self.assertIsNone(row["boneCount"])
        self.assertEqual(row["keys"], [])

    def test_cli_writes_json_and_markdown(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / "root"
            model = root / "custom" / "slimegiant" / "unknown" / "3490792.m2"
            model.parent.mkdir(parents=True)
            model.write_bytes(build_m2(make_bones()))
            Path(str(model)[:-3] + "00.skin").write_bytes(build_skin([0x00010000 | 1502, 1507]))
            out_json = Path(tmp) / "out" / "a.json"
            out_md = Path(tmp) / "out" / "a.md"
            rc = audit.main(["--root", str(root), "--json", str(out_json), "--md", str(out_md)])
            self.assertEqual(rc, 0)
            report = json.loads(out_json.read_text(encoding="utf-8"))
            md = out_md.read_text(encoding="utf-8")
            s = report["summary"]
            self.assertEqual(s["modelsScanned"], 1)
            self.assertEqual(s["eligibleCount"], 1)
            self.assertEqual(s["appendedCount"], 0)
            self.assertEqual(s["geosetHits"]["1502"], 1)
            self.assertEqual(s["geosetHits"]["1507"], 1)
            self.assertEqual(s["geosetHits"]["1510"], 0)
            self.assertEqual(report["eligible"][0]["race"], "Slime Giant")
            self.assertEqual(report["eligible"][0]["raceIds"], [104])
            self.assertEqual(report["eligible"][0]["geosets1502_1510"], [1502, 1507])
            self.assertIn("3490792.m2", md)
            self.assertIn("1502", md)
            self.assertIn("missing-model", md)
            self.assertIn("复算命令", md)
            self.assertEqual(len(report["roots"]), 1)
            self.assertEqual(report["roots"][0]["kind"], "loose-dir")
            self.assertEqual(report["roots"][0]["models"], 1)


if __name__ == "__main__":
    unittest.main()
