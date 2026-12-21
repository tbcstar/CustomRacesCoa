#!/usr/bin/env node
// r25 gate: the r22 test is byte-pinned, so one red stays expected; this script proves that red is the r24 face,
// re-checks the anchor shape, the stray set, the r24 allowlist, cape zero-diff and the two offline probes.
import { execFileSync, spawnSync } from "node:child_process";
import { createHash } from "node:crypto";
import { existsSync, readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = join(HERE, "..", "..", "..", "..");
const R22_TEST = "Tools/__tests__/r22_sky_contract.test.mjs";
const R24_TEST = "Tools/__tests__/r24_body_shape_contract.test.mjs";
const R22_BASE = "e2572e40";
const R22_ERA = "aa446694"; // the r22 test was created during r22 dev, so its r22-era bytes live here
const R25_BASE = "aa446694";
const PY_PROBES = [
  "docs/teamflow/20261221-r25-r24-anchor-rework/scripts/q25_pivot_anchor_check.py",
  "docs/teamflow/20261221-r25-r24-anchor-rework/scripts/q25_stale_anchor_claims.py",
];
const HEADER_DEPS_GATE = "docs/teamflow/20261221-r25-r24-anchor-rework/scripts/check-r25-header-deps.mjs";
const FIX_FACE = [
  "Engine/Source/Model2/M2Model.cpp",
  "Engine/Source/Model2/M2Model.h",
  "Engine/Source/Retail/BodyShape.h",
];
// r27's map-load guards live under WorldClient but are not render; exempt exactly these four paths.
const R27_MAP_FACE = ["WoW/Source/WorldClient/Map.cpp", "WoW/Source/WorldClient/MapArea.cpp", "WoW/Source/WorldClient/MapArea.h", "WoW/Source/WorldClient/MapLowDetail.cpp"];
// r28 closure touches the shared log boundary and its HdSky call; exempt exactly these paths.
const R28_FACE = [
  "Engine/Source/Gx/CGxDevice/CGxDevice.cpp",
  "Engine/Source/Gx/CGxDevice/CGxDevice.h",
  "Engine/Source/Gx/CGxDeviceVulkan/CGxDeviceVulkan.cpp",
  "Engine/Source/Gx/CGxDeviceD3d9Ex/CGxDeviceD3d9Ex.cpp",
  "Engine/Source/Gx/CGxDeviceD3d/CGxDeviceD3d.cpp",
  "WoW/Source/WorldClient/HD/HdSky.cpp",
];
// r32 widened the r24 face with the Gx boundary (already exempt in r24's FORBIDDEN); exempt exactly these paths.
const R32_FACE = ["Engine/Source/Gx/Gx.h", "Engine/Source/Gx/Gx.cpp"];
// r33 mounts the native BN* bridge from GameUI's init sequence: UI init wiring, not render; exempt exactly this path.
const R33_FACE = ["WoW/Source/Ui/GameUI.cpp"];

const failures = [];
const pass = (label, detail) => console.log(`[r25] ${label} ..... PASS${detail ? " (" + detail + ")" : ""}`);
const fail = (label, detail) => { failures.push(`${label}: ${detail}`); console.log(`[r25] ${label} ..... FAIL (${detail})`); };
const git = (...args) => execFileSync("git", args, { cwd: ROOT, encoding: "utf8", maxBuffer: 1 << 28 });
const read = (rel) => readFileSync(join(ROOT, rel), "utf8");

function runNodeTest(rel) {
  const out = spawnSync(process.execPath, ["--test", rel], { cwd: ROOT, encoding: "utf8", maxBuffer: 1 << 28 });
  const text = ((out.stdout || "") + (out.stderr || "")).replace(/\r/g, "");
  const count = (tag) => { const hit = text.match(new RegExp("^# " + tag + " (\\d+)$", "m")); return hit ? Number(hit[1]) : -1; };
  const failedNames = [...text.matchAll(/^not ok \d+ - (.+)$/gm)].map((hit) => hit[1].trim());
  return { status: out.status, pass: count("pass"), fail: count("fail"), failedNames, text };
}

// The r22 test is byte-pinned, so its own allow-face can be read back out of it instead of duplicated here.
function r22Face() {
  const src = read(R22_TEST);
  const str = (name) => { const hit = src.match(new RegExp("const " + name + " = '([^']+)';")); return hit ? hit[1] : null; };
  const start = src.indexOf("const ALLOW = [");
  const block = src.slice(start, src.indexOf("];", start));
  const allow = [...block.matchAll(/^\s*\/(.+)\/([a-z]*),\s*$/gm)].map((hit) => new RegExp(hit[1], hit[2]));
  const pinned = new Map([...src.matchAll(/^\s*\['([^']+)', '([0-9a-f]{64})'\],\s*$/gm)].map((hit) => [hit[1], hit[2]]));
  return { task: str("TASK"), r23: str("R23_TASK"), allow, pinned };
}

function sha256(rel) {
  return createHash("sha256").update(readFileSync(join(ROOT, rel))).digest("hex");
}

function changedPaths(base) {
  const tracked = git("diff", "--name-only", base).split(/\r?\n/).filter(Boolean);
  const untracked = git("ls-files", "--others", "--exclude-standard").split(/\r?\n/).filter(Boolean);
  return [...new Set([...tracked, ...untracked])].sort();
}

function computeStray() {
  const { task, r23, allow, pinned } = r22Face();
  if (!task || !r23 || !allow.length) throw new Error("cannot read the allow-face out of " + R22_TEST);
  const r21Pinned = (rel) => pinned.has(rel) && existsSync(join(ROOT, rel)) && pinned.get(rel) === sha256(rel);
  return changedPaths(R22_BASE).filter((rel) => !(
    rel.startsWith(task) || rel.startsWith(r23) || allow.some((re) => re.test(rel)) || r21Pinned(rel)
  ));
}

// The r24 contract test owns the authoritative allowed face; the stray set must fit inside it.
function r24Face() {
  const src = read(R24_TEST);
  const start = src.indexOf("const ALLOWED_PATHS");
  const open = src.indexOf("[", start);
  const block = open < 0 ? "" : src.slice(open, src.indexOf("]);", open));
  const paths = [...block.matchAll(/"([^"]+)"/g)].map((hit) => hit[1]);
  const preStart = src.indexOf("const PREFIXES");
  const preOpen = preStart < 0 ? -1 : src.indexOf("[", preStart);
  const preBlock = preOpen < 0 ? "" : src.slice(preOpen, src.indexOf("];", preOpen));
  const prefixes = [...preBlock.matchAll(/"([^"]+)"/g)].map((hit) => hit[1]);
  return { paths, prefixes };
}

// The face may widen with later requirements, but it must never reach the r22/r23 render tree.
const RENDER_FACE = /^(Engine\/Source\/(Gx|WorldClient)\/|WoW\/Source\/(Ui|WorldClient)\/)/;
const isRenderFace = (rel) => RENDER_FACE.test(rel) && !R27_MAP_FACE.includes(rel) && !R28_FACE.includes(rel) && !R32_FACE.includes(rel) && !R33_FACE.includes(rel);

export function assertStrayShape(stray) {
  const { paths, prefixes } = r24Face();
  if (!paths.length || !prefixes.length) throw new Error("cannot read the allowed face out of " + R24_TEST);
  if (!stray.length) throw new Error("stray is empty: the r22 whitelist red vanished, so the rollback or the baseline moved");
  const offenders = stray.filter((rel) => !(paths.includes(rel) || prefixes.some((pre) => rel.startsWith(pre))));
  if (offenders.length) throw new Error("stray outside the r24 face: " + offenders.join(", "));
  for (const rel of FIX_FACE) {
    if (!stray.includes(rel)) throw new Error("stray omits " + rel + ": the fix would be invisible to the r22 gate");
  }
  const render = stray.filter(isRenderFace);
  if (render.length) throw new Error("stray reaches the r22/r23 render face: " + render.join(", "));
  const clean = paths.every((rel) => !isRenderFace(rel));
  if (!clean) throw new Error("the r24 face may not cover render paths");
  return { stray, face: paths.length + " paths + " + prefixes.length + " prefixes" };
}

function checkR22Pinned() {
  let expected;
  let actual;
  try {
    expected = git("rev-parse", R22_ERA + ":" + R22_TEST).trim();
    actual = git("hash-object", R22_TEST).trim();
  } catch (error) {
    fail("r22 rollback", "git could not resolve the baseline blob: " + String(error.message).split("\n")[0]);
    return;
  }
  if (expected !== actual) {
    fail("r22 rollback", R22_TEST + " is not byte-identical to " + R22_BASE + " (" + actual.slice(0, 8) + " != " + expected.slice(0, 8) + ")");
    return;
  }
  pass("r22 rollback", R22_ERA + " blob " + actual.slice(0, 8));
}

function checkExpectedRed() {
  const run = runNodeTest(R22_TEST);
  if (run.pass === 6 && run.fail === 1 && run.failedNames.length === 1 && /^r22 whitelist/.test(run.failedNames[0])) {
    pass("r22 expected red", "1 red / 6 green, red = " + run.failedNames[0]);
  } else {
    fail("r22 expected red", `pass=${run.pass} fail=${run.fail} reds=[${run.failedNames.join(" | ")}]`);
  }
  return run;
}

function checkStrayShape(run) {
  let stray;
  try {
    stray = computeStray();
    const shape = assertStrayShape(stray);
    pass("stray shape", stray.length + " files inside the r24/r25 face (" + shape.face + ")");
  } catch (error) {
    fail("stray shape", error.message);
    return;
  }
  const parsed = [...run.text.matchAll(/^\s*\+\s+'([^']+)',?$/gm)].map((hit) => hit[1]).sort();
  if (parsed.length && JSON.stringify(parsed) !== JSON.stringify(stray)) {
    const onlyR22 = parsed.filter((rel) => !stray.includes(rel));
    const onlyDerived = stray.filter((rel) => !parsed.includes(rel));
    fail("stray parity", `r22 reports ${parsed.length} / derived ${stray.length}; only-in-r22=[${onlyR22.join(", ")}] only-in-derived=[${onlyDerived.join(", ")}]`);
    return;
  }
  pass("stray parity", parsed.length ? "matches the r22 gate output" : "r22 output not parsed, derivation only");
}

function checkR24Green() {
  const run = runNodeTest(R24_TEST);
  if (run.status === 0 && run.fail === 0 && run.pass >= 8) {
    pass("r24 contract", run.pass + " pass / 0 fail");
  } else {
    fail("r24 contract", `status=${run.status} pass=${run.pass} fail=${run.fail} reds=[${run.failedNames.join(" | ")}]`);
  }
}

function checkAnchorShape() {
  const cpp = read("Engine/Source/Model2/M2Model.cpp");
  const hdr = read("Engine/Source/Model2/M2Model.h");
  const shape = read("Engine/Source/Retail/BodyShape.h");
  const problems = [];
  if (!cpp.includes("C3Vector at = restPivot * boneMatrix;")) problems.push("the weld does not anchor at the rest pivot");
  if (cpp.includes("C3Vector at = joint * boneMatrix;")) problems.push("the joint anchor is still in the tree");
  if (!cpp.includes("if (bindAxisScale || anchorJoint)")) problems.push("the two procedural paths do not share one weld");
  if (!cpp.includes("anchorJoint = (bone->m_proceduralFlags & 1) != 0;")) problems.push("the post-multiplied path ignores the intent bit");
  if (!hdr.includes("bool anchorPivot = false);")) problems.push("the setter lost its default");
  if ((shape.match(/anchorPivot = true;/g) || []).length !== 1) problems.push("BodyShape must ask for the weld exactly once (twist)");
  if (problems.length) fail("anchor shape", problems.join("; "));
  else pass("anchor shape", "rest pivot + shared weld + one twist writer");
}

function checkCapeZeroDiff() {
  const paths = ["Engine/Source/Retail/CapePhysics.cpp", "Engine/Source/Retail/CapePhysics.h", "WoW/Source/WorldClient/Unit_C.cpp"];
  const diff = git("diff", "--name-only", R25_BASE, "--", ...paths).split(/\r?\n/).filter(Boolean);
  if (diff.length) fail("cape/wheel zero diff", diff.join(", "));
  else pass("cape/wheel zero diff", "relative to " + R25_BASE);
}

function checkProbes() {
  for (const probe of PY_PROBES) {
    const out = spawnSync(process.execPath === "" ? "python" : "python", [probe], { cwd: ROOT, encoding: "utf8", maxBuffer: 1 << 28 });
    const text = (out.stdout || "") + (out.stderr || "");
    if (out.status === 0 && /RESULT: PASS/.test(text)) {
      pass(probe.split("/").pop(), "RESULT: PASS");
    } else {
      fail(probe.split("/").pop(), "exit " + out.status + " " + (text.match(/RESULT: .*|FAIL .*/g) || []).join(" | "));
    }
  }
}

function checkHeaderDeps() {
  const out = spawnSync(process.execPath, [HEADER_DEPS_GATE], { cwd: ROOT, encoding: "utf8", maxBuffer: 1 << 28 });
  const text = ((out.stdout || "") + (out.stderr || "")).replace(/\r/g, "");
  if (out.status === 0 && /^RESULT: (PASS|SKIP)/m.test(text)) {
    pass("header deps", (text.match(/^objects=.*$/m) || text.match(/^RESULT: SKIP.*$/m) || [""])[0].trim());
  } else {
    fail("header deps", "exit " + out.status + " " + (text.match(/RESULT: .*/g) || []).join(" | "));
  }
}

function main() {
  checkR22Pinned();
  const run = checkExpectedRed();
  checkStrayShape(run);
  checkR24Green();
  checkAnchorShape();
  checkCapeZeroDiff();
  checkProbes();
  checkHeaderDeps();
  if (failures.length) {
    console.log("\nRESULT: FAIL (" + failures.length + ")");
    for (const line of failures) console.log("  - " + line);
    process.exit(1);
  }
  console.log("\nRESULT: PASS");
}

main();
