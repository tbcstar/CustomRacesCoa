#!/usr/bin/env python3
"""r45 S3 minimal fixer for the original-ten-races FACE m_flags.

Only the uint32 m_flags at live row +0x1C is written, keyed by the five-tuple
shared with the independent baseline. Every other byte of CharSections.dbc is
preserved. Dry-run is the default; --apply backs up the whole archive, replaces
the member via SFileRemoveFile -> SFileCreateFile, reads it back and restores
the backup on any failure. Reuses the r44 parser and the r45 probe criterion.

CLI: python r45_apply_face_flags.py [--apply] [--live-archive PATH]
     [--baseline-data-dir PATH] [--backup-dir PATH]
"""
import argparse
import collections
import ctypes as c
import hashlib
import importlib.util
import shutil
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

TOOL = 'r45_apply_face_flags'
DBC_NAME = probe.DBC_NAME
FLAGS_OFFSET = probe.FLAGS_OFFSET
RECORD_SIZE = probe.RECORD_SIZE
DATA_HEADER_SIZE = 20
UIPARENT_NAME = r'Interface\FrameXML\UIParent.lua'
LOCALE = 'enUS'

PRE_APPLY_ARCHIVE_SHA = 'ce3f0a11d929010f9d748f038aae7496ef113e6f542e7ccb5a51eb5aa4b089c3'
PRE_LIVE_DBC_SHA = 'f782b2324d685646233de0540aadcce17df6ab0d554f736ac1a572424c178cec'
EXPECTED_LIVE_RECORDS = 334758
EXPECTED_CLASSIC_FACE_ROWS = 15475
R43_UIPARENT_SHA = 'e2b01a24a4f51d4a812bdab9dfbe5d9b86e8f0ca3aba2cbfc23200badf6c0a20'

DEFAULT_LIVE_ARCHIVE = Path(r'D:/Game/ascension-live - 副本/Data/patch-ZZZZZ.mpq')
DEFAULT_BASELINE_DATA_DIR = Path(r'D:/Game/ascension-live/Data')
DEFAULT_BACKUP_DIR = Path(r'D:/Game/ascension-live - 副本/_addon-backups/20261226-r45-face-flags')


def _sha256(raw):
    return hashlib.sha256(raw).hexdigest()


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


