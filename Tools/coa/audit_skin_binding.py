#!/usr/bin/env python3
"""Read-only audit: M2 data-vertex bone indices vs Esteria skin slot bone bytes."""
import argparse
import json
import struct
import sys

try:
    from .audit_cape_chains import parse_m2
except ImportError:
    from audit_cape_chains import parse_m2

GEOMETRY_MAGIC = b"EAGM"
GEOMETRY_NAME_LEN = 128
M2_VERTICES_COUNT = 0x3C
M2_VERTICES_OFFSET = 0x40
M2_VERTEX_STRIDE = 48
M2_VERTEX_WEIGHTS = 0x0C
M2_VERTEX_INDICES = 0x10
SKIN_MAGIC = b"SKIN"
SKIN_HEADER_MIN = 0x2C
SKIN_VERTICES_COUNT = 0x04
SKIN_VERTICES_OFFSET = 0x08
SKIN_BONES_COUNT = 0x14
SKIN_BONES_OFFSET = 0x18
SKIN_SECTIONS_COUNT = 0x1C
SKIN_SECTIONS_OFFSET = 0x20
SKIN_SECTION_SIZE = 48
M2_BONECOMBOS_COUNT = 0x78
M2_BONECOMBOS_OFFSET = 0x7C
SHADER_PALETTE_LIMIT = 75  # CM2SceneRender uploads min(section->m_boneCount, 75) bones


def _empty_m2(error=None):
    return {
        "ok": False, "error": error, "boneCount": 0, "numSkinProfiles": 0,
        "bones": [], "boneIndicesById": [], "vertexCount": 0, "vertexOffset": 0,
        "vertices": [], "weights": [], "maxDataIndex": None,
        "maxWeightedIndex": None, "dataIndexOutOfRange": 0,
        "boneCombos": [], "boneComboCount": 0,
    }


def _parse_m2_bytes(data):
    out = _empty_m2()
    base = parse_m2(data)
    out["ok"] = bool(base.get("ok"))
    out["error"] = base.get("error")
    out["boneCount"] = int(base.get("boneCount") or 0)
    out["numSkinProfiles"] = int(base.get("numSkinProfiles") or 0)
    out["bones"] = base.get("bones") or []
    out["boneIndicesById"] = base.get("boneIndicesById") or []
    if not out["ok"]:
        return out
    if len(data) >= M2_BONECOMBOS_OFFSET + 4:
        bc, bo = struct.unpack_from("<II", data, M2_BONECOMBOS_COUNT)
        out["boneComboCount"] = bc
        if bc and (bo < 0 or bo + bc * 2 > len(data)):
            out["ok"] = False
            out["error"] = "truncated-bonecombos(count=%d offset=%d size=%d)" % (bc, bo, len(data))
            return out
        if bc:
            out["boneCombos"] = list(struct.unpack_from("<%dH" % bc, data, bo))
    if len(data) < M2_VERTICES_OFFSET + 4:
        out["ok"] = False
        out["error"] = "truncated-vertices-header(%d)" % len(data)
        return out
    vc, vo = struct.unpack_from("<II", data, M2_VERTICES_COUNT)
    out["vertexCount"] = vc
    out["vertexOffset"] = vo
    if vc == 0:
        return out
    if vo < 0 or vo + vc * M2_VERTEX_STRIDE > len(data):
        out["ok"] = False
        out["error"] = "truncated-vertices(count=%d offset=%d size=%d)" % (vc, vo, len(data))
        return out
    vertices = []
    weights = []
    max_all = 0
    max_weighted = 0
    out_of_range = 0
    bone_count = out["boneCount"]
    for i in range(vc):
        base_off = vo + i * M2_VERTEX_STRIDE
        w = struct.unpack_from("<4B", data, base_off + M2_VERTEX_WEIGHTS)
        idx = struct.unpack_from("<4B", data, base_off + M2_VERTEX_INDICES)
        weights.append(w)
        vertices.append(idx)
        if max(idx) > max_all:
            max_all = max(idx)
        for k in range(4):
            if w[k] > 0:
                if idx[k] > max_weighted:
                    max_weighted = idx[k]
                if bone_count > 0 and idx[k] >= bone_count:
                    out_of_range += 1
    out["vertices"] = vertices
    out["weights"] = weights
    out["maxDataIndex"] = max_all
    out["maxWeightedIndex"] = max_weighted
    out["dataIndexOutOfRange"] = out_of_range
    return out


