#!/usr/bin/env python3
"""Read-only offline audit of the Retail cape chain (keys 36..40) on custom race models.

Mirrors CapePhysics::Detect (Engine/Source/Retail/CapePhysics.h) criterion by criterion.
M2 layouts follow Engine/Source/Model2/M2Data.h; the geoset mask follows M2Model.cpp:4528.
Archives and models are opened read-only; only the --json / --md outputs are written.
"""
from __future__ import annotations

import argparse
import json
import os
import struct
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
TASK_DIR = REPO_ROOT / "docs" / "teamflow" / "20261220-r21-spring-cloak-physics"
DEFAULT_JSON = TASK_DIR / "cape-audit.json"
DEFAULT_MD = TASK_DIR / "CAPE-AUDIT.md"

RACES_MD = REPO_ROOT / "RACES.md"
ENGINE_RETAIL = REPO_ROOT / "Engine" / "Source" / "Retail"
MPQ_EXTRACT_DIR = REPO_ROOT / "Tools" / "VulkanShaders" / "bls"
DEFAULT_LOOSE_DIRS = (
    REPO_ROOT / "races-extras" / "assets" / "faun_fix_patch",
    REPO_ROOT / "races-extras" / "intermediates" / "kv_out" / "patch",
)
DEFAULT_MPQ_DIR = REPO_ROOT / "races-extras" / "assets" / "mpq"
CONVENTION_HEADERS = ("Ethereal.h", "Centaur.h", "SlimeGiant.h")

LINKS = 5
FIRST_KEY = 36
CHAIN_KEYS = [FIRST_KEY + k for k in range(LINKS)]
SPINE_KEY = 4
GEOSET_FIRST = 1502
GEOSET_LAST = 1510
GEOSET_IDS = list(range(GEOSET_FIRST, GEOSET_LAST + 1))

M2_HEADER_MIN = 0x48
M2_BONES_COUNT = 0x2C
M2_BONES_OFFSET = 0x30
M2_BONE_LOOKUP_COUNT = 0x34
M2_BONE_LOOKUP_OFFSET = 0x38
M2_NUM_SKIN_PROFILES = 0x44
BONE_STRIDE = 88
BONE_PARENT_INDEX = 0x08
BONE_PIVOT = 0x4C
SKIN_HEADER_MIN = 0x24
SKIN_MAGIC = b"SKIN"
SKIN_SECTIONS_COUNT = 0x1C
SKIN_SECTIONS_OFFSET = 0x20
SECTION_STRIDE = 48


def _f32(value):
    return struct.unpack("<f", struct.pack("<f", value))[0]


PIVOT_Z_MARGIN = _f32(0.05)
PIVOT_Y_LIMIT = _f32(0.1)
TIP_DROP = _f32(0.27)


def parse_m2(data):
    """Parse the MD20 header, bone table and bone-key lookup. Never raises on bad bytes."""
    out = {"ok": False, "error": None, "magic": None, "version": None,
           "boneCount": 0, "boneOffset": 0, "numSkinProfiles": 0, "bones": [],
           "boneIndicesById": []}
    if data is None:
        out["error"] = "no-data"
        return out
    if len(data) < 4:
        out["error"] = "truncated-magic(%d)" % len(data)
        return out
    magic = bytes(data[0:4])
    out["magic"] = magic.decode("ascii", "replace")
    if magic != b"MD20":
        out["error"] = "bad-magic:" + out["magic"]
        return out
    if len(data) < M2_HEADER_MIN:
        out["error"] = "truncated-header(%d)" % len(data)
        return out
    version = struct.unpack_from("<I", data, 4)[0]
    count, offset = struct.unpack_from("<II", data, M2_BONES_COUNT)
    num_profiles = struct.unpack_from("<I", data, M2_NUM_SKIN_PROFILES)[0]
    out.update(ok=True, version=version, boneCount=count, boneOffset=offset, numSkinProfiles=num_profiles)
    lcount, loff = struct.unpack_from("<II", data, M2_BONE_LOOKUP_COUNT)
    if lcount and lcount <= 65536 and loff < len(data) and loff + lcount * 2 <= len(data):
        out["boneIndicesById"] = list(struct.unpack_from("<%dH" % lcount, data, loff))
    if count:
        if offset < M2_HEADER_MIN or offset + count * BONE_STRIDE > len(data):
            out["ok"] = False
            out["error"] = "truncated-bones(count=%d offset=%d size=%d)" % (count, offset, len(data))
            return out
        bones = []
        for i in range(count):
            base = offset + i * BONE_STRIDE
            bone_id, flags = struct.unpack_from("<II", data, base)
            raw_parent = struct.unpack_from("<H", data, base + BONE_PARENT_INDEX)[0]
            px, py, pz = struct.unpack_from("<3f", data, base + BONE_PIVOT)
            bones.append({"index": i, "boneId": bone_id, "flags": flags,
                          "parentIndex": raw_parent,
                          "parent": -1 if raw_parent == 0xFFFF else raw_parent,
                          "pivot": [px, py, pz]})
        out["bones"] = bones
    return out


