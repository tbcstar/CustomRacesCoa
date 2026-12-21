#!/usr/bin/env node
// r32 contract gate: display-device fallback pure policy + console wiring, scope allow-face and regression gates.
import { execFileSync, spawnSync } from "node:child_process";
import { existsSync, readFileSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), "../../../..");
const BASE = "b1624b4a";
const TASK = "docs/teamflow/20261221-r32-display-device-fallback/";
const GATE = TASK + "scripts/check-r32-contract.mjs";
const POLICY_H = "WoW/Source/ConsoleDevice/DisplayFallbackPolicy.h";
const POLICY_CPP = "WoW/Source/ConsoleDevice/DisplayFallbackPolicy.cpp";
const DETECT = "WoW/Source/ConsoleDevice/ConsoleDetect.cpp";
const GX_H = "Engine/Source/Gx/Gx.h";
const GX_CPP = "Engine/Source/Gx/Gx.cpp";
const TEST_CPP = "CoA/Tests/DisplayFallbackPolicyTest.cpp";
const TESTS_CMAKE = "CoA/Tests/CMakeLists.txt";
const TEST = "Tools/__tests__/r32_display_fallback_contract.test.mjs";
const R24_TEST = "Tools/__tests__/r24_body_shape_contract.test.mjs";
const CVAR = "WoW/Source/ConsoleDevice/ConsoleDevice_CVar.cpp";
const R26_GATE = "docs/teamflow/20261221-r26-hairtex-nullguard/scripts/check-r26-contract.mjs";
const R28_GATE = "docs/teamflow/20261221-r28-r27-login-av-regression/scripts/check-r28-contract.mjs";
const R29_GATE = "docs/teamflow/20261221-r29-r28-terrain-missing-fix/scripts/check-r29-contract.mjs";
const R30_GATE = "docs/teamflow/20261221-r30-vsync-default-off/scripts/check-r30-contract.mjs";
const R31_GATE = "docs/teamflow/20261221-r31-maxfps-defaults-300-60/scripts/check-r31-contract.mjs";
const COATEST = "out/build/x64-Release/bin/CoATests.exe";
// r32 authorised face: new pure module + its tests, GxLogFlush, console wiring, the gates updated for the face.
const R32_FACE = [
  POLICY_H, POLICY_CPP, DETECT, GX_H, GX_CPP, TEST_CPP, TESTS_CMAKE, TEST, R24_TEST,
  R26_GATE, R28_GATE, R29_GATE, R30_GATE, R31_GATE,
  "Tools/comment_budget.json", "docs/teamflow/memory.md",
];
const ALLOW_PREFIX = [TASK];
const REQUIRED = [POLICY_H, POLICY_CPP, DETECT, GX_H, GX_CPP, TEST_CPP, TESTS_CMAKE, TEST, GATE];
const SELF_TEST = process.argv.includes("--self-test");
const failures = [];
let passed = 0;
const pass = (label, detail) => { passed++; console.log("[r32] " + label + " ..... PASS" + (detail ? " (" + detail + ")" : "")); };
const fail = (label, detail) => { failures.push(label + ": " + detail); console.log("[r32] " + label + " ..... FAIL (" + detail + ")"); };
const read = (rel) => readFileSync(join(ROOT, rel), "utf8").replace(/\r\n/g, "\n");
const git = (...args) => execFileSync("git", args, { cwd: ROOT, encoding: "utf8", maxBuffer: 1 << 28 });

function changedPaths() {
  const tracked = git("diff", "--name-only", BASE).split(/\r?\n/).filter(Boolean);
  const untracked = git("ls-files", "--others", "--exclude-standard").split(/\r?\n/).filter(Boolean);
  return [...new Set([...tracked, ...untracked])].sort();
}

function allowProblems(paths) {
  const problems = [];
  const outside = paths.filter((rel) => !(R32_FACE.includes(rel) || ALLOW_PREFIX.some((pre) => rel.startsWith(pre))));
  if (outside.length) problems.push("paths outside the r32 face: " + outside.join(", "));
  const missing = REQUIRED.filter((rel) => !paths.includes(rel));
  if (missing.length) problems.push("required changed paths missing: " + missing.join(", "));
  return problems;
}

