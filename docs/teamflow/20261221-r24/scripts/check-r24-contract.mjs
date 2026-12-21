#!/usr/bin/env node
// r24 contract gate: r24 contract test (owns whitelist/zero-diff/data), audit tests, comment budget, whitespace, artifact record, read-only deployed-exe hash.
import { execFileSync, spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { existsSync, readFileSync, statSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = resolve(dirname(fileURLToPath(import.meta.url)), '../../../..');
const BASE = 'aa446694';
const TASK = 'docs/teamflow/20261221-r24/';
const R24_TEST = 'Tools/__tests__/r24_body_shape_contract.test.mjs';
const SOURCE_FILES = ['Engine/Source/Model2/M2Model.cpp', 'Engine/Source/Model2/M2Shared.cpp'];
const EXE = 'bin/Win/CoA64.exe';
const DEPLOYED = process.env.R24_DEPLOYED_EXE || 'D:\\Game\\ascension-live - 副本\\CoA64.exe';
const DEPLOYED_SHA = 'B95EA8C2E317DDE75C6F4C16D4FD6992BFFF32C89DBCF423284AF04A3E3D096F';
const PYTHON = process.env.PYTHON || 'python';

const read = (p) => readFileSync(join(root, p), 'utf8');
const sha256 = (buf) => createHash('sha256').update(buf).digest('hex').toUpperCase();
const tail = (s, n = 400) => String(s || '').replace(/\s+/g, ' ').trim().slice(-n);
const git = (...a) => execFileSync('git', a, { cwd: root, encoding: 'utf8', maxBuffer: 64 * 1024 * 1024 });
let passed = 0; const failed = [];
function check(name, cond, detail = '') { if (cond) { passed++; console.log('ok   ' + name); } else { failed.push(name + (detail ? ' :: ' + detail : '')); console.log('FAIL ' + name + (detail ? ' :: ' + detail : '')); } }

// 1) r24 contract test. Its whitelist assertion is the single source of truth (no second list here).
const tests = spawnSync(process.execPath, ['--test', R24_TEST], { cwd: root, encoding: 'utf8', timeout: 180000, windowsHide: true });
const tout = String(tests.stdout || '') + String(tests.stderr || '');
const npass = Number((tout.match(/^# pass (\d+)/m) || [])[1] || 0);
const nfail = Number((tout.match(/^# fail (\d+)/m) || [])[1] || 0);
check('r24 contract test (source contract, file whitelist, zero-diff, data snapshot): ' + npass + ' passed, ' + nfail + ' failed',
  tests.status === 0 && nfail === 0 && npass >= 6, tail(tout));
console.log('note: the changed-file whitelist is asserted inside ' + R24_TEST + '; this checker keeps no duplicate list.');

// 2) Offline audit: self-test + real-bin regression (r24_*.py).
const selfTest = spawnSync(PYTHON, ['Tools/coa/audit_skin_binding.py', '--self-test'], { cwd: root, encoding: 'utf8', timeout: 120000, windowsHide: true });
const selfOut = String(selfTest.stdout || '') + String(selfTest.stderr || '');
check('audit_skin_binding.py --self-test', selfTest.status === 0 && /"selfTest"\s*:\s*true/.test(selfOut) && /"pairedMismatch"\s*:\s*1/.test(selfOut) && /"paletteLimit"\s*:\s*75/.test(selfOut), tail(selfOut));
const unittest = spawnSync(PYTHON, ['-m', 'unittest', 'discover', '-s', 'Tools/coa/tests', '-t', 'Tools/coa', '-p', 'test_r24_*.py'], { cwd: root, encoding: 'utf8', timeout: 180000, windowsHide: true });
const utOut = String(unittest.stdout || '') + String(unittest.stderr || '');
const utRan = Number((utOut.match(/Ran (\d+) tests?/) || [])[1] || 0);
check('python r24 audit tests: ' + utRan + ' tests', unittest.status === 0 && utRan >= 17 && /\bOK\b/.test(utOut), tail(utOut));

// 2b) QA-02 gate: the palette-local mapping contract must be recorded, not inverted.
const mem = read('docs/teamflow/memory.md');
const testSrc = read(R24_TEST);
check('QA-02 memory records the boneCombos palette-local contract', /boneCombos\[boneComboIndex \+ skinByte\] == dataIndex/.test(mem) && !/不是同一编号空间/.test(mem) && !/不得用 `skin->m_bones\[j\]` 覆盖/.test(mem));
check('QA-02 contract test no longer forbids skin->m_bones in the vertex paths', !/assert\.doesNotMatch\(body, \/m_bones/.test(testSrc) && !/assert\.doesNotMatch\(body, \/m_skinData->m_bones/.test(testSrc) && /skin->m_bones\[j\]/.test(testSrc));

// 2c) Real-fixture proof (only where the extracted M2 fixtures exist): the palette remap must be exact.
for (const name of ['highmountaintaurenfemale', 'highmountaintaurenmale']) {
  const m2p = 'C:/Users/yuan/AppData/Local/Temp/' + name + '.m2';
  if (!existsSync(m2p)) { console.log('skip real-fixture audit (missing): ' + name); continue; }
  const a = spawnSync(PYTHON, ['Tools/coa/audit_skin_binding.py', '--m2', m2p, '--geometry-bin', 'races-extras/assets/client_root/EsteriaAppearanceGeometry.bin', '--skin-name', name], { cwd: root, encoding: 'utf8', timeout: 120000, windowsHide: true });
  const ao = String(a.stdout || '') + String(a.stderr || '');
  let parsed = null; try { parsed = JSON.parse(String(a.stdout || '').trim().split(/\r?\n/).pop()); } catch {}
  check('real-fixture audit ' + name + ': mappedMismatch 0, palette overflow 0', a.status === 0 && parsed && parsed.mappedMismatch === 0 && parsed.skinByteOutOfRange === 0 && parsed.mappedCompared > 0, tail(ao));
}

// 3) Comment budget ratchet and whitespace.
const budget = spawnSync(process.execPath, ['Tools/comment_budget.mjs'], { cwd: root, encoding: 'utf8', timeout: 120000, windowsHide: true });
const budgetOut = String(budget.stdout || '') + String(budget.stderr || '');
check('comment budget ratchet (comment_budget.mjs)', budget.status === 0 && /comment_budget: OK/.test(budgetOut), tail(budgetOut));
const diffCheck = spawnSync('git', ['diff', '--check'], { cwd: root, encoding: 'utf8', maxBuffer: 64 * 1024 * 1024 });
// git's LF/CRLF notice goes to stderr on a clean tree; whitespace errors go to stdout with a non-zero exit.
const diffOut = String(diffCheck.stdout || '');
const diffWarn = String(diffCheck.stderr || '').trim();
check('git diff --check is clean', diffCheck.status === 0 && diffOut.trim() === '', tail(diffOut + (diffWarn ? '\n[stderr] ' + diffWarn : '')));

// 4) Record the changed paths exactly as git reports them (the contract test above judges them).
const tracked = git('diff', '--name-only', '--no-renames', BASE).split(/\r?\n/).filter(Boolean);
const untracked = git('ls-files', '--others', '--exclude-standard', '--', 'Engine', 'WoW', 'Tools', 'docs').split(/\r?\n/).filter(Boolean);
console.log('changed vs ' + BASE + ' (' + tracked.length + ' tracked, ' + untracked.length + ' untracked under Engine/WoW/Tools/docs):');
for (const p of [...tracked, ...untracked]) console.log('  ' + p);

// 5) Deliverable existence.
const required = [
  TASK + 'PRD.md', TASK + 'TECHNICAL.md', TASK + 'scripts/check-r24-contract.mjs',
  R24_TEST, 'Tools/coa/audit_skin_binding.py', 'Tools/coa/tests/test_r24_skin_binding_audit.py', 'docs/teamflow/memory.md',
];
const missing = required.filter((p) => !existsSync(join(root, p)));
check('r24 deliverables exist (' + required.length + ' paths)', missing.length === 0, missing.join(', '));

// 6) Build artifact recorded and fresh relative to the two changed C++ sources.
const exeAbs = join(root, EXE);
if (existsSync(exeAbs)) {
  const st = statSync(exeAbs);
  const srcNewest = Math.max(...SOURCE_FILES.map((p) => statSync(join(root, p)).mtimeMs));
  console.log('info: ' + EXE + ' mtime=' + new Date(st.mtimeMs).toISOString() + ' size=' + st.size + ' sha256=' + sha256(readFileSync(exeAbs)));
  check('build artifact ' + EXE + ' is newer than both changed sources', st.mtimeMs >= srcNewest, 'exe ' + new Date(st.mtimeMs).toISOString());
} else {
  check('build artifact ' + EXE + ' exists', false, 'run the Wow build first');
}

// 7) Deployment copy is only hashed, never written.
if (existsSync(DEPLOYED)) {
  const actual = sha256(readFileSync(DEPLOYED));
  check('deployed CoA64.exe untouched (read-only SHA256 == baseline)', actual === DEPLOYED_SHA, actual);
} else {
  check('deployed CoA64.exe readable for read-only SHA256 check', false, 'not found: ' + DEPLOYED);
}

console.log('manual real-device gates still open (not counted as passed):');
for (const item of [
  'female Highmountain Tauren, character creation all sliders 100% + gear ON: no spikes (AC-2/AC-5/AC-12)',
  'BreastSize/ButtSize back to 50 while the rest stay 100: still clean (control for the shaped path, AC-3)',
  'gear slots on/off, in-game idle / 360 turn / jump / sheath, relog: consistent (AC-4/AC-5/AC-7)',
  'male Highmountain + Nightborne / Centaur / Ethereal / Sylvari / Slime Giant + vanilla female human: no new spikes (AC-8)',
  'NaN/Inf and outlier vertex check, 100 slider switches / 5 relogs / 5 minutes stable (AC-9); frame-time p50 regression <= 2% (AC-10)',
]) console.log('  TODO ' + item);

console.log('r24 contract: ' + passed + ' passed, ' + failed.length + ' failed');
if (failed.length) { console.error(failed.join('\n')); process.exit(1); }
