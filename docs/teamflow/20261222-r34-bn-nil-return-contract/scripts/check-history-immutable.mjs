#!/usr/bin/env node
// r34 gate: ADR-0008 freezes every task folder once created, so this run may only write its own
// folder and docs/teamflow/memory.md -- never a prior requirement's (that is how r33 was rewritten).
import { execSync } from 'node:child_process';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const repoRoot = join(dirname(fileURLToPath(import.meta.url)), '..', '..', '..', '..');
const SELF = 'docs/teamflow/20261222-r34-bn-nil-return-contract/';
const ALLOWED = new Set(['docs/teamflow/memory.md']);

// Porcelain lists both tracked edits and new files, so a folder cannot be polluted unnoticed.
const changed = execSync('git status --porcelain -- docs/teamflow', { cwd: repoRoot, encoding: 'utf8' })
  .split(/\r?\n/)
  .filter(Boolean)
  .map((line) => line.slice(3).trim().replace(/^"|"$/g, ''))
  .filter((path) => path.startsWith('docs/teamflow/') && !path.startsWith(SELF) && !ALLOWED.has(path));

if (changed.length > 0) {
  console.error(`FAIL history immutability: ${changed.length} path(s) outside this run's folder and memory.md`);
  for (const path of changed) console.error(`  ${path}`);
  process.exit(1);
}
console.log('PASS history immutability: no prior task folder is modified');