def compute_patched_dbc(live_raw, baseline_raw):
    """Return (patched_live_raw, stats); only shared FACE rows' +0x1C m_flags change."""
    try:
        live_rows = r44.parse_charsections(live_raw)
        base_rows = r44.parse_charsections(baseline_raw)
    except Exception as exc:
        raise ValueError('cannot parse CharSections.dbc: %s' % exc)
    if len(live_rows) != EXPECTED_LIVE_RECORDS:
        raise ValueError('live record count %d != expected %d' % (len(live_rows), EXPECTED_LIVE_RECORDS))
    need = DATA_HEADER_SIZE + len(live_rows) * RECORD_SIZE
    if len(live_raw) < need:
        raise ValueError('live raw too short: %d < %d' % (len(live_raw), need))
    live_face = r44.face_rows(live_rows)
    if len(live_face) != EXPECTED_CLASSIC_FACE_ROWS:
        raise ValueError('live classic FACE rows %d != expected %d' % (len(live_face), EXPECTED_CLASSIC_FACE_ROWS))

    live_face_ids = set(id(r) for r in live_face)
    live_by = {}
    live_index = {}
    for i, r in enumerate(live_rows):
        if id(r) not in live_face_ids:
            continue
        k = r44.row_key(r)
        if k in live_by:
            raise ValueError('duplicate live FACE key: %r' % (k,))
        live_by[k] = r
        live_index[k] = i

    base_by = {}
    for r in r44.face_rows(base_rows):
        k = r44.row_key(r)
        if k in base_by:
            raise ValueError('duplicate baseline FACE key: %r' % (k,))
        base_by[k] = r
    if not base_by:
        raise ValueError('baseline has no classic FACE rows')
    missing = sorted(set(base_by) - set(live_by))
    if missing:
        raise ValueError('baseline classic FACE key missing from live: %r' % (missing[0],))

    buf = bytearray(live_raw)
    changed = 0
    unchanged = 0
    migration = collections.Counter()
    for k in sorted(base_by):
        lr = live_by[k]
        br = base_by[k]
        off = DATA_HEADER_SIZE + live_index[k] * RECORD_SIZE + FLAGS_OFFSET
        old = struct.unpack_from('<I', buf, off)[0]
        if old != (int(lr['flags']) & 0xFFFFFFFF):
            raise ValueError('flags offset mismatch for key %r: raw=%d parsed=%d' % (k, old, lr['flags']))
        new = int(br['flags']) & 0xFFFFFFFF
        if old != new:
            struct.pack_into('<I', buf, off, new)
            changed += 1
            migration['%d->%d' % (old, new)] += 1
        else:
            unchanged += 1
    patched = bytes(buf)
    if len(patched) != len(live_raw):
        raise ValueError('patched length changed: %d -> %d' % (len(live_raw), len(patched)))
    stats = {
        'totalRows': len(live_rows),
        'classicFaceRows': len(live_face),
        'baselineClassicFaceRows': len(base_by),
        'sharedFaceKeys': len(base_by),
        'liveOnlyFaceKeys': len(live_by) - len(base_by),
        'changedRows': changed,
        'unchangedRows': unchanged,
        'migration': {k: migration[k] for k in sorted(migration)},
        'rawSizeBefore': len(live_raw),
        'rawSizeAfter': len(patched),
        'rawSha256Before': _sha256(live_raw),
        'rawSha256After': _sha256(patched),
    }
    return patched, stats


def extract_member(storm, archive, name=DBC_NAME):
    archive = Path(archive)
    try:
        arc = r44.Arc(storm, archive)
    except OSError as exc:
        print('[r45-apply] cannot open %s: %s' % (archive, exc), file=sys.stderr)
        return None
    try:
        return arc.read(name)
    finally:
        arc.close()


def replace_member(storm, archive, name, data):
    """Remove then recreate one member in place; never rebuilds the archive."""
    archive = Path(archive)
    remove = storm.SFileRemoveFile
    remove.argtypes = [r44.H, c.c_char_p]
    remove.restype = c.c_bool
    h = r44.H()
    if not storm.SFileOpenArchive(str(archive).encode('mbcs'), 0, 0, c.byref(h)):
        raise RuntimeError('SFileOpenArchive for write failed: %s' % archive)
    fh = r44.H()
    created = False
    finished = False
    try:
        if not remove(h, name.encode('mbcs')):
            raise RuntimeError('SFileRemoveFile failed for %s' % name)
        if not storm.SFileCreateFile(h, name.encode('mbcs'), 0, len(data), 0, 0x00080000, c.byref(fh)):
            raise RuntimeError('SFileCreateFile failed for %s' % name)
        created = True
        if data:
            buf = c.create_string_buffer(data, len(data))
            if not storm.SFileWriteFile(fh, buf, len(data), 0x02):
                raise RuntimeError('SFileWriteFile failed for %s' % name)
        if not storm.SFileFinishFile(fh):
            raise RuntimeError('SFileFinishFile failed for %s' % name)
        finished = True
        if not storm.SFileFlushArchive(h):
            raise RuntimeError('SFileFlushArchive failed for %s' % name)
    finally:
        if created and not finished:
            try:
                storm.SFileCloseFile(fh)
            except Exception:
                pass
        if h.value:
            storm.SFileCloseArchive(h)


def _read_baseline_dbc(storm, data_dir):
    for p in r44.archive_list(Path(data_dir), LOCALE):
        try:
            arc = r44.Arc(storm, p)
        except OSError as exc:
            print('[r45-apply] cannot open %s: %s' % (p.name, exc), file=sys.stderr)
            continue
        try:
            raw = arc.read(DBC_NAME)
        finally:
            arc.close()
        if raw is not None:
            return raw, p.name
    raise FileNotFoundError('no %s in patch chain under %s' % (DBC_NAME, data_dir))