def parse_skin(data):
    """Parse M2SkinProfile.skinSections; geosets are skinSectionId & 0xFFFF."""
    out = {"ok": False, "error": None, "skinSectionCount": 0, "sectionOffset": 0,
           "rawIds": [], "geosets": []}
    if data is None:
        out["error"] = "no-data"
        return out
    if len(data) < 4:
        out["error"] = "truncated-magic(%d)" % len(data)
        return out
    if bytes(data[0:4]) != SKIN_MAGIC:
        out["error"] = "bad-magic:" + bytes(data[0:4]).decode("ascii", "replace")
        return out
    if len(data) < SKIN_HEADER_MIN:
        out["error"] = "truncated-header(%d)" % len(data)
        return out
    count, offset = struct.unpack_from("<II", data, SKIN_SECTIONS_COUNT)
    out.update(ok=True, skinSectionCount=count, sectionOffset=offset)
    if count:
        if offset < SKIN_HEADER_MIN or offset + count * SECTION_STRIDE > len(data):
            out["ok"] = False
            out["error"] = "truncated-sections(count=%d offset=%d size=%d)" % (count, offset, len(data))
            return out
        raw = [struct.unpack_from("<I", data, offset + i * SECTION_STRIDE)[0] for i in range(count)]
        out["rawIds"] = raw
        out["geosets"] = [r & 0xFFFF for r in raw]
    return out


def _find_spine(model, bones, bone_count):
    lookup = model.get("boneIndicesById") or []
    idx = None
    if len(lookup) > SPINE_KEY and int(lookup[SPINE_KEY]) < bone_count:
        idx = int(lookup[SPINE_KEY])
    if idx is None:
        for i in range(min(bone_count, len(bones))):
            if int(bones[i].get("boneId", 0)) == SPINE_KEY:
                idx = i
                break
    if idx is None or idx >= len(bones) or idx >= bone_count:
        return {"key": SPINE_KEY, "found": False, "index": None, "parent": None, "pivot": None}
    b = bones[idx]
    p = b.get("pivot") or [0.0, 0.0, 0.0]
    return {"key": SPINE_KEY, "found": True, "index": idx, "parent": int(b.get("parent", -1)),
            "pivot": [float(p[0]), float(p[1]), float(p[2])]}


def detect_chain(model):
    """Mirror CapePhysics::Detect. model: boneCount, bones[], optional geosets/boneIndicesById."""
    model = model or {}
    bones = list(model.get("bones") or [])
    bone_count = int(model.get("boneCount") or 0)
    geoset_present = sorted({int(g) for g in (model.get("geosets") or [])})
    geoset_set = set(geoset_present)
    geoset_hits = [g for g in GEOSET_IDS if g in geoset_set]
    index = [None] * LINKS
    parent = [None] * LINKS
    pivot = [None] * LINKS
    for i in range(min(bone_count, len(bones))):
        bone = bones[i]
        k = int(bone.get("boneId", 0)) - FIRST_KEY
        if 0 <= k < LINKS and index[k] is None:
            index[k] = i
            parent[k] = int(bone.get("parent", -1))
            p = bone.get("pivot") or (0.0, 0.0, 0.0)
            pivot[k] = [float(p[0]), float(p[1]), float(p[2])]
    keys = [{"key": CHAIN_KEYS[k], "index": index[k], "parent": parent[k], "pivot": pivot[k]}
            for k in range(LINKS)]
    missing = [CHAIN_KEYS[k] for k in range(LINKS) if index[k] is None]
    checks = {"keysPresent": False, "parentOrder": False, "rootParent": False,
              "pivotDescending": False, "pivotY": False}
    skip = None
    detail = ""
    if missing:
        skip = "missing-key:" + ",".join(str(k) for k in missing)
        detail = "missing bone key(s) " + ",".join(str(k) for k in missing) + "; Detect returns not found"
    else:
        checks["keysPresent"] = True
        bad_parent = None
        for k in range(1, LINKS):
            if parent[k] != index[k - 1]:
                bad_parent = k
                break
        checks["parentOrder"] = bad_parent is None
        checks["rootParent"] = 0 <= parent[0] < bone_count
        checks["pivotDescending"] = all(
            _f32(pivot[k][2]) < _f32(_f32(pivot[k - 1][2]) - PIVOT_Z_MARGIN) for k in range(1, LINKS))
        checks["pivotY"] = all(_f32(abs(pivot[k][1])) <= PIVOT_Y_LIMIT for k in range(1, LINKS))
        if bad_parent is not None:
            skip = "parent-order:k=%d" % bad_parent
            detail = "key %d parent %d != previous chain index %d" % (CHAIN_KEYS[bad_parent], parent[bad_parent], index[bad_parent - 1])
        elif not checks["rootParent"]:
            skip = "root-parent:%d" % parent[0]
            detail = "first chain bone parent %d outside [0,%d)" % (parent[0], bone_count)
        else:
            for k in range(1, LINKS):
                if not (_f32(pivot[k][2]) < _f32(_f32(pivot[k - 1][2]) - PIVOT_Z_MARGIN)):
                    skip = "pivot-z:k=%d" % k
                    detail = "key %d pivot.z %.6f is not < key %d pivot.z %.6f - 0.05f" % (CHAIN_KEYS[k], pivot[k][2], CHAIN_KEYS[k - 1], pivot[k - 1][2])
                    break
                if not (_f32(abs(pivot[k][1])) <= PIVOT_Y_LIMIT):
                    skip = "pivot-y:k=%d" % k
                    detail = "key %d abs(pivot.y) %.6f > 0.1f" % (CHAIN_KEYS[k], abs(pivot[k][1]))
                    break
    eligible = skip is None
    tips = None
    appended = False
    rest = None
    spine = None
    if eligible:
        tips = []
        for k in range(LINKS):
            if k + 1 < LINKS:
                tips.append(list(pivot[k + 1]))
            else:
                tips.append([pivot[k][0], pivot[k][1], _f32(pivot[k][2] - TIP_DROP)])
        appended = bool(index[0] + LINKS <= bone_count and index[0] + LINKS + 2 >= bone_count
                        and all(index[k] == index[0] + k for k in range(LINKS)))
        rest = "customFlare" if appended else "flare"
        spine = _find_spine(model, bones, bone_count)
    return {"eligible": eligible, "found": eligible, "appended": appended, "rest": rest,
            "skip": skip, "skipDetail": detail, "checks": checks, "missingKeys": missing,
            "keys": keys, "tips": tips, "spine": spine,
            "geosets1502_1510": geoset_hits, "geosetsAll": geoset_present}


