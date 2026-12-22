#!/usr/bin/env node
// r34 gate: replays the BN* contract test plus the behavioural regression floors from r30-r33.
// The historical checkers' allow-face assertions are skipped here: every requirement changes paths,
// so they are structurally red on any tree other than their own run (see r34 summary).
import { spawnSync } from 'node:child_process';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const repoRoot = join(dirname(fileURLToPath(import.meta.url)), '..', '..', '..', '..');
const test = (name) => ['node', '--test', join('Tools', '__tests__', name)];

const STEPS = [
  { label: 'r34 BN* contract', argv: test('r34_bn_contract.test.mjs'), nodeTest: true },
  { label: 'r33 bridge regression', argv: test('realid_native_bridge.test.mjs'), nodeTest: true },
  { label: 'r33 realid contract', argv: test('realid_contract.test.mjs'), nodeTest: true,
    superseded: [/the stock Battle.net UI scripts stay untouched/]},
  { label: 'r30 vsync default', argv: test('r30_vsync_default_off.test.mjs'), nodeTest: true },
  { label: 'r31 maxFPS defaults', argv: test('r31_maxfps_defaults.test.mjs'), nodeTest: true },
  { label: 'r32 display fallback', argv: test('r32_display_fallback_contract.test.mjs'), nodeTest: true },
  { label: 'comment budget ratchet', argv: ['node', join('Tools', 'comment_budget.mjs')] },
  { label: 'comment budget (diff)', argv: test('comment_budget_diff.test.mjs'), nodeTest: true },
  { label: 'whitespace hygiene', argv: ['git', 'diff', '--check'] },
  { label: 'history immutability (ADR-0008)',
    argv: ['node', join('docs', 'teamflow', '20261222-r34-bn-nil-return-contract', 'scripts', 'check-history-immutable.mjs')] },
];

function parse(argv) {
  const options = { framexml: null };
  for (let i = 0; i < argv.length; i += 1) {
    if (argv[i] === '--framexml') {
      options.framexml = argv[i + 1] ?? null;
      i += 1;
    } else if (argv[i] === '--help' || argv[i] === '-h') {
      console.log('usage: node check-r34-contract.mjs [--framexml <FriendsFrame.lua>]');
      process.exit(0);
    } else {
      console.log(`unknown argument: ${argv[i]}`);
      process.exit(2);
    }
  }
  return options;
}

const failures = (text) => [...text.matchAll(/^not ok \d+ - (.+)$/gm)].map((match) => match[1].trim());
const tail = (text) => text.split('\n').filter((line) => line.trim() !== '').slice(-6);

const options = parse(process.argv.slice(2));
const env = { ...process.env };
if (options.framexml) env.R34_FRAMEXML = options.framexml;

let failed = 0;
for (const step of STEPS) {
  const started = Date.now();
  const result = spawnSync(step.argv[0], step.argv.slice(1), { cwd: repoRoot, encoding: 'utf8', env });
  const elapsed = Date.now() - started;
  const ok = result.error === undefined && result.status === 0;
  if (ok) {
    const counts = step.nodeTest ? (result.stdout.match(/# (pass|fail) \d+/g) ?? []).join(' ') : '';
    console.log(`PASS  ${step.label} (${elapsed} ms)${counts ? `  ${counts}` : ''}`);
    continue;
  }
  const broken = failures(result.stdout);
  const waived = step.superseded !== undefined && broken.length > 0
    && broken.every((name) => step.superseded.some((pattern) => pattern.test(name)));
  if (waived) {
    console.log(`KNOWN ${step.label} (${elapsed} ms)  superseded by r34: ${broken.join('; ')}`);
    continue;
  }
  failed += 1;
  console.log(`FAIL  ${step.label} (${elapsed} ms)  exit=${result.status ?? result.error?.code}`);
  for (const line of broken.length > 0 ? broken.map((name) => `not ok: ${name}`) : tail(`${result.stdout}\n${result.stderr}`)) {
    console.log(`      ${line}`);
  }
}

console.log('');
console.log(failed === 0 ? `PASS ${STEPS.length}/${STEPS.length} (${STEPS.length} steps, known-superseded steps reported as KNOWN)` : `FAIL ${failed}/${STEPS.length}`);
process.exitCode = failed === 0 ? 0 : 1;