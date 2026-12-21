#!/usr/bin/env node
// r30 contract gate: vsync defaults off (CVar + all CGxFormat seeds), explicit gxVSync=1 preserved, runtime toggle and allow-face.
import { execFileSync, spawnSync } from "node:child_process";
import { existsSync, readFileSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), "../../../..");
const BASE = "49348469";
const TASK = "docs/teamflow/20261221-r30-vsync-default-off/";
const GATE = TASK + "scripts/check-r30-contract.mjs";
const CVAR = "WoW/Source/ConsoleDevice/ConsoleDevice_CVar.cpp";
const DETECT = "WoW/Source/ConsoleDevice/ConsoleDetect.cpp";
const DEVICE = "WoW/Source/ConsoleDevice/ConsoleDevice.cpp";
const TEST = "Tools/__tests__/r30_vsync_default_off.test.mjs";
const R24_TEST = "Tools/__tests__/r24_body_shape_contract.test.mjs";
const R23_GATE = "docs/teamflow/20261221-r23-hd-sky-fogfast-rework/scripts/check-r23-contract.mjs";
const R26_GATE = "docs/teamflow/20261221-r26-hairtex-nullguard/scripts/check-r26-contract.mjs";
const R29_GATE = "docs/teamflow/20261221-r29-r28-terrain-missing-fix/scripts/check-r29-contract.mjs";
const MEMORY = "docs/teamflow/memory.md";
const R30_FACE = [CVAR, DETECT, DEVICE, TEST];
const R31_TEST = "Tools/__tests__/r31_maxfps_defaults.test.mjs";
const R31_TASK = "docs/teamflow/20261221-r31-maxfps-defaults-300-60/";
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
const ALLOW_EXACT = new Set([...R30_FACE, MEMORY, R24_TEST, R23_GATE, R26_GATE, R29_GATE, R31_TEST, ...R32_FACE]);
const ALLOW_PREFIX = [TASK, R31_TASK, "docs/teamflow/20261221-r32-display-device-fallback/"];
const REQUIRED = [...R30_FACE, MEMORY, GATE, R24_TEST, R23_GATE, R26_GATE, R29_GATE];
const CLEAN_FACE = [...REQUIRED];
const SELF_TEST = process.argv.includes("--self-test");
const failures = [];
let passed = 0;
const pass = (label, detail) => { passed++; console.log("[r30] " + label + " ..... PASS" + (detail ? " (" + detail + ")" : "")); };
const fail = (label, detail) => { failures.push(label + ": " + detail); console.log("[r30] " + label + " ..... FAIL (" + detail + ")"); };
const read = (rel) => readFileSync(join(ROOT, rel), "utf8").replace(/\r\n/g, "\n");
const git = (...args) => execFileSync("git", args, { cwd: ROOT, encoding: "utf8", maxBuffer: 1 << 28 });

function blockOf(text, signature) {
  const start = text.indexOf(signature);
  if (start < 0) return "";
  const open = text.indexOf("{", start);
  if (open < 0) return "";
  let depth = 0;
  for (let i = open; i < text.length; i++) {
    if (text[i] === "{") depth++;
    else if (text[i] === "}" && --depth === 0) return text.slice(start, i + 1);
  }
  return "";
}

function splitArgs(text) {
  const args = [];
  let depth = 0;
  let quote = null;
  let cur = "";
  for (const ch of text) {
    if (quote) { cur += ch; if (ch === quote) quote = null; continue; }
    if (ch === "\"" || ch === "'") { quote = ch; cur += ch; continue; }
    if (ch === "(" || ch === "{" || ch === "[") depth++;
    else if (ch === ")" || ch === "}" || ch === "]") depth--;
    if (ch === "," && depth === 0) { args.push(cur.trim()); cur = ""; continue; }
    cur += ch;
  }
  if (cur.trim()) args.push(cur.trim());
  return args;
}

function sFormats(detect) {
  const marker = "static CGxFormat s_formats[] = {";
  const start = detect.indexOf(marker);
  if (start < 0) return [];
  const block = blockOf(detect.slice(start), marker);
  return [...block.matchAll(/CGxFormat\s*\(([^()]*)\)/g)].map((hit) => splitArgs(hit[1]));
}

