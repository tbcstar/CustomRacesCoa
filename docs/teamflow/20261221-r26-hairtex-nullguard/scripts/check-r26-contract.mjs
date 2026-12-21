#!/usr/bin/env node
// r26 gate: the three CharSections lookups go through ComponentGetSectionsRecord (it repeats the raw index rewrite),
// null-check the record before deref, keep the texture on a hole; keepRec guarded too.
import { execFileSync } from "node:child_process";
import { readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = join(HERE, "..", "..", "..", "..");
const BASE = "b5f24c78";
const CORE = "WoW/Common/ComponentCore/CharacterComponent.cpp";
const PY_TEST = "Tools/coa/tests/test_character_component_null_guards.py";
const SELF = "docs/teamflow/20261221-r26-hairtex-nullguard/scripts/check-r26-contract.mjs";
const HOLE_LOG = '**** CharSections hole: race %d sex %d var %d color %d';
const GUARDED = [
  ["extra skin texture", "void CCharacterComponent::ReplaceExtraSkinTexture("],
  ["hair texture", "void CCharacterComponent::ReplaceHairTexture("],
  ["base variation", "void CCharacterComponent::LoadBaseVariation("],
];
const ZERO_DIFF = [
  "WoW/Common/ComponentCore/ComponentUtils.cpp",
  "WoW/Common/ComponentCore/ComponentUtils.h",
  "Engine/Source/Model2/M2Model.cpp",
  "Engine/Source/Model2/M2Model.h",
  "Engine/Source/Retail/BodyShape.h",
];
const ZERO_DIFF_PREFIX = [/^WoW\/Source\/WorldClient\/HD\//, /^Engine\/Source\/Gx\//];
// The r25 closeout lands in the r24/r25 gate files, so the face admits exactly those three.
const CLOSEOUT = [
  "Tools/__tests__/r24_body_shape_contract.test.mjs",
  "docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-contract.mjs",
  "docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-header-deps.mjs",
];
// r27 mpq-read-nonfatal lands on the Engine read-failure / async-zero / map-tile / CoA log face.
const R27_FACE = [
  "CoA/Source/Modules/AttachFixes.cpp",
  "CoA/Source/Modules/AttachFixes.h",
  "CoA/Source/Modules/AttachFixesClient.cpp",
  "CoA/Source/Runtime/Logger.cpp",
  "Engine/Source/BlizzardCore/SFile2-Core.cpp",
  "Engine/Source/BlizzardCore/SFile2-Core.h",
  "Engine/Source/BLPFile/blp.cpp",
  "Engine/Source/Services/AsyncFile.cpp",
  "WoW/Source/WorldClient/Map.cpp",
  "WoW/Source/WorldClient/MapArea.cpp",
  "WoW/Source/WorldClient/MapArea.h",
  "WoW/Source/WorldClient/MapLowDetail.cpp",
  "Tools/coa/tests/test_sfile_read_nonfatal.py",
  "Tools/comment_budget.json",
];
// r28 login-av regression lands on the shared Gx log boundary, its HdSky call cast, and the gates that re-pin it.
const R28_FACE = [
  "Engine/Source/Gx/CGxDevice/CGxDevice.cpp",
  "Engine/Source/Gx/CGxDevice/CGxDevice.h",
  "Engine/Source/Gx/CGxDeviceVulkan/CGxDeviceVulkan.cpp",
  "Engine/Source/Gx/CGxDeviceD3d9Ex/CGxDeviceD3d9Ex.cpp",
  "Engine/Source/Gx/CGxDeviceD3d/CGxDeviceD3d.cpp",
  "WoW/Source/WorldClient/HD/HdSky.cpp",
  "Tools/__tests__/r23_sky_fogfast_contract.test.mjs",
  "Tools/__tests__/r28_gxlog_noinline.test.mjs",
  "docs/teamflow/20261221-r23-hd-sky-fogfast-rework/scripts/check-r23-contract.mjs",
];
// r29 terrain-missing fix lands on the one MVER token line, its new source test, lineage gates and memory.
const R29_FACE = [
  "Tools/__tests__/r29_terrain_mver_contract.test.mjs",
];
// r30 vsync default off lands on ConsoleDevice defaults and its source contract test.
const R30_FACE = [
  "WoW/Source/ConsoleDevice/ConsoleDevice.cpp",
  "WoW/Source/ConsoleDevice/ConsoleDevice_CVar.cpp",
  "WoW/Source/ConsoleDevice/ConsoleDetect.cpp",
  "Tools/__tests__/r30_vsync_default_off.test.mjs",
];
// r31 maxFPS/maxFPSBk defaults land on the same CVar registration lines plus its source contract test.
const R31_FACE = [
  "Tools/__tests__/r31_maxfps_defaults.test.mjs",
];
// r32 display-device fallback adds the pure policy module, its offline tests and GxLogFlush.
const R32_FACE = [
  "CoA/Tests/CMakeLists.txt",
  "CoA/Tests/DisplayFallbackPolicyTest.cpp",
  "Engine/Source/Gx/Gx.cpp",
  "Engine/Source/Gx/Gx.h",
  "WoW/Source/ConsoleDevice/ConsoleDetect.cpp",
  "WoW/Source/ConsoleDevice/DisplayFallbackPolicy.cpp",
  "WoW/Source/ConsoleDevice/DisplayFallbackPolicy.h",
  "Tools/__tests__/r32_display_fallback_contract.test.mjs",
];
const ALLOW_EXACT = new Set([CORE, PY_TEST, SELF, "docs/teamflow/memory.md", ...CLOSEOUT, ...R27_FACE, ...R28_FACE, ...R29_FACE, ...R30_FACE, ...R31_FACE, ...R32_FACE]);
const ALLOW_PREFIX = ["docs/teamflow/20261221-r26-hairtex-nullguard/", "docs/teamflow/20261221-r27-mpq-read-nonfatal/", "docs/teamflow/20261221-r28-r27-login-av-regression/", "docs/teamflow/20261221-r29-r28-terrain-missing-fix/", "docs/teamflow/20261221-r30-vsync-default-off/", "docs/teamflow/20261221-r31-maxfps-defaults-300-60/", "docs/teamflow/20261221-r32-display-device-fallback/"];
const REQUIRED = [CORE, PY_TEST, SELF];

const failures = [];
const pass = (label, detail) => console.log(`[r26] ${label} ..... PASS${detail ? " (" + detail + ")" : ""}`);
const fail = (label, detail) => { failures.push(`${label}: ${detail}`); console.log(`[r26] ${label} ..... FAIL (${detail})`); };
const git = (...args) => execFileSync("git", args, { cwd: ROOT, encoding: "utf8", maxBuffer: 1 << 28 });
const read = (rel) => readFileSync(join(ROOT, rel), "utf8");

// Brace-depth slice of one member body, so a guard shape is asserted on code text, not on a line number.
function functionBody(src, signature) {
  const start = src.indexOf(signature);
  if (start < 0) return null;
  const open = src.indexOf("{", start);
  if (open < 0) return null;
  let depth = 0;
  for (let i = open; i < src.length; i++) {
    if (src[i] === "{") depth++;
    else if (src[i] === "}") { depth--; if (depth === 0) return src.slice(open + 1, i); }
  }
  return null;
}

function changedPaths(base) {
  const tracked = git("diff", "--name-only", base).split(/\r?\n/).filter(Boolean);
  const untracked = git("ls-files", "--others", "--exclude-standard").split(/\r?\n/).filter(Boolean);
  return [...new Set([...tracked, ...untracked])].sort();
}

// One site: declare the local, validate the index, null-check, log, return -- and only then deref.
function guardProblems(signature, src) {
  const body = functionBody(src, signature);
  return body === null ? ["cannot slice " + signature] : bodyProblems(body);
}

// Split out so the self-test can mutate one body instead of the whole file.
function bodyProblems(body) {
  const slot = body.indexOf("this->GetSectionsRecord(");
  if (slot < 0) return ["no `this->GetSectionsRecord(...)` record lookup"];
  const problems = [];
  if (!body.slice(Math.max(0, slot - 240), slot).includes("CharSectionsRec* const rec = ")) problems.push("the record is not bound to `CharSectionsRec* const rec`");
  const validate = body.lastIndexOf("ComponentValidateBase(", slot);
  if (validate < 0) problems.push("the index is not validated before the record lookup");
  const guard = body.indexOf("if (!rec)", slot);
  const log = body.indexOf("DebugLog(", slot);
  const fallback = body.indexOf("return;", guard < 0 ? slot : guard);
  const deref = body.indexOf("rec->m_textureName", slot);
  if (guard < 0) problems.push("the slot is never null-checked");
  if (deref < 0) problems.push("no rec->m_textureName dereference");
  if (guard >= 0 && log < guard) problems.push("the hole branch leaves no DebugLog");
  if (guard >= 0 && fallback < guard) problems.push("the hole branch does not return (must keep the current texture)");
  if (guard >= 0 && deref >= 0 && guard > deref) problems.push("the null check sits AFTER the dereference");
  if (log >= 0 && !body.includes(HOLE_LOG)) problems.push("the hole log is not the shared CharSections hole line");
  return problems;
}

function checkGuard(label, signature, src) {
  const problems = guardProblems(signature, src);
  if (problems.length) fail("guard " + label, problems.join("; "));
  else pass("guard " + label, "validate -> bind -> !rec/return -> deref");
}

function checkUniformShape(src) {
  const shapes = GUARDED.map(([, signature]) => functionBody(src, signature) || "");
  const problems = [];
  for (const body of shapes) {
    if ((body.match(/CharSectionsRec\* const rec = this->GetSectionsRecord\(/g) || []).length !== 1) problems.push("the local is not named `rec` exactly once, and not read through the seam");
    if ((body.match(/if \(!rec\)/g) || []).length !== 1) problems.push("expected exactly one `if (!rec)`");
  }
  if (!shapes.every((body) => body.includes(HOLE_LOG))) problems.push("the three sites do not share one hole log line");
  if (problems.length) fail("guard shape", [...new Set(problems)].join("; "));
  else pass("guard shape", "one `rec` binding + one `if (!rec)` + one hole log in all 3 sites");
}

// QA R26-QA-01: a hole keeps the current texture, so the destroy may only run once the record is known good.
function lbvProblems(body) {
  if (body === null) return ["cannot slice LoadBaseVariation"];
  const guard = body.indexOf("if (!rec)");
  if (guard < 0) return ["no `if (!rec)` hole guard"];
  const destroy = body.indexOf("TextureCacheDestroyTexture(texture)");
  if (destroy < 0) return ["no texture destroy site in the CharSections path"];
  const problems = [];
  if (destroy < guard) problems.push("the texture is destroyed before the hole guard");
  const holeEnd = body.indexOf("}", guard);
  if (holeEnd > guard && body.slice(guard, holeEnd).includes("TextureCacheDestroyTexture")) problems.push("the hole branch drops the current texture");
  return problems;
}

function checkLbvDegrade(src) {
  const problems = lbvProblems(functionBody(src, "void CCharacterComponent::LoadBaseVariation("));
  if (problems.length) fail("degrade keeps the texture", problems.join("; "));
  else pass("degrade keeps the texture", "hole guard precedes the destroy; the hole branch returns without touching it");
}

// QA R26-QA-02, class-wide: any surviving raw chain indexes with the pre-rewrite preference and can read
// past a sparse row into a neighbour pointer, where a null check cannot help.
function rawChainProblems(text) {
  // A colour-row read is the defect class; the table teardown walks `m_variation[...]` without touching one.
  return [...text.matchAll(/s_chrVarArray\[[^\]\n]*\](?:\.[A-Za-z_]\w*\[[^\]\n]*\])+\.m_color\[/g)].map((hit) => text.slice(hit.index, hit.index + 70).split("\n")[0].trim());
}

function checkNoRawChain(src) {
  const problems = rawChainProblems(src);
  if (problems.length) fail("no raw CharSections chain", problems.length + " site(s): " + problems[0]);
  else pass("no raw CharSections chain", "every record lookup goes through ComponentGetSectionsRecord");
}

function keepRecProblems(src) {
  const prev = functionBody(src, "bool CCharacterComponent::SetPrevFacialFeature(");
  const next = functionBody(src, "bool CCharacterComponent::SetNextFacialFeature(");
  const problems = [];
  if (!prev) return ["cannot slice SetPrevFacialFeature"];
  if (!next) problems.push("cannot slice the SetNextFacialFeature twin for comparison");
  if (prev && !/if \(keepRec && ComponentFlagsMatch\(keepRec->m_flags, selection\)\) \{/.test(prev)) problems.push("SetPrevFacialFeature does not short-circuit on a null keepRec");
  if (prev && (prev.match(/if \(keepRec && ComponentFlagsMatch\(keepRec->m_flags/g) || []).length !== 1) problems.push("SetPrevFacialFeature must guard keepRec exactly once");
  for (const [name, body] of [["SetPrevFacialFeature", prev], ["SetNextFacialFeature", next]]) {
    if (!body) continue;
    for (const hit of body.matchAll(/keepRec->/g)) {
      // The read must sit inside `if (keepRec && ...)`, so the enclosing predicate is what gets checked.
      const predicate = body.lastIndexOf("if (", hit.index);
      const head = predicate < 0 ? "" : body.slice(predicate, hit.index);
      if (!/^if \(\s*keepRec\s*&&/.test(head)) problems.push(name + " reads keepRec-> outside `if (keepRec && ...)`");
    }
  }
  return [...new Set(problems)];
}

function checkPrevFacialKeepRec(src) {
  const problems = keepRecProblems(src);
  if (problems.length) fail("P1 prev keepRec", problems.join("; "));
  else pass("P1 prev keepRec", "prev and next share the `keepRec &&` shape");
}

function checkCoreZeroDiff() {
  const diff = changedPaths(BASE).filter((rel) => ZERO_DIFF.includes(rel));
  if (diff.length) fail("core zero diff", diff.join(", "));
  else pass("core zero diff", ZERO_DIFF.length + " files vs " + BASE);
}

// r30/r31 intentionally move three registration defaults only: gxVSync 1 -> 0, maxFPS 200 -> 300, maxFPSBk 30 -> 60.
const CVAR_DEFAULT_MOVES = [
  ['    s_cvGxVSync = CVar::Register("gxVSync", "vsync on or off", 3, "1", CVGxVSyncCallback, CATEGORY_GRAPHICS, false, nullptr, false);',
   '    s_cvGxVSync = CVar::Register("gxVSync", "vsync on or off", 3, "0", CVGxVSyncCallback, CATEGORY_GRAPHICS, false, nullptr, false);'],
  ['    s_cvMaxFPS = CVar::Register("maxFPS", "Set FPS limit", 1, "200", CVGxMaxFPSCallback, CATEGORY_GRAPHICS, false, nullptr, false);',
   '    s_cvMaxFPS = CVar::Register("maxFPS", "Set FPS limit", 1, "300", CVGxMaxFPSCallback, CATEGORY_GRAPHICS, false, nullptr, false);'],
  ['    s_cvMaxFPSBk = CVar::Register("maxFPSBk", "Set background FPS limit", 1, "30", CVGxMaxFPSBkCallback, CATEGORY_GRAPHICS, false, nullptr, false);',
   '    s_cvMaxFPSBk = CVar::Register("maxFPSBk", "Set background FPS limit", 1, "60", CVGxMaxFPSBkCallback, CATEGORY_GRAPHICS, false, nullptr, false);'],
];

function cvarRegistrationProblems(diffText) {
  const touched = diffText.replace(/\r/g, "").split("\n").filter((line) => /^[-+]/.test(line) && !/^(---|\+\+\+)/.test(line) && /CVar::Register\(/.test(line));
  if (!touched.length) return [];
  const minus = touched.filter((line) => line.startsWith('-')).map((line) => line.slice(1));
  const plus = touched.filter((line) => line.startsWith('+')).map((line) => line.slice(1));
  if (minus.length === plus.length) {
    const unused = new Set(CVAR_DEFAULT_MOVES.map((_, index) => index));
    let matched = true;
    for (let i = 0; i < minus.length; i++) {
      const hit = [...unused].find((index) => CVAR_DEFAULT_MOVES[index][0] === minus[i] && CVAR_DEFAULT_MOVES[index][1] === plus[i]);
      if (hit === undefined) { matched = false; break; }
      unused.delete(hit);
    }
    if (matched) return [];
  }
  return [touched.length + " CVar::Register line(s) changed beyond the three allowed default moves: " + touched[0].trim().slice(0, 110)];
}

function checkCvarDefaultChange() {
  const problems = cvarRegistrationProblems(git("diff", BASE, "--", "WoW/Source/ConsoleDevice/ConsoleDevice_CVar.cpp"));
  if (problems.length) fail("cvar defaults: only gxVSync/maxFPS/maxFPSBk moves", problems.join("; "));
  else pass("cvar defaults: only gxVSync/maxFPS/maxFPSBk moves", "no other CVar::Register line touched");
}

function checkRenderZeroDiff() {
  // The r28 face is the only negative exemption; every other HD/Gx path stays zero-diff.
  const hits = changedPaths(BASE).filter((rel) => ZERO_DIFF_PREFIX.some((re) => re.test(rel)) && !R28_FACE.includes(rel) && !R32_FACE.includes(rel));
  if (hits.length) fail("render/HD zero diff", hits.join(", "));
  else pass("render/HD zero diff", "no HD shader / Gx path touched");
}

function allowProblems(changed) {
  const problems = [];
  const offenders = changed.filter((rel) => !(ALLOW_EXACT.has(rel) || ALLOW_PREFIX.some((pre) => rel.startsWith(pre))));
  if (offenders.length) problems.push("outside the r26 face: " + offenders.join(", "));
  const missing = REQUIRED.filter((rel) => !changed.includes(rel));
  if (missing.length) problems.push(changed.length + " files, but the fix face omits " + missing.join(", "));
  return problems;
}

function checkAllowList() {
  const changed = changedPaths(BASE);
  const problems = allowProblems(changed);
  if (problems.length) fail("change allow-list", problems.join("; "));
  else pass("change allow-list", changed.length + " files inside " + (ALLOW_EXACT.size + ALLOW_PREFIX.length) + " allow entries");
}

// A gate that can only pass proves nothing: feed each predicate a broken copy and demand a red,
// then a clean copy and demand silence. Offline, in memory, no tree mutation.
function selfTest(src) {
  const hair = functionBody(src, GUARDED[1][1]);
  const derefLine = "const char* textureName = rec->m_textureName[0];";
  const guarded = hair !== null && hair.includes("if (!rec) {") && hair.includes(derefLine);
  // Hoist the dereference above the null check: the guard exists but no longer protects anything.
  const moved = guarded ? (() => {
    const guardAt = hair.indexOf("if (!rec) {");
    const derefAt = hair.indexOf(derefLine);
    return hair.slice(0, guardAt) + derefLine + "\n" + hair.slice(guardAt, derefAt) + hair.slice(derefAt + derefLine.length);
  })() : null;
  const gxOld = '    s_cvGxVSync = CVar::Register("gxVSync", "vsync on or off", 3, "1", CVGxVSyncCallback, CATEGORY_GRAPHICS, false, nullptr, false);';
  const gxNew = gxOld.replace('3, "1",', '3, "0",');
  const fpsOld = '    s_cvMaxFPS = CVar::Register("maxFPS", "Set FPS limit", 1, "200", CVGxMaxFPSCallback, CATEGORY_GRAPHICS, false, nullptr, false);';
  const fpsNew = fpsOld.replace('1, "200",', '1, "300",');
  const fpBkOld = '    s_cvMaxFPSBk = CVar::Register("maxFPSBk", "Set background FPS limit", 1, "30", CVGxMaxFPSBkCallback, CATEGORY_GRAPHICS, false, nullptr, false);';
  const fpBkNew = fpBkOld.replace('1, "30",', '1, "60",');
  const cases = [
    ["clean source", () => GUARDED.every(([, signature]) => guardProblems(signature, src).length === 0) && keepRecProblems(src).length === 0],
    ["missing !rec guard", () => hair !== null && bodyProblems(hair.replace("if (!rec) {", "if (false) {")).length > 0],
    // A seam read replaced by the raw chain is exactly the QA R26-QA-02 shape.
    ["raw chain instead of the seam", () => rawChainProblems(src + "\n  CharSectionsRec* rec = s_chrVarArray[0].m_variation[0].m_variation[1].m_color[2];\n").length > 0],
    ["texture dropped before the hole guard", () => lbvProblems("TextureCacheDestroyTexture(texture);\n" + (functionBody(src, GUARDED[2][1]) || "" )).length > 0],
    ["guard after deref", () => moved !== null && bodyProblems(moved).length > 0],
    ["unguarded keepRec", () => keepRecProblems(src.replace("if (keepRec && ComponentFlagsMatch(keepRec->m_flags, selection)) {", "if (ComponentFlagsMatch(keepRec->m_flags, selection)) {")).length > 0],
    ["stray change", () => allowProblems(["WoW/Source/WorldClient/HD/HdFog.cpp"]).length > 0],
    ["stray Gx file still banned", () => allowProblems(["Engine/Source/Gx/CGxDeviceVulkan/Other.cpp"]).length > 0],
    ["r28 face accepted", () => allowProblems([...REQUIRED, ...R28_FACE]).length === 0],
    ["r29 face accepted", () => allowProblems([...REQUIRED, ...R29_FACE]).length === 0],
    ["r30 face accepted", () => allowProblems([...REQUIRED, ...R30_FACE]).length === 0],
    ["r30 cvar default-only diff accepted", () => cvarRegistrationProblems("-" + gxOld + "\n+" + gxNew + "\n").length === 0],
    ["r30 cvar stray registration rejected", () => cvarRegistrationProblems("-" + gxOld + "\n+" + gxNew + "\n-    s_cvGxOther = CVar::Register(\"gxOther\", \"x\", 0, \"1\", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);\n+    s_cvGxOther = CVar::Register(\"gxOther\", \"x\", 0, \"0\", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);\n").length > 0],
    ["r30 cvar stray option change rejected", () => cvarRegistrationProblems("-" + gxOld + "\n+" + gxNew.replace('3, "0",', '2, "0",') + "\n").length > 0],
    ["r31 face accepted", () => allowProblems([...REQUIRED, ...R31_FACE]).length === 0],
    ["r31 cvar maxFPS/maxFPSBk default-only diff accepted", () => cvarRegistrationProblems("-" + fpsOld + "\n+" + fpsNew + "\n-" + fpBkOld + "\n+" + fpBkNew + "\n").length === 0],
    ["r31 combined three-default diff accepted", () => cvarRegistrationProblems("-" + gxOld + "\n+" + gxNew + "\n-" + fpsOld + "\n+" + fpsNew + "\n-" + fpBkOld + "\n+" + fpBkNew + "\n").length === 0],
    ["r31 cvar wrong maxFPS value rejected", () => cvarRegistrationProblems("-" + fpsOld + "\n+" + fpsNew.replace('"300"', '"240"') + "\n").length > 0],
    ["r31 cvar stray maxFPSBk option change rejected", () => cvarRegistrationProblems("-" + fpBkOld + "\n+" + fpBkNew.replace('1, "60",', '0, "60",') + "\n").length > 0],
    ["allow-list accepts the fix face", () => allowProblems(REQUIRED).length === 0],
  ];
  for (const [label, run] of cases) {
    let ok = false;
    try { ok = run() === true; } catch (error) { ok = false; }
    const negative = /missing|unguarded|stray|after deref|dropped|raw chain/.test(label);
    if (ok) pass("self-test " + label, negative ? "rejected as designed" : "accepted as designed");
    else fail("self-test " + label, negative ? "the predicate missed the broken copy" : "the predicate rejected the clean copy");
  }
}

function main() {
  const src = read(CORE);
  // red-first: prove the predicates bite before trusting their green
  selfTest(src);
  for (const [label, signature] of GUARDED) checkGuard(label, signature, src);
  checkUniformShape(src);
  checkLbvDegrade(src);
  checkNoRawChain(src);
  checkPrevFacialKeepRec(src);
  checkCoreZeroDiff();
  checkCvarDefaultChange();
  checkRenderZeroDiff();
  checkAllowList();
  if (failures.length) {
    console.log("\nRESULT: FAIL (" + failures.length + ")");
    for (const line of failures) console.log("  - " + line);
    process.exit(1);
  }
  console.log("\nRESULT: PASS");
}

main();
