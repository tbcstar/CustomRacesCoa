#!/usr/bin/env node
// r28 machine gate: the final executable must call CGxDevice::Log out of line from LogSkyDiag,
// with no inlined __stdio_common_vsprintf left in that function range.
import { spawnSync } from "node:child_process";
import { existsSync, readFileSync, readdirSync } from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const HERE = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(HERE, "..", "..", "..", "..");
const EXE = path.join(ROOT, "bin", "Win", "CoA64.exe");
const MAP = path.join(ROOT, "bin", "Win", "CoA64.map");
const SELF_TEST = process.argv.includes("--self-test");

const failures = [];
const pass = (label, detail) => console.log("[r28] " + label + " ..... PASS" + (detail ? " (" + detail + ")" : ""));
const fail = (label, detail) => { failures.push(label + ": " + detail); console.log("[r28] " + label + " ..... FAIL (" + detail + ")"); };

const MAP_LINE = /^\s*([0-9A-Fa-f]{4}):([0-9A-Fa-f]{8})\s+(.+?)\s+([0-9A-Fa-f]{16})(?:\s+.*)?$/;

function parseMap(text) {
  const rows = [];
  for (const raw of text.split(/\r?\n/)) {
    if (!raw.includes(":")) continue;
    const m = MAP_LINE.exec(raw);
    if (!m) continue;
    rows.push({ section: m[1], symbol: m[3].trim(), address: parseInt(m[4], 16) });
  }
  return rows;
}

function findFunction(rows, predicate, label) {
  const hits = rows.filter((r) => predicate(r.symbol));
  if (hits.length !== 1) {
    throw new Error("expected exactly one map symbol for " + label + ", got " + hits.length + ": " + hits.map((h) => h.symbol).join(", "));
  }
  return hits[0];
}

function symbolRange(rows, fn) {
  const after = rows
    .filter((r) => r.section === fn.section && r.address > fn.address && !r.symbol.startsWith("$"))
    .map((r) => r.address)
    .sort((a, b) => a - b);
  const end = after.length ? after[0] - 1 : fn.address + 0x3ff;
  return { start: fn.address, end };
}

// Direct calls appear either as an absolute address or as a resolved map symbol such as ?Log@CGxDevice@@...
export function analyzeDisasm(text, logAddresses) {
  const addrs = new Set(logAddresses);
  const calls = [];
  for (const raw of text.split(/\r?\n/)) {
    const line = raw.trim();
    if (!/^[0-9A-Fa-f]+:\s+call\b/.test(line)) continue;
    const afterCall = line.replace(/^[0-9A-Fa-f]+:\s+call\s+/, "").trim();
    let target = null;
    let kind = "other";
    const num = /^([0-9A-Fa-f]{16})(?:\s|$)/.exec(afterCall);
    if (num) {
      target = parseInt(num[1], 16);
      if (addrs.has(target)) kind = "log-address";
    } else if (/^\?Log@CGxDevice@@SAXPEBDZZ(?:\s|$)/.test(afterCall)) {
      target = afterCall.split(/\s+/)[0];
      kind = "log-symbol";
    }
    calls.push({ raw: line, target, kind });
  }
  const logCalls = calls.filter((c) => c.kind !== "other");
  const vsprintf = /__stdio_common_vsprintf/i.test(text);
  return { logCalls, hasLogCall: logCalls.length > 0, hasVsprintf: vsprintf, ok: logCalls.length > 0 && !vsprintf };
}

function selfTest() {
  const logAddresses = [0x1400f05b0];
  const before = [
    "  LogSkyDiag:",
    "  00000001409539A9: call        __local_stdio_printf_options",
    "  00000001409539DD: call        qword ptr [__imp___stdio_common_vsprintf]",
    "  00000001409539FE: call        ?SLogWrite@@YAXPEAUHSLOG__@@PEBDZZ",
  ].join("\n");
  const bad = analyzeDisasm(before, logAddresses);
  if (bad.ok || !bad.hasVsprintf || bad.hasLogCall) {
    fail("self-test inlined vsprintf", "parser must reject inlined __stdio_common_vsprintf without an external Log call");
  } else {
    pass("self-test inlined vsprintf", "rejected");
  }
  const afterSymbol = [
    "  LogSkyDiag:",
    "  000000014095399A: call        ?SkyDiagText@HD@@YA_KPEAD_K@Z",
    "  00000001409539A9: call        ?Log@CGxDevice@@SAXPEBDZZ",
  ].join("\n");
  const goodSymbol = analyzeDisasm(afterSymbol, logAddresses);
  if (!goodSymbol.ok || !goodSymbol.hasLogCall || goodSymbol.hasVsprintf) {
    fail("self-test external Log symbol", "parser must accept a direct call to the external CGxDevice::Log symbol");
  } else {
    pass("self-test external Log symbol", "accepted");
  }
  const afterAddress = [
    "  LogSkyDiag:",
    "  00000001409539A9: call        00000001400F05B0",
  ].join("\n");
  const goodAddress = analyzeDisasm(afterAddress, logAddresses);
  if (!goodAddress.ok) {
    fail("self-test external Log address", "parser must accept a direct call to the mapped CGxDevice::Log address");
  } else {
    pass("self-test external Log address", "accepted");
  }
  const wrongSymbol = analyzeDisasm(
    "  00000001409539A9: call        ?Log@CGxDevice@@SAXPEBDPEAD@Z\n",
    [0x1400f05b0, 0x1400f0500]);
  if (wrongSymbol.ok) {
    fail("self-test va_list overload symbol", "a call to Log(const char*, va_list) must not satisfy the varargs requirement");
  } else {
    pass("self-test va_list overload symbol", "rejected");
  }
  const wrongAddress = analyzeDisasm(
    "  00000001409539A9: call        00000001400F0500\n", logAddresses);
  if (wrongAddress.ok) {
    fail("self-test va_list overload address", "a call to the va_list overload address must not satisfy the varargs requirement");
  } else {
    pass("self-test va_list overload address", "rejected");
  }
  const unrelated = analyzeDisasm("  00000001409539A9: call        00000001400F0999\n", logAddresses);
  if (unrelated.ok) {
    fail("self-test unrelated call", "a call to another function must not satisfy the Log requirement");
  } else {
    pass("self-test unrelated call", "rejected");
  }
  if (failures.length) {
    console.error("[r28] self-test failed: " + failures.join("; "));
    process.exit(1);
  }
  console.log("[r28] self-test passed");
}

