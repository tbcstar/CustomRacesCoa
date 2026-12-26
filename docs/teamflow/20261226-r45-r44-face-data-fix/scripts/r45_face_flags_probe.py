#!/usr/bin/env python3
"""r45 S1 read-only root-cause probe for the original-ten-races face flags.

Reads the effective CharSections.dbc from the live patch chain and from the independent
baseline install, then reports the m_flags distribution, the shared FACE key diff and the
ComponentFlagsMatch selection counts. Reuses the r44 layer probe parser/chain helpers;
face_flag_analysis() is the single flags criterion shared by gate and apply.

CLI: python r45_face_flags_probe.py [--live-data-dir DIR] [--baseline-data-dir DIR]
     [--locale enUS] [--stormlib DLL] [--out JSON]
"""
import argparse
import collections
import datetime
import hashlib
import importlib.util
import json
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve()
REPO = HERE.parents[4]
R44_PATH = REPO / 'docs' / 'teamflow' / '20261226-r44-original-races-face' / 'scripts' / 'r44_layer_probe.py'


def _load_r44():
    if 'r44_layer_probe' in sys.modules:
        return sys.modules['r44_layer_probe']
    spec = importlib.util.spec_from_file_location('r44_layer_probe', R44_PATH)
    if spec is None or spec.loader is None:
        raise ImportError('cannot load r44 layer probe: %s' % R44_PATH)
    mod = importlib.util.module_from_spec(spec)
    sys.modules['r44_layer_probe'] = mod
    spec.loader.exec_module(mod)
    return mod


r44 = _load_r44()

TOOL = 'r45_face_flags_probe'
RACE_IDS = tuple(range(1, 12))
FACE_SECTION = 1
DBC_NAME = r'DBFilesClient\CharSections.dbc'
FLAGS_OFFSET = 0x1C
RECORD_SIZE = 40
SELECTION_COUNT = 7
DEFAULT_LIVE_DATA_DIR = Path(r'D:/Game/ascension-live - 副本/Data')
DEFAULT_BASELINE_DATA_DIR = Path(r'D:/Game/ascension-live/Data')
DEFAULT_OUT = HERE.parents[1] / 'artifacts' / 'r45_face_flags_probe.json'


def flags_match(flags, selection):
    """Mirror ComponentFlagsMatch (ComponentUtils.cpp:15-41)."""
    f = int(flags) & 0xFFFFFFFF
    if selection == 0:
        return bool(f & 0x1) and not (f & 0xC)
    if selection == 1:
        return bool(f & 0x1) and bool(f & 0x14) and not (f & 0x8)
    if selection == 2:
        return bool(f & 0x3) and not (f & 0xC)
    if selection == 3:
        return bool(f & 0x3) and bool(f & 0x14) and not (f & 0x8)
    if selection == 4:
        return True
    if selection == 5:
        return not (f & 0xC)
    if selection == 6:
        return bool(f & 0x14) and not (f & 0x8)
    return False


def _index_face(rows, label):
    out = {}
    for r in r44.face_rows(rows):
        k = r44.row_key(r)
        if k in out:
            raise ValueError('duplicate FACE key in %s: %r' % (label, k))
        out[k] = r
    return out


def _histogram(rows):
    hist = collections.Counter(int(r['flags']) & 0xFFFFFFFF for r in rows)
    return {str(k): hist[k] for k in sorted(hist)}


def _selection_counts(shared_keys, by_key):
    counts = {}
    for sel in range(SELECTION_COUNT):
        counts[str(sel)] = sum(1 for k in shared_keys if flags_match(by_key[k]['flags'], sel))
    return counts


def _classic_non_face_digest(raw, rows):
    h = hashlib.sha256()
    n = 0
    for i, r in enumerate(rows):
        if r['raceID'] in RACE_IDS and r['sexID'] in (0, 1) and r['baseSection'] != FACE_SECTION:
            off = 20 + i * RECORD_SIZE
            h.update(raw[off:off + RECORD_SIZE])
            n += 1
    return h.hexdigest(), n