def load_m2(path):
    try:
        with open(path, "rb") as handle:
            data = handle.read()
    except (OSError, TypeError, ValueError) as exc:
        return _empty_m2("io-error:%s" % exc)
    out = _parse_m2_bytes(data)
    out["path"] = str(path)
    return out


def _parse_skin(skin):
    out = {
        "ok": False, "error": None, "slotVertices": [], "boneBytes": b"",
        "maxSkinByte": None, "vertexCount": 0, "boneSlotCount": 0,
        "sections": [], "sectionCount": 0,
    }
    if skin is None:
        out["error"] = "no-data"
        return out
    try:
        raw = bytes(skin)
    except Exception as exc:
        out["error"] = "not-bytes:%s" % exc
        return out
    if len(raw) < 4:
        out["error"] = "truncated-magic(%d)" % len(raw)
        return out
    if raw[:4] != SKIN_MAGIC:
        out["error"] = "bad-magic:%s" % raw[:4].decode("latin1", "replace")
        return out
    if len(raw) < SKIN_HEADER_MIN:
        out["error"] = "truncated-header(%d)" % len(raw)
        return out
    vc, vo = struct.unpack_from("<II", raw, SKIN_VERTICES_COUNT)
    nb, bo = struct.unpack_from("<II", raw, SKIN_BONES_COUNT)
    out["vertexCount"] = vc
    out["boneSlotCount"] = nb
    if vc and (vo < SKIN_HEADER_MIN or vo + vc * 2 > len(raw)):
        out["error"] = "truncated-vertices(count=%d offset=%d size=%d)" % (vc, vo, len(raw))
        return out
    if nb and (bo < SKIN_HEADER_MIN or bo + nb * 4 > len(raw)):
        out["error"] = "truncated-bones(count=%d offset=%d size=%d)" % (nb, bo, len(raw))
        return out
    sc, so = struct.unpack_from("<II", raw, SKIN_SECTIONS_COUNT)
    out["sectionCount"] = sc
    if sc and (so < SKIN_HEADER_MIN or so + sc * SKIN_SECTION_SIZE > len(raw)):
        out["error"] = "truncated-sections(count=%d offset=%d size=%d)" % (sc, so, len(raw))
        return out
    sections = []
    for i in range(sc):
        sid, vstart, vcount, istart, icount, bcnt, bcombo, binfl = struct.unpack_from(
            "<IHHHHHHH", raw, so + i * SKIN_SECTION_SIZE)
        sections.append({
            "id": sid, "vertexStart": vstart, "vertexCount": vcount,
            "indexStart": istart, "indexCount": icount,
            "boneCount": bcnt, "boneComboIndex": bcombo, "boneInfluences": binfl,
        })
    out["sections"] = sections
    out["slotVertices"] = list(struct.unpack_from("<%dH" % vc, raw, vo)) if vc else []
    out["boneBytes"] = raw[bo:bo + nb * 4] if nb else b""
    out["maxSkinByte"] = max(out["boneBytes"]) if out["boneBytes"] else None
    out["ok"] = True
    return out


def load_skin_file(path):
    with open(path, "rb") as handle:
        return handle.read()


def load_skin_from_geometry_bin(bin_path, needle):
    with open(bin_path, "rb") as handle:
        data = handle.read()
    if len(data) < 12 or data[:4] != GEOMETRY_MAGIC:
        raise ValueError("bad geometry bin magic/header")
    count = struct.unpack_from("<I", data, 8)[0]
    wanted = (needle or "").lower()
    if not wanted:
        raise ValueError("empty skin needle")
    off = 12
    for i in range(count):
        if off + GEOMETRY_NAME_LEN + 4 > len(data):
            raise ValueError("truncated geometry entry %d" % i)
        name = data[off:off + GEOMETRY_NAME_LEN].split(b"\0", 1)[0].decode("latin1")
        off += GEOMETRY_NAME_LEN
        length = struct.unpack_from("<I", data, off)[0]
        off += 4
        if off + length > len(data):
            raise ValueError("truncated geometry skin %d (%s)" % (i, name))
        blob = data[off:off + length]
        off += length
        if wanted in name.lower():
            return blob
    raise ValueError("geometry skin not found: %r" % needle)