function findDumpbin() {
  if (process.env.R28_DUMPBIN && existsSync(process.env.R28_DUMPBIN)) return process.env.R28_DUMPBIN;
  const where = spawnSync("where", ["dumpbin"], { encoding: "utf8" });
  if (where.status === 0) {
    const first = String(where.stdout).split(/\r?\n/).map((s) => s.trim()).find(Boolean);
    if (first && existsSync(first)) return first;
  }
  const pf86 = process.env["ProgramFiles(x86)"] || "C:/Program Files (x86)";
  const vswhere = path.join(pf86, "Microsoft Visual Studio", "Installer", "vswhere.exe");
  if (existsSync(vswhere)) {
    const r = spawnSync(vswhere, ["-latest", "-products", "*", "-find", "VC/Tools/MSVC/*/bin/Hostx64/x64/dumpbin.exe"], { encoding: "utf8" });
    const first = String(r.stdout || "").split(/\r?\n/).map((s) => s.trim()).find(Boolean);
    if (first && existsSync(first)) return first;
  }
  const roots = [process.env.ProgramFiles, process.env["ProgramFiles(x86)"], "C:/Program Files", "C:/Program Files (x86)"].filter(Boolean);
  for (const root of roots) {
    const vsRoot = path.join(root, "Microsoft Visual Studio");
    if (!existsSync(vsRoot)) continue;
    for (const year of readdirSync(vsRoot)) {
      const yearDir = path.join(vsRoot, year);
      let editions = [];
      try { editions = readdirSync(yearDir); } catch { continue; }
      for (const edition of editions) {
        const msvcRoot = path.join(yearDir, edition, "VC", "Tools", "MSVC");
        if (!existsSync(msvcRoot)) continue;
        let versions = [];
        try { versions = readdirSync(msvcRoot); } catch { continue; }
        for (const version of versions) {
          const candidate = path.join(msvcRoot, version, "bin", "Hostx64", "x64", "dumpbin.exe");
          if (existsSync(candidate)) return candidate;
        }
      }
    }
  }
  return null;
}

function formal() {
  if (!existsSync(EXE)) {
    fail("executable exists", EXE);
    return;
  }
  if (!existsSync(MAP)) {
    fail("linker map exists", MAP);
    return;
  }
  const dumpbin = findDumpbin();
  if (!dumpbin) {
    fail("dumpbin available", "dumpbin.exe not found on PATH, via vswhere, or under Program Files");
    return;
  }
  pass("toolchain", dumpbin);
  const rows = parseMap(readFileSync(MAP, "utf8"));
  let sky, logs, variadic;
  try {
    sky = findFunction(rows, (s) => /^\?LogSkyDiag@/.test(s), "LogSkyDiag");
    logs = rows.filter((r) => /^\?Log@CGxDevice@@SAXPEBD/.test(r.symbol));
    variadic = rows.find((r) => r.symbol === "?Log@CGxDevice@@SAXPEBDZZ");
  } catch (err) {
    fail("map symbols", String(err.message || err));
    return;
  }
  if (logs.length !== 2 || !variadic) {
    fail("map symbols", "expected both static CGxDevice::Log overloads and the varargs symbol, got " + logs.length);
    return;
  }
  // Only the varargs overload is a valid target: char* text must never bind to Log(const char*, va_list).
  const logAddrs = [variadic.address];
  const range = symbolRange(rows, sky);
  console.log("[r28] LogSkyDiag = 0x" + range.start.toString(16) + "..0x" + range.end.toString(16));
  console.log("[r28] CGxDevice::Log = " + logs.map((l) => "0x" + l.address.toString(16)).join(", "));
  const r = spawnSync(dumpbin, ["/disasm:nobytes", "/range:0x" + range.start.toString(16) + ",0x" + range.end.toString(16), EXE], { encoding: "utf8", maxBuffer: 64 * 1024 * 1024 });
  if (r.status !== 0) {
    fail("dumpbin disassembly", "exit " + r.status + " " + String(r.stderr || "").trim().slice(0, 300));
    return;
  }
  const text = String(r.stdout || "");
  if (!/LogSkyDiag/.test(text)) {
    fail("LogSkyDiag disassembly", "function label missing from dumpbin output");
    return;
  }
  const a = analyzeDisasm(text, logAddrs);
  if (a.hasLogCall) pass("direct call to external CGxDevice::Log", a.logCalls.map((c) => c.raw).join(" | "));
  else fail("direct call to external CGxDevice::Log", "no direct call to the varargs static Log overload in LogSkyDiag range");
  if (a.hasVsprintf) fail("no inlined __stdio_common_vsprintf", "found __stdio_common_vsprintf inside LogSkyDiag");
  else pass("no inlined __stdio_common_vsprintf", "absent");
}

if (SELF_TEST) {
  selfTest();
} else {
  formal();
  if (failures.length) {
    console.error("[r28] contract FAILED: " + failures.join("; "));
    process.exit(1);
  }
  console.log("[r28] contract PASSED");
}
