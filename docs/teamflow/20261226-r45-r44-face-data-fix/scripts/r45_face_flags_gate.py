#!/usr/bin/env python3
"""r45 S2 read-only red/green gate for the original-ten-races FACE m_flags.

Judges the live effective CharSections.dbc against the independent baseline on the
shared FACE keys only. The single flags criterion lives in r45_face_flags_probe.
face_flag_analysis(); row ids and the two sides' total row counts are never compared.

CLI: python r45_face_flags_gate.py --check-live [--live-data-dir DIR]
     [--baseline-data-dir DIR] [--mutate-one-flag] [--json-out FILE]
Exit codes: 0 = gate green, 1 = gate red, 2 = usage/environment error.
"""
import argparse
import datetime
import hashlib
import importlib.util
import json
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve()
PROBE_PATH = HERE.parent / 'r45_face_flags_probe.py'


def _load_probe():
    name = 'r45_face_flags_probe'
    if name in sys.modules:
        return sys.modules[name]
    spec = importlib.util.spec_from_file_location(name, PROBE_PATH)
    if spec is None or spec.loader is None:
        raise ImportError('cannot load r45 face flags probe: %s' % PROBE_PATH)
    mod = importlib.util.module_from_spec(spec)
    sys.modules[name] = mod
    spec.loader.exec_module(mod)
    return mod


probe = _load_probe()
r44 = probe.r44

TOOL = 'r45_face_flags_gate'
DBC_NAME = probe.DBC_NAME
DBC_RECORD_SIZE = probe.RECORD_SIZE
FLAGS_OFFSET = probe.FLAGS_OFFSET
# Live-side invariants only; the baseline install has its own (42,354) total.
EXPECTED_LIVE_RECORDS = 334758
EXPECTED_CLASSIC_FACE_ROWS = 15475
EXPECTED_SHARED_FACE_KEYS = 12957
SELECTION_COUNT = probe.SELECTION_COUNT
DEFAULT_LIVE_DATA_DIR = probe.DEFAULT_LIVE_DATA_DIR
DEFAULT_BASELINE_DATA_DIR = probe.DEFAULT_BASELINE_DATA_DIR


def evaluate(live_raw, baseline_raw):
    """Judge live vs baseline on shared FACE keys; ids and total rows are ignored."""
    analysis = probe.face_flag_analysis(live_raw, baseline_raw)
    live = analysis['live']
    base = analysis['baseline']
    other = analysis['otherFieldDiffsOnSharedKeys']
    metrics = {
        'totalRows': live['totalRows'],
        'classicFaceRows': live['classicFaceRows'],
        'sharedFaceKeys': analysis['sharedFaceKeys'],
        'flagDiffsOnSharedKeys': analysis['flagDiffsOnSharedKeys'],
        'selectionPassEqualsBaseline': analysis['selectionPassEqualsBaseline'],
        'otherFieldDiffsOnSharedKeys': other,
        'textureNameDiffsOnSharedKeys': other['textureNames'],
        'liveSelectionPassCounts': live['selectionPassCounts'],
        'baselineSelectionPassCounts': base['selectionPassCounts'],
        'baselineTotalRows': base['totalRows'],
        'baselineClassicFaceRows': base['classicFaceRows'],
    }
    failures = []
    if live['totalRows'] != EXPECTED_LIVE_RECORDS:
        failures.append('live total rows %d != expected %d' % (live['totalRows'], EXPECTED_LIVE_RECORDS))
    if live['classicFaceRows'] != EXPECTED_CLASSIC_FACE_ROWS:
        failures.append('live classic face rows %d != expected %d' % (live['classicFaceRows'], EXPECTED_CLASSIC_FACE_ROWS))
    if analysis['sharedFaceKeys'] != EXPECTED_SHARED_FACE_KEYS:
        failures.append('shared FACE keys %d != expected %d' % (analysis['sharedFaceKeys'], EXPECTED_SHARED_FACE_KEYS))
    if analysis['flagDiffsOnSharedKeys'] != 0:
        failures.append('flags differ from baseline on %d shared FACE keys' % analysis['flagDiffsOnSharedKeys'])
    if other['textureNames'] != 0:
        failures.append('textureNames differ from baseline on %d shared FACE keys' % other['textureNames'])
    if other['keyFields'] != 0:
        failures.append('key fields differ on %d shared FACE keys' % other['keyFields'])
    if not analysis['selectionPassEqualsBaseline']:
        diff = ', '.join(
            '%d: live=%s baseline=%s' % (s, live['selectionPassCounts'][str(s)], base['selectionPassCounts'][str(s)])
            for s in range(SELECTION_COUNT)
            if live['selectionPassCounts'][str(s)] != base['selectionPassCounts'][str(s)])
        failures.append('selection pass counts differ from baseline (%s)' % diff)
    return {'ok': not failures, 'failures': failures, 'metrics': metrics}


def _shared_face_record_indexes(rows, base_by):
    out = {}
    for i, r in enumerate(rows):
        k = r44.row_key(r)
        if k in base_by and k not in out:
            out[k] = i
    return out