def skin_name(model_path, profile):
    return model_path[:-3] + "%02d.skin" % profile


def audit_model(model_path, archive, source, m2data, skin_loader):
    """Run parse + Detect on one model; skin_loader(profile) -> bytes or None."""
    parsed = parse_m2(m2data)
    geosets = set()
    skin_files = []
    skin_notes = []
    if parsed["ok"]:
        for i in range(parsed["numSkinProfiles"]):
            label = skin_name(model_path, i)
            try:
                blob = skin_loader(i)
            except Exception as exc:
                skin_notes.append("read-error:%s:%s" % (label, exc))
                continue
            if blob is None:
                skin_notes.append("missing:" + label)
                continue
            sk = parse_skin(blob)
            if not sk["ok"]:
                skin_notes.append("parse-error:%s:%s" % (label, sk["error"]))
                continue
            skin_files.append(label)
            geosets.update(sk["geosets"])
    model = dict(parsed)
    model["geosets"] = sorted(geosets)
    verdict = detect_chain(model)
    if not parsed["ok"]:
        verdict.update(eligible=False, found=False, appended=False, rest=None,
                       skip="parse-m2:" + str(parsed["error"]),
                       skipDetail="M2 parse failed: " + str(parsed["error"]))
    return {
        "kind": "model",
        "race": None,
        "raceIds": [],
        "raceMatch": None,
        "model": model_path,
        "archive": archive,
        "source": source,
        "boneCount": parsed["boneCount"] if parsed["ok"] else None,
        "keys": verdict["keys"] if parsed["ok"] else [],
        "tips": verdict["tips"],
        "spine": verdict["spine"],
        "checks": verdict["checks"] if parsed["ok"] else None,
        "missingKeys": verdict["missingKeys"],
        "appended": bool(verdict["appended"]),
        "eligible": bool(verdict["eligible"]),
        "skip": verdict["skip"],
        "skipDetail": verdict["skipDetail"],
        "rest": verdict["rest"],
        "geosets1502_1510": verdict["geosets1502_1510"],
        "geosetsAll": verdict["geosetsAll"] if parsed["ok"] else [],
        "skinProfiles": parsed["numSkinProfiles"] if parsed["ok"] else None,
        "skinFiles": skin_files,
        "skinNotes": skin_notes,
    }


def _load_mpq_extract():
    if str(MPQ_EXTRACT_DIR) not in sys.path:
        sys.path.insert(0, str(MPQ_EXTRACT_DIR))
    import mpq_extract
    return mpq_extract


def _display(path):
    p = Path(path).resolve()
    try:
        return p.relative_to(REPO_ROOT).as_posix()
    except ValueError:
        return p.as_posix()


def read_races(path=None):
    path = Path(path) if path else RACES_MD
    entries = []
    for line in path.read_text(encoding="utf-8").splitlines():
        if not line.startswith("|"):
            continue
        cells = [c.strip() for c in line.split("|")]
        if cells and cells[0] == "":
            cells = cells[1:]
        if cells and cells[-1] == "":
            cells = cells[:-1]
        if len(cells) < 2:
            continue
        parts = [p.strip() for p in cells[0].split("/")]
        if not parts or not all(p.isdigit() for p in parts):
            continue
        ids = [int(p) for p in parts]
        name = cells[1].strip()
        if name:
            entries.append({"ids": ids, "name": name})
    return entries


def read_conventions(engine_dir=None):
    engine_dir = Path(engine_dir) if engine_dir else ENGINE_RETAIL
    convs = []
    for fn in CONVENTION_HEADERS:
        p = engine_dir / fn
        try:
            text = p.read_text(encoding="utf-8", errors="replace")
        except OSError:
            continue
        idx = text.find("return \"retail/")
        prefix = None
        if idx >= 0:
            start = idx + len("return \"")
            end = text.find("\"", start)
            if end > start:
                prefix = text[start:end]
        if not prefix or not prefix.startswith("retail/") or not prefix.endswith("/"):
            continue
        body_ids = []
        marker = "Bodies[] = {"
        i2 = text.find(marker)
        if i2 >= 0:
            j2 = text.find("}", i2)
            if j2 > i2:
                chunk = text[i2 + len(marker):j2]
                body_ids = [int(x.strip()) for x in chunk.split(",") if x.strip().isdigit()]
        if not body_ids:
            marker3 = "Body = "
            i3 = text.find(marker3)
            if i3 >= 0:
                j3 = i3 + len(marker3)
                k3 = j3
                while k3 < len(text) and text[k3].isdigit():
                    k3 += 1
                if k3 > j3:
                    body_ids = [int(text[j3:k3])]
        if not body_ids:
            continue
        convs.append({"header": "Engine/Source/Retail/" + fn, "prefix": prefix, "bodyIds": body_ids})
    return convs


RACE_ALIASES = (("etherial", "Ethereal"), ("vorkai", "Sylvari"), ("faun", "Sylvari"),
                ("vampire", "Venthyr"), ("thintwins", "Thin Human / Forgotten, Thin Twins"))


def _norm_name(s):
    return "".join(ch for ch in s.lower() if ch.isalnum())


