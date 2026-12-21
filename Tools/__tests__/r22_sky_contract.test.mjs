import { test } from 'node:test';
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { dirname, join } from 'node:path';
import { readFileSync } from 'node:fs';
import { createHash } from 'node:crypto';

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const read = (p) => readFileSync(join(root, p), 'utf8');
const git = (...a) => execFileSync('git', a, { cwd: root, encoding: 'utf8', maxBuffer: 64 * 1024 * 1024 });
const BASE = 'e2572e40';
const TASK = 'docs/teamflow/20261220-r22-hd-sky-fragment-perf/';
const R23_TASK = 'docs/teamflow/20261221-r23-hd-sky-fogfast-rework/';
const R24_TASK = 'docs/teamflow/20261221-r24/';
const sky = read('WoW/Source/WorldClient/HD/HdSky.cpp');
const skyH = read('WoW/Source/WorldClient/HD/HdSky.h');
const fog = read('WoW/Source/WorldClient/HD/HdFog.cpp');
const comp = read('WoW/Source/WorldClient/HD/Shaders/Fog.comp');
const spirv = read('WoW/Source/WorldClient/HD/Shaders/Spirv.inc');
const oldSpirv = git('show', BASE + ':WoW/Source/WorldClient/HD/Shaders/Spirv.inc');

const ALLOW = [
  /^WoW\/Source\/WorldClient\/HD\/HdSky\.(cpp|h)$/,
  /^WoW\/Source\/WorldClient\/HD\/HdFog\.(cpp|h)$/,
  /^WoW\/Source\/WorldClient\/HD\/Shaders\/(Fog\.comp|Spirv\.inc)$/,
  /^Tools\/__tests__\/r22_[^/]+\.test\.mjs$/,
  /^Tools\/__tests__\/r23_[^/]+\.test\.mjs$/,
  /^Tools\/comment_budget\.json$/,
  /^docs\/teamflow\/memory\.md$/,
];

// r24 body-shape fix owns only its two Model2 sources, its audit/tests and its task folder (see r24 contract test).
const R24_ALLOW = [
  /^Engine\/Source\/Model2\/M2Model\.cpp$/,
  /^Engine\/Source\/Model2\/M2Shared\.cpp$/,
  /^Tools\/coa\/audit_skin_binding\.py$/,
  /^Tools\/coa\/tests\/test_r24_[^/]+\.py$/,
  /^Tools\/__tests__\/r24_[^/]+\.test\.mjs$/,
];

// r21 post-delivery edits (live backfill + frozen-range test) landed after r22 dev; pin exact bytes, never the path alone.
const R21_CARRYOVER = new Map([
  ['Tools/__tests__/cape_r21_contract.test.mjs', 'fbc5f1327f29534ad45d6b7952a60c065d3f0db69be0f232f4a4771a5f7be563'],
  ['docs/teamflow/20261220-r21-spring-cloak-physics/ACCEPTANCE.md', '409247852b1a2f53f5885911dde913f5ea432160ec52cd67f5b0ab183786c747'],
]);
const sha256 = (p) => createHash('sha256').update(readFileSync(join(root, p))).digest('hex');
const r21Pinned = (p) => R21_CARRYOVER.has(p) && R21_CARRYOVER.get(p) === sha256(p);

function changedPaths() {
  const tracked = git('diff', '--name-only', BASE).split(/\r?\n/).filter(Boolean);
  const untracked = git('ls-files', '--others', '--exclude-standard').split(/\r?\n/).filter(Boolean);
  return [...new Set([...tracked, ...untracked])].sort();
}

test('r22 whitelist: changes since BASE stay inside the r22/r23/r24 owner sets and task folders', () => {
  const outside = changedPaths().filter((p) => !(p.startsWith(TASK) || p.startsWith(R23_TASK) || p.startsWith(R24_TASK) || ALLOW.some((r) => r.test(p)) || R24_ALLOW.some((r) => r.test(p)) || r21Pinned(p)));
  assert.deepEqual(outside, []);
  const frozen = git('diff', '--name-only', BASE, '--',
    'WoW/Source/WorldClient/HD/HdStages.h', 'WoW/Source/WorldClient/HD/HdStages.cpp',
    'WoW/Source/Ui/WorldFrame.cpp', 'WoW/Source/WorldClient/DayNightRender.cpp',
    'WoW/Source/WorldClient/DayNight.cpp', 'WoW/Source/WorldClient/World.cpp',
    'WoW/Source/Client_CVar.cpp').split(/\r?\n/).filter(Boolean);
  assert.deepEqual(frozen, []);
});

