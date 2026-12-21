# r25 gate (offline): both procedural paths (0x100 BindAxisScale, post-multiplied twist) must weld the
# joint at the image of the rest pivot, and that anchor must close the scaled-joint gap on real models.
# Anchoring at the joint (the r24 delivery) re-applies the parent chain, so the gap stays about 1 m.
import math
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", "..", ".."))
M2_CPP = os.path.join(ROOT, "Engine", "Source", "Model2", "M2Model.cpp")
M2_H = os.path.join(ROOT, "Engine", "Source", "Model2", "M2Model.h")
SHAPE = os.path.join(ROOT, "Engine", "Source", "Retail", "BodyShape.h")
GEOMETRY = "races-extras/assets/client_root/EsteriaAppearanceGeometry.bin"
FIXTURES = os.environ.get("Q25_M2_DIR", "C:/Users/yuan/AppData/Local/Temp")
MODELS = ("highmountaintaurenfemale", "highmountaintaurenmale")
GAP_TOL = 1e-4
FAILS = []


def fail(msg):
    FAILS.append(msg)
    print("FAIL " + msg)


def read(path):
    with open(path, "r", encoding="utf-8", errors="replace") as handle:
        return handle.read()


def source_anchor():
    """The subtracted point decides the mode: restPivot is correct, joint is the r24 defect."""
    src = read(M2_CPP)
    start = src.find("if (bindAxisScale || anchorJoint)")
    if start < 0:
        fail("M2Model.cpp has no shared weld block (if (bindAxisScale || anchorJoint))")
        return None
    block = src[start:start + 1600]
    hit = re.search(r"C3Vector\s+at\s*=\s*([A-Za-z_][A-Za-z0-9_]*)\s*\*\s*boneMatrix\s*;", block)
    if not hit:
        fail("the weld block computes no anchor (C3Vector at = ... * boneMatrix;)")
        return None
    return hit.group(1)


def check_intent():
    cpp = read(M2_CPP)
    hdr = read(M2_H)
    shape = read(SHAPE)
    if "anchorJoint = (bone->m_proceduralFlags & 1) != 0;" not in cpp:
        fail("the post-multiplied path ignores the anchor intent bit")
    if "bone->m_proceduralFlags = anchorPivot ? 1u : 0u;" not in cpp:
        fail("the setter must write the intent together with the matrix, never alone")
    if "bone->m_proceduralFlags = 0;" not in cpp:
        fail("the boneId entry point must clear a stale intent")
    if "uint32_t m_proceduralFlags;" not in hdr:
        fail("M2ModelBone carries no procedural anchor slot")
    if "bool anchorPivot = false);" not in hdr:
        fail("SetBoneProceduralTransformByIndex must default the anchor intent to false")
    if "anchorPivot = true;" not in shape:
        fail("the BodyShape twist frame never asks for the weld")
    if shape.count("anchorPivot = true;") != 1:
        fail("only the twist frame may ask for the weld")
    print("intent channel: procedural slot bit0, header default false, BodyShape twist is the only writer")


def mmul(left, right):
    return [[sum(left[r][k] * right[k][c] for k in range(3)) for c in range(3)] for r in range(3)]


def vmul(vec, mat):
    return [sum(vec[k] * mat[k][c] for k in range(3)) for c in range(3)]


def load(name, audit):
    path = os.path.join(FIXTURES, name + ".m2")
    if not os.path.exists(path):
        fail("missing fixture " + path + " (point Q25_M2_DIR at the folder holding the highmountain .m2 files)")
        return None
    with open(path, "rb") as handle:
        data = handle.read()
    raw = audit.load_skin_from_geometry_bin(GEOMETRY, name)
    model = audit.load_m2(path)
    skin = audit._parse_skin(raw)
    count, offset = struct.unpack_from("<II", data, 0x3C)
    pos = [struct.unpack_from("<3f", data, offset + i * 48) for i in range(count)]
    return model, skin, raw, pos


