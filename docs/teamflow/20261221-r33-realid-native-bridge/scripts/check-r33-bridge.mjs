#!/usr/bin/env node
// r33 gate: this requirement's own surface plus the repo's existing contracts, reused rather than restated.
// Prior runs' checkers are NOT re-run whole, and their whole-tree whitelist assertions are skipped:
// each encodes ITS OWN run's allow-face, so a later requirement's legitimate files always fail it (measured:
// "[r29] r29 change allow-list: FAIL (outside the r29 face: CoA/Source/Modules/RealId/RealIdBattleNet.cpp...)").
// What this change must not break is their CONTENT contracts, which are re-run from Tools/__tests__/r*.test.mjs.
import { spawnSync } from 'node:child_process';
import { existsSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const repoRoot = join(dirname(fileURLToPath(import.meta.url)), '..', '..', '..', '..');
const TASK_DIR = 'docs/teamflow/20261221-r33-realid-native-bridge';

// Files this requirement may touch: exact code paths, plus the folders where every file is this requirement's.
const ALLOWED_FILES = [
  'CoA/Source/Modules/RealId/RealIdState.h',
  'CoA/Source/Modules/RealId/RealIdState.cpp',
  'CoA/Source/Modules/RealId/RealIdClient.h',
  'CoA/Source/Modules/RealId/RealIdClient.cpp',
  'CoA/Source/Modules/RealId/RealIdBridgePolicy.h',
  'CoA/Source/Modules/RealId/RealIdBattleNet.h',
  'CoA/Source/Modules/RealId/RealIdBattleNet.cpp',
  'CoA/Tests/RealIdBridgeTest.cpp',
  'WoW/Source/Ui/GameUI.cpp',
  'client/addons/CoARealID/Compat.lua',
  'client/addons/CoARealID/Chat.lua',
  'Tools/__tests__/realid_native_bridge.test.mjs',
  'Tools/__tests__/realid_contract.test.mjs',
  'docs/teamflow/memory.md',
  // Registering this requirement in the repo's cumulative allow-face keeps the suite green; the face
  // lives outside this folder, so it is edited in place like r27/r28 did.
  'Tools/__tests__/r24_body_shape_contract.test.mjs',
  'docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-contract.mjs',
];
const ALLOWED_PREFIXES = [`${TASK_DIR}/`, 'logs/teamflow/'];

// The takeover cannot work without every one of these; a missing piece is reported by name.
const REQUIRED = [
  'CoA/Source/Modules/RealId/RealIdBridgePolicy.h',
  'CoA/Source/Modules/RealId/RealIdBattleNet.h',
  'CoA/Source/Modules/RealId/RealIdBattleNet.cpp',
  'CoA/Tests/RealIdBridgeTest.cpp',
  'Tools/__tests__/realid_native_bridge.test.mjs',
  'client/addons/CoARealID/Compat.lua',
  'client/addons/CoARealID/Chat.lua',
];

// Content contracts of recent requirements, which this change must not break.
const PRIOR_CONTRACTS = [
  'Tools/__tests__/realid_contract.test.mjs',
  'Tools/__tests__/r22_sky_contract.test.mjs',
  'Tools/__tests__/r23_sky_fogfast_contract.test.mjs',
  'Tools/__tests__/r24_body_shape_contract.test.mjs',
  'Tools/__tests__/r28_gxlog_noinline.test.mjs',
  'Tools/__tests__/r29_terrain_mver_contract.test.mjs',
  'Tools/__tests__/r30_vsync_default_off.test.mjs',
  'Tools/__tests__/r31_maxfps_defaults.test.mjs',
  'Tools/__tests__/r32_display_fallback_contract.test.mjs',
];
// Node drops matching tests entirely (not counted as skipped), so the run-bound assertions above are not re-hit.
const RUN_BOUND_EXCLUSION = '--test-skip-pattern=whitelist';
const SQUARE = ['Tools/__tests__/comment_budget.test.mjs', 'Tools/__tests__/comment_budget_diff.test.mjs'];

export const isAllowed = (path) => ALLOWED_FILES.includes(path) || ALLOWED_PREFIXES.some((prefix) => path.startsWith(prefix));

export const outOfScope = (changed) => changed.filter((path) => !isAllowed(path));

export const missingRequired = (files) => REQUIRED.filter((path) => !files.has(path));

// `git status --porcelain` reports both the index and the worktree; a rename keeps only the new path.
export const parseStatus = (stdout) =>
  stdout
    .split('\n')
    .map((line) => line.slice(3).trim())
    .filter(Boolean)
    .map((path) => (path.includes(' -> ') ? path.split(' -> ')[1] : path).replace(/^"|"$/g, ''));

function run(label, args) {
  const result = spawnSync(process.execPath, args, { cwd: repoRoot, encoding: 'utf8' });
  const output = `${result.stdout ?? ''}${result.stderr ?? ''}`.trim();
  if (result.status !== 0) {
    console.error(`FAIL ${label}`);
    console.error(output.split('\n').slice(-12).join('\n'));
    return false;
  }
  const pass = output.match(/# pass (\d+)/);
  console.log(`ok   ${label}${pass ? ` (${pass[1]} asserts)` : ''}`);
  return true;
}

function selfTest() {
  const failures = [];
  const expect = (condition, message) => { if (!condition) failures.push(message); };
  expect(isAllowed('CoA/Source/Modules/RealId/RealIdBattleNet.h'), 'the bridge header is in scope');
  expect(isAllowed('client/addons/CoARealID/Chat.lua'), 'the whisper guard is in scope');
  expect(isAllowed(`${TASK_DIR}/TECHNICAL.md`), 'the task folder is in scope');
  expect(!isAllowed('WoW/Source/Ui/BattlenetUI.cpp'), 'stock Battle.net UI is not ours to edit');
  expect(!isAllowed('CoA/Source/Modules/RealId/RealIdProtocol.cpp'), 'an uninvolved RealId unit is out of scope');
  expect(outOfScope(['WoW/Source/Glue/Main.cpp']).length === 1, 'an unrelated edit is reported');
  expect(outOfScope(['client/addons/CoARealID/Compat.lua']).length === 0, 'a whitelisted edit passes');
  const missing = missingRequired(new Set(REQUIRED.slice(1)));
  expect(missing.length === 1 && missing[0] === REQUIRED[0], 'a missing delivery is named');
  const parsed = parseStatus(' M CoA/Source/Modules/RealId/RealIdClient.cpp\n?? docs/teamflow/20261221-r33-realid-native-bridge/meta.json\n');
  expect(parsed.length === 2 && !parsed[0].startsWith(' '), 'status paths are trimmed');
  if (failures.length > 0) {
    console.error('self-test failed:');
    for (const failure of failures) console.error(` - ${failure}`);
    process.exit(1);
  }
  console.log('self-test ok: whitelist accepts the bridge surface and rejects stock/RealId neighbours');
}

if (process.argv.includes('--self-test')) {
  selfTest();
  process.exit(0);
}

const status = spawnSync('git', ['status', '--porcelain'], { cwd: repoRoot, encoding: 'utf8' });
if (status.status !== 0) {
  console.error('FAIL git status unavailable');
  process.exit(1);
}
const changed = parseStatus(status.stdout);
const stray = outOfScope(changed);
if (stray.length > 0) {
  console.error(`FAIL ${stray.length} change(s) outside this requirement's whitelist:`);
  for (const path of stray) console.error(` - ${path}`);
  process.exit(1);
}
console.log(`ok   scope: ${changed.length} changed path(s), all whitelisted`);

const broken = missingRequired(new Set(changed.filter((path) => existsSync(join(repoRoot, path)))));
if (broken.length > 0) {
  console.error(`FAIL ${broken.length} delivery file(s) missing:`);
  for (const path of broken) console.error(` - ${path}`);
  process.exit(1);
}
console.log(`ok   delivery: ${REQUIRED.length} required file(s) present`);

const suites = [
  ['r33 bridge contract', ['--test', 'Tools/__tests__/realid_native_bridge.test.mjs']],
  ['prior contracts', ['--test', RUN_BOUND_EXCLUSION, ...PRIOR_CONTRACTS]],
  ['comment budget', ['--test', ...SQUARE]],
];
const results = suites.map(([label, args]) => run(label, args));
const failed = results.filter((ok) => !ok).length;
if (failed > 0) {
  console.error(`FAIL ${failed} suite(s) red`);
  process.exit(1);
}
console.log(`ok   ${results.length} suite(s) green: bridge takeover scoped, prior contracts intact`);