test('r22 cvar defaults: r20/r21 defaults and bit semantics untouched (r23 owns the deleted cvars)', () => {
  assert.match(fog, /OptionCVars::Register\("hdPostfxFogRef"[^\n]*,\s*"0"\)/);
  assert.match(sky, /OptionCVars::Register\("hdSky"[^\n]*,\s*"1"\)/);
  assert.match(fog, /OptionCVars::Register\("hdFog"[^\n]*,\s*"1"\)/);
  assert.match(comp, /#define c_ref fog\.flags\.x/);
  assert.match(comp, /bool RefBit\(int bit\) \{ return \(int\(c_ref \+ 0\.5\) & bit\) != 0; \}/);
  assert.match(comp, /if \(RefBit\(2\) && sky && c_vp\.z <= 2\.5\) return sceneRGB;/);
});

test('r22 r18 invariants: BoundSun kSun 0.85 and the C1 shoulder literals are still in Fog.comp', () => {
  assert.match(comp, /vec3 BoundSun\(vec3 s\)/);
  assert.match(comp, /const float kSun = 0\.85;/);
  assert.match(comp, /const float kKnee = 0\.40;/);
  assert.match(comp, /const float kCap = 0\.50;/);
  assert.match(comp, /col \*= 0\.75;/);
  assert.match(comp, /const float kSkySun = 0\.35;/);
  assert.match(comp, /const float kLift = 0\.45;/);
});

test('r22 r19 invariants: HdStages zero diff vs BASE, point values and fire order intact, fog at AfterLiquids/100', () => {
  const diff = git('diff', '--name-only', BASE, '--', 'WoW/Source/WorldClient/HD/HdStages.h', 'WoW/Source/WorldClient/HD/HdStages.cpp').trim();
  assert.equal(diff, '');
  const h = read('WoW/Source/WorldClient/HD/HdStages.h');
  for (const [name, n] of [['AfterOpaqueWorld', 0], ['BeforeLiquids', 4], ['AfterLiquids', 3], ['BeforeUi', 2], ['AfterWorldBeforeSpells', 5], ['AfterWorldGrade', 6], ['AfterWorldBloom', 7]]) {
    assert.match(h, new RegExp(name + ' = ' + n + ','));
  }
  assert.match(h, /0, 4, 3, 2, 5, 7, 6/);
  assert.match(fog, /const HD::Stages::Stage \w+\{HD::Stages::Point::AfterLiquids, 100, "HD\.Fog"/);
  assert.match(fog, /HD::Stages::Register\(stage\)/);
  assert.match(read('WoW/Source/Ui/WorldFrame.cpp'), /HD::Stages::Run\(HD::Stages::Point::AfterLiquids\);/);
});

test('r22 HdSky.h sky entry points are still declared (r23 owns the fixed cvar and constants)', () => {
  for (const fn of ['SkyPass_Dome = 0', 'SkyPass_Clouds = 1', 'void RegisterSkyCVars();', 'bool SkyBeginDraw(int32_t pass);', 'void SkyEndDraw();']) assert.ok(skyH.includes(fn), fn);
});

test('r22 fog layout and march invariants: Parameters 37*16, flags.x mask, relative D and jitter (r23 owns fast removal)', () => {
  assert.match(fog, /static_assert\(sizeof\(Parameters\) == 37 \* 16/);
  assert.match(fog, /p\.flags\.x = float\(refMask\);/);
  assert.equal((fog.match(/Row flags;/g) || []).length, 1);
  assert.match(comp, /float D = ray\.sky \? c_range\.x : min\(ray\.dist, c_range\.x\);/);
  assert.match(comp, /float jitter = fract\(52\.9829189 \* fract\(dot\(vpos, vec2\(0\.06711056, 0\.00583715\)\)\)\);/);
});

test('r22 Spirv.inc: the five fog arrays exist and the symbol set still matches BASE', () => {
  const parse = (s) => {
    const m = {};
    const re = /static const uint32_t (\w+)\[\]\s*=\s*\{([\s\S]*?)\};/g;
    let x;
    while ((x = re.exec(s))) m[x[1]] = x[2].replace(/\s+/g, ' ').trim();
    return m;
  };
  const now = parse(spirv);
  const before = parse(oldSpirv);
  for (const name of ['kFogSingle', 'kFogMarch', 'kFogBlur', 'kFogComposite', 'kFogProbe']) {
    assert.ok(now[name] && now[name].split(',').length > 100, name);
  }
  assert.deepEqual(Object.keys(now).sort(), Object.keys(before).sort());
});