def audit_skin(m2, skin):
    """Audit the skin mapping the shader path needs.

    M2 data vertex m_indices are model-global bone numbers. A skin section uploads only
    min(section.boneCount, 75) palette entries drawn from boneCombos[boneComboIndex + i],
    so a vertex buffer index must be the section-local byte skin->m_bones[j][k] and must
    satisfy boneCombos[boneComboIndex + skinByte] == dataIndex (weighted influences).
    """
    m2 = m2 if isinstance(m2, dict) else {}
    parsed = _parse_skin(skin)
    vertices = m2.get("vertices") or []
    weights = m2.get("weights") or []
    combos = m2.get("boneCombos") or []
    data_vertices = int(m2.get("vertexCount") or len(vertices))
    bone_count = int(m2.get("boneCount") or 0)
    slot_vertices = parsed["slotVertices"]
    bone_bytes = parsed["boneBytes"]
    bone_slots = len(bone_bytes) // 4
    slots = min(len(slot_vertices), bone_slots)
    errors = []
    if not m2.get("ok", False):
        errors.append("m2:%s" % (m2.get("error") or "invalid"))
    if not parsed["ok"]:
        errors.append("skin:%s" % (parsed["error"] or "invalid"))
    elif len(slot_vertices) != bone_slots:
        errors.append("slot-count-mismatch(vertices=%d,bones=%d)" % (len(slot_vertices), bone_slots))
    max_data = m2.get("maxDataIndex")
    max_weighted = m2.get("maxWeightedIndex")
    if vertices and max_data is None:
        max_data = max((max(v) for v in vertices), default=0)
    if weights and max_weighted is None:
        max_weighted = 0
        for w, idx in zip(weights, vertices):
            for k in range(4):
                if w[k] > 0 and idx[k] > max_weighted:
                    max_weighted = idx[k]
    data_out_of_range = int(m2.get("dataIndexOutOfRange") or 0)

    compared = 0
    mapped_ok = 0
    mapped_bad = 0
    palette_over = 0
    combo_missing = 0
    slot_vertex_out_of_range = 0
    samples = []
    max_palette = 0
    for section in parsed["sections"]:
        vstart = section["vertexStart"]
        vcount = section["vertexCount"]
        bone_count_section = section["boneCount"]
        bcombo = section["boneComboIndex"]
        binfl = section["boneInfluences"]
        palette = min(bone_count_section, SHADER_PALETTE_LIMIT)
        max_palette = max(max_palette, palette)
        for j in range(vstart, vstart + vcount):
            if j >= slots:
                slot_vertex_out_of_range += 1
                continue
            vi = slot_vertices[j]
            if vi >= data_vertices or vi >= len(vertices):
                slot_vertex_out_of_range += 1
                continue
            sb = bone_bytes[j * 4:j * 4 + 4]
            di = vertices[vi]
            wi = weights[vi] if vi < len(weights) else None
            for k in range(min(binfl, 4)):
                if wi is not None and wi[k] == 0:
                    continue
                compared += 1
                if sb[k] >= palette:
                    palette_over += 1
                    mapped_bad += 1
                else:
                    at = bcombo + sb[k]
                    if at >= len(combos):
                        combo_missing += 1
                        mapped_bad += 1
                    elif combos[at] != di[k]:
                        mapped_bad += 1
                    else:
                        mapped_ok += 1
                if mapped_bad and len(samples) < 3 and (sb[k] >= palette or bcombo + sb[k] >= len(combos) or combos[bcombo + sb[k]] != di[k]):
                    samples.append({
                        "slot": j, "dataVertex": vi, "bone": k,
                        "dataIndices": list(di), "skinBones": list(sb),
                        "palette": palette, "boneComboIndex": bcombo,
                        "expectedGlobal": combos[bcombo + sb[k]] if bcombo + sb[k] < len(combos) else None,
                    })

    if palette_over:
        errors.append("skin-byte-palette-overflow(%d)" % palette_over)
    if combo_missing:
        errors.append("bone-combo-index-missing(%d)" % combo_missing)
    if mapped_bad:
        errors.append("bone-combo-mismatch(%d)" % mapped_bad)
    if slot_vertex_out_of_range:
        errors.append("slot-vertex-range(%d)" % slot_vertex_out_of_range)
    if data_out_of_range:
        errors.append("data-index-range(%d)" % data_out_of_range)
    ok = not errors
    return {
        "schemaVersion": 2,
        "ok": ok,
        "error": "; ".join(errors) if errors else None,
        "slots": slots,
        "sections": len(parsed["sections"]),
        "dataVertices": data_vertices,
        "boneCount": bone_count,
        "maxDataIndex": max_data,
        "maxWeightedIndex": max_weighted,
        "maxSkinByte": parsed["maxSkinByte"],
        "maxPalette": max_palette,
        "shaderPaletteLimit": SHADER_PALETTE_LIMIT,
        # Legacy field names kept for the gate: paired* now means the boneCombos mapping.
        "pairedCompared": compared,
        "pairedMatch": mapped_ok,
        "pairedMismatch": mapped_bad,
        "pairedMismatchPct": round(mapped_bad * 100.0 / compared, 2) if compared else 0.0,
        "mappedCompared": compared,
        "mappedOk": mapped_ok,
        "mappedMismatch": mapped_bad,
        "skinByteOutOfRange": palette_over,
        "boneComboIndexMissing": combo_missing,
        "slotVertexOutOfRange": slot_vertex_out_of_range,
        "dataIndexOutOfRange": data_out_of_range,
        "mismatchSamples": samples,
        "skinError": parsed["error"],
        "m2Error": m2.get("error"),
    }


