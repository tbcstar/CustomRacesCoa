#!/usr/bin/env node
// r25 header-dependency gate (R25-QA-02). The T5 guard fixed CMake's /showIncludes prefix, so objects
// compiled after it record project headers again. Objects compiled before it keep "#deps 0" until a
// one-time full rebuild; after that rebuild only records that can never have project-header deps stay
// at zero: TUs emptied by the x64 arch guard, .rc.res resources, and system-header-only TUs (ninja
// records in-tree headers only). Any other zero-dep record is a blind spot and fails this gate.
import { execFileSync } from "node:child_process";
import { existsSync, readFileSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = resolve(HERE, "..", "..", "..", "..");
const BUILD = join(ROOT, "out", "build", "x64-Release");
const NINJA_CANDIDATES = [
  process.env.NINJA,
  "C:/Program Files/Microsoft Visual Studio/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja/ninja.exe",
  "ninja",
].filter(Boolean);

const norm = (s) => s.replace(/\$/g, "").replace(/\\/g, "/");

export function findNinja() {
  for (const candidate of NINJA_CANDIDATES) {
    try { execFileSync(candidate, ["--version"], { stdio: "ignore", timeout: 15000 }); return candidate; } catch { /* next */ }
  }
  return null;
}

export function parseDeps(text) {
  const records = new Map();
  let current = null;
  for (const line of text.split(/\r?\n/)) {
    const head = /^(.+?):\s+#deps\s+(\d+)/.exec(line);
    if (head) { current = { out: head[1], count: Number(head[2]), deps: [] }; records.set(norm(head[1]), current); continue; }
    if (current && /^\s+\S/.test(line)) current.deps.push(line.trim());
  }
  return records;
}

export function classifyZero(out, sourceText) {
  if (/\.res$/i.test(out)) return "rc-resource";
  if (/\bWOWDECOMP_ARCH_32\b/.test(sourceText)) return "arch32-empty";
  const includes = [...sourceText.matchAll(/^\s*#\s*include\s*([<"])([^>"]+)[>"]/gm)];
  if (includes.some((hit) => hit[1] === '"')) return null;
  return "system-only";
}

function sourceMap() {
  const map = new Map();
  const text = readFileSync(join(BUILD, "build.ninja"), "utf8");
  for (const line of text.split(/\r?\n/)) {
    if (!line.startsWith("build ")) continue;
    const m = /^build\s+(.+?):\s+\S+\s+(.+)$/.exec(line);
    if (!m) continue;
    const src = norm(m[2].trim().split(/\s+/)[0]);
    for (const out of m[1].split(" | ")[0].trim().split(/\s+/)) if (!map.has(norm(out))) map.set(norm(out), src);
  }
  return map;
}

function locate(src) {
  for (const candidate of [resolve(ROOT, src), resolve(BUILD, src), resolve(ROOT, src.replace(/^(\.\.\/)+/, ""))]) {
    if (existsSync(candidate)) return candidate;
  }
  return null;
}

function selfTest() {
  const cases = [
    ["with project include", "x.obj", "#include \"M2Model.h\"\nint f();\n", false],
    ["x64-empty arch guard", "x.obj", "#if defined(WOWDECOMP_ARCH_32)\nint f() { return 0; }\n#endif\n", true],
    ["system headers only", "x.obj", "#include <windows.h>\n#include <cstdio>\n", true],
    ["resource record", "x.rc.res", "", true],
  ];
  for (const [label, out, text, expected] of cases) {
    const ok = (classifyZero(out, text) !== null) === expected;
    if (!ok) { console.log("SELF-TEST FAIL: " + label); return 1; }
  }
  console.log("SELF-TEST PASS");
  return 0;
}

function main() {
  if (process.argv.includes("--self-test")) return selfTest();
  if (!existsSync(join(BUILD, "build.ninja"))) {
    console.log("RESULT: SKIP no out/build/x64-Release build dir; run Tools/coa/check.bat first");
    return 0;
  }
  const ninja = findNinja();
  if (!ninja) { console.log("RESULT: FAIL no ninja executable found"); return 1; }
  const records = parseDeps(execFileSync(ninja, ["-C", BUILD, "-t", "deps"], { encoding: "utf8", maxBuffer: 256 * 1024 * 1024, timeout: 120000 }));
  if (!records.size) { console.log("RESULT: FAIL no #deps records parsed from ninja -t deps"); return 1; }
  const map = sourceMap();
  const kinds = {};
  const unexplained = [];
  let zero = 0;
  let consumers = 0;
  let unitC = null;
  let model = null;
  for (const [out, rec] of records) {
    if (/BodyShape\.h$/.test(rec.deps.join(" ")) || rec.deps.some((d) => /(^|[\\/])BodyShape\.h$/.test(d))) consumers++;
    if (/Unit_C\.cpp\.obj$/.test(out)) unitC = rec;
    if (/M2Model\.cpp\.obj$/.test(out)) model = rec;
    if (rec.count !== 0) continue;
    zero++;
    const src = map.get(out);
    const file = src ? locate(src) : null;
    const kind = file ? classifyZero(out, readFileSync(file, "utf8")) : null;
    if (kind) kinds[kind] = (kinds[kind] || 0) + 1;
    else unexplained.push(out + (file ? "" : " (no source mapping)"));
  }
  const expected = zero - unexplained.length;
  console.log(`objects=${records.size} zero_deps=${zero} expected_zero=${expected} unexplained_zero=${unexplained.length} kinds=${JSON.stringify(kinds)}`);
  console.log(`BodyShape.h dependents=${consumers} Unit_C.cpp.obj=#deps ${unitC ? unitC.count : "missing"} M2Model.cpp.obj=#deps ${model ? model.count : "missing"}`);
  const problems = [];
  if (unexplained.length) problems.push(unexplained.length + " zero-dep object(s) have project includes and no recorded deps");
  if (!unitC) problems.push("Unit_C.cpp.obj is not in the deps database");
  else if (!unitC.deps.some((d) => /(^|[\\/])BodyShape\.h$/.test(d))) problems.push("Unit_C.cpp.obj does not record BodyShape.h: a BodyShape.h edit would not rebuild it");
  if (!model || model.count === 0) problems.push("M2Model.cpp.obj records no header dependencies");
  if (problems.length) {
    for (const line of unexplained.slice(0, 15)) console.log("  zero-dep blind spot: " + line);
    console.log("RESULT: FAIL " + problems.join("; "));
    return 1;
  }
  console.log("RESULT: PASS every zero-dep record is header-free by construction; BodyShape.h edits rebuild their consumers");
  return 0;
}

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) process.exitCode = main();