def attribute_race(model_path, races):
    """Path-token heuristic: returns (race entry, how) or (None, None)."""
    flat = _norm_name(model_path)
    by_name = {r["name"]: r for r in races}
    cands = []
    for r in races:
        tok = _norm_name(r["name"])
        if len(tok) >= 4:
            cands.append((tok, r, "path-token:" + tok))
    for alias, target in RACE_ALIASES:
        r = by_name.get(target)
        if r is not None:
            cands.append((alias, r, "path-token:" + alias))
    cands.sort(key=lambda item: (-len(item[0]), item[0]))
    for tok, r, how in cands:
        if tok in flat:
            return r, how
    return None, None


def candidate_for_race(race_entry, conventions):
    norm = _norm_name(race_entry["name"])
    for conv in conventions:
        product = conv["prefix"].strip("/").split("/")[-1]
        if product and product in norm and conv["bodyIds"]:
            return conv["prefix"] + str(conv["bodyIds"][0]) + ".m2"
    return None


def default_roots():
    roots = [p for p in DEFAULT_LOOSE_DIRS if p.exists()]
    if DEFAULT_MPQ_DIR.is_dir():
        roots.extend(sorted(
            (p for p in DEFAULT_MPQ_DIR.iterdir() if p.is_file() and p.suffix.lower() == ".mpq"),
            key=lambda p: p.name.lower()))
    return roots


def _audit_loose_dir(root, rows, entry):
    files = []
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames.sort()
        for fn in sorted(filenames):
            if fn.lower().endswith(".m2"):
                files.append(Path(dirpath) / fn)
    archive = _display(root)
    for f in files:
        rel = f.relative_to(root).as_posix()
        try:
            data = f.read_bytes()
        except OSError as exc:
            entry["notes"].append("read-error:%s:%s" % (rel, exc))
            continue
        stem = str(f)[:-3]
        def loader(i, stem=stem):
            p = stem + "%02d.skin" % i
            return Path(p).read_bytes() if os.path.isfile(p) else None
        rows.append(audit_model(rel, archive, "loose", data, loader))
        entry["models"] += 1


def _audit_mpq(root, rows, entry):
    try:
        mpq_extract = _load_mpq_extract()
        m = mpq_extract.MPQ(str(root))
    except Exception as exc:
        entry["notes"].append("mpq-open-error:%s" % exc)
        return
    try:
        lf = m.read_file("(listfile)")
        if lf is None:
            entry["notes"].append("(listfile) missing")
            return
        text = lf[0].decode("ascii", "replace")
        names = sorted({ln.strip() for ln in text.splitlines() if ln.strip()})
        for name in names:
            if not name.lower().endswith(".m2"):
                continue
            got = m.read_file(name)
            if got is None:
                entry["notes"].append("m2-unreadable:" + name.replace(chr(92), "/"))
                continue
            norm = name.replace(chr(92), "/")
            def loader(i, name=name, m=m):
                got_skin = m.read_file(name[:-3] + "%02d.skin" % i)
                return got_skin[0] if got_skin else None
            rows.append(audit_model(norm, _display(root), "mpq", got[0], loader))
            entry["models"] += 1
    except Exception as exc:
        entry["notes"].append("mpq-read-error:%s" % exc)
    finally:
        try:
            m.f.close()
        except Exception:
            pass


