#!/usr/bin/env node
// r31 contract gate: maxFPS default 300 / maxFPSBk default 60, callbacks + Gx cap chain, r30 gxVSync off intact, allow-face.
import { execFileSync, spawnSync } from "node:child_process";
import { existsSync, readFileSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), "../../../..");
const BASE = "943e84f9";
const TASK = "docs/teamflow/20261221-r31-maxfps-defaults-300-60/";
const GATE = TASK + "scripts/check-r31-contract.mjs";
const CVAR = "WoW/Source/ConsoleDevice/ConsoleDevice_CVar.cpp";
const GX = "Engine/Source/Gx/Gx.cpp";
const GXDEV = "Engine/Source/Gx/CGxDevice/CGxDevice.cpp";
const TEST = "Tools/__tests__/r31_maxfps_defaults.test.mjs";
const R30_TEST = "Tools/__tests__/r30_vsync_default_off.test.mjs";
const R24_TEST = "Tools/__tests__/r24_body_shape_contract.test.mjs";
const R23_GATE = "docs/teamflow/20261221-r23-hd-sky-fogfast-rework/scripts/check-r23-contract.mjs";
const R26_GATE = "docs/teamflow/20261221-r26-hairtex-nullguard/scripts/check-r26-contract.mjs";
const R29_GATE = "docs/teamflow/20261221-r29-r28-terrain-missing-fix/scripts/check-r29-contract.mjs";
const R30_GATE = "docs/teamflow/20261221-r30-vsync-default-off/scripts/check-r30-contract.mjs";
const MEMORY = "docs/teamflow/memory.md";
const FP_FACE = [CVAR, TEST];
const COMPAT_FACE = [R24_TEST, R23_GATE, R26_GATE, R29_GATE, R30_GATE, MEMORY];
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
const ALLOW_EXACT = new Set([...FP_FACE, ...COMPAT_FACE, GATE, ...R32_FACE]);
const ALLOW_PREFIX = [TASK, "docs/teamflow/20261221-r32-display-device-fallback/"];
const REQUIRED = [...FP_FACE, ...COMPAT_FACE, GATE];
const CLEAN_FACE = [...REQUIRED];
const SELF_TEST = process.argv.includes("--self-test");
const failures = [];
let passed = 0;
const pass = (label, detail) => { passed++; console.log("[r31] " + label + " ..... PASS" + (detail ? " (" + detail + ")" : "")); };
const fail = (label, detail) => { failures.push(label + ": " + detail); console.log("[r31] " + label + " ..... FAIL (" + detail + ")"); };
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

const FPS_REGISTRATION = 's_cvMaxFPS = CVar::Register("maxFPS", "Set FPS limit", 1, "300", CVGxMaxFPSCallback, CATEGORY_GRAPHICS, false, nullptr, false);';
const FPS_BK_REGISTRATION = 's_cvMaxFPSBk = CVar::Register("maxFPSBk", "Set background FPS limit", 1, "60", CVGxMaxFPSBkCallback, CATEGORY_GRAPHICS, false, nullptr, false);';
const VSYNC_REGISTRATION = 's_cvGxVSync = CVar::Register("gxVSync", "vsync on or off", 3, "0", CVGxVSyncCallback, CATEGORY_GRAPHICS, false, nullptr, false);';

