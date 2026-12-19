import { test } from 'node:test';
import assert from 'node:assert/strict';
import { fileURLToPath } from 'node:url';
import { dirname, join } from 'node:path';
import { existsSync, readFileSync, readdirSync } from 'node:fs';

const repoRoot = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const read = (...parts) => readFileSync(join(repoRoot, ...parts), 'utf8');

// D1: the dsh-openwolf workspace cache is tool state, never a delivery artifact.
test('.gitignore ignores the agent workspace cache', () => {
  const lines = read('.gitignore').split(/\r?\n/).map((line) => line.trim());
  assert.ok(lines.includes('.dshwolf/'), '.gitignore must list .dshwolf/');
});

// D2: this build has no showPerformance cvar or Lua overlay; perf is the only surface.
test('perf console command is registered and documented', () => {
  assert.ok(/ConsoleCommandRegister\("perf"/.test(read('WoW', 'Source', 'Client_CVar.cpp')),
    'Client_CVar.cpp must register the perf command');
  const change = read('docs', 'teamflow', '20261218-r1-vulkan-terrain-port', 'TECH-CHANGE.md');
  assert.ok(change.includes('`perf`') && /本地无 `showPerformance`/.test(change),
    'TECH-CHANGE must name the perf command and record the missing showPerformance cvar');
});

// D3: upstream counts a missing horizon surface as a cold fallback, not only terrain holes.
test('MapRenderChunk counts a missing horizon surface in fallbackCold', () => {
  const src = read('WoW', 'Source', 'WorldClient', 'MapRenderChunk.cpp');
  assert.ok(/m_holes\s*\|\|\s*TerrainHorizon::MissingSurface\(c->m_cOffset\.x, c->m_cOffset\.y\)/.test(src),
    'fallbackCold must also count TerrainHorizon::MissingSurface per chunk offset');
});

// D4: ADR-0008 task folders are self-contained, so full runs carry both decision docs. A tech-mode run starts at the
// technical stage and a patch run is a single targeted fix: neither produces a PRD, and backfilling one is forbidden.
test('every full-run docs/teamflow task folder has PRD.md and ACCEPTANCE.md', () => {
  const root = join(repoRoot, 'docs', 'teamflow');
  const missing = [];
  for (const entry of readdirSync(root, { withFileTypes: true })) {
    if (!entry.isDirectory()) continue;
    const metaPath = join(root, entry.name, 'meta.json');
    if (!existsSync(metaPath)) continue;
    const meta = JSON.parse(readFileSync(metaPath, 'utf8'));
    if (meta.mode !== 'full') continue;
    for (const file of ['PRD.md', 'ACCEPTANCE.md']) {
      if (!existsSync(join(root, entry.name, file))) missing.push(`${entry.name}/${file}`);
    }
  }
  assert.deepEqual(missing, [], `task folders missing artifacts: ${missing.join(', ')}`);
});

// D7: a doc may only credit WorldPerfTick with pipeline stats the code reads there.
test('documented perf exits match the code that emits them', () => {
  const doc = (...parts) => read('docs', 'teamflow', '20261218-r1-vulkan-terrain-port', ...parts);
  const change = doc('TECH-CHANGE.md');
  const acceptance = doc('ACCEPTANCE.md');
  const prd = doc('PRD.md');
  const world = read('WoW', 'Source', 'WorldClient', 'World.cpp');
  const console = read('WoW', 'Source', 'Client_Console.cpp');
  const frame = read('Engine', 'Source', 'Gx', 'CGxDeviceVulkan', 'Vulkan', 'Frame.cpp');
  for (const [name, text] of [['TECH-CHANGE.md', change], ['ACCEPTANCE.md', acceptance], ['PRD.md', prd]]) {
    const claims = text.split(/\r?\n/).some((line) => line.includes('WorldPerfTick') && line.includes('GetStats'));
    assert.equal(claims, world.includes('GetStats'),
      `${name}: WorldPerfTick may only be credited with GetStats when World.cpp reads it`);
  }
  const claimsPipeline = /`perf`[^\n]*(描述符|寄存器环|Vulkan 统计)/.test(change + acceptance + prd);
  const printsPipeline = /GetStats|descriptorRetained/.test(console);
  assert.equal(claimsPipeline, printsPipeline,
    'the perf command must not be documented with pipeline stats it does not print');
  assert.ok(frame.includes('refused by full pools'), 'Frame.cpp keeps the full-pools log line');
  for (const line of ['vulkan: perf:', 'refused by full pools', 'texture sets/frame']) {
    assert.ok(acceptance.includes(line), `ACCEPTANCE must name the ${line} exit`);
  }
  assert.ok(console.includes('GxPerfDrawCalls') && console.includes('GxPerfTriangles'),
    'the perf command carries the Gx draw counters');
  assert.ok(world.includes('Logs\\WorldPerf.log'), 'WorldPerfTick writes Logs/WorldPerf.log');
});

// D8: the change note covers the self-check and repo config the delivery touches.
test('TECH-CHANGE impact scope lists the self-check and repo config edits', () => {
  const change = read('docs', 'teamflow', '20261218-r1-vulkan-terrain-port', 'TECH-CHANGE.md');
  for (const path of ['.gitignore', 'Tools/coa/check.bat', 'Tools/comment_budget.mjs', 'Tools/comment_budget.json']) {
    assert.ok(change.includes(path), `影响范围 must list ${path}`);
  }
});