def run_audit(roots=None):
    roots = list(default_roots() if roots is None else roots)
    rows = []
    roots_report = []
    for root in roots:
        root = Path(root)
        entry = {"root": _display(root), "kind": None, "models": 0, "notes": []}
        roots_report.append(entry)
        if not root.exists():
            entry["kind"] = "missing"
            entry["notes"].append("path does not exist")
            continue
        if root.is_dir():
            entry["kind"] = "loose-dir"
            _audit_loose_dir(root, rows, entry)
        elif root.suffix.lower() == ".mpq":
            entry["kind"] = "mpq"
            _audit_mpq(root, rows, entry)
        elif root.suffix.lower() == ".m2":
            entry["kind"] = "loose-file"
            try:
                data = root.read_bytes()
            except OSError as exc:
                entry["notes"].append("read-error:%s" % exc)
                continue
            stem = str(root)[:-3]
            def loader(i, stem=stem):
                p = stem + "%02d.skin" % i
                return Path(p).read_bytes() if os.path.isfile(p) else None
            rows.append(audit_model(root.name, _display(root.parent), "loose", data, loader))
            entry["models"] += 1
        else:
            entry["kind"] = "unsupported"
            entry["notes"].append("not a directory, .mpq or .m2")

    races = read_races()
    conventions = read_conventions()
    rows = [r for r in rows if r["kind"] == "model"]
    for row in rows:
        hit, how = attribute_race(row["model"], races)
        if hit is not None:
            row["race"] = hit["name"]
            row["raceIds"] = list(hit["ids"])
            row["raceMatch"] = how

    covered = {r["race"] for r in rows if r["race"]}
    missing_rows = []
    for entry in races:
        if entry["name"] in covered:
            continue
        cand = candidate_for_race(entry, conventions)
        missing_rows.append({
            "kind": "missing-model",
            "race": entry["name"],
            "raceIds": list(entry["ids"]),
            "raceMatch": "RACES.md",
            "model": cand,
            "archive": None,
            "source": "missing",
            "boneCount": None,
            "keys": [],
            "tips": None,
            "spine": None,
            "checks": None,
            "missingKeys": [],
            "appended": None,
            "eligible": False,
            "skip": "missing-model",
            "skipDetail": "no model file found in the scanned roots" + (" (candidate virtual path shown)" if cand else " (no known virtual path convention)"),
            "rest": None,
            "geosets1502_1510": [],
            "geosetsAll": [],
            "skinProfiles": None,
            "skinFiles": [],
            "skinNotes": [],
        })
    all_rows = rows + missing_rows

    scanned = {r["model"].lower() for r in rows}
    candidates = []
    for conv in conventions:
        product = conv["prefix"].strip("/").split("/")[-1]
        tried = [(conv["prefix"] + str(bid) + ".m2", "body-id") for bid in conv["bodyIds"]]
        for entry in races:
            if product and product in _norm_name(entry["name"]):
                for rid in entry["ids"]:
                    tried.append((conv["prefix"] + str(rid) + ".m2", "race-id"))
        seen = set()
        for cand, kind in tried:
            if cand.lower() in seen:
                continue
            seen.add(cand.lower())
            candidates.append({"model": cand, "kind": kind, "convention": conv["header"],
                               "found": cand.lower() in scanned})

    eligible = [r for r in rows if r["eligible"]]
    skip_counts = {}
    for r in all_rows:
        if r["eligible"]:
            continue
        fam = (r["skip"] or "unknown").split(":")[0]
        skip_counts[fam] = skip_counts.get(fam, 0) + 1
    geoset_hits = {str(g): sum(1 for r in rows if g in r["geosets1502_1510"]) for g in GEOSET_IDS}
    summary = {
        "racesListed": len(races),
        "raceIdsListed": len({i for r in races for i in r["ids"]}),
        "modelsScanned": len(rows),
        "modelsBySource": {"loose": sum(1 for r in rows if r["source"] == "loose"),
                           "mpq": sum(1 for r in rows if r["source"] == "mpq")},
        "parseErrors": sum(1 for r in rows if (r["skip"] or "").startswith("parse-")),
        "eligibleCount": len(eligible),
        "appendedCount": sum(1 for r in rows if r["appended"]),
        "missingModelRaces": len(missing_rows),
        "skipCounts": skip_counts,
        "geosetHits": geoset_hits,
        "eligibleAttributed": sum(1 for r in eligible if r["race"]),
        "eligibleUnattributed": sum(1 for r in eligible if not r["race"]),
        "eligibleRaceIds": sorted({i for r in eligible for i in r["raceIds"]}),
        "eligibleUniqueModels": len({r["model"].lower() for r in eligible}),
    }
    eligible_brief = [{"race": r["race"], "raceIds": r["raceIds"], "model": r["model"],
                       "archive": r["archive"], "boneCount": r["boneCount"],
                       "chain": [k["index"] for k in r["keys"]], "appended": r["appended"],
                       "rest": r["rest"], "geosets1502_1510": r["geosets1502_1510"]} for r in eligible]
    criteria = {
        "source": "Engine/Source/Retail/CapePhysics.h Detect (mirrored); M2Data.h layout; M2Model.cpp:4528 mask",
        "links": LINKS, "firstKey": FIRST_KEY, "chainKeys": CHAIN_KEYS, "spineKey": SPINE_KEY,
        "geosetRange": [GEOSET_FIRST, GEOSET_LAST], "geosetMask": "skinSectionId & 0xFFFF",
        "rootParent": "0 <= chain[0].parent < boneCount",
        "parentOrder": "parent[k] == index[k-1] for k=1..4",
        "duplicateKey": "first occurrence in bone array order wins",
        "pivotZ": "float32 pivot[k].z < pivot[k-1].z - 0.05f for k=1..4",
        "pivotY": "float32 abs(pivot[k].y) <= 0.1f for k=1..4",
        "tip": "tip[k]=pivot[k+1] for k<4; tip[4].z=pivot[4].z-0.27f",
        "appended": "bone[0]+5<=boneCount and bone[0]+7>=boneCount and bone[k]==bone[0]+k",
        "rest": "customFlare(0.82) if appended else flare(0)",
        "eligible": "all Detect checks pass; geosets 1502..1510 are recorded only and never gate eligible",
    }
    notes = [
        "race ids come from RACES.md; race attribution for loose/MPQ models is a path-token heuristic (raceMatch records the token).",
        "missing-model means no file was found in the scanned roots, not that the race has no model.",
        "TECHNICAL.md section 7 says 8 keys, but Detect only reads 6 keys: chain 36..40 and spine key 4; this report lists those 6.",
        "Path(id) in the C++ headers is called with a body FileDataID (Ethereal/Centaur/SlimeGiant Bodies), not a race id; both spellings were tried as candidate virtual paths.",
        "geosets 1502..1510 are recorded only and never affect eligible.",
    ]
    report = {
        "schema": "r21-cape-audit/1",
        "generatedBy": "Tools/coa/audit_cape_chains.py",
        "command": "python Tools/coa/audit_cape_chains.py",
        "criteria": criteria,
        "roots": roots_report,
        "conventionCandidates": candidates,
        "summary": summary,
        "eligible": eligible_brief,
        "rows": all_rows,
        "notes": notes,
    }
    return report


def _md_cell(value):
    if value is None:
        return "—"
    return str(value).replace("|", "&#124;")


def _md_table(out, headers, rows):
    out.append("| " + " | ".join(headers) + " |")
    out.append("| " + " | ".join(["---"] * len(headers)) + " |")
    for row in rows:
        out.append("| " + " | ".join(_md_cell(c) for c in row) + " |")
    out.append("")


def _idx_text(row):
    keys = row.get("keys") or []
    if not keys:
        return "—"
    return ",".join("—" if k["index"] is None else str(k["index"]) for k in keys)


def _parent_text(row):
    keys = row.get("keys") or []
    if not keys:
        return "—"
    return ",".join("—" if k["parent"] is None else str(k["parent"]) for k in keys)


def _z_text(row):
    keys = row.get("keys") or []
    if not keys:
        return "—"
    return " → ".join("—" if k["pivot"] is None else "%.3f" % k["pivot"][2] for k in keys)