def wanted_all(bones):
    bykey = {}
    for bone in bones:
        bykey.setdefault(bone["boneId"], []).append(bone["index"])
    ssize = bones[bykey[6][0]]["pivot"][2] / 1.85
    wanted = {}
    for table in SLIDERS.values():
        for key, axes, amount, mx, my, mz in table:
            idx = bykey[key][0]
            acc = wanted.setdefault(idx, [1.0, 1.0, 1.0, 0.0, 0.0, 0.0])
            factor = 1.0 + amount
            for axis in range(3):
                if axes & (1 << axis):
                    acc[axis] *= factor
            acc[3] += mx * ssize
            acc[4] += my * ssize
            acc[5] += mz * ssize
    hip = bykey[55][0]
    knee = bykey[57][0]
    root = bykey[26][0]
    ankle = min(bone["pivot"][2] for bone in bones if bone["parent"] == knee)
    acc = wanted.setdefault(root, [1.0, 1.0, 1.0, 0.0, 0.0, 0.0])
    acc[5] += (bones[hip]["pivot"][2] - ankle) * 0.3
    return wanted


def mats_anchored(bones, wanted):
    """World = restPivot-anchored: the joint offset is welded back to the parent-chain position."""
    mats = [None] * len(bones)
    for index, bone in enumerate(bones):
        parent = bone["parent"]
        pivot = bone["pivot"]
        if parent < 0:
            linear, trans = [[1.0, 0, 0], [0, 1.0, 0], [0, 0, 1.0]], [0.0, 0.0, 0.0]
        else:
            linear, trans = mats[parent]
        if index not in wanted:
            mats[index] = (linear, trans)
            continue
        acc = wanted[index]
        scale = acc[:3]
        proc = acc[3:]
        mat = mmul([[scale[0], 0, 0], [0, scale[1], 0], [0, 0, scale[2]]], linear)
        shift = [vmul(proc, linear)[k] + trans[k] for k in range(3)]
        joint = [sum(pivot[k] * linear[k][j] for k in range(3)) + trans[j] for j in range(3)]
        at = [sum(pivot[k] * mat[k][j] for k in range(3)) + shift[j] for j in range(3)]
        shift = [shift[j] + joint[j] - at[j] for j in range(3)]
        mats[index] = (mat, shift)
    return mats


def joint_gap(bones, wanted, mats):
    gap = 0.0
    worst = None
    pairs = 0
    for index, bone in enumerate(bones):
        parent = bone["parent"]
        pivot = bone["pivot"]
        if parent < 0 or index not in wanted or parent not in wanted:
            continue
        mat, trans = mats[index]
        pmat, ptrans = mats[parent]
        here = [sum(pivot[k] * mat[k][j] for k in range(3)) + trans[j] for j in range(3)]
        there = [sum(pivot[k] * pmat[k][j] for k in range(3)) + ptrans[j] for j in range(3)]
        pairs += 1
        dist = math.dist(here, there)
        if dist > gap:
            gap = dist
            worst = (parent, index)
    return gap, worst, pairs


def skinned(model, pos, mats):
    out = []
    for index, (x, y, z) in enumerate(pos):
        weights = model["weights"][index]
        bones = model["vertices"][index]
        tx = ty = tz = 0.0
        total = 0.0
        for slot in range(4):
            if weights[slot] == 0:
                continue
            mat, trans = mats[bones[slot]]
            tx += weights[slot] * (x * mat[0][0] + y * mat[1][0] + z * mat[2][0] + trans[0])
            ty += weights[slot] * (x * mat[0][1] + y * mat[1][1] + z * mat[2][1] + trans[1])
            tz += weights[slot] * (x * mat[0][2] + y * mat[1][2] + z * mat[2][2] + trans[2])
            total += weights[slot]
        out.append((tx / total, ty / total, tz / total))
    return out


def edge_stretch(skin, raw, pos, out):
    index_count, index_offset = struct.unpack_from("<II", raw, 0x0C)
    indices = struct.unpack_from("<%dH" % index_count, raw, index_offset)
    slots = skin["slotVertices"]
    ratios = []
    for section in skin["sections"]:
        for tri in range(section["indexStart"], section["indexStart"] + section["indexCount"], 3):
            corners = indices[tri:tri + 3]
            for a in range(3):
                first = slots[corners[a]]
                second = slots[corners[(a + 1) % 3]]
                before = math.dist(pos[first], pos[second])
                if before <= 1e-5:
                    continue
                ratios.append(math.dist(out[first], out[second]) / before)
    ratios.sort(reverse=True)
    return ratios


