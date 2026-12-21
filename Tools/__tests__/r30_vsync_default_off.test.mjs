import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (rel) => readFileSync(join(ROOT, rel), "utf8").replace(/\r\n/g, "\n");
const CVAR = "WoW/Source/ConsoleDevice/ConsoleDevice_CVar.cpp";
const DETECT = "WoW/Source/ConsoleDevice/ConsoleDetect.cpp";
const DEVICE = "WoW/Source/ConsoleDevice/ConsoleDevice.cpp";
const cvar = read(CVAR);
const detect = read(DETECT);
const device = read(DEVICE);

function blockOf(text, signature) {
  const start = text.indexOf(signature);
  assert.ok(start >= 0, "missing signature: " + signature);
  const open = text.indexOf("{", start);
  assert.ok(open >= 0, "missing body for: " + signature);
  let depth = 0;
  for (let i = open; i < text.length; i++) {
    if (text[i] === "{") depth++;
    else if (text[i] === "}" && --depth === 0) return text.slice(start, i + 1);
  }
  assert.fail("unbalanced braces for " + signature);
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

function callArgs(text, marker) {
  const start = text.indexOf(marker);
  assert.ok(start >= 0, "missing call: " + marker);
  const open = text.indexOf("(", start + marker.length);
  assert.ok(open >= 0, "missing open paren: " + marker);
  let depth = 0;
  let quote = null;
  for (let i = open; i < text.length; i++) {
    const ch = text[i];
    if (quote) { if (ch === quote && text[i - 1] !== "\\") quote = null; continue; }
    if (ch === "\"" || ch === "'") { quote = ch; continue; }
    if (ch === "(") depth++;
    else if (ch === ")" && --depth === 0) return splitArgs(text.slice(open + 1, i));
  }
  assert.fail("unbalanced call: " + marker);
}

function sFormats() {
  const start = detect.indexOf("static CGxFormat s_formats[] = {");
  assert.ok(start >= 0, "s_formats missing");
  const block = blockOf(detect.slice(start), "static CGxFormat s_formats[] = {");
  return [...block.matchAll(/CGxFormat\s*\(([^()]*)\)/g)].map((hit) => splitArgs(hit[1]));
}

function namedFormat(name) {
  const hit = device.match(new RegExp("\\bCGxFormat\\s+" + name + "\\s*\\(([^;]*?)\\)\\s*;"));
  assert.ok(hit, name + " missing");
  return splitArgs(hit[1]);
}

const registration = callArgs(cvar, "s_cvGxVSync = CVar::Register");
const defaultVsync = Number(registration[3].replace(/"/g, ""));
const formatVsync = sFormats().map((args) => Number(args[5]));
const resetBlock = blockOf(device, "if (s_hwDetect || s_hwChanged) {");
const preservesExplicitVsync = resetBlock.includes("CVar* vsyncVar = CVar::Lookup(\"gxVSync\");")
  && resetBlock.includes("s_requestedFormat.m_vsync = vsyncVar && vsyncVar->m_intValue != 0;");

test("r30: gxVSync registration defaults off and keeps the runtime toggle", () => {
  assert.equal(registration.length, 9, "gxVSync CVar::Register argument count changed");
  assert.equal(registration[0], "\"gxVSync\"", "registered name changed");
  assert.equal(registration[1], "\"vsync on or off\"", "help text changed");
  assert.equal(registration[2], "3", "flags changed");
  assert.equal(defaultVsync, 0, "gxVSync registered default must be 0");
  assert.equal(registration[4], "CVGxVSyncCallback", "runtime callback changed");
  assert.equal(registration[5], "CATEGORY_GRAPHICS", "category changed");
  assert.equal(registration[6], "false", "setCommand flag changed");
  assert.equal((cvar.match(/"gxVSync"/g) || []).length, 1, "gxVSync must be registered exactly once");
  const callback = blockOf(cvar, "static bool CVGxVSyncCallback(");
  assert.ok(callback.includes("s_requestedFormat.m_vsync = SStrToInt(value);"), "CVar value no longer drives requested format");
  assert.ok(callback.includes("return true;"), "runtime callback must accept the value");
  const setter = blockOf(cvar, "bool SetGxCVars(const CGxFormat& format)");
  assert.ok(setter.includes("SStrPrintf(value, sizeof(value), \"%d\", format.m_vsync);"), "SetGxCVars no longer formats m_vsync");
  assert.ok(setter.includes("s_cvGxVSync->Set(value, true, false, false, true);"), "SetGxCVars must still mirror the requested value");
  const update = blockOf(cvar, "bool UpdateGxCVars()");
  assert.ok(update.includes("s_cvGxVSync->Update();"), "gxVSync Update lost");
});

test("r30: every default CGxFormat seeds vsync off", () => {
  const formats = sFormats();
  assert.equal(formats.length, 7, "s_formats entry count changed");
  for (const [index, args] of formats.entries()) {
    assert.equal(args.length, 11, "s_formats[" + index + "] argument count changed");
    assert.equal(args[5].trim(), "0", "s_formats[" + index + "] still seeds vsync");
  }
  for (const name of ["s_desktopFormat", "s_fallbackFormat"]) {
    const args = namedFormat(name);
    assert.equal(args.length, 11, name + " argument count changed");
    assert.equal(args[5].trim(), "0", name + " still seeds vsync");
  }
});

test("r30: hwDetect/hwChanged reset preserves explicit gxVSync", () => {
  assert.ok(resetBlock.includes("s_requestedFormat = *s_defaults.m_format;"), "hardware defaults no longer reset the format");
  assert.ok(preservesExplicitVsync, "hwDetect reset must read the existing CVar instead of dropping an explicit gxVSync=1");
  assert.ok(resetBlock.includes("SetGxCVars(s_requestedFormat);"), "hwDetect reset must still mirror the final format");
});

test("r30: startup state model defaults to 0 and honours explicit config", () => {
  assert.equal(defaultVsync, 0);
  assert.ok(formatVsync.every((value) => value === 0));
  const simulate = (config, hwDetect, preserve = preservesExplicitVsync) => {
    let cvarValue = config === "unset" ? defaultVsync : Number(config);
    let requested = cvarValue;
    if (hwDetect) {
      requested = formatVsync[0];
      requested = preserve ? cvarValue : requested;
    }
    if (requested !== 0 && requested !== 1) assert.fail("unexpected vsync " + requested);
    return requested;
  };
  assert.equal(simulate("unset", true), 0, "first run without gxVSync must default off");
  assert.equal(simulate("unset", false), 0, "later runs without gxVSync must stay off");
  assert.equal(simulate("1", true), 1, "explicit Config.wtf gxVSync=1 must survive the first-run hardware reset");
  assert.equal(simulate("1", false), 1, "explicit Config.wtf gxVSync=1 must survive a normal start");
  assert.equal(simulate("0", true), 0, "explicit gxVSync=0 must stay off");
  assert.equal(simulate("1", true, false), 0, "without the reset-branch read the explicit 1 is lost");
});