function checkSource(src) {
  const errors = [];
  const { cvar, gx, gxdev } = src;
  if (!cvar.includes(FPS_REGISTRATION)) errors.push("maxFPS registration no longer defaults to 300 with unchanged options");
  if ((cvar.match(/"maxFPS"/g) || []).length !== 1) errors.push("maxFPS must be registered exactly once");
  if (cvar.includes('"maxFPS", "Set FPS limit", 1, "200"')) errors.push("old maxFPS default 200 still present");
  if (!cvar.includes(FPS_BK_REGISTRATION)) errors.push("maxFPSBk registration no longer defaults to 60 with unchanged options");
  if ((cvar.match(/"maxFPSBk"/g) || []).length !== 1) errors.push("maxFPSBk must be registered exactly once");
  if (cvar.includes('"maxFPSBk", "Set background FPS limit", 1, "30"')) errors.push("old maxFPSBk default 30 still present");
  if (!cvar.includes(VSYNC_REGISTRATION)) errors.push("r30 gxVSync registration no longer defaults to 0");
  if ((cvar.match(/"gxVSync"/g) || []).length !== 1) errors.push("gxVSync must be registered exactly once");
  const fg = blockOf(cvar, "static bool CVGxMaxFPSCallback(");
  for (const needle of ["uint32_t maxFPS = SStrToInt(value);", "if (maxFPS - 1 <= 6) {", "maxFPS = 8;", "GxSetMaxFPS(maxFPS);", "return true;"]) {
    if (!fg.includes(needle)) errors.push("CVGxMaxFPSCallback lost: " + needle);
  }
  const bg = blockOf(cvar, "static bool CVGxMaxFPSBkCallback(");
  for (const needle of ["uint32_t maxFPSBk = SStrToInt(value);", "if (maxFPSBk - 1 <= 6) {", "maxFPSBk = 8;", "GxSetMaxFPSBk(maxFPSBk);", "return true;"]) {
    if (!bg.includes(needle)) errors.push("CVGxMaxFPSBkCallback lost: " + needle);
  }
  const setter = blockOf(cvar, "bool SetGxCVars(const CGxFormat& format)");
  if (!setter) errors.push("SetGxCVars body missing");
  else if (/maxFPS/.test(setter)) errors.push("SetGxCVars must not overwrite maxFPS/maxFPSBk");
  if (!/void GxSetMaxFPS\(uint32_t maxFPS\) \{\s*s_maxFPS = maxFPS;\s*\}/.test(gx)) errors.push("GxSetMaxFPS setter chain changed");
  if (!/uint32_t GxGetMaxFPS\(\) \{\s*return s_maxFPS;\s*\}/.test(gx)) errors.push("GxGetMaxFPS getter chain changed");
  if (!/void GxSetMaxFPSBk\(uint32_t maxFPSBk\) \{\s*s_maxFPSBk = maxFPSBk;\s*\}/.test(gx)) errors.push("GxSetMaxFPSBk setter chain changed");
  if (!/uint32_t GxGetMaxFPSBk\(\) \{\s*return s_maxFPSBk;\s*\}/.test(gx)) errors.push("GxGetMaxFPSBk getter chain changed");
  const wait = blockOf(gxdev, "void CGxDevice::WaitForFPSCap()");
  for (const needle of ["uint32_t maxFps = GxGetMaxFPS() ? GxGetMaxFPS() : 0xFFFFFFFF;", "uint32_t maxFpsBk = GxGetMaxFPSBk() ? GxGetMaxFPSBk() : 0xFFFFFFFF;", "if (!this->m_windowFocus && maxFps >= maxFpsBk) {", "if (maxFps <= 8) {", "uint32_t frameMs = 1000 / maxFps;"]) {
    if (!wait.includes(needle)) errors.push("WaitForFPSCap lost: " + needle);
  }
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
  if (outside.length) problems.push("paths outside the r31 face: " + outside.join(", "));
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
  return { cvar: read(CVAR), gx: read(GX), gxdev: read(GXDEV) };
}

function runNodeTest(rel, extra = []) {
  const out = spawnSync(process.execPath, ["--test", rel, ...extra], { cwd: ROOT, encoding: "utf8", timeout: 180000, windowsHide: true, maxBuffer: 1 << 28 });
  const text = String(out.stdout || "") + String(out.stderr || "");
  const count = (tag) => { const hit = text.match(new RegExp("^# " + tag + " (\\d+)$", "m")); return hit ? Number(hit[1]) : -1; };
  const failedNames = [...text.matchAll(/^not ok \d+ - (.+)$/gm)].map((hit) => hit[1].trim());
  return { status: out.status, pass: count("pass"), fail: count("fail"), failedNames, text };
}