def recompute():
    os.chdir(ROOT)
    sys.path.insert(0, os.path.join(ROOT, "Tools", "coa"))
    import audit_skin_binding as audit

    for name in MODELS:
        loaded = load(name, audit)
        if loaded is None:
            return
        model, skin, raw, pos = loaded
        wanted = wanted_all(model["bones"])
        mats = mats_anchored(model["bones"], wanted)
        gap, worst, pairs = joint_gap(model["bones"], wanted, mats)
        out = skinned(model, pos, mats)
        ratios = edge_stretch(skin, raw, pos, out)
        over3 = sum(1 for value in ratios if value > 3)
        over5 = sum(1 for value in ratios if value > 5)
        worst_ratio = ratios[0] if ratios else 0.0
        print("%-24s anchored scaledBones=%d pairs=%d jointGap=%.4f m worstJoint=%s maxRatio=%.1fx >3x=%d >5x=%d"
              % (name, len(wanted), pairs, gap, worst, worst_ratio, over3, over5))
        if gap > GAP_TOL:
            fail("%s anchored jointGap=%.4f m exceeds %.4f m" % (name, gap, GAP_TOL))
        if pairs == 0:
            fail(name + " has no scaled parent/child pair, the probe proves nothing")
        ceiling = 4.8 if name.endswith("female") else 15.5
        if worst_ratio > ceiling:
            fail("%s anchored maxRatio=%.1fx exceeds %.1fx" % (name, worst_ratio, ceiling))
        if name.endswith("female") and over5 != 0:
            fail("female anchored still has %d edges over 5x (expected 0)" % over5)
        if not name.endswith("female") and over5 > 20:
            fail("male anchored has %d edges over 5x, residual is out of bounds" % over5)


SLIDERS = {
    "Height": [(54, 7, 0.25, 0, 0, 0)],
    "HeadSize": [(6, 7, 0.35, 0, 0, 0)],
    "NeckLength": [(50, 0, 0, 0, 0, 0.06)],
    "ShoulderWidth": [(2, 0, 0, 0, 0.05, 0), (3, 0, 0, 0, -0.05, 0)],
    "ArmLength": [(0, 4, 0.25, 0, 0, 0), (1, 4, 0.25, 0, 0, 0)],
    "ArmGirth": [(0, 3, 0.3, 0, 0, 0), (1, 3, 0.3, 0, 0, 0)],
    "ChestSize": [(48, 3, 0.25, 0, 0, 0)],
    "WaistWidth": [(4, 3, 0.25, 0, 0, 0)],
    "TorsoLength": [(4, 4, 0.2, 0, 0, 0)],
    "HipWidth": [(51, 3, 0.25, 0, 0, 0)],
    "LegLength": [(55, 4, 0.3, 0, 0, 0), (56, 4, 0.3, 0, 0, 0), (70, 4, 0.3, 0, 0, 0), (71, 4, 0.3, 0, 0, 0), (57, 4, 0.3, 0, 0, 0), (58, 4, 0.3, 0, 0, 0)],
    "LegGirth": [(55, 3, 0.3, 0, 0, 0), (56, 3, 0.3, 0, 0, 0), (70, 3, 0.3, 0, 0, 0), (71, 3, 0.3, 0, 0, 0), (57, 3, 0.3, 0, 0, 0), (58, 3, 0.3, 0, 0, 0)],
}


def main():
    anchor = source_anchor()
    print("source anchor: %s" % (anchor or "none"))
    if anchor != "restPivot":
        fail("the weld must subtract restPivot * boneMatrix, found: %s" % (anchor or "none"))
    check_intent()
    recompute()
    print("RESULT: " + ("PASS" if not FAILS else "FAIL (%d)" % len(FAILS)))
    return 0 if not FAILS else 1


if __name__ == "__main__":
    sys.exit(main())