def face_flag_analysis(live_raw, baseline_raw):
    """Single flags criterion: shared FACE keys, live flags vs independent baseline flags."""
    live_rows = r44.parse_charsections(live_raw)
    base_rows = r44.parse_charsections(baseline_raw)
    live_face = r44.face_rows(live_rows)
    base_face = r44.face_rows(base_rows)
    live_by = _index_face(live_rows, 'live')
    base_by = _index_face(base_rows, 'baseline')
    shared = sorted(set(live_by) & set(base_by))

    flag_diffs = 0
    id_diffs = 0
    texture_diffs = 0
    key_field_diffs = 0
    migration = collections.Counter()
    for k in shared:
        lr = live_by[k]
        br = base_by[k]
        if lr['flags'] != br['flags']:
            flag_diffs += 1
        if lr['id'] != br['id']:
            id_diffs += 1
        if list(lr['textureNames']) != list(br['textureNames']):
            texture_diffs += 1
        if r44.row_key(lr) != r44.row_key(br):
            key_field_diffs += 1
        migration['%d->%d' % (br['flags'], lr['flags'])] += 1

    live_counts = _selection_counts(shared, live_by)
    base_counts = _selection_counts(shared, base_by)
    live_digest, live_nonface = _classic_non_face_digest(live_raw, live_rows)
    base_digest, base_nonface = _classic_non_face_digest(baseline_raw, base_rows)

    return {
        'live': {
            'totalRows': len(live_rows),
            'classicFaceRows': len(live_face),
            'flagsHistogram': _histogram(live_face),
            'selectionPassCounts': live_counts,
        },
        'baseline': {
            'totalRows': len(base_rows),
            'classicFaceRows': len(base_face),
            'flagsHistogram': _histogram(base_face),
            'selectionPassCounts': base_counts,
        },
        'sharedFaceKeys': len(shared),
        'flagDiffsOnSharedKeys': flag_diffs,
        'otherFieldDiffsOnSharedKeys': {
            'id': id_diffs,
            'textureNames': texture_diffs,
            'keyFields': key_field_diffs,
        },
        'migration': {k: migration[k] for k in sorted(migration)},
        'classicNonFaceDigest': {
            'live': live_digest,
            'baseline': base_digest,
            'equal': live_digest == base_digest,
        },
        'selectionPassEqualsBaseline': live_counts == base_counts,
    }


def _read_effective_dbc(storm, data_dir, locale):
    chain = r44.archive_list(data_dir, locale)
    for p in chain:
        try:
            arc = r44.Arc(storm, p)
        except OSError as exc:
            print('[r45-probe] cannot open %s: %s' % (p.name, exc), file=sys.stderr)
            continue
        try:
            raw = arc.read(DBC_NAME)
        finally:
            arc.close()
        if raw is not None:
            return {'mpq': p.name, 'path': str(p), 'raw': raw}
    raise FileNotFoundError('no %s in patch chain under %s' % (DBC_NAME, data_dir))


def build_probe(live_data_dir, baseline_data_dir, locale='enUS', stormlib=None):
    live_data_dir = Path(live_data_dir)
    baseline_data_dir = Path(baseline_data_dir)
    storm = r44.load_storm(Path(stormlib) if stormlib else r44.DEFAULT_STORM)
    live = _read_effective_dbc(storm, live_data_dir, locale)
    base = _read_effective_dbc(storm, baseline_data_dir, locale)
    analysis = face_flag_analysis(live['raw'], base['raw'])
    result = {
        'tool': TOOL,
        'generatedAt': datetime.datetime.now().astimezone().isoformat(timespec='seconds'),
        'sources': {
            'live': {
                'mpq': live['mpq'],
                'rawSize': len(live['raw']),
                'rawSha256': hashlib.sha256(live['raw']).hexdigest(),
            },
            'baseline': {
                'mpq': base['mpq'],
                'rawSize': len(base['raw']),
                'rawSha256': hashlib.sha256(base['raw']).hexdigest(),
            },
        },
    }
    result.update(analysis)
    green = (analysis['flagDiffsOnSharedKeys'] == 0 and analysis['selectionPassEqualsBaseline'])
    result['verdict'] = 'green' if green else 'red'
    return result


def main(argv=None):
    ap = argparse.ArgumentParser(description='r45 S1 read-only face flags probe')
    ap.add_argument('--live-data-dir', type=Path, default=DEFAULT_LIVE_DATA_DIR)
    ap.add_argument('--baseline-data-dir', type=Path, default=DEFAULT_BASELINE_DATA_DIR)
    ap.add_argument('--locale', default='enUS')
    ap.add_argument('--stormlib', type=Path, default=None)
    ap.add_argument('--out', type=Path, default=DEFAULT_OUT)
    try:
        args = ap.parse_args(argv)
    except SystemExit as exc:
        return int(exc.code) if isinstance(exc.code, int) else 2
    try:
        result = build_probe(args.live_data_dir, args.baseline_data_dir, args.locale, args.stormlib)
        out = args.out if args.out.is_absolute() else (Path.cwd() / args.out)
        out.parent.mkdir(parents=True, exist_ok=True)
        with open(out, 'w', encoding='utf-8') as f:
            json.dump(result, f, ensure_ascii=False, separators=(',', ':'))
    except Exception as exc:
        print('[r45-probe] error: %s' % exc, file=sys.stderr)
        return 2
    print('[r45-probe] verdict=%s sharedFaceKeys=%d flagDiffs=%d classicFaceRows=%d selectionLive=%s -> %s' % (
        result['verdict'], result['sharedFaceKeys'], result['flagDiffsOnSharedKeys'],
        result['live']['classicFaceRows'], json.dumps(result['live']['selectionPassCounts'], sort_keys=True), out))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
