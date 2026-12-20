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
  /^Tools\/comment_budget\.json$/,
  /^docs\/teamflow\/memory\.md$/,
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

test('r22 whitelist: only the sky/fog owners, the r22 test + task folder and memory changed', () => {
  const outside = changedPaths().filter((p) => !(p.startsWith(TASK) || ALLOW.some((r) => r.test(p)) || r21Pinned(p)));
  assert.deepEqual(outside, []);
  const frozen = git('diff', '--name-only', BASE, '--',
    'WoW/Source/WorldClient/HD/HdStages.h', 'WoW/Source/WorldClient/HD/HdStages.cpp',
    'WoW/Source/Ui/WorldFrame.cpp', 'WoW/Source/WorldClient/DayNightRender.cpp',
    'WoW/Source/WorldClient/DayNight.cpp', 'WoW/Source/WorldClient/World.cpp',
    'WoW/Source/Client_CVar.cpp').split(/\r?\n/).filter(Boolean);
  assert.deepEqual(frozen, []);
});

test('r22 cvar defaults: hdSkyFix 1, hdFogFast 1, r20/r21 defaults and bit semantics untouched', () => {
  assert.match(fog, /OptionCVars::Register\("hdPostfxFogRef"[^\n]*,\s*"0"\)/);
  assert.match(sky, /OptionCVars::Register\("hdSky"[^\n]*,\s*"1"\)/);
  assert.match(fog, /OptionCVars::Register\("hdFog"[^\n]*,\s*"1"\)/);
  assert.match(sky, /OptionCVars::Register\("hdSkyFix"[^\n]*,\s*"1"\)/);
  assert.match(fog, /OptionCVars::Register\("hdFogFast"[^\n]*,\s*"1"\)/);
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

test('r22 hdSkyFix: c26..c28 constants, kPsCount 9, gate only on the Forever branch', () => {
  assert.match(sky, /float4 c_fix\s*:\s*register\(c26\)/);
  assert.match(sky, /float4 c_zenith\s*:\s*register\(c27\)/);
  assert.match(sky, /float4 c_horizon\s*:\s*register\(c28\)/);
  assert.match(sky, /const uint32_t kPsFirst = 20;/);
  assert.match(sky, /const uint32_t kPsCount = 9;/);
  assert.match(sky, /float s_savedPs\[kPsCount \* 4\];/);
  assert.match(sky, /bool forever = mode != 2;/);
  assert.match(sky, /float fix = forever && OptionCVars::Bool\(s_fix, true\) \? 1\.0f : 0\.0f;/);
  assert.match(sky, /if \(c_fix\.x > 0\.5\) \{/);
  assert.match(sky, /c = lerp\(c_horizon\.rgb, c_zenith\.rgb, sqrt\(saturate\(d\.z\)\)\);/);
  assert.match(sky, /return float4\(c, i\.col\.a\);/);
  assert.match(sky, /m_bands\.m_skyColors\[0\]/);
  assert.match(sky, /m_bands\.m_skyColors\[5\]/);
  for (const fn of ['SkyPass_Dome = 0', 'SkyPass_Clouds = 1', 'void RegisterSkyCVars();', 'bool SkyBeginDraw(int32_t pass);', 'void SkyEndDraw();']) assert.ok(skyH.includes(fn), fn);
});

test('r22 hdFogFast: flags.y only, Parameters 37*16, paired F1 early-outs with debug3 guard, F2 absolute layering', () => {
  assert.match(fog, /static_assert\(sizeof\(Parameters\) == 37 \* 16/);
  assert.match(fog, /p\.flags\.x = float\(refMask\);/);
  assert.match(fog, /p\.flags\.y = OptionCVars::Bool\(s_fast, true\) \? 1\.0f : 0\.0f;/);
  assert.equal((fog.match(/Row flags;/g) || []).length, 1);
  assert.match(comp, /bool FastBit\(\) \{ return fog\.flags\.y > 0\.5; \}/);
  assert.match(comp, /if \(FastBit\(\) && ray\.sky && c_vp\.z <= 2\.5\) return vec4\(0\.0, 0\.0, 0\.0, 1\.0\);/);
  assert.match(comp, /if \(FastBit\(\) && sky && c_vp\.z <= 2\.5\) return sceneRGB;/);
  assert.match(comp, /float t1 = \(FastBit\(\) \? c_range\.x : D\) \* u \* u;/);
  assert.match(comp, /if \(FastBit\(\) && t1 > D\) t1 = D;/);
  assert.match(comp, /if \(FastBit\(\) && t1 >= D\) break;/);
  assert.match(comp, /float D = ray\.sky \? c_range\.x : min\(ray\.dist, c_range\.x\);/);
  assert.match(comp, /float jitter = fract\(52\.9829189 \* fract\(dot\(vpos, vec2\(0\.06711056, 0\.00583715\)\)\)\);/);
});

test('r22 Spirv.inc: five fog arrays exist, only the shader arrays whose pass changed differ from BASE', () => {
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
  const changed = Object.keys(now).filter((k) => now[k] !== before[k]).sort();
  assert.deepEqual(changed, ['kFogComposite', 'kFogMarch', 'kFogSingle']);
  assert.deepEqual(Object.keys(now).sort(), Object.keys(before).sort());
});
