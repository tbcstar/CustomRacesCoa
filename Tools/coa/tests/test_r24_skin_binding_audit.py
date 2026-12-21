import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS_COA = Path(__file__).resolve().parents[1]
REPO_ROOT = Path(__file__).resolve().parents[3]
if str(TOOLS_COA) not in sys.path:
    sys.path.insert(0, str(TOOLS_COA))

import audit_skin_binding as audit

GEOMETRY_BIN = REPO_ROOT / "races-extras" / "assets" / "client_root" / "EsteriaAppearanceGeometry.bin"
REAL_SKIN_BONE_BYTE_CEILING = 73
REAL_SKIN_ENTRY_COUNT = 28


def section(vcount, bone_count, bone_combo_index=0, bone_influences=1, vstart=0):
    return {
        "id": 0, "vertexStart": vstart, "vertexCount": vcount,
        "indexStart": 0, "indexCount": 0, "boneCount": bone_count,
        "boneComboIndex": bone_combo_index, "boneInfluences": bone_influences,
    }


def build_m2(vertex_indices, weights=None, bone_count=None, bone_combos=None):
    if bone_count is None:
        bone_count = 1 + max(max(v) for v in vertex_indices)
    if bone_combos is None:
        bone_combos = list(range(bone_count))
    bone_offset = 0x100
    vertices_offset = bone_offset + bone_count * 88
    combo_offset = vertices_offset + len(vertex_indices) * 48
    size = combo_offset + len(bone_combos) * 2
    buf = bytearray(size)
    buf[0:4] = b"MD20"
    struct.pack_into("<I", buf, 4, 264)
    struct.pack_into("<II", buf, 0x2C, bone_count, bone_offset)
    struct.pack_into("<II", buf, 0x3C, len(vertex_indices), vertices_offset)
    struct.pack_into("<II", buf, 0x78, len(bone_combos), combo_offset)
    for i in range(bone_count):
        struct.pack_into("<I", buf, bone_offset + i * 88, i)
        struct.pack_into("<H", buf, bone_offset + i * 88 + 8, 0xFFFF)
    for i, idx in enumerate(vertex_indices):
        base = vertices_offset + i * 48
        w = weights[i] if weights else (255, 0, 0, 0)
        struct.pack_into("<4B", buf, base + 12, *w)
        struct.pack_into("<4B", buf, base + 16, *idx)
    struct.pack_into("<%dH" % len(bone_combos), buf, combo_offset, *bone_combos)
    return bytes(buf)


def build_skin(slot_vertices, bone_slots, sections=None):
    if sections is None:
        top = max((max(b) for b in bone_slots), default=0) + 1
        sections = [section(len(slot_vertices), top)]
    soff = 0x2C
    voff = soff + len(sections) * 48
    boff = (voff + len(slot_vertices) * 2 + 3) & ~3
    buf = bytearray(boff + len(bone_slots) * 4)
    buf[0:4] = b"SKIN"
    struct.pack_into("<II", buf, 0x04, len(slot_vertices), voff)
    struct.pack_into("<II", buf, 0x14, len(bone_slots), boff)
    struct.pack_into("<II", buf, 0x1C, len(sections), soff)
    for i, s in enumerate(sections):
        struct.pack_into("<IHHHHHHH", buf, soff + i * 48,
                         s["id"], s["vertexStart"], s["vertexCount"], s["indexStart"], s["indexCount"],
                         s["boneCount"], s["boneComboIndex"], s["boneInfluences"])
    if slot_vertices:
        struct.pack_into("<%dH" % len(slot_vertices), buf, voff, *slot_vertices)
    for i, bones in enumerate(bone_slots):
        struct.pack_into("<4B", buf, boff + i * 4, *bones)
    return bytes(buf)


def read_geometry_entries():
    data = GEOMETRY_BIN.read_bytes()
    assert data[:4] == b"EAGM", "geometry bin magic"
    count = struct.unpack_from("<I", data, 8)[0]
    off = 12
    rows = []
    for _ in range(count):
        name = data[off:off + 128].split(b"\0", 1)[0].decode("latin1")
        off += 128
        length = struct.unpack_from("<I", data, off)[0]
        off += 4
        rows.append((name, data[off:off + length]))
        off += length
    assert off == len(data), "geometry bin has trailing bytes"
    return rows


