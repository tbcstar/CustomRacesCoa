#!/usr/bin/env node
// r29 contract gate: numeric ADT MVER token, boundary/order, r29 change face, r26/r27/r28 guards.
import { execFileSync } from "node:child_process";
import { readFileSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), "../../../..");
const BASE = "a2d19c79";
const TASK = "docs/teamflow/20261221-r29-r28-terrain-missing-fix/";
const GATE = TASK + "scripts/check-r29-contract.mjs";
const MAP_AREA = "WoW/Source/WorldClient/MapArea.cpp";
const TEST = "Tools/__tests__/r29_terrain_mver_contract.test.mjs";
const R27_GATE = "docs/teamflow/20261221-r27-mpq-read-nonfatal/scripts/check-r27-contract.mjs";
const R26_GATE = "docs/teamflow/20261221-r26-hairtex-nullguard/scripts/check-r26-contract.mjs";
const R24_TEST = "Tools/__tests__/r24_body_shape_contract.test.mjs";
const R23_GATE = "docs/teamflow/20261221-r23-hd-sky-fogfast-rework/scripts/check-r23-contract.mjs";
const MEMORY = "docs/teamflow/memory.md";
const PY_TEST = "Tools/coa/tests/test_sfile_read_nonfatal.py";

// r29 authorised face only: the single-line fix, the new source test/gate, lineage gate sync and memory.
const R30_FACE = [
  "WoW/Source/ConsoleDevice/ConsoleDevice.cpp",
  "WoW/Source/ConsoleDevice/ConsoleDevice_CVar.cpp",
  "WoW/Source/ConsoleDevice/ConsoleDetect.cpp",
  "Tools/__tests__/r30_vsync_default_off.test.mjs",
];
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
const ALLOW_EXACT = new Set([MAP_AREA, TEST, MEMORY, R27_GATE, R26_GATE, R24_TEST, R23_GATE, PY_TEST, ...R30_FACE, ...R31_FACE, ...R32_FACE]);
const ALLOW_PREFIX = [TASK, "docs/teamflow/20261221-r30-vsync-default-off/", "docs/teamflow/20261221-r31-maxfps-defaults-300-60/", "docs/teamflow/20261221-r32-display-device-fallback/"];
const REQUIRED = [MAP_AREA, TEST, GATE, MEMORY];
const CLEAN_FACE = [MAP_AREA, TEST, GATE, MEMORY, R27_GATE, R26_GATE, R24_TEST, R23_GATE, PY_TEST, ...R30_FACE, ...R31_FACE];

const SELF_TEST = process.argv.includes("--self-test");
const failures = [];
let passed = 0;
const pass = (label, detail) => { passed++; console.log("[r29] " + label + " ..... PASS" + (detail ? " (" + detail + ")" : "")); };
const fail = (label, detail) => { failures.push(label + ": " + detail); console.log("[r29] " + label + " ..... FAIL (" + detail + ")"); };
const read = (rel) => readFileSync(join(ROOT, rel), "utf8").replace(/\r\n/g, "\n");
const git = (...args) => execFileSync("git", args, { cwd: ROOT, encoding: "utf8", maxBuffer: 1 << 28 });

function blockOf(text, signature) {
  const start = text.indexOf(signature);
  if (start < 0) return null;
  const open = text.indexOf("{", start);
  if (open < 0) return null;
  let depth = 0;
  for (let i = open; i < text.length; i++) {
    if (text[i] === "{") depth++;
    else if (text[i] === "}") {
      depth--;
      if (depth === 0) return text.slice(start, i + 1);
    }
  }
  return null;
}

function loadTree() {
  return {
    mapAreaCpp: read(MAP_AREA),
    mapAreaH: read("WoW/Source/WorldClient/MapArea.h"),
    charComp: read("WoW/Common/ComponentCore/CharacterComponent.cpp"),
    sfileCore: read("Engine/Source/BlizzardCore/SFile2-Core.cpp"),
    gxH: read("Engine/Source/Gx/CGxDevice/CGxDevice.h"),
    gxCpp: read("Engine/Source/Gx/CGxDevice/CGxDevice.cpp"),
    r29Test: read(TEST),
  };
}