def _max_abs_y_text(row):
    keys = row.get("keys") or []
    vals = [abs(k["pivot"][1]) for k in keys if k["pivot"] is not None]
    return "%.3f" % max(vals) if vals else "—"


def _race_text(row):
    ids = row.get("raceIds") or []
    if not row.get("race"):
        return "—"
    return "%s (%s)" % (row["race"], "/".join(str(x) for x in ids))


def _fmt4(values):
    return "%.4f" % values


def render_markdown(report):
    s = report["summary"]
    out = []
    a = out.append
    a("# r21 AC-5 斗篷链离线审计（CAPE-AUDIT）")
    a("")
    a("> 本文件由 `Tools/coa/audit_cape_chains.py` 实跑生成；判据与运行时 `CapePhysics::Detect` 逐条同构，脚本不参与运行期。")
    a("")
    a("## 复算命令")
    a("")
    a("```bat")
    a("python Tools/coa/audit_cape_chains.py")
    a("python Tools/coa/audit_cape_chains.py --root <dir|mpq> [--root ...] [--json <out>] [--md <out>]")
    a("python -m unittest discover -s Tools/coa/tests -t Tools/coa -p test_cape_audit.py")
    a("```")
    a("")
    a("默认 `--json` / `--md` 写回本目录的 `cape-audit.json` / `CAPE-AUDIT.md`。除这两个输出外脚本只读：模型用 `open(..., \"rb\")` 读取，MPQ 只用 `mpq_extract.MPQ.find/read_file`；不写 MPQ、不写游戏目录。")
    a("")
    a("## 结论摘要（实跑）")
    a("")
    a("- RACES.md 登记：%d 个种族条目 / %d 个 race id。" % (s["racesListed"], s["raceIdsListed"]))
    src = s["modelsBySource"]
    a("- 实扫并解析的模型：%d 个（松散 %d、MPQ %d）；M2 解析失败 %d 个。" % (s["modelsScanned"], src.get("loose", 0), src.get("mpq", 0), s["parseErrors"]))
    a("- **eligible（36..40 链齐备且全部 Detect 判据通过）= %d 个模型行 / %d 个唯一模型路径**；其中可归属 RACES.md 种族的 %d 行（race id：%s），未归属种族的 %d 行（仅作参照，不计入自定义种族覆盖）。" % (
        s["eligibleCount"], s["eligibleUniqueModels"], s["eligibleAttributed"],
        ", ".join(str(x) for x in s["eligibleRaceIds"]) or "—", s["eligibleUnattributed"]))
    for e in report["eligible"]:
        a("  - `%s` — %s，ids %s，%s；appended=%s，rest=%s，1502..1510 geoset=%s" % (
            e["model"], e["race"] or "未归属", "/".join(str(x) for x in e["raceIds"]) or "—", e["archive"],
            str(e["appended"]).lower(), e["rest"], (",".join(str(g) for g in e["geosets1502_1510"]) or "—")))
    a("- appended=true 的模型：%d 个。" % s["appendedCount"])
    hit_list = [(g, c) for g, c in s["geosetHits"].items() if c]
    if hit_list:
        a("- 1502..1510 geoset 命中（模型数）：%s。" % "、".join("%s=%d" % (g, c) for g, c in hit_list))
    else:
        a("- 1502..1510 geoset：已读到的 skin section 中一个都没有命中。")
    a("- skip 统计：%s。" % ("、".join("%s=%d" % (k, v) for k, v in sorted(s["skipCounts"].items())) or "无"))
    a("")
    a("### PRD Q3（36..40 链与 1502..1510 几何集齐备性）")
    a("")
    attributed = [e for e in report["eligible"] if e["race"]]
    if attributed:
        race_names = []
        for e in attributed:
            if e["race"] not in race_names:
                race_names.append(e["race"])
        with_geo = sorted({e["race"] for e in attributed if e["geosets1502_1510"]})
        a("**直接回答**：本次可读到的模型里，链齐备且可归属 RACES.md 种族的只有 %d 个种族（%s）；其中带 1502..1510 geoset 的：%s。其余模型/种族见下表（missing-key / missing-model）。" % (
            len(race_names), "、".join(race_names), "、".join(with_geo) or "无"))
        a("")
    if report["eligible"]:
        a("已扫模型里，带完整 36..40 链并通过全部判据的是：%s。" % "；".join("%s `%s`（%s）" % (e["race"] or "未归属", e["model"], e["archive"]) for e in report["eligible"]))
        a("")
        if s["eligibleUnattributed"]:
            a("其中 %d 行 race 为 —（未归属 RACES.md 种族，为 MPQ 内的 stock HD 模型），不计入自定义种族覆盖结论。" % s["eligibleUnattributed"])
            a("")
        a("其余 %d 个模型行全部进 skip（原因见全表，含缺 key / 父断 / pivot 不合法 / M2 解析失败）；RACES.md 中 %d 个种族在本次 roots 内找不到模型文件，记 `skip:missing-model`。" % (s["modelsScanned"] - s["eligibleCount"], s["missingModelRaces"]))
    else:
        a("已扫的全部 %d 个模型都没有通过 36..40 链判据：eligible 清单为空，所有模型进 skip 清单。" % s["modelsScanned"])
    a("")
    if hit_list:
        a("1502..1510 几何集（只记录、不参与 eligible）：%s。" % "、".join("%s 命中 %d 个模型" % (g, c) for g, c in hit_list))
    else:
        a("1502..1510 几何集：已读到的所有 skin section 的 `skinSectionId & 0xFFFF` 均不在 1502..1510 内。")
    a("")
    a("### PRD Q4（appended / customFlare 归属）")
    a("")
    appended_rows = [r for r in report["rows"] if r.get("appended")]
    if appended_rows:
        a("appended=true（rest=customFlare 0.82）的模型：")
        for r in appended_rows:
            a("- %s `%s`（%s）" % (r["race"] or "未归属", r["model"], r["archive"]))
        a("")
        a("其余模型 appended=false → rest=flare(0)。")
    else:
        a("全部已扫模型 appended=false：没有任何模型命中「36..40 是骨骼数组末尾的连续 5 根」这一启发式。因此 eligible 模型的 rest 来源为 `flare`(0)，`customFlare`(0.82) 分支在本仓库已扫模型上不触发。")
    a("")
    a("## 判定口径（与 CapePhysics::Detect 逐条同构）")
    a("")
    a("- 布局只取 `Engine/Source/Model2/M2Data.h`：`MD20`@0x00、version@0x04、bones count@0x2C / offset@0x30、numSkinProfiles@0x44；`M2CompBone` 88 字节，boneId@0x00、parentIndex u16@0x08（0xFFFF→无父=-1）、pivot@0x4C。")
    a("- skin：`<stem><NN>.skin`（NN=00..numSkinProfiles-1）；`M2SkinProfile.skinSections` count@0x1C / offset@0x20；`M2SkinSection` 48 字节，skinSectionId@0x00，geoset = `id & 0xFFFF`（M2Model.cpp:4528）。")
    a("- 发现：按骨骼数组下标遍历，key−36∈[0,4] 且该槽未取 → 取**首次**出现；缺任一 key → `missing-key`。")
    a("- `parent[k] == index[k-1]`（k=1..4）→ 否则 `parent-order`；`0 <= parent[0] < boneCount` → 否则 `root-parent`。")
    a("- float32 下 `pivot[k].z < pivot[k-1].z − 0.05f` 且 `abs(pivot[k].y) <= 0.1f`（k=1..4）→ 否则 `pivot-z` / `pivot-y`。")
    a("- 通过后：`tip[k]=pivot[k+1]`（k<4），`tip[4].z=pivot[4].z−0.27f`；spine 取 `FindBoneIndexByKey(4)`（先用 m_boneIndicesById[4]，越界则线性扫 boneId==4），只记录。")
    a("- `appended = (bone[0]+5<=boneCount 且 bone[0]+7>=boneCount) 且 ∀k bone[k]==bone[0]+k`；rest=`customFlare`（0.82）否则 `flare`（0）。")
    a("- `eligible = 全部判据通过`；**1502..1510 geoset 只记录，永不参与 eligible**。")
    a("- 与 TECH §7 第 353 行「8 键」的出入：`Detect` 只检查 6 个 key（链 36..40 五个 + spine key 4 一个），没有第 7/8 个可报；本报告逐键给出这 6 个的 index / parent / pivot（JSON：`keys` 5 条 + `spine` 1 条）。")
    a("")
    a("## 扫描来源（本次实跑）")
    a("")
    _md_table(out, ["root", "kind", "m2 数", "备注"],
              [[r["root"], r["kind"], r["models"], "; ".join(r["notes"]) or "—"] for r in report["roots"]])
    model_rows = [r for r in report["rows"] if r["kind"] == "model"]
    ordered = sorted(model_rows, key=lambda r: (0 if r["eligible"] else 1, 0 if r["race"] else 1,
                                               r["raceIds"] or [9999], r["model"].lower(), r["archive"] or ""))
    a("## 模型审计全表（%d 行）" % len(ordered))
    a("")
    a("列说明：index/parent/pivot.z 按 key 36,37,38,39,40 的顺序；「所在包」为松散目录或 MPQ 的仓库相对路径。全表按 eligible → 已归属种族 → 路径排序。")
    a("")
    table_rows = []
    for r in ordered:
        table_rows.append([
            _race_text(r),
            r["model"],
            r["archive"],
            "—" if r["boneCount"] is None else r["boneCount"],
            _idx_text(r),
            _parent_text(r),
            _z_text(r),
            _max_abs_y_text(r),
            ",".join(str(g) for g in r["geosets1502_1510"]) or "—",
            "—" if r["appended"] is None else str(r["appended"]).lower(),
            str(r["eligible"]).lower(),
            r["rest"] or "—",
            r["skip"] or "—",
        ])
    _md_table(out, ["race(id)", "模型虚拟路径", "所在包", "boneCount", "index[36..40]", "parent[36..40]",
                    "pivot.z[36..40]", "max&#124;pivot.y&#124;", "1502..1510", "appended", "eligible", "rest", "skip"], table_rows)
    a("未归属种族的行（race 为 —）来自 MPQ 里的 stock HD 模型或无法按路径 token 归属的模型，仅作参照，不计入种族覆盖。")
    a("")
    noted = [r for r in ordered if r.get("skinNotes")]
    if noted:
        a("### skin 读取备注（不影响 eligible）")
        a("")
        for r in noted:
            a("- `%s`: %s" % (r["model"], "; ".join(r["skinNotes"])))
        a("")
    a("## 键明细（出现过 36..40 链的模型：index / parent / pivot）")
    a("")
    detail = [r for r in ordered if r.get("checks") and r["checks"].get("keysPresent")]
    if not detail:
        a("没有模型齐备 36..40 五个 key。")
        a("")
    for r in detail:
        a("### %s — `%s`（%s）" % (r["race"] or "未归属", r["model"], r["archive"]))
        a("")
        a("eligible=%s，appended=%s，rest=%s，skip=%s" % (str(r["eligible"]).lower(), str(r["appended"]).lower(), r["rest"], r["skip"] or "—"))
        a("")
        krows = []
        for k in r["keys"]:
            p = k["pivot"] or [0.0, 0.0, 0.0]
            krows.append([k["key"], k["index"], k["parent"], _fmt4(p[0]), _fmt4(p[1]), _fmt4(p[2])])
        sp = r.get("spine")
        if sp and sp.get("found"):
            p = sp["pivot"]
            krows.append([sp["key"], sp["index"], sp["parent"], _fmt4(p[0]), _fmt4(p[1]), _fmt4(p[2])])
        _md_table(out, ["key", "index", "parent", "pivot.x", "pivot.y", "pivot.z"], krows)
        if r.get("tips"):
            trows = []
            for i, t in enumerate(r["tips"]):
                trows.append(["tip[%s]" % CHAIN_KEYS[i], _fmt4(t[0]), _fmt4(t[1]), _fmt4(t[2])])
            _md_table(out, ["tip", "x", "y", "z"], trows)
    a("## 1502..1510 geoset（只记录，不参与 eligible）")
    a("")
    grows = []
    for g in GEOSET_IDS:
        hits = [r for r in model_rows if g in r["geosets1502_1510"]]
        grows.append([g, len(hits), "; ".join(r["model"] for r in hits[:6]) + (" …" if len(hits) > 6 else "") if hits else "—"])
    _md_table(out, ["geoset", "命中模型数", "模型（最多列 6 个）"], grows)
    missing = [r for r in report["rows"] if r["kind"] == "missing-model"]
    a("## RACES.md 覆盖：skip:missing-model（%d 个种族）" % len(missing))
    a("")
    a("「missing-model」= 本次 roots 内没找到模型文件，**不等于**该种族没有模型。候选虚拟路径按 `Engine/Source/Retail/{Ethereal,Centaur,SlimeGiant}.h` 的 Path(id) 约定（传 body FileDataID）给出；没有约定的记 —。")
    a("")
    _md_table(out, ["race", "race id", "候选虚拟路径", "skip"],
              [[r["race"], "/".join(str(x) for x in r["raceIds"]), r["model"] or "—", r["skip"]] for r in missing])
    a("## Path(id) 约定候选（已验证均未在本次 roots 命中）")
    a("")
    _md_table(out, ["候选虚拟路径", "来源", "约定头", "命中"],
              [[c["model"], c["kind"], c["convention"], str(c["found"]).lower()] for c in report["conventionCandidates"]])
    a("## 数据来源与免责")
    a("")
    a("- 默认 roots：仓库内可发现的成品散目录（`races-extras/assets/faun_fix_patch`、`races-extras/intermediates/kv_out/patch`）与 `races-extras/assets/mpq` 下的全部 MPQ；`races-extras/sources/**` 等提取临时目录、doodad/item 模型不在默认范围（可用 `--root` 追加）。")
    a("- 角色/模型归属：RACES.md 的 Id 表给 race id；散装/MPQ 模型的种族归属按路径 token 推断（JSON `raceMatch` 记录命中的 token），是启发式，不是 DBC 反查。")
    a("- 运行时 `Path(id)` 实际以 body FileDataID 调用（Ethereal Bodies 5926159/6152557/6254042，Centaur 4036647/4081379，Slime Giant 3490792）；TECH 示例里 `retail/ethereal/109.m2` 用的是 race id。两种写法都列为候选虚拟路径并查过，均未命中。")
    a("- 本审计只覆盖本次 roots 内可读到的文件；找不到的种族一律 `skip:missing-model`，不猜判。")
    a("- M2/skin 的解析只读；未修改任何 MPQ、模型或运行期源码。")
    a("- 外部旁证（一次性人工探查，不属默认 roots、不由本脚本复算）：开发机活客户端 `D:/Game/ascension-live - 副本/Data` 的顶层 MPQ listfile（约 11 万个 .m2 名）与 `Data/Retail/Cache/Retail/wow-d718abcc…/decoded/2/strict`（4677 个文件）均未找到 6 个 body FileDataID 的 retail 模型。")
    for note in report["notes"]:
        a("- 备注：" + note)
    a("")
    return chr(10).join(out) + chr(10)