class SyntheticAuditTests(unittest.TestCase):
    def test_global_to_local_mapping_mismatch_is_detected(self):
        # combos[1 + 1] == 2 matches data vertex 0; combos[1 + 0] == 3 does not match data vertex 1 (1).
        m2 = audit._parse_m2_bytes(build_m2([(2, 0, 0, 0), (1, 0, 0, 0)], bone_count=4, bone_combos=[0, 3, 2, 1]))
        self.assertTrue(m2["ok"], m2["error"])
        skin = build_skin([0, 1], [(1, 0, 0, 0), (0, 0, 0, 0)], [section(2, 2, bone_combo_index=1)])
        result = audit.audit_skin(m2, skin)
        self.assertFalse(result["ok"], result)
        self.assertEqual(result["pairedCompared"], 2)
        self.assertEqual(result["pairedMismatch"], 1)
        self.assertEqual(result["pairedMatch"], 1)
        self.assertEqual(result["mappedMismatch"], 1)
        self.assertEqual(result["mismatchSamples"][0]["slot"], 1)
        self.assertEqual(result["mismatchSamples"][0]["expectedGlobal"], 3)

    def test_matching_bonecombo_indirection_reports_zero_mismatch(self):
        m2 = audit._parse_m2_bytes(build_m2([(0, 0, 0, 0), (1, 0, 0, 0)], bone_count=4))
        skin = build_skin([0, 1], [(0, 0, 0, 0), (1, 0, 0, 0)], [section(2, 2)])
        result = audit.audit_skin(m2, skin)
        self.assertTrue(result["ok"], result)
        self.assertEqual(result["pairedCompared"], 2)
        self.assertEqual(result["pairedMismatch"], 0)
        self.assertEqual(result["pairedMismatchPct"], 0.0)
        self.assertEqual(result["mismatchSamples"], [])

    def test_skin_byte_at_or_beyond_palette_is_failure(self):
        m2 = audit._parse_m2_bytes(build_m2([(1, 0, 0, 0)], bone_count=2))
        result = audit.audit_skin(m2, build_skin([0], [(2, 0, 0, 0)], [section(1, 2)]))
        self.assertFalse(result["ok"])
        self.assertEqual(result["skinByteOutOfRange"], 1)
        self.assertGreaterEqual(result["maxSkinByte"], 2)
        self.assertIn("palette", result["error"].lower())

    def test_shader_palette_caps_section_bone_count_at_75(self):
        m2 = audit._parse_m2_bytes(build_m2([(0, 0, 0, 0)], bone_count=200, bone_combos=list(range(200))))
        result = audit.audit_skin(m2, build_skin([0], [(80, 0, 0, 0)], [section(1, 100)]))
        self.assertEqual(result["maxPalette"], 75)
        self.assertEqual(result["shaderPaletteLimit"], 75)
        self.assertEqual(result["skinByteOutOfRange"], 1)
        self.assertFalse(result["ok"])

    def test_data_index_beyond_bone_count_is_failure(self):
        m2 = audit._parse_m2_bytes(build_m2([(3, 0, 0, 0)], bone_count=2))
        self.assertTrue(m2["ok"], m2["error"])
        self.assertEqual(m2["dataIndexOutOfRange"], 1)
        result = audit.audit_skin(m2, build_skin([0], [(1, 0, 0, 0)], [section(1, 2)]))
        self.assertFalse(result["ok"])
        self.assertEqual(result["pairedMismatch"], 1)

    def test_missing_bone_combos_is_failure(self):
        m2 = audit._parse_m2_bytes(build_m2([(0, 0, 0, 0)], bone_count=2, bone_combos=[]))
        self.assertTrue(m2["ok"], m2["error"])
        result = audit.audit_skin(m2, build_skin([0], [(0, 0, 0, 0)], [section(1, 2)]))
        self.assertFalse(result["ok"])
        self.assertEqual(result["boneComboIndexMissing"], 1)

    def test_slot_vertex_out_of_range(self):
        m2 = audit._parse_m2_bytes(build_m2([(0, 0, 0, 0)], bone_count=2))
        result = audit.audit_skin(m2, build_skin([0, 9], [(0, 0, 0, 0), (1, 0, 0, 0)], [section(2, 2)]))
        self.assertFalse(result["ok"])
        self.assertEqual(result["slotVertexOutOfRange"], 1)
        self.assertEqual(result["pairedCompared"], 1)

    def test_slot_count_mismatch_is_failure(self):
        m2 = audit._parse_m2_bytes(build_m2([(0, 0, 0, 0)], bone_count=2))
        result = audit.audit_skin(m2, build_skin([0, 0], [(0, 0, 0, 0)], [section(2, 2)]))
        self.assertFalse(result["ok"])
        self.assertIn("slot-count-mismatch", result["error"])
        self.assertEqual(result["slots"], 1)

    def test_zero_weight_influences_are_not_counted(self):
        m2 = audit._parse_m2_bytes(build_m2([(0, 1, 0, 0)], weights=[(255, 0, 0, 0)], bone_count=2))
        skin = build_skin([0], [(0, 1, 0, 0)], [section(1, 2, bone_influences=2)])
        result = audit.audit_skin(m2, skin)
        self.assertTrue(result["ok"], result)
        self.assertEqual(result["pairedCompared"], 1)

    def test_malformed_skin_and_m2_never_raise(self):
        m2 = audit._parse_m2_bytes(build_m2([(0, 1, 0, 0)], bone_count=2))
        short_skin = b"SKIN" + b"\0" * 30
        cases = [
            audit.audit_skin({}, b""),
            audit.audit_skin(None, None),
            audit.audit_skin(m2, b""),
            audit.audit_skin(m2, b"SKIN"),
            audit.audit_skin(m2, b"SKIN" + b"\0" * 20),
            audit.audit_skin(m2, b"NOPE" + b"\0" * 60),
            audit.audit_skin(m2, b"SKIN" + struct.pack("<II", 4, 0x30) + b"\0" * 40),
            audit.audit_skin(m2, short_skin),
            audit.audit_skin(m2, bytearray(60)),
            audit.audit_skin(audit._parse_m2_bytes(b"MD20"), build_skin([0], [(0, 1, 0, 0)])),
            audit.audit_skin(audit._parse_m2_bytes(b""), build_skin([0], [(0, 1, 0, 0)])),
        ]
        for index, result in enumerate(cases):
            self.assertIsInstance(result, dict, index)
            self.assertFalse(result["ok"], index)
            self.assertIsInstance(result["pairedMismatch"], int, index)

    def test_valid_zero_slot_skin_is_accepted(self):
        m2 = audit._parse_m2_bytes(build_m2([(0, 1, 0, 0)], bone_count=2))
        result = audit.audit_skin(m2, build_skin([], []))
        self.assertTrue(result["ok"], result)
        self.assertEqual(result["slots"], 0)
        self.assertIsNone(result["maxSkinByte"])
        self.assertEqual(result["pairedMismatchPct"], 0.0)


