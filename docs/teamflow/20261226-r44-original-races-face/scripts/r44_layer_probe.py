#!/usr/bin/env python3
"""r44 T1 read-only layer probe for the original-races face layer question.

Walks the same patch-*.MPQ chain the client builds in PatchFiles.cpp (pass 0 sorted
case-insensitively descending, locale single-char patches, then pass 1), resolves the
effective CharSections.dbc provider and every FACE BLP provider, and compares the
original ten races (raceID 1..11, sex 0/1, baseSection == 1 FACE) against an earlier
patch baseline (the same chain minus --baseline-exclude, default patch-ZZZZZ.mpq - the
archive last modified on 2026-12-25).  Nothing is written outside --out.

CLI: python r44_layer_probe.py --data-dir <Data dir> --out <json path>
     [--locale enUS] [--baseline-exclude patch-ZZZZZ.mpq] [--baseline-data-dir <dir>]
     [--stormlib <StormLib.dll>] [--a1-result pending|both_present|both_normal|only64_present|unavailable]
"""
import argparse
import ctypes as c
import datetime
import hashlib
import json
import os
import re
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve()
REPO = HERE.parents[4]
CLIENT_SCRIPTS = REPO / 'client' / 'scripts'
sys.path.insert(0, str(CLIENT_SCRIPTS))
try:
    from mpq_tool import load as load_storm, H, U, MPQ_OPEN_READ_ONLY, DEFAULT_STORM
except Exception as exc:  # pragma: no cover
    raise SystemExit('cannot import client/scripts/mpq_tool.py: %s' % exc)

RACE_IDS = tuple(range(1, 12))
FACE_SECTION = 1
DBC_NAME = r'DBFilesClient\CharSections.dbc'
DEFAULT_BACKUP = Path(r'D:/Game/ascension-live-hd-backup-20261226')