function namedFormat(device, name) {
  const hit = device.match(new RegExp("\\bCGxFormat\\s+" + name + "\\s*\\(([^;]*?)\\)\\s*;"));
  return hit ? splitArgs(hit[1]) : [];
}

function checkSource(src) {
  const errors = [];
  const { cvar, detect, device } = src;
  const registration = 's_cvGxVSync = CVar::Register("gxVSync", "vsync on or off", 3, "0", CVGxVSyncCallback, CATEGORY_GRAPHICS, false, nullptr, false);';
  if (!cvar.includes(registration)) errors.push("gxVSync registration no longer defaults to 0 with the unchanged options");
  if ((cvar.match(/"gxVSync"/g) || []).length !== 1) errors.push("gxVSync must be registered exactly once");
  const callback = blockOf(cvar, "static bool CVGxVSyncCallback(");
  if (!callback.includes("s_requestedFormat.m_vsync = SStrToInt(value);") || !callback.includes("return true;")) errors.push("runtime CVGxVSyncCallback toggle is missing");
  const setter = blockOf(cvar, "bool SetGxCVars(const CGxFormat& format)");
  if (!setter.includes("SStrPrintf(value, sizeof(value), \"%d\", format.m_vsync);") || !setter.includes("s_cvGxVSync->Set(value, true, false, false, true);")) errors.push("SetGxCVars no longer mirrors format.m_vsync into the CVar");
  const update = blockOf(cvar, "bool UpdateGxCVars()");
  if (!update.includes("s_cvGxVSync->Update();")) errors.push("UpdateGxCVars no longer updates gxVSync");
  const formats = sFormats(detect);
  if (formats.length !== 7) errors.push("s_formats entry count is " + formats.length + ", expected 7");
  formats.forEach((args, index) => {
    if (args.length !== 11 || args[5].trim() !== "0") errors.push("s_formats[" + index + "] does not seed vsync 0");
  });
  for (const name of ["s_desktopFormat", "s_fallbackFormat"]) {
    const args = namedFormat(device, name);
    if (args.length !== 11 || args[5].trim() !== "0") errors.push(name + " does not seed vsync 0");
  }
  const reset = blockOf(device, "if (s_hwDetect || s_hwChanged) {");
  const lookup = "CVar* vsyncVar = CVar::Lookup(\"gxVSync\");";
  const preserve = "s_requestedFormat.m_vsync = vsyncVar && vsyncVar->m_intValue != 0;";
  const lookupAt = reset.indexOf(lookup);
  const preserveAt = reset.indexOf(preserve);
  const setAt = reset.indexOf("SetGxCVars(s_requestedFormat);");
  if (!reset.includes("s_requestedFormat = *s_defaults.m_format;")) errors.push("hwDetect/hwChanged defaults reset is missing");
  if (lookupAt < 0) errors.push("hwDetect/hwChanged reset no longer reads the existing gxVSync CVar");
  if (preserveAt < 0) errors.push("hwDetect/hwChanged reset drops explicit gxVSync=1");
  else if (lookupAt < 0 || lookupAt > preserveAt) errors.push("explicit gxVSync lookup must precede the preserve assignment");
  else if (setAt < 0 || preserveAt > setAt) errors.push("explicit gxVSync preservation must run before SetGxCVars");
  if (/m_vsync\s*=\s*1\b/.test(cvar + detect + device)) errors.push("startup source still force-assigns m_vsync = 1");
  return errors;
}

function changedPaths() {
  const tracked = git("diff", "--name-only", BASE).split(/\r?\n/).filter(Boolean);
  const untracked = git("ls-files", "--others", "--exclude-standard").split(/\r?\n/).filter(Boolean);
  return [...new Set([...tracked, ...untracked])].sort();
}

function allowProblems(paths) {
  const problems = [];
  const outside = paths.filter((rel) => !(ALLOW_EXACT.has(rel) || ALLOW_PREFIX.some((pre) => rel.startsWith(pre))));
  if (outside.length) problems.push("paths outside the r30 face: " + outside.join(", "));
  const missing = REQUIRED.filter((rel) => !paths.includes(rel));
  if (missing.length) problems.push("required changed paths missing: " + missing.join(", "));
  return problems;
}

function run(label, fn) {
  let problems;
  try { problems = fn(); } catch (error) { problems = ["threw: " + (error && error.message ? error.message : String(error))]; }
  if (problems.length) fail(label, problems.join("; "));
  else pass(label, "ok");
}