function checkMapArea(src) {
  const errors = [];
  const cpp = src.mapAreaCpp;
  if (/memcmp\s*\([^;\n]*m_token/.test(cpp)) errors.push("MapArea.cpp still runs a string memcmp on m_token");
  if (cpp.includes('memcmp(&version->m_token, "MVER", 4)')) errors.push("legacy r27 MVER memcmp is back");
  const body = blockOf(cpp, "void CMapArea::ProcessIffChunks()");
  if (!body) return errors.concat("ProcessIffChunks block not found");
  const tokenAt = body.indexOf("version->m_token != 0x4D564552u");
  if (tokenAt < 0) errors.push("ProcessIffChunks must compare the MVER token numerically: version->m_token != 0x4D564552u");
  const guard = "if (!version || version->m_token != 0x4D564552u || static_cast<int64_t>(this->m_fileSize) < need) {";
  if (!body.includes(guard)) errors.push("guard must keep !version -> numeric MVER -> m_fileSize < need");
  const headerAt = body.indexOf("this->m_header = reinterpret_cast<SMAreaHeader*>");
  const chunkAt = body.indexOf("this->m_chunkInfo = reinterpret_cast<SMChunkInfo*>");
  if (headerAt < 0 || chunkAt < 0) errors.push("m_header / m_chunkInfo assignment missing");
  else if (tokenAt < 0 || tokenAt > headerAt || tokenAt > chunkAt) errors.push("numeric MVER check must precede m_header / m_chunkInfo assignment");
  if (!body.includes("sizeof(SMAreaHeader)")) errors.push("need must keep sizeof(SMAreaHeader)");
  const guardAt = body.indexOf(guard);
  if (guardAt >= 0) {
    const retAt = body.indexOf("return;", guardAt);
    const failBody = retAt > guardAt ? body.slice(guardAt, retAt + "return;".length) : "";
    for (const line of ["this->m_header = nullptr;", "this->m_chunkInfo = nullptr;", "this->m_doodadDefCount = 0;", "this->m_mapObjDefCount = 0;"]) {
      if (!failBody.includes(line)) errors.push("empty-tile branch must keep " + line);
    }
  }
  const sets = (cpp.match(/m_loadFailed = 1;/g) || []).length;
  if (sets !== 1) errors.push("m_loadFailed must be set in exactly one place, found " + sets);
  const load = blockOf(cpp, "void CMapArea::Load(const char* fileName)");
  if (!load || !load.includes("m_loadFailed = 1;")) errors.push("m_loadFailed = 1 must stay in CMapArea::Load");
  if (!src.mapAreaH.includes("/* 008C */ int32_t m_loadFailed;")) errors.push("MapArea.h must keep the /* 008C */ m_loadFailed slot");
  const emptyGuard = "if (!this->m_chunkInfo || !this->m_fileBuffer) {";
  const prepare = blockOf(cpp, "CMapChunk* CMapArea::PrepareChunk(");
  const pAt = prepare ? prepare.indexOf(emptyGuard) : -1;
  if (pAt < 0 || pAt > prepare.indexOf("this->m_chunkInfo[index]")) errors.push("PrepareChunk must null-guard before m_chunkInfo[index]");
  const update = blockOf(cpp, "void CMapArea::Update(int32_t addToScene, CiRect* chunkRect)");
  const uAt = update ? update.indexOf(emptyGuard) : -1;
  if (uAt < 0 || uAt > update.indexOf("this->PrepareChunk(")) errors.push("Update must null-guard before PrepareChunk");
  return errors;
}

function checkGuards(src) {
  const errors = [];
  const comp = src.charComp;
  if ((comp.match(/if \(!rec\) \{/g) || []).length < 3) errors.push("r26 CharacterComponent !rec guards missing");
  if ((comp.match(/DebugLog\("\*\*\*\* CharSections hole:/g) || []).length < 3) errors.push("r26 CharSections hole log missing");
  if (!comp.includes("if (keepRec && ComponentFlagsMatch(keepRec->m_flags, selection)) {")) errors.push("r26 keepRec guard missing");
  const core = src.sfileCore;
  if (!core.includes("g_sfileReadFailedHook(file->m_name, Blizzard::Debug::ErrorStackAsText(stack));")) errors.push("r27 read-failure log hook missing");
  const fn = blockOf(core, "int32_t STORMAPI SFileReadFile(");
  if (!fn) errors.push("r27 SFileReadFile block missing");
  else {
    const start = fn.indexOf("if (Blizzard::Mopaq::SFileReadFile(file->m_file, buffer, count, &read)) {");
    const end = fn.indexOf("SErrSetLastError(38);", start);
    if (start < 0 || end <= start) errors.push("r27 compressed/PAQ read-failure branch missing");
    else if (fn.slice(start, end).includes("SErrDisplayAppFatal")) errors.push("r27 read failure is fatal again");
  }
  const gxH = src.gxH;
  const gxCpp = src.gxCpp;
  if ((gxH.match(/static __declspec\(noinline\) void Log\(const char\* format, (?:\.\.\.|va_list args)\);/g) || []).length !== 2) errors.push("r28 both CGxDevice::Log declarations must stay noinline");
  if ((gxCpp.match(/^__declspec\(noinline\) void CGxDevice::Log\(const char\* format, (?:va_list args|\.\.\.)\) \{/gm) || []).length !== 2) errors.push("r28 both CGxDevice::Log definitions must stay noinline");
  return errors;
}

function checkSourceTest(testText) {
  const errors = [];
  if (!testText.includes("5245564d0400000012000000")) errors.push("r29 test must embed the real ADT MVER header bytes (REVM, size 4, version 18)");
  if (!testText.includes("0x4D564552")) errors.push("r29 test must pin the numeric MVER token 0x4D564552");
  if (!/memcmp/i.test(testText) || !testText.includes('"MVER"')) errors.push("r29 test must keep the legacy memcmp MVER counterexample");
  for (const name of [
    "r29: real ADT MVER header bytes are accepted by numeric token",
    "r29: rejected header leaves CMapArea empty (zero buffer / truncated file)",
    "r29: source keeps numeric MVER check before m_chunkInfo and keeps r26/r27/r28 guards",
  ]) {
    if (!testText.includes(name)) errors.push("r29 regression test missing: " + name);
  }
  for (const literal of ["460992", "83", "148"]) {
    if (!testText.includes(literal)) errors.push("r29 regression test must cover " + literal);
  }
  return errors;
}

function allowProblems(changed) {
  const problems = [];
  const offenders = changed.filter((rel) => !(ALLOW_EXACT.has(rel) || ALLOW_PREFIX.some((pre) => rel.startsWith(pre))));
  if (offenders.length) problems.push("outside the r29 face: " + offenders.join(", "));
  const missing = REQUIRED.filter((rel) => !changed.includes(rel));
  if (missing.length) problems.push("changed set omits required r29 files: " + missing.join(", "));
  return problems;
}

function changedPaths() {
  const tracked = git("diff", "--name-only", BASE).split(/\r?\n/).filter(Boolean);
  const untracked = git("ls-files", "--others", "--exclude-standard").split(/\r?\n/).filter(Boolean);
  return [...new Set([...tracked, ...untracked])].sort();
}

function mutateBlock(cpp, signature, transform) {
  const body = blockOf(cpp, signature);
  return body ? cpp.replace(body, transform(body)) : cpp;
}

function moveTokenAfterChunkAssignment(cpp) {
  const lines = cpp.split("\n");
  const ci = lines.findIndex((l) => l.includes("this->m_chunkInfo = reinterpret_cast<SMChunkInfo*>"));
  const gi = lines.findIndex((l) => l.includes("version->m_token != 0x4D564552u"));
  if (ci < 0 || gi < 0) return cpp;
  lines[gi] = lines[gi].replace("version->m_token != 0x4D564552u || ", "");
  lines.splice(ci + 1, 0, "    if (version->m_token != 0x4D564552u) { return; }");
  return lines.join("\n");
}

// Self-test: every predicate gets a clean copy (must accept) and a broken copy (must reject).
function selfTest(src) {
  const clean = [...checkMapArea(src), ...checkGuards(src), ...checkSourceTest(src.r29Test), ...allowProblems(CLEAN_FACE)];
  const cases = [
    ["clean source bundle accepted", true, () => clean],
    ["clean r29 change face accepted", true, () => allowProblems(CLEAN_FACE)],
    ["legacy memcmp token rejected", false, () => checkMapArea({ ...src, mapAreaCpp: src.mapAreaCpp.replace("version->m_token != 0x4D564552u", 'memcmp(&version->m_token, "MVER", 4) != 0') })],
    ["numeric check after m_chunkInfo assignment rejected", false, () => checkMapArea({ ...src, mapAreaCpp: moveTokenAfterChunkAssignment(src.mapAreaCpp) })],
    ["missing !version guard rejected", false, () => checkMapArea({ ...src, mapAreaCpp: src.mapAreaCpp.replace("if (!version || version->m_token != 0x4D564552u ||", "if (version->m_token != 0x4D564552u ||") })],
    ["missing fileSize boundary rejected", false, () => checkMapArea({ ...src, mapAreaCpp: src.mapAreaCpp.replace(" || static_cast<int64_t>(this->m_fileSize) < need", "") })],
    ["failure branch not clearing chunkInfo rejected", false, () => checkMapArea({ ...src, mapAreaCpp: mutateBlock(src.mapAreaCpp, "void CMapArea::ProcessIffChunks()", (b) => b.replace("        this->m_chunkInfo = nullptr;\n        this->m_doodadDefCount = 0;", "        this->m_doodadDefCount = 0;")) })],
    ["second m_loadFailed writer rejected", false, () => checkMapArea({ ...src, mapAreaCpp: src.mapAreaCpp + "\nvoid probe_second_writer() { m_loadFailed = 1; }\n" })],
    ["PrepareChunk guard removed rejected", false, () => checkMapArea({ ...src, mapAreaCpp: mutateBlock(src.mapAreaCpp, "CMapChunk* CMapArea::PrepareChunk(", (b) => b.replace("if (!this->m_chunkInfo || !this->m_fileBuffer) {", "if (true) {")) })],
    ["Update guard removed rejected", false, () => checkMapArea({ ...src, mapAreaCpp: mutateBlock(src.mapAreaCpp, "void CMapArea::Update(int32_t addToScene, CiRect* chunkRect)", (b) => b.replace("if (!this->m_chunkInfo || !this->m_fileBuffer) {", "if (true) {")) })],
    ["stray change rejected", false, () => allowProblems([...CLEAN_FACE, "WoW/Source/WorldClient/HD/HdFog.cpp"])],
    ["required MapArea.cpp omitted rejected", false, () => allowProblems(CLEAN_FACE.filter((p) => p !== MAP_AREA))],
    ["r26 guard removed rejected", false, () => checkGuards({ ...src, charComp: src.charComp.replace(/if \(!rec\) \{/g, "if (true) {") })],
    ["r27 fatal read path rejected", false, () => checkGuards({ ...src, sfileCore: src.sfileCore.replace("g_sfileReadFailedHook(file->m_name, Blizzard::Debug::ErrorStackAsText(stack));", 'SErrDisplayAppFatal("x");') })],
    ["r28 noinline removed rejected", false, () => checkGuards({ ...src, gxH: src.gxH.replace(/__declspec\(noinline\)/, "") })],
    ["fixture byte order damaged rejected", false, () => checkSourceTest(src.r29Test.replace("5245564d0400000012000000", "4d5645520400000012000000"))],
    ["missing regression test name rejected", false, () => checkSourceTest(src.r29Test.replace("r29: real ADT MVER header bytes are accepted by numeric token", "r29: renamed"))],
  ];
  for (const [label, wantClean, run] of cases) {
    let problems;
    try { problems = run(); } catch (error) { problems = ["threw: " + (error && error.message ? error.message : String(error))]; }
    const ok = wantClean ? problems.length === 0 : problems.length > 0;
    if (ok) pass("self-test " + label, wantClean ? "accepted as designed" : "rejected as designed");
    else fail("self-test " + label, wantClean ? "clean copy rejected: " + problems.join("; ") : "broken copy slipped through");
  }
}

function run(label, fn) {
  let problems;
  try { problems = fn(); } catch (error) { problems = ["threw: " + (error && error.message ? error.message : String(error))]; }
  if (problems.length) fail(label, problems.join("; "));
  else pass(label, "ok");
}

function formal() {
  const src = loadTree();
  run("numeric MVER / boundary / order", () => checkMapArea(src));
  run("r26/r27/r28 guards", () => checkGuards(src));
  run("r29 real-byte regression content", () => checkSourceTest(src.r29Test));
  run("r29 change allow-list", () => allowProblems(changedPaths()));
}

if (SELF_TEST) {
  selfTest(loadTree());
} else {
  formal();
}
if (failures.length) {
  console.error("[r29] contract FAILED (" + failures.length + "): " + failures.join(" | "));
  process.exit(1);
}
console.log("[r29] contract PASSED (" + passed + " checks)");