class RealGeometryBinTests(unittest.TestCase):
    def test_loader_matches_independent_parse_on_all_28_skins(self):
        self.assertTrue(GEOMETRY_BIN.is_file(), str(GEOMETRY_BIN))
        rows = read_geometry_entries()
        self.assertEqual(len(rows), REAL_SKIN_ENTRY_COUNT)
        names = [name for name, _ in rows]
        self.assertEqual(len(set(names)), REAL_SKIN_ENTRY_COUNT)
        observed_max = 0
        for name, raw in rows:
            self.assertEqual(raw[:4], b"SKIN", name)
            loaded = audit.load_skin_from_geometry_bin(str(GEOMETRY_BIN), name)
            self.assertEqual(loaded, raw, name)
            parsed = audit._parse_skin(loaded)
            self.assertTrue(parsed["ok"], "%s: %s" % (name, parsed["error"]))
            self.assertEqual(len(parsed["slotVertices"]), parsed["boneSlotCount"], name)
            self.assertLessEqual(parsed["maxSkinByte"], REAL_SKIN_BONE_BYTE_CEILING, name)
            self.assertGreaterEqual(len(parsed["sections"]), 1, name)
            observed_max = max(observed_max, parsed["maxSkinByte"])
        self.assertEqual(observed_max, REAL_SKIN_BONE_BYTE_CEILING)
        print("r24 geometry skins=%d maxSkinByte=%d" % (len(rows), observed_max))

    def test_real_female_skin_maps_clean_through_real_bone_combos(self):
        raw = audit.load_skin_from_geometry_bin(str(GEOMETRY_BIN), "highmountaintaurenfemale")
        parsed = audit._parse_skin(raw)
        self.assertTrue(parsed["ok"], parsed["error"])
        slots = parsed["slotVertices"]
        bone_bytes = parsed["boneBytes"]
        data_vertices = max(slots) + 1
        # Build model-global data indices as the inverse of the documented palette mapping:
        # dataIndex == boneCombos[boneComboIndex + skinByte]. Any vertex-buffer consumer must remap.
        need = 1
        for s in parsed["sections"]:
            for j in range(s["vertexStart"], s["vertexStart"] + s["vertexCount"]):
                sb = bone_bytes[j * 4:j * 4 + 4]
                for k in range(min(s["boneInfluences"], 4)):
                    need = max(need, s["boneComboIndex"] + sb[k] + 1)
        # Real boneCombos are a long lookup table; fold it modulo 200 so every global stays a uint8.
        combos = [i % 200 for i in range(need)]
        indices = [(0, 0, 0, 0)] * data_vertices
        weights = [(0, 0, 0, 0)] * data_vertices
        for s in parsed["sections"]:
            for j in range(s["vertexStart"], s["vertexStart"] + s["vertexCount"]):
                sb = bone_bytes[j * 4:j * 4 + 4]
                idx = [combos[s["boneComboIndex"] + sb[k]] if k < s["boneInfluences"] else 0 for k in range(4)]
                w = [255 if k < s["boneInfluences"] else 0 for k in range(4)]
                # Later sections override; identity mapping makes each slot's local byte unique per vertex.
                indices[slots[j]] = tuple(idx)
                weights[slots[j]] = tuple(w)
        m2 = audit._parse_m2_bytes(build_m2(indices, weights=weights, bone_count=need, bone_combos=combos))
        self.assertTrue(m2["ok"], m2["error"])
        result = audit.audit_skin(m2, raw)
        self.assertTrue(result["ok"], result["error"])
        self.assertEqual(result["slots"], 51697)
        self.assertEqual(result["sections"], len(parsed["sections"]))
        self.assertEqual(result["maxPalette"], 65)
        self.assertEqual(result["skinByteOutOfRange"], 0)
        self.assertEqual(result["slotVertexOutOfRange"], 0)
        self.assertGreater(result["pairedCompared"], 0)
        self.assertEqual(result["pairedMismatch"], 0)

    def test_geometry_loader_lookup_and_errors(self):
        blob = audit.load_skin_from_geometry_bin(str(GEOMETRY_BIN), "HIGHMOUNTAINTAURENFEMALE")
        self.assertEqual(blob[:4], b"SKIN")
        parsed = audit._parse_skin(blob)
        self.assertEqual(parsed["boneSlotCount"], 51697)
        self.assertEqual(parsed["maxSkinByte"], 64)
        with self.assertRaises(ValueError):
            audit.load_skin_from_geometry_bin(str(GEOMETRY_BIN), "no-such-skin-xyz")
        with self.assertRaises(ValueError):
            audit.load_skin_from_geometry_bin(str(GEOMETRY_BIN), "")
        with tempfile.TemporaryDirectory() as tmp:
            bad = Path(tmp) / "bad.bin"
            bad.write_bytes(b"NOPE")
            with self.assertRaises(ValueError):
                audit.load_skin_from_geometry_bin(str(bad), "x")
            trunc = Path(tmp) / "trunc.bin"
            trunc.write_bytes(b"EAGM" + struct.pack("<II", 1, 1) + b"\0" * 20)
            with self.assertRaises(ValueError):
                audit.load_skin_from_geometry_bin(str(trunc), "x")
            with self.assertRaises(OSError):
                audit.load_skin_from_geometry_bin(str(Path(tmp) / "missing.bin"), "x")