function loadTree() {
  return { cvar: read(CVAR), detect: read(DETECT), device: read(DEVICE) };
}

function runNodeTest(rel) {
  const out = spawnSync(process.execPath, ["--test", rel], { cwd: ROOT, encoding: "utf8", timeout: 180000, windowsHide: true, maxBuffer: 1 << 28 });
  const text = String(out.stdout || "") + String(out.stderr || "");
  const count = (tag) => { const hit = text.match(new RegExp("^# " + tag + " (\\d+)$", "m")); return hit ? Number(hit[1]) : -1; };
  const failedNames = [...text.matchAll(/^not ok \d+ - (.+)$/gm)].map((hit) => hit[1].trim());
  return { status: out.status, pass: count("pass"), fail: count("fail"), failedNames, text };
}

function formal() {
  for (const rel of [CVAR, DETECT, DEVICE, TEST, R24_TEST, R23_GATE, R26_GATE, R29_GATE, MEMORY]) {
    if (!existsSync(join(ROOT, rel))) fail("required file exists", rel);
  }
  const src = loadTree();
  run("defaults off + explicit gxVSync preserved + runtime toggle", () => checkSource(src));
  run("changed paths fit the r30 allow-face", () => allowProblems(changedPaths()));
  const nt = runNodeTest(TEST);
  if (nt.status === 0 && nt.fail === 0 && nt.pass >= 4 && nt.failedNames.length === 0) {
    pass("r30 offline contract (node --test)", nt.pass + " pass / 0 fail");
  } else {
    fail("r30 offline contract (node --test)", "status=" + nt.status + " pass=" + nt.pass + " fail=" + nt.fail + " reds=[" + nt.failedNames.join(" | ") + "]");
  }
}

function selfTest() {
  const src = loadTree();
  const cases = [
    ["clean source bundle accepted", true, () => checkSource(src)],
    ["clean r30 change face accepted", true, () => allowProblems(CLEAN_FACE)],
    ["stray product file rejected", false, () => allowProblems([...CLEAN_FACE, "WoW/Source/WorldClient/World.cpp"])],
    ["required ConsoleDevice file omitted rejected", false, () => allowProblems(CLEAN_FACE.filter((p) => p !== CVAR))],
    ["CVar default reverted to 1 rejected", false, () => checkSource({ ...src, cvar: src.cvar.replace('"gxVSync", "vsync on or off", 3, "0"', '"gxVSync", "vsync on or off", 3, "1"') })],
    ["first s_format vsync reverted to 1 rejected", false, () => checkSource({ ...src, detect: src.detect.replace("60, 0, true, false, true, true, 0)", "60, 1, true, false, true, true, 0)") })],
    ["desktop format vsync reverted to 1 rejected", false, () => checkSource({ ...src, device: src.device.replace("60, 0, true, false, true, true, 0);", "60, 1, true, false, true, true, 0);") })],
    ["hwDetect preserve lines removed rejected", false, () => checkSource({ ...src, device: src.device.replace("        CVar* vsyncVar = CVar::Lookup(\"gxVSync\");\n        s_requestedFormat.m_vsync = vsyncVar && vsyncVar->m_intValue != 0;\n", "") })],
    ["runtime callback toggle removed rejected", false, () => checkSource({ ...src, cvar: src.cvar.replace("s_requestedFormat.m_vsync = SStrToInt(value);", "s_requestedFormat.m_vsync = 0;") })],
  ];
  for (const [label, wantClean, run] of cases) {
    let problems;
    try { problems = run(); } catch (error) { problems = ["threw: " + (error && error.message ? error.message : String(error))]; }
    const ok = wantClean ? problems.length === 0 : problems.length > 0;
    if (ok) pass("self-test " + label, wantClean ? "accepted as designed" : "rejected as designed");
    else fail("self-test " + label, wantClean ? "clean copy rejected: " + problems.join("; ") : "broken copy slipped through");
  }
}

if (SELF_TEST) selfTest();
else formal();
if (failures.length) {
  console.error("[r30] contract FAILED (" + failures.length + "): " + failures.join(" | "));
  process.exit(1);
}
console.log("[r30] contract PASSED (" + passed + " checks)");
