import { test } from 'node:test';
import assert from 'node:assert/strict';
import { fileURLToPath } from 'node:url';
import { dirname, join } from 'node:path';
import { readFileSync } from 'node:fs';

const repoRoot = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const read = (...parts) => readFileSync(join(repoRoot, ...parts), 'utf8');

// r6 D1: one undecided hang round must keep the TECH-CHANGE §4.2.4 default mitigation.
test('r6 hang mitigation: GxRecording defaults stop recording and world-layer reuse', () => {
  const src = read('Engine', 'Source', 'Gx', 'GxRecording.h');
  assert.match(src, /inline bool enabled = false;/,
    'GxRecording::enabled must default to false until the hang root cause is fixed');
  assert.match(src, /inline int mode = 0;/,
    'GxRecording::mode must default to 0 (direct Emit) until the hang root cause is fixed');
  assert.match(src, /inline int sceneMode = 0;/,
    'GxRecording::sceneMode must default to 0 (direct Emit) until the hang root cause is fixed');
  assert.match(src, /inline bool reuseWorld = false[,;]/,
    'GxRecording::reuseWorld must default to false until the hang root cause is fixed');
  const change = read('docs', 'teamflow', '20261219-r6-azeroth-exposure-hang', 'TECH-CHANGE.md');
  assert.ok(change.includes('默认止血记录'), 'TECH-CHANGE must record the §4.2.4 mitigation');
});