def _precondition_errors(storm, archive, live_raw):
    errors = []
    archive_sha = sha256_file(archive)
    if archive_sha != PRE_APPLY_ARCHIVE_SHA:
        errors.append('archive sha256 mismatch: actual=%s expected=%s' % (archive_sha, PRE_APPLY_ARCHIVE_SHA))
    live_sha = _sha256(live_raw)
    if live_sha != PRE_LIVE_DBC_SHA:
        errors.append('live DBC sha256 mismatch: actual=%s expected=%s' % (live_sha, PRE_LIVE_DBC_SHA))
    uip = extract_member(storm, archive, UIPARENT_NAME)
    if uip is None:
        errors.append('r43 UIParent.lua member missing from archive')
    elif _sha256(uip) != R43_UIPARENT_SHA:
        errors.append('r43 UIParent.lua sha256 mismatch: actual=%s expected=%s' % (_sha256(uip), R43_UIPARENT_SHA))
    return errors


def _rollback(backup_path, archive):
    shutil.copyfile(backup_path, archive)
    restored = sha256_file(archive)
    if restored != PRE_APPLY_ARCHIVE_SHA:
        raise RuntimeError('rollback copy sha256 mismatch: actual=%s expected=%s' % (restored, PRE_APPLY_ARCHIVE_SHA))
    return restored


def _print_stats(stats):
    print('[r45-apply] rows=%d classicFaceRows=%d sharedFaceKeys=%d liveOnlyFaceKeys=%d changedRows=%d unchangedRows=%d dbcSha256 %s -> %s' % (
        stats['totalRows'], stats['classicFaceRows'], stats['sharedFaceKeys'], stats['liveOnlyFaceKeys'],
        stats['changedRows'], stats['unchangedRows'], stats['rawSha256Before'], stats['rawSha256After']))