class LoaderAndCliTests(unittest.TestCase):
    def test_load_m2_missing_or_malformed_file_is_reported(self):
        with tempfile.TemporaryDirectory() as tmp:
            missing = audit.load_m2(str(Path(tmp) / "missing.m2"))
            self.assertFalse(missing["ok"])
            junk = Path(tmp) / "junk.m2"
            junk.write_bytes(b"MD20" + b"\0" * 8)
            loaded = audit.load_m2(str(junk))
            self.assertFalse(loaded["ok"])
            self.assertEqual(loaded["vertices"], [])

    def test_load_skin_file_roundtrip_and_main_exit_codes(self):
        with tempfile.TemporaryDirectory() as tmp:
            m2_path = Path(tmp) / "tiny.m2"
            skin_path = Path(tmp) / "tiny.skin"
            m2_path.write_bytes(build_m2([(0, 1, 0, 0)], bone_count=2, bone_combos=[0, 1]))
            skin_path.write_bytes(build_skin([0], [(0, 0, 0, 0)], [section(1, 2)]))
            self.assertEqual(audit.load_skin_file(str(skin_path)), skin_path.read_bytes())
            self.assertEqual(audit.main(["--m2", str(m2_path), "--skin", str(skin_path)]), 0)
            skin_path.write_bytes(build_skin([0], [(2, 0, 0, 0)], [section(1, 2)]))
            self.assertEqual(audit.main(["--m2", str(m2_path), "--skin", str(skin_path)]), 1)
            self.assertEqual(audit.main(["--m2", str(m2_path)]), 2)
            self.assertEqual(audit.main(["--m2", str(m2_path), "--skin", str(skin_path), "--geometry-bin", str(GEOMETRY_BIN)]), 2)
            self.assertEqual(audit.main(["--m2", str(m2_path), "--geometry-bin", str(GEOMETRY_BIN)]), 2)

    def test_self_test_entry_point(self):
        self.assertEqual(audit.main(["--self-test"]), 0)


if __name__ == "__main__":
    unittest.main()