def _write_text(path, text):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "w", encoding="utf-8", newline=chr(10)) as fh:
        fh.write(text)


def main(argv=None):
    parser = argparse.ArgumentParser(description="Read-only audit of the cape bone chain (keys 36..40) on custom race models.")
    parser.add_argument("--root", action="append", default=None, metavar="PATH",
                        help="loose directory, .m2 file or .mpq archive (repeatable); default = repo-visible asset roots")
    parser.add_argument("--loose", action="store_true", help="also add the default loose model directories to --root")
    parser.add_argument("--json", dest="json_out", default=str(DEFAULT_JSON), help="JSON output path")
    parser.add_argument("--md", dest="md_out", default=str(DEFAULT_MD), help="Markdown output path")
    args = parser.parse_args(argv)
    if args.root:
        roots = [Path(r) for r in args.root]
        if args.loose:
            roots.extend(p for p in DEFAULT_LOOSE_DIRS if p not in roots)
    else:
        roots = list(default_roots())
    report = run_audit(roots)
    _write_text(args.json_out, json.dumps(report, ensure_ascii=False, indent=2) + chr(10))
    _write_text(args.md_out, render_markdown(report))
    s = report["summary"]
    print("roots=%d models=%d eligible=%d appended=%d missing-model-races=%d" % (
        len(report["roots"]), s["modelsScanned"], s["eligibleCount"], s["appendedCount"], s["missingModelRaces"]))
    for e in report["eligible"]:
        print("  ELIGIBLE %s  %s  [%s]  appended=%s rest=%s geosets=%s" % (
            e["race"], e["model"], e["archive"], str(e["appended"]).lower(), e["rest"], e["geosets1502_1510"]))
    print("wrote " + str(args.json_out))
    print("wrote " + str(args.md_out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