def main(argv=None):
    ap = argparse.ArgumentParser(description='r45 S3 minimal face m_flags fixer (dry-run by default)')
    ap.add_argument('--apply', action='store_true', help='write the patched member into the MPQ (default: dry-run, writes nothing)')
    ap.add_argument('--live-archive', type=Path, default=DEFAULT_LIVE_ARCHIVE)
    ap.add_argument('--baseline-data-dir', type=Path, default=DEFAULT_BASELINE_DATA_DIR)
    ap.add_argument('--backup-dir', type=Path, default=None)
    try:
        args = ap.parse_args(argv)
    except SystemExit as exc:
        return int(exc.code) if isinstance(exc.code, int) else 2
    archive = args.live_archive
    backup_dir = args.backup_dir if args.backup_dir is not None else (
        archive.parent.parent / '_addon-backups' / '20261226-r45-face-flags')
    try:
        storm = r44.load_storm(r44.DEFAULT_STORM)
        live_raw = extract_member(storm, archive)
        if live_raw is None:
            raise RuntimeError('member %s not found in %s' % (DBC_NAME, archive))
        baseline_raw, baseline_mpq = _read_baseline_dbc(storm, args.baseline_data_dir)
        patched_raw, stats = compute_patched_dbc(live_raw, baseline_raw)
        print('[r45-apply] mode=%s archive=%s baseline=%s' % ('apply' if args.apply else 'dry-run', archive, baseline_mpq))
        _print_stats(stats)
        if stats['changedRows'] == 0:
            print('[r45-apply] already fixed: 0 shared FACE rows need a flags change; no-op (no writes)')
            return 0
        errors = _precondition_errors(storm, archive, live_raw)
        if errors:
            for reason in errors:
                print('[r45-apply] PRECONDITION FAIL: %s' % reason, file=sys.stderr)
            return 1
        if not args.apply:
            print('[r45-apply] dry-run OK: would rewrite 1 member (%s) in %s; archive and disk untouched' % (DBC_NAME, archive))
            return 0
        backup_path = backup_dir / (archive.name + '.bak')
        backup_dir.mkdir(parents=True, exist_ok=True)
        if backup_path.exists():
            existing = sha256_file(backup_path)
            if existing != PRE_APPLY_ARCHIVE_SHA:
                print('[r45-apply] existing backup sha256 mismatch (%s): %s; refusing to overwrite' % (existing, backup_path), file=sys.stderr)
                return 1
            print('[r45-apply] reusing verified backup: %s' % backup_path)
        else:
            shutil.copyfile(archive, backup_path)
            copied = sha256_file(backup_path)
            if copied != PRE_APPLY_ARCHIVE_SHA:
                print('[r45-apply] backup sha256 mismatch (%s): %s; refusing to write' % (copied, backup_path), file=sys.stderr)
                return 1
            print('[r45-apply] backup: %s' % backup_path)
        print('[r45-apply] backup verified: size=%d sha256=%s' % (backup_path.stat().st_size, PRE_APPLY_ARCHIVE_SHA))
        try:
            replace_member(storm, archive, DBC_NAME, patched_raw)
            readback = extract_member(storm, archive, DBC_NAME)
            if readback != patched_raw:
                raise RuntimeError('readback mismatch: got len=%s sha256=%s expected len=%d sha256=%s' % (
                    'None' if readback is None else len(readback),
                    'None' if readback is None else _sha256(readback), len(patched_raw), stats['rawSha256After']))
            readback_stats = compute_patched_dbc(readback, baseline_raw)[1]
            if readback_stats['changedRows'] != 0:
                raise RuntimeError('readback still needs %d flags changes' % readback_stats['changedRows'])
            analysis = probe.face_flag_analysis(readback, baseline_raw)
            if analysis['flagDiffsOnSharedKeys'] != 0 or not analysis['selectionPassEqualsBaseline']:
                raise RuntimeError('readback analysis not green: flagDiffs=%d selectionEqualsBaseline=%s' % (
                    analysis['flagDiffsOnSharedKeys'], analysis['selectionPassEqualsBaseline']))
            uip = extract_member(storm, archive, UIPARENT_NAME)
            if uip is None or _sha256(uip) != R43_UIPARENT_SHA:
                raise RuntimeError('r43 UIParent.lua sha256 changed after write: %s' % ('None' if uip is None else _sha256(uip)))
            archive_after = sha256_file(archive)
            if archive_after == PRE_APPLY_ARCHIVE_SHA:
                raise RuntimeError('archive sha256 unchanged after replace_member')
        except Exception as exc:
            print('[r45-apply] WRITE/VERIFY FAILED: %s' % exc, file=sys.stderr)
            print('[r45-apply] restoring backup %s -> %s' % (backup_path, archive), file=sys.stderr)
            try:
                restored = _rollback(backup_path, archive)
            except Exception as rexc:
                print('[r45-apply] ROLLBACK FAILED: %s' % rexc, file=sys.stderr)
                return 1
            print('[r45-apply] rollback OK: restored archive sha256=%s' % restored, file=sys.stderr)
            return 1
        print('[r45-apply] applied: archive=%s size=%d sha256=%s' % (archive, archive.stat().st_size, archive_after))
        print('[r45-apply] readback OK: dbc sha256=%s rows=%d classicFaceRows=%d sharedFaceKeys=%d flagDiffs=0 selectionPassEqualsBaseline=True r43UIParentSha256=%s' % (
            _sha256(readback), readback_stats['totalRows'], readback_stats['classicFaceRows'], readback_stats['sharedFaceKeys'], R43_UIPARENT_SHA))
        return 0
    except Exception as exc:
        print('[r45-apply] error: %s' % exc, file=sys.stderr)
        return 1


if __name__ == '__main__':
    raise SystemExit(main())