def mutate_one_flag(live_raw, baseline_raw):
    """Return (mutated_copy, mutation) flipping one shared FACE row in memory only."""
    live_rows = r44.parse_charsections(live_raw)
    base_rows = r44.parse_charsections(baseline_raw)
    base_by = {}
    for r in r44.face_rows(base_rows):
        k = r44.row_key(r)
        if k in base_by:
            raise ValueError('duplicate baseline FACE key: %r' % (k,))
        base_by[k] = r
    indexes = _shared_face_record_indexes(live_rows, base_by)
    keys = sorted(indexes)
    if not keys:
        raise ValueError('no shared FACE key to mutate')
    # Prefer a currently-equal row so the negative control starts from a green state.
    chosen = next((k for k in keys if live_rows[indexes[k]]['flags'] == base_by[k]['flags']), keys[0])
    idx = indexes[chosen]
    off = 20 + idx * DBC_RECORD_SIZE + FLAGS_OFFSET
    buf = bytearray(live_raw)
    old = struct.unpack_from('<I', buf, off)[0]
    new = old ^ 0x1
    struct.pack_into('<I', buf, off, new)
    mutation = {
        'key': list(chosen),
        'recordIndex': idx,
        'byteOffset': off,
        'oldFlags': old,
        'newFlags': new,
    }
    return bytes(buf), mutation


def _sha256(raw):
    return hashlib.sha256(raw).hexdigest()


def _read_effective_dbc(storm, data_dir, locale):
    """Walk the Client PatchFiles chain and return the first archive providing the DBC."""
    for p in r44.archive_list(data_dir, locale):
        try:
            arc = r44.Arc(storm, p)
        except OSError as exc:
            print('[r45-gate] cannot open %s: %s' % (p.name, exc), file=sys.stderr)
            continue
        try:
            raw = arc.read(DBC_NAME)
        finally:
            arc.close()
        if raw is not None:
            return {'mpq': p.name, 'path': str(p), 'raw': raw}
    raise FileNotFoundError('no %s in patch chain under %s' % (DBC_NAME, data_dir))


def _resolve_sources(live_data_dir, baseline_data_dir, locale, stormlib=None):
    storm = r44.load_storm(Path(stormlib) if stormlib else r44.DEFAULT_STORM)
    live = _read_effective_dbc(storm, Path(live_data_dir), locale)
    base = _read_effective_dbc(storm, Path(baseline_data_dir), locale)
    return live, base


def main(argv=None):
    ap = argparse.ArgumentParser(description='r45 S2 read-only face flags red/green gate')
    ap.add_argument('--check-live', action='store_true', help='required: judge the live effective CharSections.dbc')
    ap.add_argument('--live-data-dir', type=Path, default=DEFAULT_LIVE_DATA_DIR)
    ap.add_argument('--baseline-data-dir', type=Path, default=DEFAULT_BASELINE_DATA_DIR)
    ap.add_argument('--locale', default='enUS')
    ap.add_argument('--stormlib', type=Path, default=None)
    ap.add_argument('--mutate-one-flag', action='store_true', help='in-memory negative control: flip one shared FACE row')
    ap.add_argument('--json-out', type=Path, default=None)
    try:
        args = ap.parse_args(argv)
    except SystemExit as exc:
        return int(exc.code) if isinstance(exc.code, int) else 2
    if not args.check_live:
        print('[r45-gate] usage error: --check-live is required', file=sys.stderr)
        return 2
    try:
        live, base = _resolve_sources(args.live_data_dir, args.baseline_data_dir, args.locale, args.stormlib)
        live_raw = live['raw']
        mutation = None
        if args.mutate_one_flag:
            live_raw, mutation = mutate_one_flag(live_raw, base['raw'])
        result = evaluate(live_raw, base['raw'])
        out = {
            'tool': TOOL,
            'generatedAt': datetime.datetime.now().astimezone().isoformat(timespec='seconds'),
            'mode': 'mutate-one-flag' if args.mutate_one_flag else 'check-live',
            'ok': result['ok'],
            'verdict': 'green' if result['ok'] else 'red',
            'failures': result['failures'],
            'metrics': result['metrics'],
            'mutation': mutation,
            'sources': {
                'live': {
                    'mpq': live['mpq'],
                    'rawSize': len(live['raw']),
                    'rawSha256': _sha256(live['raw']),
                    'judgedRawSha256': _sha256(live_raw),
                },
                'baseline': {
                    'mpq': base['mpq'],
                    'rawSize': len(base['raw']),
                    'rawSha256': _sha256(base['raw']),
                },
            },
        }
        if args.json_out is not None:
            out_path = args.json_out if args.json_out.is_absolute() else (Path.cwd() / args.json_out)
            out_path.parent.mkdir(parents=True, exist_ok=True)
            with open(out_path, 'w', encoding='utf-8') as f:
                json.dump(out, f, ensure_ascii=False, indent=2)
                f.write('\n')
    except Exception as exc:
        print('[r45-gate] error: %s' % exc, file=sys.stderr)
        return 2
    m = result['metrics']
    print('[r45-gate] verdict=%s totalRows=%d classicFaceRows=%d sharedFaceKeys=%d flagDiffs=%d textureNameDiffs=%d selectionPassEqualsBaseline=%s' % (
        out['verdict'], m['totalRows'], m['classicFaceRows'], m['sharedFaceKeys'],
        m['flagDiffsOnSharedKeys'], m['textureNameDiffsOnSharedKeys'], m['selectionPassEqualsBaseline']))
    if mutation is not None:
        print('[r45-gate] mutation key=%s recordIndex=%d byteOffset=%d flags %d -> %d' % (
            tuple(mutation['key']), mutation['recordIndex'], mutation['byteOffset'], mutation['oldFlags'], mutation['newFlags']))
    for reason in result['failures']:
        print('[r45-gate] FAIL: %s' % reason)
    if args.json_out is not None:
        print('[r45-gate] json -> %s' % out_path)
    return 0 if result['ok'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
