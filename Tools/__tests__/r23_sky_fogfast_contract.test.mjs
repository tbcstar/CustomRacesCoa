import { test } from 'node:test';
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { dirname, join } from 'node:path';

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const read = (p) => readFileSync(join(root, p), 'utf8');
const git = (...a) => execFileSync('git', a, { cwd: root, encoding: 'utf8', maxBuffer: 64 * 1024 * 1024 });
const BASE = '9b4abd9a';
const sky = read('WoW/Source/WorldClient/HD/HdSky.cpp');
const skyH = read('WoW/Source/WorldClient/HD/HdSky.h');
const fog = read('WoW/Source/WorldClient/HD/HdFog.cpp');
const comp = read('WoW/Source/WorldClient/HD/Shaders/Fog.comp');
const spirv = read('WoW/Source/WorldClient/HD/Shaders/Spirv.inc');

test('r23 removed: hdSkyFix/c_fix/s_fix, hdFogFast registration, FastBit and flags.y are gone', () => {
  assert.doesNotMatch(sky, /hdSkyFix|c_fix|\bs_fix\b|c_zenith|c_horizon/);
  assert.doesNotMatch(skyH, /hdSkyFix|c_fix|\bs_fix\b/);
  // The one remaining hdFogFast mention is the required 'absent' diagnostic literal.
  assert.equal((fog.match(/hdFogFast/g) || []).length, 1);
  assert.ok(fog.includes('hdFogFast=absent'));
  assert.doesNotMatch(fog, /OptionCVars::Register\("hdFogFast"/);
  assert.doesNotMatch(fog, /\bs_fast\b/);
  assert.doesNotMatch(fog, /flags\.y\s*=/);
  assert.doesNotMatch(comp, /FastBit|fog\.flags\.y/);
  assert.equal((sky.match(/OptionCVars::Register\("hdSky"/g) || []).length, 1);
  assert.match(fog, /OptionCVars::Register\("hdFog"[^\n]*,\s*"1"\)/);
  assert.match(fog, /OptionCVars::Register\("hdPostfxFogRef"[^\n]*,\s*"0"\)/);
});

test('r23 Forever sky: c_sky c26, six bands c27..c32 every frame, kPsCount 13, alpha 1 path', () => {
  assert.match(sky, /float4 c_sky\s*:\s*register\(c26\)/);
  for (let i = 0; i < 6; i++) assert.match(sky, new RegExp('float4 c_band' + i + '\\s*:\\s*register\\(c' + (27 + i) + '\\)'));
  assert.match(sky, /const uint32_t kPsFirst = 20;/);
  assert.match(sky, /const uint32_t kPsCount = 13;/);
  assert.match(sky, /forever \? 1\.0f : 0\.0f, 0\.0f, 0\.0f, 0\.0f,/);
  assert.match(sky, /for \(int32_t i = 0; i < 6; i\+\+\) \{\s*\n\s*const CImVector& band = info\.m_bands\.m_skyColors\[i\];/);
  for (const line of [
    'ps[(7 + i) * 4 + 0] = band.r * (1.0f / 255.0f);',
    'ps[(7 + i) * 4 + 1] = band.g * (1.0f / 255.0f);',
    'ps[(7 + i) * 4 + 2] = band.b * (1.0f / 255.0f);',
    'ps[(7 + i) * 4 + 3] = 0.0f;',
  ]) assert.ok(sky.includes(line), line);
  // DayNight s_skyThetaTable knots, six-band piecewise interpolation.
  assert.match(sky, /if \(u <= 0\.17\) return lerp\(c_band0\.rgb, c_band1\.rgb, saturate\(u \/ 0\.17\)\);/);
  assert.match(sky, /if \(u <= 0\.20\) return lerp\(c_band1\.rgb, c_band2\.rgb, \(u - 0\.17\) \/ 0\.03\);/);
  assert.match(sky, /if \(u <= 0\.23\) return lerp\(c_band2\.rgb, c_band3\.rgb, \(u - 0\.20\) \/ 0\.03\);/);
  assert.match(sky, /if \(u <= 0\.24\) return lerp\(c_band3\.rgb, c_band4\.rgb, \(u - 0\.23\) \/ 0\.01\);/);
  assert.match(sky, /if \(u <= 0\.25\) return lerp\(c_band4\.rgb, c_band5\.rgb, \(u - 0\.24\) \/ 0\.01\);/);
  assert.match(sky, /return c_band5\.rgb;/);
  // Forever direction -> cos(theta) -> u path and alpha = 1.
  assert.match(sky, /float3 d = normalize\(i\.dir\.xyz\);/);
  assert.match(sky, /if \(c_sky\.x > 0\.5\) \{/);
  assert.match(sky, /float r = -0\.70710678 \* d\.z \+ sqrt\(0\.5 \* d\.z \* d\.z \+ 0\.5\);/);
  assert.match(sky, /float cosT = clamp\(0\.70710678 \+ r \* d\.z, -1\.0, 1\.0\);/);
  assert.match(sky, /float u = acos\(cosT\) \/ 3\.14159265;/);
  assert.match(sky, /c = SkyBand\(u\);/);
  assert.match(sky, /a = 1\.0;/);
  // hdSky 2 keeps the vertex-colour path; glow, test view and dither are untouched.
  assert.match(sky, /float3 c = i\.col\.rgb;/);
  assert.match(sky, /float a = i\.col\.a;/);
  assert.match(sky, /return float4\(c, a\);/);
  assert.match(sky, /if \(c_parm\.w > 0\.5\) c = k;/);
  assert.match(sky, /c \+= Dither\(i\.clip\) \* c_parm\.y;/);
});

test('r23 sky diagnostics: SkyDiagText fields, FNV-1a64 SkyPS hash, hdSkyDiag only on change in Dome', () => {
  assert.match(skyH, /size_t SkyDiagText\(char\* out, size_t size\);/);
  assert.match(sky, /size_t HD::SkyDiagText\(char\* out, size_t size\) \{/);
  assert.match(sky, /"hdSky=%d state=%s ps=%s info=%s"/);
  assert.match(sky, /14695981039346656037ULL/);
  assert.match(sky, /1099511628211ULL/);
  assert.match(sky, /case StateIdle: return "idle";/);
  assert.match(sky, /case StateCompiling: return "compiling";/);
  assert.match(sky, /case StateReady: return "ready";/);
  assert.match(sky, /case StateFailed: return "failed";/);
  assert.match(sky, /"%016llx"/);
  assert.match(sky, /char hash\[20\] = "none";/);
  assert.match(sky, /CGxDevice::Log\("hdSkyDiag %s\\n", static_cast<const char\*>\(text\)\);/);
  assert.equal((sky.match(/"hdSkyDiag /g) || []).length, 1);
  assert.match(sky, /if \(mode == s_diagMode && state == s_diagState && havePs == s_diagHavePs && ps == s_diagPs\) return;/);
  assert.match(sky, /if \(pass == HD::SkyPass_Dome\) LogSkyDiag\(\);/);
  assert.match(sky, /if \(pass == HD::SkyPass_Dome && s_sky && remastered\) LogSkyDiag\(\);/);
  assert.equal((sky.match(/LogSkyDiag\(\);/g) || []).length, 2);
  assert.match(sky, /HD::SkyDiagText\(text, sizeof text\);/);
});

test('r23 hdFogFast withdrawn: relative 32-step march, no break, layout and r18/r20 invariants intact', () => {
  assert.match(fog, /static_assert\(sizeof\(Parameters\) == 37 \* 16/);
  assert.match(fog, /p\.flags\.x = float\(refMask\);/);
  assert.match(fog, /Row flags;/);
  assert.match(comp, /float t1 = D \* u \* u;/);
  assert.match(comp, /for \(int s = 1; s <= 32; s\+\+\) \{/);
  assert.doesNotMatch(comp, /\bbreak\b/);
  assert.doesNotMatch(comp, /c_range\.x : D/);
  assert.match(comp, /#define c_ref fog\.flags\.x/);
  assert.match(comp, /bool RefBit\(int bit\) \{ return \(int\(c_ref \+ 0\.5\) & bit\) != 0; \}/);
  assert.match(comp, /if \(RefBit\(2\) && ray\.sky\) return vec4\(0\.0, 0\.0, 0\.0, 1\.0\);/);
  assert.match(comp, /if \(RefBit\(2\) && sky && c_vp\.z <= 2\.5\) return sceneRGB;/);
  assert.equal((comp.match(/c_vp\.z <= 2\.5/g) || []).length, 1);
  assert.match(comp, /const float kSun = 0\.85;/);
  assert.match(comp, /const float kSkySun = 0\.35;/);
  assert.match(comp, /const float kLift = 0\.45;/);
  assert.match(comp, /const float kKnee = 0\.40;/);
  assert.match(comp, /const float kCap = 0\.50;/);
  assert.match(comp, /col \*= 0\.75;/);
  assert.match(comp, /col \*= \(kKnee \+ \(kCap - kKnee\) \* \(1\.0 - exp\(-\(peak - kKnee\) \/ \(kCap - kKnee\)\)\)\) \/ peak;/);
});

test('r23 fog diagnostics: hdFogDiag on fog/ref/sky change with effective values and SkyDiagText', () => {
  assert.match(fog, /#include "WoW\/Source\/WorldClient\/HD\/HdSky\.h"/);
  assert.match(fog, /const int32_t fog = OptionCVars::Bool\(s_enabled, false\) \? 1 : 0;/);
  assert.match(fog, /const int32_t ref = OptionCVars::Int\(s_ref, 0, 7, 0\);/);
  assert.match(fog, /HD::SkyDiagText\(sky, sizeof sky\);/);
  assert.match(fog, /if \(fog == s_lastFog && ref == s_lastRef && !std::strcmp\(sky, s_lastSky\)\) return;/);
  assert.match(fog, /CGxDevice::Log\("hdFogDiag hdFog=%d hdPostfxFogRef=%d flags\.x=%d hdFogFast=absent sky=%s\\n",/);
  assert.match(fog, /fog, ref, fog \? ref : 0, sky\);/);
  assert.match(fog, /if \(Visuals::Current\(\) == Visuals::AzerothRemastered\) LogFogDiag\(\);/);
  assert.equal((fog.match(/"hdFogDiag /g) || []).length, 1);
});

test('r23 T1 freeze: DayNight/World/WorldFrame/HdStages untouched, CloudPS/CloudVS byte-identical', () => {
  const frozenDiff = git('diff', '--name-only', BASE, '--',
    'WoW/Source/WorldClient/DayNight.cpp', 'WoW/Source/WorldClient/DayNightRender.cpp',
    'WoW/Source/WorldClient/World.cpp', 'WoW/Source/Ui/WorldFrame.cpp',
    'WoW/Source/WorldClient/HD/HdStages.h', 'WoW/Source/WorldClient/HD/HdStages.cpp');
  assert.equal(frozenDiff.trim(), '');
  const norm = (s) => s.replace(/\r\n/g, '\n');
  const oldSky = norm(git('show', BASE + ':WoW/Source/WorldClient/HD/HdSky.cpp'));
  const nowSky = norm(sky);
  function block(src, sig) {
    const start = src.indexOf(sig);
    assert.ok(start >= 0, sig);
    const end = src.indexOf('\n}\n', start);
    assert.ok(end > start, sig);
    return src.slice(start, end + 3);
  }
  for (const sig of ['float4 CloudPS(CloudVertex i) : COLOR0', 'CloudVertex CloudVS(float3 p : POSITION']) {
    assert.equal(block(nowSky, sig), block(oldSky, sig));
  }
});

test('r23 Spirv.inc keeps the five fog arrays and the generated Fog.comp header', () => {
  for (const name of ['kFogSingle', 'kFogMarch', 'kFogBlur', 'kFogComposite', 'kFogProbe']) {
    assert.ok(new RegExp('static const uint32_t ' + name + '\\[\\]').test(spirv), name);
  }
  assert.match(spirv, /Generated by Shaders\/Compile\.py/);
  assert.match(spirv, /Fog\.comp/);
});