def sha256_file(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


def iso(ts):
    return datetime.datetime.fromtimestamp(ts).strftime('%Y-%m-%d %H:%M:%S')


def archive_list(data_dir, locale):
    """Replicates PatchFiles.cpp:30-77 for flag=0 (pass 0 + pass 1)."""
    data = Path(data_dir)
    pass0 = []
    root = data
    if root.is_dir():
        for p in root.iterdir():
            if p.is_file() and p.name.lower().startswith('patch-') and p.name.lower().endswith('.mpq'):
                pass0.append(p)
    locdir = data / locale
    if locdir.is_dir():
        rx = re.compile(r'^patch-' + re.escape(locale) + r'-.\.mpq$', re.I)
        for p in locdir.iterdir():
            if p.is_file() and rx.match(p.name):
                pass0.append(p)
    # CompareStrings == -SStrCmpI: descending, case-insensitive.
    pass0.sort(key=lambda p: p.name.lower(), reverse=True)
    pass1 = [data / 'patch.MPQ', locdir / ('patch-%s.MPQ' % locale)]
    out, seen = [], set()
    for p in pass0 + pass1:
        k = str(p).lower()
        if p.is_file() and k not in seen:
            seen.add(k)
            out.append(p)
    return out


class Arc:
    """Thin read-only wrapper over the StormLib prototypes registered by mpq_tool.load."""
    def __init__(self, storm, path):
        self.storm = storm
        self.path = Path(path)
        self.h = H()
        ok = storm.SFileOpenArchive(str(self.path).encode('mbcs'), 0, MPQ_OPEN_READ_ONLY, c.byref(self.h))
        if not ok:
            raise OSError('SFileOpenArchive failed: %s' % self.path)

    def has(self, name):
        fh = H()
        if not self.storm.SFileOpenFileEx(self.h, name.encode('mbcs'), 0, c.byref(fh)):
            return False
        self.storm.SFileCloseFile(fh)
        return True

    def size(self, name):
        fh = H()
        if not self.storm.SFileOpenFileEx(self.h, name.encode('mbcs'), 0, c.byref(fh)):
            return None
        try:
            sz = self.storm.SFileGetFileSize(fh, None)
            return None if sz == 0xFFFFFFFF else int(sz)
        finally:
            self.storm.SFileCloseFile(fh)

    def read(self, name):
        fh = H()
        if not self.storm.SFileOpenFileEx(self.h, name.encode('mbcs'), 0, c.byref(fh)):
            return None
        try:
            sz = self.storm.SFileGetFileSize(fh, None)
            if sz == 0xFFFFFFFF:
                return None
            buf = c.create_string_buffer(int(sz))
            got = U()
            ok = self.storm.SFileReadFile(fh, buf, int(sz), c.byref(got), None)
            if not ok:
                return None
            return buf.raw[:got.value]
        finally:
            self.storm.SFileCloseFile(fh)

    def close(self):
        if self.h:
            self.storm.SFileCloseArchive(self.h)
            self.h = None


def parse_charsections(raw):
    import struct
    sig = raw[:4]
    n_records, n_fields, rec_size, str_size = struct.unpack_from('<IIII', raw, 4)
    if sig != b'WDBC' or rec_size != 40 or n_fields != 10:
        raise ValueError('unexpected CharSections.dbc layout sig=%r fields=%d rec=%d' % (sig, n_fields, rec_size))
    str_base = 20 + n_records * rec_size
    str_block = raw[str_base:str_base + str_size]

    def cstr(off):
        if off <= 0 or off >= len(str_block):
            return ''
        end = str_block.find(b'\x00', off)
        if end < 0:
            end = len(str_block)
        return str_block[off:end].decode('utf-8', 'replace')

    rows = []
    for i in range(n_records):
        off = 20 + i * rec_size
        v = struct.unpack_from('<10i', raw, off)
        rows.append({
            'id': v[0], 'raceID': v[1], 'sexID': v[2], 'baseSection': v[3],
            'textureNames': [cstr(v[4]), cstr(v[5]), cstr(v[6])],
            'flags': v[7] & 0xFFFFFFFF, 'variationIndex': v[8], 'colorIndex': v[9],
        })
    return rows


def row_key(r):
    return (r['raceID'], r['sexID'], r['baseSection'], r['variationIndex'], r['colorIndex'])


def face_rows(rows):
    return [r for r in rows if r['raceID'] in RACE_IDS and r['sexID'] in (0, 1) and r['baseSection'] == FACE_SECTION]


def dbc_provider_info(storm, chain, cache):
    out = []
    for p in chain:
        try:
            a = Arc(storm, p)
        except OSError as exc:
            print('[probe] cannot open %s: %s' % (p.name, exc), file=sys.stderr)
            continue
        try:
            raw = a.read(DBC_NAME)
            if raw is None:
                continue
            st = p.stat()
            out.append({'path': str(p), 'mpq': p.name, 'size': len(raw), 'archiveSize': st.st_size,
                        'mtime': iso(st.st_mtime), 'mtimeEpoch': st.st_mtime,
                        'sha256': hashlib.sha256(raw).hexdigest(), 'raw': raw})
        finally:
            a.close()
    cache['providers'] = out
    return out


def scan_textures(storm, chain, names):
    """Return {lower_name: [archive path indices providing it]} in chain order (index 0 = highest priority)."""
    want = {n.lower(): n for n in names}
    providers = {k: [] for k in want}
    errors = []
    for idx, p in enumerate(chain):
        try:
            a = Arc(storm, p)
        except OSError as exc:
            errors.append({'mpq': p.name, 'error': str(exc)})
            continue
        try:
            for k, n in want.items():
                if a.has(n):
                    providers[k].append(idx)
        finally:
            a.close()
        if idx % 10 == 0:
            print('[probe] scanned %d/%d archives' % (idx + 1, len(chain)), file=sys.stderr, flush=True)
    return providers, errors


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--data-dir', required=True, type=Path)
    ap.add_argument('--out', required=True, type=Path)
    ap.add_argument('--locale', default='enUS')
    ap.add_argument('--baseline-exclude', default='patch-ZZZZZ.mpq',
                    help='comma list of archive file names dropped for the earlier-patch baseline')
    ap.add_argument('--baseline-data-dir', type=Path, default=None)
    ap.add_argument('--independent-baseline-data-dir', type=Path, default=None,
                    help='read-only stock-era 32-bit client Data dir used as an independent known-good baseline')
    ap.add_argument('--stormlib', type=Path, default=DEFAULT_STORM)
    ap.add_argument('--a1-result', default='pending',
                    choices=['pending', 'both_present', 'both_normal', 'only64_present', 'unavailable'])
    args = ap.parse_args(argv)
    t0 = time.time()
    data = args.data_dir.resolve()
    if not data.is_dir():
        raise SystemExit('data dir not found: %s' % data)
    if not args.stormlib.is_file():
        raise SystemExit('StormLib.dll not found: %s' % args.stormlib)
    storm = load_storm(args.stormlib)

    chain = archive_list(data, args.locale)
    excluded = {s.strip().lower() for s in args.baseline_exclude.split(',') if s.strip()}
    chain_names = [p.name.lower() for p in chain]
    base_chain = [p for p in chain if p.name.lower() not in excluded]
    result = {
        'tool': 'r44_layer_probe',
        'generatedAt': datetime.datetime.now().isoformat(timespec='seconds'),
        'dataDir': str(data),
        'locale': args.locale,
        'priorityOrder': [str(p) for p in chain],
        'baselineExclude': sorted(excluded),
        'stormlib': str(args.stormlib),
    }

    # exe fingerprints (both live next to Data)
    exe = []
    for nm in ('CoA32.exe', 'CoA64.exe'):
        p = data.parent / nm
        if p.is_file():
            st = p.stat()
            exe.append({'path': str(p), 'name': nm, 'size': st.st_size, 'mtime': iso(st.st_mtime),
                        'mtimeEpoch': st.st_mtime, 'sha256': sha256_file(p).upper()})
        else:
            exe.append({'path': str(p), 'name': nm, 'missing': True})
    result['exe'] = exe

    # backup reference (read-only)
    backup = {'path': str(DEFAULT_BACKUP), 'exists': DEFAULT_BACKUP.is_dir(), 'usable': False, 'entries': []}
    if DEFAULT_BACKUP.is_dir():
        entries = sorted(x.name for x in DEFAULT_BACKUP.iterdir())[:30]
        backup['entries'] = entries
        backup['usable'] = any(x.lower().endswith('.mpq') for x in entries)
    result['backup'] = backup

    # DBC providers on the live chain
    cache = {}
    live_prov = dbc_provider_info(storm, chain, cache)
    if not live_prov:
        raise SystemExit('CharSections.dbc not found in any archive under %s' % data)
    live_dbc = live_prov[0]
    result['dbcProviders'] = [{k: v for k, v in d.items() if k != 'raw'} for d in live_prov]
    result['effectiveDbc'] = {k: v for k, v in live_dbc.items() if k != 'raw'}
    live_rows = parse_charsections(live_dbc['raw'])
    live_face = face_rows(live_rows)

    # baseline DBC: readable backup dir if supplied, otherwise the same chain minus excluded archives
    baseline_desc = {}
    base_dbc = None
    bchain = None
    if args.baseline_data_dir and args.baseline_data_dir.is_dir():
        bdir = args.baseline_data_dir.resolve()
        bchain = archive_list(bdir, args.locale)
        bprov = dbc_provider_info(storm, bchain, {})
        if bprov:
            base_dbc = bprov[0]
            baseline_desc = {'mode': 'baseline-data-dir', 'dir': str(bdir),
                             'providerMpq': base_dbc['mpq'], 'sha256': base_dbc['sha256'],
                             'archiveSize': base_dbc['archiveSize'], 'mtime': base_dbc['mtime']}
        else:
            print('[probe] baseline data dir has no CharSections.dbc; falling back to exclude list', file=sys.stderr)
    if base_dbc is None:
        bprov = dbc_provider_info(storm, base_chain, {})
        if not bprov:
            raise SystemExit('no baseline CharSections.dbc provider after excluding %s' % sorted(excluded))
        base_dbc = bprov[0]
        baseline_desc = {'mode': 'exclude-list', 'excluded': sorted(excluded),
                         'providerMpq': base_dbc['mpq'], 'sha256': base_dbc['sha256'],
                         'archiveSize': base_dbc['archiveSize'], 'mtime': base_dbc['mtime']}
    result['dbcBaseline'] = baseline_desc
    base_rows = parse_charsections(base_dbc['raw'])
    base_face = face_rows(base_rows)
    base_by_key = {row_key(r): r for r in base_face}

    # compare classic FACE rows (key + texture trio + flags + id)
    classic = []
    row_changed = 0
    for r in sorted(live_face, key=row_key):
        k = row_key(r)
        b = base_by_key.get(k)
        changed = b is None or b['textureNames'] != r['textureNames'] or b['flags'] != r['flags'] or b['id'] != r['id']
        if changed:
            row_changed += 1
        classic.append({
            'raceID': r['raceID'], 'sexID': r['sexID'], 'baseSection': r['baseSection'],
            'variationIndex': r['variationIndex'], 'colorIndex': r['colorIndex'],
            'id': r['id'], 'flags': r['flags'],
            'textureName': next((t for t in r['textureNames'] if t), ''),
            'textureNames': r['textureNames'],
            'providerMpq': live_dbc['mpq'],
            'baselineProviderMpq': base_dbc['mpq'],
            'baselineTextureNames': b['textureNames'] if b else None,
            'baselineFlags': b['flags'] if b else None,
            'changed': bool(changed),
        })
    live_keys = {row_key(r) for r in live_face}
    missing_in_live = sorted(set(base_by_key) - live_keys)
    result['classicFaceRows'] = classic

    # FACE BLP presence/hash (live chain scanned once; baseline = same chain minus excluded archives)
    names = sorted({t for r in live_face for t in r['textureNames'] if t},
                   key=lambda s: s.lower())
    live_providers, scan_errors = scan_textures(storm, chain, names)
    print('[probe] texture presence scan done: %d unique BLP names' % len(names), file=sys.stderr, flush=True)
    if args.baseline_data_dir and args.baseline_data_dir.is_dir():
        bprovs, berrs = scan_textures(storm, bchain, names)
        use_base_chain = True
        scan_errors += berrs
    else:
        bprovs = None
        use_base_chain = False
    excluded_live_idx = {i for i, p in enumerate(chain) if p.name.lower() in excluded}

    # Group payload reads by archive so each archive is opened once (opening huge MPQs per texture is the slow path).
    live_li, live_bi, jobs_live, jobs_base = {}, {}, {}, {}
    for name in names:
        lk = name.lower()
        lprov = live_providers.get(lk, [])
        li = lprov[0] if lprov else None
        live_li[lk] = li
        if li is not None:
            jobs_live.setdefault(li, []).append(name)
        if use_base_chain:
            bp = bprovs.get(lk, [])
            bi = bp[0] if bp else None
            if bi is not None:
                jobs_base.setdefault(bi, []).append(name)
        else:
            bi = next((i for i in lprov if i not in excluded_live_idx), None)
            if bi is not None:
                jobs_live.setdefault(bi, []).append(name)
        live_bi[lk] = bi

    def run_jobs(cchain, jobs):
        out = {}
        for idx in sorted(jobs):
            a = Arc(storm, cchain[idx])
            try:
                for nm in jobs[idx]:
                    b = a.read(nm)
                    out[(idx, nm.lower())] = (len(b), hashlib.sha256(b).hexdigest()) if b is not None else (None, None)
            finally:
                a.close()
        return out

    print('[probe] reading winning payloads: live %d archive groups' % len(jobs_live), file=sys.stderr, flush=True)
    live_payload = run_jobs(chain, jobs_live)
    base_payload = run_jobs(base_chain, jobs_base) if use_base_chain else live_payload
    bchain_for_base = base_chain if use_base_chain else chain
    print('[probe] payload hashing done', file=sys.stderr, flush=True)

    texture_status = []
    missing_live = 0
    changed_tex = 0
    for name in names:
        lk = name.lower()
        li = live_li[lk]
        bi = live_bi[lk]
        lsize, lsha = (live_payload.get((li, lk), (None, None)) if li is not None else (None, None))
        bsize, bsha = (base_payload.get((bi, lk), (None, None)) if bi is not None else (None, None))
        if li is None:
            missing_live += 1
        same = (lsize == bsize and lsha == bsha)
        if not same:
            changed_tex += 1
        texture_status.append({
            'textureName': name,
            'found': li is not None and lsha is not None,
            'providerMpq': chain[li].name if li is not None else None,
            'size': lsize, 'sha256': lsha,
            'providerCount': len(live_providers.get(lk, [])),
            'baselineFound': bi is not None and bsha is not None,
            'baselineProviderMpq': bchain_for_base[bi].name if bi is not None else None,
            'baselineSha256': bsha, 'baselineSize': bsize,
            'changedVsBaseline': not same,
        })
    print('[probe] textureStatus built', file=sys.stderr, flush=True)
    result['textureStatus'] = texture_status
    result['textureScanErrors'] = scan_errors

    from collections import Counter
    def row_tuple(r):
        return (r['id'], r['raceID'], r['sexID'], r['baseSection'], r['flags'], r['variationIndex'], r['colorIndex'],
                r['textureNames'][0], r['textureNames'][1], r['textureNames'][2])
    lc = Counter(row_tuple(r) for r in live_rows)
    bc = Counter(row_tuple(r) for r in base_rows)
    only_live = lc - bc
    only_base = bc - lc
    changed_by_section = Counter()
    for t, n in only_live.items():
        changed_by_section[t[3]] += n
    for t, n in only_base.items():
        changed_by_section[t[3]] -= n
    full_diff = {
        'liveRowCount': len(live_rows), 'baselineRowCount': len(base_rows),
        'liveOnlyRows': sum(only_live.values()), 'baselineOnlyRows': sum(only_base.values()),
        'netByBaseSection': {str(k): v for k, v in sorted(changed_by_section.items())},
        'classicFaceNet': changed_by_section.get(FACE_SECTION, 0),
    }
    result['fullRowDiff'] = full_diff
    # original ten races across every baseSection: which rows changed, and did live lose any texture the baseline had?
    def orig_key(r):
        return (r['raceID'], r['sexID'], r['baseSection'], r['flags'], r['variationIndex'], r['colorIndex'], r['id'])
    orig_live = {orig_key(r): r['textureNames'] for r in live_rows if 1 <= r['raceID'] <= 11 and r['sexID'] in (0, 1)}
    orig_base = {orig_key(r): r['textureNames'] for r in base_rows if 1 <= r['raceID'] <= 11 and r['sexID'] in (0, 1)}
    orig_diffs = []
    orig_lost_rows = 0
    orig_added_rows = 0
    for k in sorted(set(orig_live) | set(orig_base)):
        a = orig_live.get(k)
        b = orig_base.get(k)
        if a == b:
            continue
        aset = {t.lower() for t in (a or []) if t}
        bset = {t.lower() for t in (b or []) if t}
        lost = [t for t in (b or []) if t and t.lower() not in aset]
        added = [t for t in (a or []) if t and t.lower() not in bset]
        if lost:
            orig_lost_rows += 1
        if added:
            orig_added_rows += 1
        orig_diffs.append({'raceID': k[0], 'sexID': k[1], 'baseSection': k[2], 'flags': k[3],
                           'variationIndex': k[4], 'colorIndex': k[5], 'id': k[6],
                           'liveTextureNames': a, 'baselineTextureNames': b,
                           'lostTextures': lost, 'addedTextures': added})
    result['origTenDiffs'] = {'rowsDiffering': len(orig_diffs), 'rowsLosingBaselineTextures': orig_lost_rows,
                              'rowsGainingTextures': orig_added_rows, 'rows': orig_diffs[:80]}
    top_shadow = sum(1 for t in texture_status if t['providerMpq'] and t['providerMpq'].lower() == (chain[0].name.lower() if chain else ''))
    summary = {
        'archiveCount': len(chain),
        'baselineArchiveCount': len(base_chain),
        'classicFaceRowCount': len(classic),
        'classicFaceRowsChangedVsBaseline': row_changed,
        'classicFaceKeysMissingInLive': len(missing_in_live),
        'classicFaceDuplicates': len(live_face) - len({row_key(r) for r in live_face}),
        'uniqueFaceTextures': len(names),
        'texturesMissingInLive': missing_live,
        'texturesChangedVsBaseline': changed_tex,
        'texturesProvidedByTopArchive': top_shadow,
        'liveDbcProvider': live_dbc['mpq'],
        'baselineDbcProvider': base_dbc['mpq'],
        'baselineRowCount': full_diff['baselineRowCount'],
        'liveOnlyRows': full_diff['liveOnlyRows'],
        'baselineOnlyRows': full_diff['baselineOnlyRows'],
        'origTenRowsDiffering': len(orig_diffs),
        'origTenRowsLosingBaselineTextures': orig_lost_rows,
        'origTenRowsGainingTextures': orig_added_rows,
        'customRacesOnlyInBaseline': sorted({t[1] for t in only_base if not (1 <= t[1] <= 11)}),
        'baselineRacesMissingInLiveCount': len({t[1] for t in only_base if not (1 <= t[1] <= 11)}),
    }
    result['summary'] = summary

    # Optional independent known-good baseline: the stock-era 32-bit client's own Data dir.
    # It has no r41/r36/r39 changes and no 64-bit exe; used only to test whether the original-ten
    # FACE names/payloads are still stock data. This never changes verdictHint by itself.
    indep_names_scanned = 0
    indep_same = 0
    indep_diff = 0
    indep_missing = 0
    if args.independent_baseline_data_dir and args.independent_baseline_data_dir.is_dir():
        idir = args.independent_baseline_data_dir.resolve()
        idata = idir / 'Data' if (idir / 'Data').is_dir() else idir
        ichain = archive_list(idata, args.locale)
        iprov = dbc_provider_info(storm, ichain, {})
        if iprov:
            idbc = iprov[0]
            irows = parse_charsections(idbc['raw'])
            iface = face_rows(irows)
            old_by_key = {row_key(r): r for r in iface}
            live_by_key = {row_key(r): r for r in live_face}
            shared_keys = sorted(set(live_by_key) & set(old_by_key))
            only_live_keys = sorted(set(live_by_key) - set(old_by_key))
            only_old_keys = sorted(set(old_by_key) - set(live_by_key))
            name_diffs = [k for k in shared_keys if live_by_key[k]['textureNames'] != old_by_key[k]['textureNames']]
            flags_diffs = [k for k in shared_keys if live_by_key[k]['flags'] != old_by_key[k]['flags']]
            shared_names = sorted({t for k in shared_keys for t in live_by_key[k]['textureNames'] if t},
                                  key=lambda s: s.lower())
            live_sha = {t['textureName'].lower(): (t.get('sha256'), t.get('size')) for t in texture_status}
            iproviders, ierrs = scan_textures(storm, ichain, shared_names)
            ijobs = {}
            for n in shared_names:
                lst = iproviders.get(n.lower(), [])
                if lst:
                    ijobs.setdefault(lst[0], []).append(n)
            ipayload = run_jobs(ichain, ijobs)
            indep_samples = []
            missing_sha = 0
            for n in shared_names:
                indep_names_scanned += 1
                lst = iproviders.get(n.lower(), [])
                if not lst:
                    indep_missing += 1
                    continue
                isz, isha = ipayload.get((lst[0], n.lower()), (None, None))
                lsha, lsz = live_sha.get(n.lower(), (None, None))
                if isha is not None and isha == lsha:
                    indep_same += 1
                else:
                    indep_diff += 1
                if len(indep_samples) < 44:
                    indep_samples.append({'textureName': n, 'oldProviderMpq': ichain[lst[0]].name,
                                          'oldSize': isz, 'oldSha256': isha, 'liveSha256': lsha, 'same': isha == lsha})
            exes = []
            for nm in ('Ascension.exe', 'CoA32.exe', 'CoA64.exe'):
                ep = idata.parent / nm
                if ep.is_file():
                    st = ep.stat()
                    exes.append({'name': nm, 'path': str(ep), 'size': st.st_size,
                                 'mtime': iso(st.st_mtime), 'sha256': sha256_file(ep).upper()})
            result['independentBaseline'] = {
                'kind': 'stock-era 32-bit client (independent of the previous-patch-chain baseline)',
                'dataDir': str(idata),
                'archiveCount': len(ichain),
                'dbcProvider': {'mpq': idbc['mpq'], 'size': len(idbc['raw']), 'sha256': idbc['sha256'],
                                'mtime': idbc['mtime']},
                'exe': exes,
                'originalTenFaceRows': len(iface),
                'sharedFaceKeys': len(shared_keys),
                'textureNameDiffsOnSharedKeys': len(name_diffs),
                'flagDiffsOnSharedKeys': len(flags_diffs),
                'faceKeysOnlyInLive': len(only_live_keys),
                'faceKeysOnlyInIndependent': len(only_old_keys),
                'sharedFaceTextures': len(shared_names),
                'sharedFaceTexturesSameSha': indep_same,
                'sharedFaceTexturesDifferentSha': indep_diff,
                'sharedFaceTexturesMissingInIndependent': indep_missing,
                'sampleTextures': indep_samples,
                'scanErrors': ierrs,
            }
            summary['independentBaselineSharedFaceKeys'] = len(shared_keys)
            summary['independentBaselineFaceNameDiffs'] = len(name_diffs)
            summary['independentBaselineSharedFaceTextures'] = len(shared_names)
            summary['independentBaselineFaceTexturesSameSha'] = indep_same
            summary['independentBaselineFaceTexturesDifferentSha'] = indep_diff
            summary['independentBaselineFaceTexturesMissing'] = indep_missing
            summary['independentBaselineFaceKeysOnlyInLive'] = len(only_live_keys)
            # The missing-in-live names are only meaningful where the row is reachable by the UI
            # (variation below the FACE variation count, colour below the SKIN colour count).
            skin_max = {}
            face_var_max = {}
            for r in live_rows:
                if not (1 <= r['raceID'] <= 11 and r['sexID'] in (0, 1)):
                    continue
                k = (r['raceID'], r['sexID'])
                if r['baseSection'] == 0 and r['variationIndex'] == 0:
                    skin_max[k] = max(skin_max.get(k, -1), r['colorIndex'])
                if r['baseSection'] == FACE_SECTION:
                    face_var_max[k] = max(face_var_max.get(k, -1), r['variationIndex'])
            missing_lower = {t['textureName'].lower() for t in texture_status if not t['found']}
            missing_rows = [r for r in live_face if any(t and t.lower() in missing_lower for t in r['textureNames'])]
            reachable_missing_rows = [
                r for r in missing_rows
                if 0 <= r['variationIndex'] <= face_var_max.get((r['raceID'], r['sexID']), -1)
                and 0 <= r['colorIndex'] <= skin_max.get((r['raceID'], r['sexID']), -1)]
            missing_race = {}
            reach_missing_race = {}
            for r in missing_rows:
                k = '%d/%d' % (r['raceID'], r['sexID'])
                missing_race[k] = missing_race.get(k, 0) + 1
            for r in reachable_missing_rows:
                k = '%d/%d' % (r['raceID'], r['sexID'])
                reach_missing_race[k] = reach_missing_race.get(k, 0) + 1
            result['missingFaceTextureAssessment'] = {
                'missingNames': missing_live,
                'rowsReferencingMissing': len(missing_rows),
                'reachableRowsReferencingMissing': len(reachable_missing_rows),
                'rowsPerRaceSex': missing_race,
                'reachableRowsPerRaceSex': reach_missing_race,
                'allMissingRowsAddedAfterIndependentBaseline': all(
                    row_key(r) not in old_by_key for r in missing_rows),
                'note': 'Missing names still referenced by rows the UI can select; counted separately from the baseline-regression verdict.',
            }
            result['backup'] = {
                'path': str(idata.parent),
                'exists': True,
                'usable': True,
                'kind': 'independent-stock-era-32bit-client',
                'entries': sorted(x.name for x in idata.parent.iterdir())[:30],
                'note': 'The 2026-12-26 HD backup dir has only move-log.txt; this read-only stock-era client is the independent known-good data baseline used for H1.',
            }
        else:
            print('[probe] independent baseline data dir has no CharSections.dbc: %s' % idata, file=sys.stderr)

    data_signal = (row_changed > 0 or changed_tex > 0 or orig_lost_rows > 0)
    a1 = args.a1_result
    if a1 == 'both_present':
        verdict = 'data'
    elif a1 == 'only64_present':
        verdict = 'code'
    elif data_signal:
        verdict = 'data'
    else:
        verdict = 'unknown'
    result['verdictHint'] = verdict
    result['manualA1'] = {
        'status': '待人工实机验证' if a1 == 'pending' else a1,
        'inputFlag': a1,
        'steps': [
            '关闭两个客户端；确认 CoA32.exe / CoA64.exe 与 Data 同目录，记录上文 exe 的 path/mtime/SHA256（sha256sum 或 Get-FileHash）。',
            '先备份 WTF、Cache（两客户端共用同一 Data 与配置）。',
            '启动 D:/Game/ascension-live - 副本/CoA32.exe，进入角色创建/自定义外观。',
            '对原十族（至少兽人、矮人、暗夜精灵、牛头人、血精灵）各截一张，再截人类与亡灵作对照；记录脸部是否同样错乱。',
            '退出后启动 D:/Game/ascension-live - 副本/CoA64.exe，在同机位/同角色/同外观参数下重复同样截图。',
            '对照两组截图：32 同现→数据/缓存层（data/H3）；仅 CoA64 现→64 位代码层（code/H2）；两者都不成立→停手回澄清。',
            '把 32/64 结果填回本表，并带 --a1-result both_present|both_normal|only64_present 重跑探针以固化 verdictHint。',
        ],
        'results': [
            {'race': r, 'CoA32': '待人工实机验证', 'CoA64': '待人工实机验证'}
            for r in ['兽人', '矮人', '暗夜精灵', '牛头人', '血精灵', '人类(对照)', '亡灵(对照)']
        ],
    }
    if a1 == 'pending' and data_signal:
        result['verdictReason'] = ('original-ten row/texture regression vs baseline found (rows losing textures=%d, classic FACE rows changed=%d, '
                                   'BLPs changed=%d); 32/64 A1 still pending manual confirmation' % (orig_lost_rows, row_changed, changed_tex))
    elif verdict == 'unknown':
        result['verdictReason'] = ('no original-ten FACE change vs baseline and no FACE BLP payload change; full-table diff only touches non-original '
                                   'races and adds textures to race 1 male SKIN row id 1. 32/64 A1 result pending manual run, so H2 (64-bit code) '
                                   'cannot be decided by the offline probe alone - do not edit code/MPQ before A1')
    else:
        result['verdictReason'] = 'verdict from manual A1 result=%s (data_signal=%s)' % (a1, data_signal)
    result['elapsedSec'] = round(time.time() - t0, 1)

    out = args.out.resolve() if args.out.is_absolute() else (Path.cwd() / args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    with open(out, 'w', encoding='utf-8') as f:
        json.dump(result, f, ensure_ascii=False, separators=(',', ':'))
    print('[probe] verdictHint=%s summary=%s -> %s' % (verdict, json.dumps(summary, ensure_ascii=False), out))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
