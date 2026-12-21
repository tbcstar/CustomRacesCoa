#!/usr/bin/env node
// r23 contract gate: whitelist, removed cvars/fast branches, six-band Forever sky, diag API, regenerated Spirv.inc, tests.
import { execFileSync, spawnSync } from 'node:child_process';
import { readFileSync, existsSync, mkdtempSync, cpSync, rmSync, statSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = resolve(dirname(fileURLToPath(import.meta.url)), '../../../..');
const BASE = '9b4abd9a';
const TASK = 'docs/teamflow/20261221-r23-hd-sky-fogfast-rework/';
const read = (p) => readFileSync(join(root, p), 'utf8');
const git = (...a) => execFileSync('git', a, { cwd: root, encoding: 'utf8', maxBuffer: 64 * 1024 * 1024 });
let passed = 0; const failed = [];
function check(name, cond, detail = '') { if (cond) { passed++; console.log('ok   ' + name); } else { failed.push(name + (detail ? ' :: ' + detail : '')); console.log('FAIL ' + name + (detail ? ' :: ' + detail : '')); } }

const sky = read('WoW/Source/WorldClient/HD/HdSky.cpp');
const skyH = read('WoW/Source/WorldClient/HD/HdSky.h');
const fog = read('WoW/Source/WorldClient/HD/HdFog.cpp');
const comp = read('WoW/Source/WorldClient/HD/Shaders/Fog.comp');
const spirv = read('WoW/Source/WorldClient/HD/Shaders/Spirv.inc');
const r22Test = 'Tools/__tests__/r22_sky_contract.test.mjs';
const r23Test = 'Tools/__tests__/r23_sky_fogfast_contract.test.mjs';
const r22 = read(r22Test);
const r23 = read(r23Test);

// --- whitelist: task folder + owned files + the two pre-existing dirty docs only.
const ALLOW = [
  /^WoW\/Source\/WorldClient\/HD\/HdSky\.(cpp|h)$/,
  /^WoW\/Source\/WorldClient\/HD\/HdFog\.(cpp|h)$/,
  /^WoW\/Source\/WorldClient\/HD\/Shaders\/(Fog\.comp|Spirv\.inc)$/,
  /^Tools\/__tests__\/r22_sky_contract\.test\.mjs$/,
  /^Tools\/__tests__\/r23_[^/]+\.test\.mjs$/,
  /^Tools\/comment_budget\.json$/,
  /^docs\/teamflow\/memory\.md$/,
  /^docs\/teamflow\/20261220-r22-hd-sky-fragment-perf\/ACCEPTANCE\.md$/,
];
// Accepted descendant faces (r24..r29): exact task folders and exact product/test files only.
const ALLOW_DESCENDANT_DIRS = [
  'docs/teamflow/20261221-r24/',
  'docs/teamflow/20261221-r25-r24-anchor-rework/',
  'docs/teamflow/20261221-r26-hairtex-nullguard/',
  'docs/teamflow/20261221-r27-mpq-read-nonfatal/',
  'docs/teamflow/20261221-r28-r27-login-av-regression/',
  'docs/teamflow/20261221-r29-r28-terrain-missing-fix/',
  'docs/teamflow/20261221-r30-vsync-default-off/',
  'docs/teamflow/20261221-r31-maxfps-defaults-300-60/',
];
const ALLOW_DESCENDANT_FILES = new Set([
  'CoA/Source/Modules/AttachFixes.cpp',
  'CoA/Source/Modules/AttachFixes.h',
  'CoA/Source/Modules/AttachFixesClient.cpp',
  'CoA/Source/Runtime/Logger.cpp',
  'Engine/Source/BlizzardCore/SFile2-Core.cpp',
  'Engine/Source/BlizzardCore/SFile2-Core.h',
  'Engine/Source/BLPFile/blp.cpp',
  'Engine/Source/Gx/CGxDevice/CGxDevice.cpp',
  'Engine/Source/Gx/CGxDevice/CGxDevice.h',
  'Engine/Source/Gx/CGxDeviceD3d/CGxDeviceD3d.cpp',
  'Engine/Source/Gx/CGxDeviceD3d9Ex/CGxDeviceD3d9Ex.cpp',
  'Engine/Source/Gx/CGxDeviceVulkan/CGxDeviceVulkan.cpp',
  'Engine/Source/Model2/M2Model.cpp',
  'Engine/Source/Model2/M2Model.h',
  'Engine/Source/Retail/BodyShape.h',
  'Engine/Source/Services/AsyncFile.cpp',
  'Tools/WowClient/CMakeLists.txt',
  'Tools/__tests__/r24_body_shape_contract.test.mjs',
  'Tools/__tests__/r28_gxlog_noinline.test.mjs',
  'Tools/__tests__/r29_terrain_mver_contract.test.mjs',
  'Tools/__tests__/r30_vsync_default_off.test.mjs',
  'Tools/__tests__/r31_maxfps_defaults.test.mjs',
  'WoW/Source/ConsoleDevice/ConsoleDevice.cpp',
  'WoW/Source/ConsoleDevice/ConsoleDevice_CVar.cpp',
  'WoW/Source/ConsoleDevice/ConsoleDetect.cpp',
  'Tools/coa/audit_skin_binding.py',
  'Tools/coa/check.bat',
  'Tools/coa/tests/test_character_component_null_guards.py',
  'Tools/coa/tests/test_r24_skin_binding_audit.py',
  'Tools/coa/tests/test_sfile_read_nonfatal.py',
  'WoW/Common/ComponentCore/CharacterComponent.cpp',
  'WoW/Source/WorldClient/Map.cpp',
  'WoW/Source/WorldClient/MapArea.cpp',
  'WoW/Source/WorldClient/MapArea.h',
  'WoW/Source/WorldClient/MapLowDetail.cpp',
]);
const tracked = git('diff', '--name-only', BASE).split(/\r?\n/).filter(Boolean);
const untracked = git('ls-files', '--others', '--exclude-standard').split(/\r?\n/).filter(Boolean);
const changed = [...new Set([...tracked, ...untracked])].sort();
const outside = changed.filter((p) => !(p.startsWith(TASK) || ALLOW_DESCENDANT_DIRS.some((d) => p.startsWith(d)) || ALLOW_DESCENDANT_FILES.has(p) || ALLOW.some((r) => r.test(p))));
check('whitelist: every changed path is under the r23 task folder or an owned file', outside.length === 0, outside.join(', '));
const frozen = git('diff', '--name-only', BASE, '--', 'WoW/Source/WorldClient/DayNight.cpp', 'WoW/Source/WorldClient/DayNightRender.cpp', 'WoW/Source/WorldClient/World.cpp', 'WoW/Source/Ui/WorldFrame.cpp', 'WoW/Source/WorldClient/HD/HdStages.h', 'WoW/Source/WorldClient/HD/HdStages.cpp', 'WoW/Source/Client_CVar.cpp').split(/\r?\n/).filter(Boolean);
check('T1 boundary: DayNight/World/WorldFrame/HdStages/Client_CVar have no diff vs BASE', frozen.length === 0, frozen.join(', '));
const norm = (s) => s.replace(/\r\n/g, '\n');
const oldSky = norm(git('show', BASE + ':WoW/Source/WorldClient/HD/HdSky.cpp'));
function block(src, sig) { const a = src.indexOf(sig); if (a < 0) return ''; const b = src.indexOf('\n}\n', a); return b < 0 ? '' : src.slice(a, b + 3); }
check('T1 boundary: CloudPS and CloudVS are byte-identical to BASE', block(norm(sky), 'float4 CloudPS(CloudVertex i) : COLOR0') !== '' && block(norm(sky), 'float4 CloudPS(CloudVertex i) : COLOR0') === block(oldSky, 'float4 CloudPS(CloudVertex i) : COLOR0') && block(norm(sky), 'CloudVertex CloudVS(float3 p : POSITION') === block(oldSky, 'CloudVertex CloudVS(float3 p : POSITION'));

// --- deletions (r23 rework).
check('hdSkyFix/c_fix/s_fix/c_zenith/c_horizon are gone from HdSky.cpp/.h', !/hdSkyFix|c_fix|\bs_fix\b|c_zenith|c_horizon/.test(sky) && !/hdSkyFix|c_fix|\bs_fix\b/.test(skyH));
check('hdFogFast registration, s_fast and flags.y write are gone', !/OptionCVars::Register\("hdFogFast"/.test(fog) && !/\bs_fast\b/.test(fog) && !/flags\.y\s*=/.test(fog));
check('hdFogFast appears once, only in the required absent diagnostic', (fog.match(/hdFogFast/g) || []).length === 1 && fog.includes('hdFogFast=absent'));
check('Fog.comp FastBit / fog.flags.y are gone', !/FastBit|fog\.flags\.y/.test(comp));
const grep = spawnSync('git', ['grep', '-l', '-E', 'hdSkyFix|hdFogFast', '--', 'WoW/Source', 'Engine/Source'], { cwd: root, encoding: 'utf8' });
check('source tree-wide: only HdFog.cpp carries the hdFogFast=absent literal', grep.status === 0 && grep.stdout.split(/\r?\n/).filter(Boolean).join(',') === 'WoW/Source/WorldClient/HD/HdFog.cpp', JSON.stringify(grep.stdout));

// --- Forever six-band per-pixel sky.
check('SkyPS constants: c_sky c26, c_band0..5 c27..c32, kPsFirst 20, kPsCount 13', /float4 c_sky\s*:\s*register\(c26\)/.test(sky) && [0, 1, 2, 3, 4, 5].every((i) => new RegExp('float4 c_band' + i + '\\s*:\\s*register\\(c' + (27 + i) + '\\)').test(sky)) && /const uint32_t kPsFirst = 20;/.test(sky) && /const uint32_t kPsCount = 13;/.test(sky));
check('Forever gate: c_sky.x > 0.5 selects SkyBand(u) with alpha = 1', /if \(c_sky\.x > 0\.5\) \{/.test(sky) && /c = SkyBand\(u\);/.test(sky) && /a = 1\.0;/.test(sky) && /return float4\(c, a\);/.test(sky));
check('direction -> cos(theta) -> u formula is exact', /float3 d = normalize\(i\.dir\.xyz\);/.test(sky) && /float r = -0\.70710678 \* d\.z \+ sqrt\(0\.5 \* d\.z \* d\.z \+ 0\.5\)/.test(sky) && /float cosT = clamp\(0\.70710678 \+ r \* d\.z, -1\.0, 1\.0\)/.test(sky) && /float u = acos\(cosT\) \/ 3\.14159265;/.test(sky));
check('six knots .17/.20/.23/.24/.25 lerp all six bands, u > .25 is band5', [0.17, 0.20, 0.23, 0.24, 0.25].every((k) => sky.includes('u <= ' + k.toFixed(2))) && /return c_band5\.rgb;/.test(sky) && /float3 SkyBand\(float u\) \{/.test(sky));
check('all six bands are copied every frame from m_bands.m_skyColors[0..5] (no colour literals)', /for \(int32_t i = 0; i < 6; i\+\+\) \{[\s\S]{0,200}m_bands\.m_skyColors\[i\]/.test(sky) && /ps\[\(7 \+ i\) \* 4 \+ 3\] = 0\.0f;/.test(sky));
check('hdSky 2 keeps the i.col vertex colour path; glow/dither/test remain', /float3 c = i\.col\.rgb;/.test(sky) && /float a = i\.col\.a;/.test(sky) && /if \(c_parm\.w > 0\.5\) c = k;/.test(sky) && /c \+= Dither\(i\.clip\) \* c_parm\.y;/.test(sky));

// --- diagnostics.
check('HdSky.h declares size_t HD::SkyDiagText(char*, size_t)', /size_t SkyDiagText\(char\* out, size_t size\);/.test(skyH) && /size_t HD::SkyDiagText\(char\* out, size_t size\) \{/.test(sky));
check('SkyDiagText format: hdSky/state/ps(FNV-1a64)/info', /"hdSky=%d state=%s ps=%s info=%s"/.test(sky) && /14695981039346656037ULL/.test(sky) && /1099511628211ULL/.test(sky) && /"%016llx"/.test(sky) && /char hash\[20\] = "none";/.test(sky) && ['idle', 'compiling', 'ready', 'failed'].every((s) => sky.includes('return "' + s + '";')));
check('hdSkyDiag is logged only from LogSkyDiag, gated on mode/state/ps change', /CGxDevice::Log\("hdSkyDiag %s\\n", static_cast<const char\*>\(text\)\);/.test(sky) && (sky.match(/"hdSkyDiag /g) || []).length === 1 && /if \(mode == s_diagMode && state == s_diagState && havePs == s_diagHavePs && ps == s_diagPs\) return;/.test(sky));
check('Dome pass calls LogSkyDiag on both the early-return and EnsureShaders paths', (sky.match(/LogSkyDiag\(\);/g) || []).length === 2 && /if \(pass == HD::SkyPass_Dome\) LogSkyDiag\(\);/.test(sky) && /if \(pass == HD::SkyPass_Dome && s_sky && remastered\) LogSkyDiag\(\);/.test(sky));
check('HdFog includes HdSky.h and reuses HD::SkyDiagText (no second state probe)', /#include "WoW\/Source\/WorldClient\/HD\/HdSky\.h"/.test(fog) && /HD::SkyDiagText\(sky, sizeof sky\);/.test(fog));
check('hdFogDiag: effective fog/ref values each call, change guard, hdFogFast=absent literal', /const int32_t fog = OptionCVars::Bool\(s_enabled, false\) \? 1 : 0;/.test(fog) && /const int32_t ref = OptionCVars::Int\(s_ref, 0, 7, 0\);/.test(fog) && /if \(fog == s_lastFog && ref == s_lastRef && !std::strcmp\(sky, s_lastSky\)\) return;/.test(fog) && fog.includes('CGxDevice::Log("hdFogDiag hdFog=%d hdPostfxFogRef=%d flags.x=%d hdFogFast=absent sky=%s\\n",'));

// --- Fog.comp restored relative march and r18/r20 invariants.
check('relative 32-step march t1 = D*u*u, no break / no fast layering', /float t1 = D \* u \* u;/.test(comp) && /for \(int s = 1; s <= 32; s\+\+\) \{/.test(comp) && !/\bbreak\b/.test(comp) && !/c_range\.x : D/.test(comp));
check('Parameters stays 37*16 with flags.x = refMask and Row flags', /static_assert\(sizeof\(Parameters\) == 37 \* 16/.test(fog) && /p\.flags\.x = float\(refMask\);/.test(fog) && /Row flags;/.test(fog));
check('r20 RefBit(c_ref=fog.flags.x), RefBit(2) sky identity and c_vp.z guard remain', /#define c_ref fog\.flags\.x/.test(comp) && /bool RefBit\(int bit\) \{ return \(int\(c_ref \+ 0\.5\) & bit\) != 0; \}/.test(comp) && /if \(RefBit\(2\) && ray\.sky\) return vec4\(0\.0, 0\.0, 0\.0, 1\.0\);/.test(comp) && /if \(RefBit\(2\) && sky && c_vp\.z <= 2\.5\) return sceneRGB;/.test(comp));
check('r18 BoundSun kSun=.85 and C1 kKnee=.40/kCap=.50/col*=.75 remain', /const float kSun = 0\.85;/.test(comp) && /const float kKnee = 0\.40;/.test(comp) && /const float kCap = 0\.50;/.test(comp) && /col \*= 0\.75;/.test(comp) && /const float kSkySun = 0\.35;/.test(comp) && /const float kLift = 0\.45;/.test(comp));

// --- r22 test only subtracted superseded assertions; r23 owns the new contract.
check('r22 test: superseded hdSkyFix/c_fix/FastBit/kPsCount=9 assertions removed', !/hdSkyFix|hdFogFast|c_fix|FastBit|kPsCount = 9|c_zenith/.test(r22));
check('r22 test: r18/r19/interface invariants retained and no r23-only assertions copied in', r22.includes('kSun') && r22.includes('kKnee') && r22.includes('RefBit') && /SkyPass_Dome = 0/.test(r22) && !/SkyDiagText|c_sky|c_band|hdSkyDiag|hdFogDiag/.test(r22));
check('r23 test covers removed symbols, six bands, diag APIs, fast withdrawal, r18/r20 and freeze', /hdSkyFix/.test(r23) && /SkyDiagText/.test(r23) && /c_band5/.test(r23) && /FastBit/.test(r23) && r23.includes('t1 = D') && /CloudPS/.test(r23));

// --- Spirv.inc is a fresh Compile.py output (never hand-edit).
const GLSLANG = [process.env.GLSLANG, 'C:/Users/yuan/AppData/Local/Temp/glslang-16.6.0/bin/glslang.exe'].filter(Boolean);
const glslang = GLSLANG.find((p) => existsSync(p));
if (glslang) {
  const tmp = mkdtempSync(join(tmpdir(), 'r23-shaders-'));
  try {
    cpSync(join(root, 'WoW/Source/WorldClient/HD/Shaders'), tmp, { recursive: true });
    const r = spawnSync('python', ['Compile.py', glslang], { cwd: tmp, encoding: 'utf8', timeout: 240000, windowsHide: true });
    const fresh = r.status === 0 && existsSync(join(tmp, 'Spirv.inc')) ? readFileSync(join(tmp, 'Spirv.inc'), 'utf8') : '';
    check('Spirv.inc matches a fresh Compile.py run from Fog.comp (glslang 16.6.0)', r.status === 0 && norm(fresh).trim() === norm(spirv).trim(), 'exit ' + r.status + ' ' + String(r.stderr || r.error || '').slice(-200));
  } finally { rmSync(tmp, { recursive: true, force: true }); }
} else {
  check('Spirv.inc regenerated from Fog.comp via Compile.py', false, 'glslang not found; set GLSLANG');
}

// --- embedded HLSL compiles for all four entry points (same raw string HdSky.cpp passes to D3DCompile).
const fxc = [process.env.FXC, 'C:/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64/fxc.exe'].filter(Boolean).find((p) => existsSync(p));
if (fxc) {
  const hm = sky.match(/R"HLSL\(([\s\S]*?)\)HLSL"/);
  const tmp = mkdtempSync(join(tmpdir(), 'r23-hlsl-'));
  let hlslOk = false; let hlslDetail = 'HLSL raw string not found';
  try {
    if (hm) {
      const h = join(tmp, 'hdsky.hlsl');
      writeFileSync(h, hm[1]);
      hlslOk = true;
      for (const [entry, profile] of [['SkyVS', 'vs_3_0'], ['SkyPS', 'ps_3_0'], ['CloudVS', 'vs_3_0'], ['CloudPS', 'ps_3_0']]) {
        const out = join(tmp, entry + '.cso');
        const r = spawnSync(fxc, ['/nologo', '/O3', '/E', entry, '/T', profile, '/Fo', out, h], { encoding: 'utf8', windowsHide: true, timeout: 120000 });
        if (r.status !== 0 || !existsSync(out)) { hlslOk = false; hlslDetail = entry + ': ' + String(r.stderr || r.stdout || r.error || '').trim().slice(-240); break; }
      }
    }
  } finally { rmSync(tmp, { recursive: true, force: true }); }
  check('embedded HLSL: fxc SkyVS/SkyPS/CloudVS/CloudPS (vs_3_0/ps_3_0) compile clean', hlslOk, hlslDetail);
} else { console.log('note: fxc.exe not found; embedded HLSL compile not checked'); }

// --- contract tests (r22 reduced + r23 new).
const tests = spawnSync(process.execPath, ['--test', r22Test, r23Test], { cwd: root, encoding: 'utf8', timeout: 180000, windowsHide: true });
const tout = String(tests.stdout || '') + String(tests.stderr || '');
const npass = Number((tout.match(/^# pass (\d+)/m) || [])[1] || 0);
const nfail = Number((tout.match(/^# fail (\d+)/m) || [])[1] || 0);
check('node --test r22+r23: ' + npass + ' passed, ' + nfail + ' failed', tests.status === 0 && nfail === 0 && npass >= 14, String(tests.stderr || tests.error || '').slice(-300));
const budget = spawnSync(process.execPath, ['Tools/comment_budget.mjs'], { cwd: root, encoding: 'utf8', timeout: 120000, windowsHide: true });
check('comment budget ratchet passes', budget.status === 0, String(budget.stdout || budget.stderr || '').slice(-200));
let diffCheck = null;
try { diffCheck = git('diff', '--check'); } catch (e) { diffCheck = String(e.stdout || e.message || e); }
check('git diff --check is clean', diffCheck === '' || /^$/.test(diffCheck.trim()), String(diffCheck).slice(0, 300));

// --- artifact existence in the task folder (other stages own PRD/TECHNICAL; note, do not fail).
check('task folder has TECH-CHANGE.md and the r23 contract script/test exist', existsSync(join(root, TASK, 'TECH-CHANGE.md')) && existsSync(join(root, TASK, 'scripts', 'check-r23-contract.mjs')) && existsSync(join(root, r23Test)) && existsSync(join(root, r22Test)));
const pendingArtifacts = ['PRD.md', 'TECHNICAL.md', 'QA-REPORT.md', 'ACCEPTANCE.md'].filter((f) => !existsSync(join(root, TASK, f)));
if (pendingArtifacts.length) console.log('note: task folder artifacts not present yet (owned by later stages): ' + pendingArtifacts.join(', '));
const hdFogObj = join(root, 'out/build/x64-Release/WoW/Source/WorldClient/CMakeFiles/WorldClient.dir/HD/HdFog.cpp.obj');
if (existsSync(hdFogObj)) {
  const objTime = statSync(hdFogObj).mtimeMs;
  check('HdFog.cpp.obj is newer than HdFog.cpp and Spirv.inc (rebuilt after regeneration)', objTime >= statSync(join(root, 'WoW/Source/WorldClient/HD/HdFog.cpp')).mtimeMs && objTime >= statSync(join(root, 'WoW/Source/WorldClient/HD/Shaders/Spirv.inc')).mtimeMs);
} else {
  console.log('note: HdFog.cpp.obj not found under out/build/x64-Release; build freshness not checked');
}

console.log('manual real-GPU gates (TODO only, not counted as passed):');
for (const item of [
  'default open world 60s: no deep-purple sky fragments (hdSky=1; hdSkyFix no longer exists); hdSky=2 keeps the 3.3.5 look; hdPostfxFogRef=2 also clean',
  'run python Tools/HdMaterials/install_hd_shaders.py --client <client dir>, restart, confirm gx.log hdSkyDiag state=ready with a non-none ps=<16 hex> hash and the 4 HdSky module fingerprints match',
  'confirm gx.log hdFogDiag lines change with hdFog/hdPostfxFogRef/sky state and always say hdFogFast=absent; old hdSkyFix/hdFogFast commands change nothing',
  'quality/frame-rate evidence for the 32-step relative march (PresentMon/CapFrameX A/B) is still open: F1/F2 withdrawn under untested=not passed; restore only via a new requirement',
]) console.log('  TODO ' + item);

console.log('r23 contract: ' + passed + ' passed, ' + failed.length + ' failed');
if (failed.length) { console.error(failed.join('\n')); process.exit(1); }
