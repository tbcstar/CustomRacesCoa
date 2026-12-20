#!/usr/bin/env node
// r22 contract gate: whitelist, cvar defaults, r18/r19 invariants, Spirv.inc regeneratable from Fog.comp.
import { execFileSync, spawnSync } from 'node:child_process';
import { readFileSync, existsSync, mkdtempSync, cpSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { createHash } from 'node:crypto';

const root = resolve(dirname(fileURLToPath(import.meta.url)), '../../../..');
const BASE = 'e2572e40';
const read = (p) => readFileSync(join(root, p), 'utf8');
const git = (...a) => execFileSync('git', a, { cwd: root, encoding: 'utf8', maxBuffer: 64 * 1024 * 1024 });
let passed = 0; const failed = [];
function check(name, cond, detail = '') { if (cond) { passed++; console.log('ok   ' + name); } else { failed.push(name + (detail ? ' :: ' + detail : '')); console.log('FAIL ' + name + (detail ? ' :: ' + detail : '')); } }

const sky = read('WoW/Source/WorldClient/HD/HdSky.cpp');
const skyH = read('WoW/Source/WorldClient/HD/HdSky.h');
const fog = read('WoW/Source/WorldClient/HD/HdFog.cpp');
const comp = read('WoW/Source/WorldClient/HD/Shaders/Fog.comp');
const spirv = read('WoW/Source/WorldClient/HD/Shaders/Spirv.inc');
const stagesH = read('WoW/Source/WorldClient/HD/HdStages.h');
const stagesC = read('WoW/Source/WorldClient/HD/HdStages.cpp');

const TASK = 'docs/teamflow/20261220-r22-hd-sky-fragment-perf/';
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
const tracked = git('diff', '--name-only', BASE).split(/\r?\n/).filter(Boolean);
const untracked = git('ls-files', '--others', '--exclude-standard').split(/\r?\n/).filter(Boolean);
const changed = [...new Set([...tracked, ...untracked])].sort();
const outside = changed.filter((p) => !(p.startsWith(TASK) || ALLOW.some((r) => r.test(p)) || r21Pinned(p)));
check('whitelist: every changed path is in the r22 task whitelist', outside.length === 0, outside.join(', '));
const frozen = git('diff', '--name-only', BASE, '--', 'WoW/Source/WorldClient/HD/HdStages.h', 'WoW/Source/WorldClient/HD/HdStages.cpp', 'WoW/Source/Ui/WorldFrame.cpp', 'WoW/Source/WorldClient/DayNightRender.cpp', 'WoW/Source/Client_CVar.cpp').split(/\r?\n/).filter(Boolean);
check('r19/r20 freeze: HdStages, WorldFrame, DayNightRender, Client_CVar have no diff vs BASE', frozen.length === 0, frozen.join(', '));

check('hdPostfxFogRef default is still "0"', /OptionCVars::Register\("hdPostfxFogRef"[^\n]*,\s*"0"\)/.test(fog));
check('hdSky default is still "1"', /OptionCVars::Register\("hdSky"[^\n]*,\s*"1"\)/.test(sky));
check('hdFog default is still "1"', /OptionCVars::Register\("hdFog"[^\n]*,\s*"1"\)/.test(fog));
check('hdSkyFix default is "1"', /OptionCVars::Register\("hdSkyFix"[^\n]*,\s*"1"\)/.test(sky));
check('hdFogFast default is "1"', /OptionCVars::Register\("hdFogFast"[^\n]*,\s*"1"\)/.test(fog));

check('r18 BoundSun keeps kSun = 0.85', /vec3 BoundSun\(vec3 s\)/.test(comp) && /const float kSun = 0\.85;/.test(comp));
check('r18 C1 shoulder keeps kKnee = 0.40 / kCap = 0.50', /const float kKnee = 0\.40;/.test(comp) && /const float kCap = 0\.50;/.test(comp) && /col \*= 0\.75;/.test(comp));
check('r20 bit semantics: RefBit() reads fog.flags.x and r20 sky identity stays', /bool RefBit\(int bit\) \{ return \(int\(c_ref \+ 0\.5\) & bit\) != 0; \}/.test(comp) && /#define c_ref fog\.flags\.x/.test(comp) && /if \(RefBit\(2\) && sky && c_vp\.z <= 2\.5\) return sceneRGB;/.test(comp));

check('r19 stage point values 0,4,3,2,5,6,7 unchanged', /AfterOpaqueWorld = 0,/.test(stagesH) && /BeforeLiquids = 4,/.test(stagesH) && /AfterLiquids = 3,/.test(stagesH) && /BeforeUi = 2,/.test(stagesH) && /AfterWorldBeforeSpells = 5,/.test(stagesH) && /AfterWorldGrade = 6,/.test(stagesH) && /AfterWorldBloom = 7,/.test(stagesH));
check('r19 fire order 0,4,3,2,5,7,6 still documented', /0, 4, 3, 2, 5, 7, 6/.test(stagesH));
check('fog registered at AfterLiquids order 100 as HD.Fog', /const HD::Stages::Stage \w+\{HD::Stages::Point::AfterLiquids, 100, "HD\.Fog"/.test(fog) && /HD::Stages::Register\(stage\)/.test(fog));
check('HdStages zero diff vs BASE (h + cpp)', git('diff', '--name-only', BASE, '--', 'WoW/Source/WorldClient/HD/HdStages.h', 'WoW/Source/WorldClient/HD/HdStages.cpp').trim() === '' && stagesH.length > 0 && stagesC.length > 0);
check('fog stage call in WorldFrame is still AfterLiquids', /HD::Stages::Run\(HD::Stages::Point::AfterLiquids\);/.test(read('WoW/Source/Ui/WorldFrame.cpp')));

check('hdSkyFix uses c_fix at c26 with kPsCount = 9', /float4 c_fix\s*:\s*register\(c26\)/.test(sky) && /kPsCount = 9;/.test(sky) && /float4 c_zenith\s*:\s*register\(c27\)/.test(sky) && /float4 c_horizon\s*:\s*register\(c28\)/.test(sky));
check('hdSkyFix only on the Forever branch: c_fix.x gates the per-pixel dome colour', /float fix = forever && OptionCVars::Bool\(s_fix, true\) \? 1\.0f : 0\.0f;/.test(sky) && /if \(c_fix\.x > 0\.5\)/.test(sky) && /c = lerp\(c_horizon\.rgb, c_zenith\.rgb, sqrt\(saturate\(d\.z\)\)\);/.test(sky));
check('HdSky.h public interface unchanged', /SkyPass_Dome = 0/.test(skyH) && /SkyPass_Clouds = 1/.test(skyH) && /void RegisterSkyCVars\(\);/.test(skyH) && /bool SkyBeginDraw\(int32_t pass\);/.test(skyH) && /void SkyEndDraw\(\);/.test(skyH));
check('hdFogFast writes Parameters.flags.y with flags.x untouched', /p\.flags\.x = float\(refMask\);/.test(fog) && /p\.flags\.y = OptionCVars::Bool\(s_fast, true\) \? 1\.0f : 0\.0f;/.test(fog) && /static_assert\(sizeof\(Parameters\) == 37 \* 16/.test(fog));
check('Fog.comp FastBit reads fog.flags.y', /bool FastBit\(\) \{ return fog\.flags\.y > 0\.5; \}/.test(comp));
check('F1: Scatter and Composite both early-out on sky with the debug3 guard', (comp.match(/FastBit\(\) && (?:ray\.)?sky && c_vp\.z <= 2\.5\) return /g) || []).length === 2);
check('F2: absolute quadratic layering + clamp to D + break', /float t1 = \(FastBit\(\) \? c_range\.x : D\) \* u \* u;/.test(comp) && /if \(FastBit\(\) && t1 > D\) t1 = D;/.test(comp) && /if \(FastBit\(\) && t1 >= D\) break;/.test(comp));

const ARRAYS = ['kFogSingle', 'kFogMarch', 'kFogBlur', 'kFogComposite', 'kFogProbe'];
const sizes = {};
for (const name of ARRAYS) {
  const m = spirv.match(new RegExp('static const uint32_t ' + name + '\\[\\]\\s*=\\s*\\{([\\s\\S]*?)\\};'));
  sizes[name] = m ? m[1].split(',').filter((t) => /0x[0-9a-fA-F]+|\d+/.test(t)).length : 0;
  check('Spirv.inc has non-empty ' + name, sizes[name] > 100, String(sizes[name]));
}
check('Spirv.inc header names Fog.comp', /Generated by Shaders\/Compile\.py/.test(spirv) && /Fog\.comp/.test(spirv.slice(0, 1200)));

const GLSLANG = [process.env.GLSLANG, 'C:/Users/yuan/AppData/Local/Temp/glslang-16.6.0/bin/glslang.exe'].filter(Boolean);
const glslang = GLSLANG.find((p) => existsSync(p));
if (glslang) {
  const tmp = mkdtempSync(join(tmpdir(), 'r22-shaders-'));
  try {
    cpSync(join(root, 'WoW/Source/WorldClient/HD/Shaders'), tmp, { recursive: true });
    const r = spawnSync('python', ['Compile.py', glslang], { cwd: tmp, encoding: 'utf8', timeout: 240000, windowsHide: true });
    const fresh = r.status === 0 && existsSync(join(tmp, 'Spirv.inc')) ? readFileSync(join(tmp, 'Spirv.inc'), 'utf8') : '';
    const norm = (s) => s.replace(/\r\n/g, '\n').trim();
    check('Spirv.inc matches a fresh Compile.py run from Fog.comp (glslang 16.6.0)', r.status === 0 && norm(fresh) === norm(spirv), 'exit ' + r.status + ' ' + String(r.stderr || r.error || '').slice(-200));
  } finally { rmSync(tmp, { recursive: true, force: true }); }
} else {
  console.log('note: glslang not found; Spirv.inc only checked for the five non-empty fog arrays');
}

console.log('r22 contract: ' + passed + ' passed, ' + failed.length + ' failed');
if (failed.length) { console.error(failed.join('\n')); process.exit(1); }