function formal() {
  for (const rel of [CVAR, GX, GXDEV, TEST, R30_TEST, R24_TEST, R23_GATE, R26_GATE, R29_GATE, R30_GATE, MEMORY]) {
    if (!existsSync(join(ROOT, rel))) fail("required file exists", rel);
  }
  const src = loadTree();
  run("maxFPS 300 / maxFPSBk 60 defaults + callbacks + Gx cap chain + r30 intact", () => checkSource(src));
  run("changed paths fit the r31 allow-face", () => allowProblems(changedPaths()));
  for (const [label, rel, minimum] of [["r31 offline contract", TEST, 5], ["r30 vsync-off regression", R30_TEST, 4]]) {
    const nt = runNodeTest(rel);
    if (nt.status === 0 && nt.fail === 0 && nt.pass >= minimum && nt.failedNames.length === 0) {
      pass(label + " (node --test)", nt.pass + " pass / 0 fail");
    } else {
      fail(label + " (node --test)", "status=" + nt.status + " pass=" + nt.pass + " fail=" + nt.fail + " reds=[" + nt.failedNames.join(" | ") + "]");
    }
  }
}

function selfTest() {
  const src = loadTree();
  const cases = [
    ["clean source bundle accepted", true, () => checkSource(src)],
    ["clean r31 change face accepted", true, () => allowProblems(CLEAN_FACE)],
    ["stray product file rejected", false, () => allowProblems([...CLEAN_FACE, "WoW/Source/WorldClient/World.cpp"])],
    ["required ConsoleDevice_CVar omitted rejected", false, () => allowProblems(CLEAN_FACE.filter((p) => p !== CVAR))],
    ["maxFPS reverted to 200 rejected", false, () => checkSource({ ...src, cvar: src.cvar.replace(FPS_REGISTRATION, FPS_REGISTRATION.replace('1, "300"', '1, "200"')) })],
    ["maxFPSBk reverted to 30 rejected", false, () => checkSource({ ...src, cvar: src.cvar.replace(FPS_BK_REGISTRATION, FPS_BK_REGISTRATION.replace('1, "60"', '1, "30"')) })],
    ["maxFPS option changed rejected", false, () => checkSource({ ...src, cvar: src.cvar.replace(FPS_REGISTRATION, FPS_REGISTRATION.replace('"Set FPS limit", 1, "300"', '"Set FPS limit", 0, "300"')) })],
    ["duplicate maxFPS registration rejected", false, () => checkSource({ ...src, cvar: src.cvar.replace(FPS_REGISTRATION, FPS_REGISTRATION + "\n    " + FPS_REGISTRATION) })],
    ["gxVSync reverted to 1 rejected (r30 regression)", false, () => checkSource({ ...src, cvar: src.cvar.replace(VSYNC_REGISTRATION, VSYNC_REGISTRATION.replace('3, "0"', '3, "1"')) })],
    ["maxFPS callback setter removed rejected", false, () => checkSource({ ...src, cvar: src.cvar.replace("GxSetMaxFPS(maxFPS);", "GxSetMaxFPS(0);") })],
    ["maxFPSBk callback clamp removed rejected", false, () => checkSource({ ...src, cvar: src.cvar.replace("if (maxFPSBk - 1 <= 6) {", "if (false) {") })],
    ["WaitForFPSCap background branch removed rejected", false, () => checkSource({ ...src, gxdev: src.gxdev.replace("if (!this->m_windowFocus && maxFps >= maxFpsBk) {", "if (false) {") })],
    ["SetGxCVars overwriting maxFPS rejected", false, () => checkSource({ ...src, cvar: src.cvar.replace("bool SetGxCVars(const CGxFormat& format) {", "bool SetGxCVars(const CGxFormat& format) {\n    maxFPS = 0;") })],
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
  console.error("[r31] contract FAILED (" + failures.length + "): " + failures.join(" | "));
  process.exit(1);
}
console.log("[r31] contract PASSED (" + passed + " checks)");