def _synthetic_m2(vertex_indices, bone_count, bone_combos=None, weights=None):
    bone_offset = 0x100
    vertices_offset = bone_offset + bone_count * 88
    if bone_combos is None:
        bone_combos = list(range(bone_count))
    combo_offset = vertices_offset + len(vertex_indices) * M2_VERTEX_STRIDE
    size = combo_offset + len(bone_combos) * 2
    buf = bytearray(size)
    buf[0:4] = b"MD20"
    struct.pack_into("<I", buf, 4, 264)
    struct.pack_into("<II", buf, 0x2C, bone_count, bone_offset)
    struct.pack_into("<II", buf, M2_VERTICES_COUNT, len(vertex_indices), vertices_offset)
    struct.pack_into("<II", buf, M2_BONECOMBOS_COUNT, len(bone_combos), combo_offset)
    for i in range(bone_count):
        struct.pack_into("<I", buf, bone_offset + i * 88, i)
        struct.pack_into("<H", buf, bone_offset + i * 88 + 8, 0xFFFF)
    for i, idx in enumerate(vertex_indices):
        base = vertices_offset + i * M2_VERTEX_STRIDE
        w = weights[i] if weights else (255, 0, 0, 0)
        struct.pack_into("<4B", buf, base + M2_VERTEX_WEIGHTS, *w)
        struct.pack_into("<4B", buf, base + M2_VERTEX_INDICES, *idx)
    struct.pack_into("<%dH" % len(bone_combos), buf, combo_offset, *bone_combos)
    return bytes(buf)


def _synthetic_skin(slot_vertices, bone_slots, sections=None):
    if sections is None:
        sections = [{
            "id": 0, "vertexStart": 0, "vertexCount": len(slot_vertices),
            "indexStart": 0, "indexCount": 0, "boneCount": max(1, (max((max(b) for b in bone_slots), default=0)) + 1),
            "boneComboIndex": 0, "boneInfluences": 1,
        }]
    soff = 0x2C
    voff = soff + len(sections) * SKIN_SECTION_SIZE
    boff = (voff + len(slot_vertices) * 2 + 3) & ~3
    buf = bytearray(boff + len(bone_slots) * 4)
    buf[0:4] = b"SKIN"
    struct.pack_into("<II", buf, SKIN_VERTICES_COUNT, len(slot_vertices), voff)
    struct.pack_into("<II", buf, SKIN_BONES_COUNT, len(bone_slots), boff)
    struct.pack_into("<II", buf, SKIN_SECTIONS_COUNT, len(sections), soff)
    for i, section in enumerate(sections):
        struct.pack_into("<IHHHHHHH", buf, soff + i * SKIN_SECTION_SIZE,
                         section["id"], section["vertexStart"], section["vertexCount"],
                         section["indexStart"], section["indexCount"], section["boneCount"],
                         section["boneComboIndex"], section["boneInfluences"])
    if slot_vertices:
        struct.pack_into("<%dH" % len(slot_vertices), buf, voff, *slot_vertices)
    for i, bones in enumerate(bone_slots):
        struct.pack_into("<4B", buf, boff + i * 4, *bones)
    return bytes(buf)