function checkSource(src) {
  const errors = [];
  const { policyCpp, detect, gx, gxHeader, cvar } = src;
  if (/#include[^\n]*(?:windows\.h|vulkan|Gx\.h|CGxDevice)/i.test(policyCpp)) errors.push("policy module pulls an OS/Gx header");
  if (!gxHeader.includes("void GxLogFlush();")) errors.push("Gx.h lost GxLogFlush declaration");
  if (!/void GxLogFlush\(\) \{\s*SLogFlushAll\(\);\s*\}/.test(gx)) errors.push("GxLogFlush no longer forwards SLogFlushAll");
  if ((detect.match(/ShowFatalMessageBox\(11,/g) || []).length !== 1) errors.push("ShowFatalMessageBox(11) must have exactly one call site");
  const fatalAt = detect.indexOf("if (decision.decision == DisplayPolicy_Fatal)");
  const boxAt = detect.indexOf("ShowFatalMessageBox(11,", fatalAt);
  const flushAt = detect.lastIndexOf("GxLogFlush();", boxAt);
  const logAt = detect.lastIndexOf("LogDisplayProbe(probe);", flushAt);
  const fallbackAt = detect.indexOf("DisplayPolicy_Fatal");
  if (fatalAt < 0 || boxAt < 0) errors.push("fatal box is not inside the Fatal branch");
  else if (logAt < fatalAt || flushAt < logAt) errors.push("fatal branch must log the probe then flush before the box");
  if (fallbackAt < 0 || detect.indexOf("DisplayFallbackDecide(in)") < 0) errors.push("policy decision call missing");
  const hookStart = detect.indexOf("static void VideoDbReadFailedHook(");
  const hookEnd = hookStart < 0 ? -1 : detect.indexOf("\n}", hookStart);
  const hook = hookStart >= 0 ? detect.slice(hookStart, hookEnd) : "";
  if (!hook.includes("s_prevReadFailedHook(name, archive);")) errors.push("r27 read-failure hook no longer forwards the previous hook");
  if (!/if \(s_prevReadFailedHook\) \{\s*s_prevReadFailedHook\(name, archive\);\s*\}/.test(hook)) errors.push("previous hook forward must be unconditional");
  for (const reg of [
    's_cvGxVSync = CVar::Register("gxVSync", "vsync on or off", 3, "0", CVGxVSyncCallback, CATEGORY_GRAPHICS, false, nullptr, false);',
    's_cvMaxFPS = CVar::Register("maxFPS", "Set FPS limit", 1, "300", CVGxMaxFPSCallback, CATEGORY_GRAPHICS, false, nullptr, false);',
    's_cvMaxFPSBk = CVar::Register("maxFPSBk", "Set background FPS limit", 1, "60", CVGxMaxFPSBkCallback, CATEGORY_GRAPHICS, false, nullptr, false);',
  ]) {
    if (!cvar.includes(reg)) errors.push("r30/r31 default reverted: " + reg.slice(0, 48));
  }
  return errors;
}

function loadTree() {
  return { policyCpp: read(POLICY_CPP), detect: read(DETECT), gx: read(GX_CPP), gxHeader: read(GX_H), cvar: read(CVAR) };
}

function run(label, fn) {
  let problems;
  try { problems = fn(); } catch (error) { problems = ["threw: " + (error && error.message ? error.message : String(error))]; }
  if (problems.length) fail(label, problems.join("; "));
  else pass(label, "ok");
}

function runNodeTest(rel, extra = []) {
  const out = spawnSync(process.execPath, ["--test", rel, ...extra], { cwd: ROOT, encoding: "utf8", timeout: 240000, windowsHide: true, maxBuffer: 1 << 28 });
  const text = String(out.stdout || "") + String(out.stderr || "");
  const count = (tag) => { const hit = text.match(new RegExp("^# " + tag + " (\\d+)$", "m")); return hit ? Number(hit[1]) : -1; };
  const failedNames = [...text.matchAll(/^not ok \d+ - (.+)$/gm)].map((hit) => hit[1].trim());
  return { status: out.status, pass: count("pass"), fail: count("fail"), failedNames, text };
}

function runNodeScript(rel, args = []) {
  const out = spawnSync(process.execPath, [rel, ...args], { cwd: ROOT, encoding: "utf8", timeout: 240000, windowsHide: true, maxBuffer: 1 << 28 });
  return { status: out.status, text: String(out.stdout || "") + String(out.stderr || "") };
}

function formal() {
  for (const rel of [...REQUIRED, R24_TEST, R26_GATE, R28_GATE, R29_GATE, R30_GATE, R31_GATE]) {
    if (!existsSync(join(ROOT, rel))) fail("required file exists", rel);
  }
  const src = loadTree();
  run("policy purity + fatal flush order + r27 forward + r30/r31 defaults", () => checkSource(src));
  run("changed paths fit the r32 allow-face", () => allowProblems(changedPaths()));
  run("git diff --check is clean", () => {
    try { git("diff", "--check"); return []; } catch (error) { return ["git diff --check reported whitespace errors: " + String(error.stdout || error.message).slice(0, 300)]; }
  });
  run("gitignore covers out/, logs/teamflow/ and *.log", () => {
    const errors = [];
    for (const probe of ["out/r32-probe/x", "logs/teamflow/r32-probe/x", "r32-probe.log"]) {
      const out = spawnSync("git", ["check-ignore", "-q", probe], { cwd: ROOT, windowsHide: true });
      if (out.status !== 0) errors.push(probe + " is not ignored");
    }
    return errors;
  });
  const nt = runNodeTest(TEST);
  if (nt.status === 0 && nt.fail === 0 && nt.pass >= 11 && nt.failedNames.length === 0) {
    pass("r32 offline contract (node --test)", nt.pass + " pass / 0 fail");
  } else {
    fail("r32 offline contract (node --test)", "status=" + nt.status + " pass=" + nt.pass + " fail=" + nt.fail + " reds=[" + nt.failedNames.join(" | ") + "]");
  }
  if (!existsSync(join(ROOT, COATEST))) {
    fail("r32 offline CoATests DisplayFallback", "missing binary " + COATEST);
  } else {
    const tests = spawnSync(COATEST, ["DisplayFallback"], { cwd: ROOT, encoding: "utf8", timeout: 120000, windowsHide: true, maxBuffer: 1 << 26 });
    const text = String(tests.stdout || "") + String(tests.stderr || "");
    const okCount = (text.match(/^ok\s+DisplayFallback_/gm) || []).length;
    if (tests.status === 0 && okCount === 9 && text.includes("9 tests, 0 failed checks")) {
      pass("r32 offline CoATests DisplayFallback", "9 tests / 0 failed");
    } else {
      fail("r32 offline CoATests DisplayFallback", "status=" + tests.status + " ok=" + okCount + " tail=" + text.slice(-200).replace(/\s+/g, " "));
    }
  }
  for (const [label, rel] of [["r26 gate", R26_GATE], ["r28 gate", R28_GATE], ["r29 gate", R29_GATE], ["r30 gate", R30_GATE], ["r31 gate", R31_GATE]]) {
    const res = runNodeScript(rel);
    if (res.status === 0) pass(label + " (node)", "exit 0");
    else fail(label + " (node)", "status=" + res.status + " tail=" + res.text.slice(-260).replace(/\s+/g, " "));
  }
  const budget = runNodeScript("Tools/comment_budget.mjs");
  if (budget.status === 0 && budget.text.includes("comment_budget: OK")) pass("comment budget", "OK");
  else fail("comment budget", "status=" + budget.status + " tail=" + budget.text.slice(-200).replace(/\s+/g, " "));
}

function selfTest() {
  const src = loadTree();
  const cases = [
    ["clean source bundle accepted", true, () => checkSource(src)],
    ["clean r32 change face accepted", true, () => allowProblems(REQUIRED)],
    ["stray product file rejected", false, () => allowProblems([...REQUIRED, "WoW/Source/WorldClient/World.cpp"])],
    ["required policy module omitted rejected", false, () => allowProblems(REQUIRED.filter((p) => p !== POLICY_CPP))],
    ["fatal flush moved after the box rejected", false, () => {
      const detect = src.detect.replace("LogDisplayProbe(probe);\n        GxLogFlush();\n        ShowFatalMessageBox(11,", "ShowFatalMessageBox(11,");
      return checkSource({ ...src, detect });
    }],
    ["removed r27 forward rejected", false, () => checkSource({ ...src, detect: src.detect.replace("s_prevReadFailedHook(name, archive);", "") })],
    ["gxVSync default reverted rejected", false, () => checkSource({ ...src, cvar: src.cvar.replace('3, "0", CVGxVSyncCallback', '3, "1", CVGxVSyncCallback') })],
    ["maxFPS default reverted rejected", false, () => checkSource({ ...src, cvar: src.cvar.replace('1, "300", CVGxMaxFPSCallback', '1, "200", CVGxMaxFPSCallback') })],
    ["policy module pulling windows.h rejected", false, () => checkSource({ ...src, policyCpp: "#include <windows.h>\n" + src.policyCpp })],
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
  console.error("[r32] contract FAILED (" + failures.length + "): " + failures.join(" | "));
  process.exit(1);
}
console.log("[r32] contract PASSED (" + passed + " checks)");