def _self_test():
    # One section maps global bone 2 through skin byte 1 at boneComboIndex 1 (combos [0,3,2,1]),
    # and slot 1 fails: skin byte 0 selects global 0 while the vertex asks for global 1.
    m2 = _parse_m2_bytes(_synthetic_m2([(2, 0, 0, 0), (1, 0, 0, 0)], 4, bone_combos=[0, 3, 2, 1]))
    assert m2["ok"], m2["error"]
    skin = _synthetic_skin([0, 1], [(1, 0, 0, 0), (0, 0, 0, 0)], sections=[{
        "id": 0, "vertexStart": 0, "vertexCount": 2, "indexStart": 0, "indexCount": 0,
        "boneCount": 2, "boneComboIndex": 1, "boneInfluences": 1,
    }])
    result = audit_skin(m2, skin)
    assert not result["ok"], result
    assert result["pairedCompared"] == 2 and result["pairedMismatch"] == 1, result
    assert result["pairedMatch"] == 1, result
    assert result["mismatchSamples"][0]["slot"] == 1, result
    assert result["mismatchSamples"][0]["expectedGlobal"] == 3, result
    matching = audit_skin(m2, _synthetic_skin([0], [(1, 0, 0, 0)], sections=[{
        "id": 0, "vertexStart": 0, "vertexCount": 1, "indexStart": 0, "indexCount": 0,
        "boneCount": 2, "boneComboIndex": 1, "boneInfluences": 1,
    }]))
    assert matching["pairedMismatch"] == 0 and matching["ok"], matching
    # Palette cap: section.boneCount 100 -> only min(100, 75) = 75 shader slots; byte 80 overflows.
    m2wide = _parse_m2_bytes(_synthetic_m2([(0, 0, 0, 0)], 200, bone_combos=list(range(200))))
    wide = audit_skin(m2wide, _synthetic_skin([0], [(80, 0, 0, 0)], sections=[{
        "id": 0, "vertexStart": 0, "vertexCount": 1, "indexStart": 0, "indexCount": 0,
        "boneCount": 100, "boneComboIndex": 0, "boneInfluences": 1,
    }]))
    assert wide["skinByteOutOfRange"] == 1 and wide["maxPalette"] == 75 and not wide["ok"], wide
    malformed = [
        audit_skin({}, b""),
        audit_skin(m2, b"SKIN"),
        audit_skin(m2, b"SKIN" + b"\0" * 20),
        audit_skin(m2, _synthetic_skin([0, 1], [(0, 0, 0, 0)])),
        audit_skin(_parse_m2_bytes(b"MD20"), skin),
        audit_skin({"ok": True, "boneCount": 0, "vertexCount": 0, "vertices": [], "weights": []},
                    _synthetic_skin([], [])),
    ]
    assert all(isinstance(item, dict) for item in malformed)
    assert all(not item["ok"] for item in malformed[:5]), malformed
    print(json.dumps({"selfTest": True, "pairedMismatch": result["pairedMismatch"],
                      "paletteLimit": wide["maxPalette"], "malformed": len(malformed)}))
    return 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--m2", help="path to the data .m2 file")
    parser.add_argument("--skin", help="path to a .skin profile")
    parser.add_argument("--geometry-bin", help="EsteriaAppearanceGeometry.bin")
    parser.add_argument("--skin-name", help="substring of the geometry entry name")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args(argv)
    if args.self_test:
        return _self_test()
    if not args.m2 or (bool(args.skin) == bool(args.geometry_bin)):
        print(json.dumps({"ok": False, "error": "need --m2 and exactly one of --skin / --geometry-bin"}))
        return 2
    if args.geometry_bin:
        if not args.skin_name:
            print(json.dumps({"ok": False, "error": "--geometry-bin needs --skin-name"}))
            return 2
        try:
            skin = load_skin_from_geometry_bin(args.geometry_bin, args.skin_name)
        except (OSError, ValueError) as exc:
            print(json.dumps({"ok": False, "error": str(exc)}))
            return 2
    else:
        try:
            skin = load_skin_file(args.skin)
        except OSError as exc:
            print(json.dumps({"ok": False, "error": str(exc)}))
            return 2
    result = audit_skin(load_m2(args.m2), skin)
    result["m2"] = args.m2
    result["skin"] = args.skin or (args.geometry_bin + "#" + args.skin_name)
    print(json.dumps(result, ensure_ascii=False, sort_keys=True))
    return 0 if result["ok"] else 1


if __name__ == "__main__":
    sys.exit(main())
