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
const GX = "Engine/Source/Gx/Gx.cpp";
const GXDEV = "Engine/Source/Gx/CGxDevice/CGxDevice.cpp";
const cvar = read(CVAR);
const detect = read(DETECT);
const device = read(DEVICE);
const gx = read(GX);
const gxdev = read(GXDEV);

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

const maxFpsArgs = callArgs(cvar, "s_cvMaxFPS = CVar::Register");
const maxFpsBkArgs = callArgs(cvar, "s_cvMaxFPSBk = CVar::Register");
const defaultMaxFps = Number(maxFpsArgs[3].replace(/"/g, ""));
const defaultMaxFpsBk = Number(maxFpsBkArgs[3].replace(/"/g, ""));

test("r31: maxFPS registers with default 300 and unchanged options", () => {
  assert.equal(maxFpsArgs.length, 9, "maxFPS CVar::Register argument count changed");
  assert.equal(maxFpsArgs[0], "\"maxFPS\"");
  assert.equal(maxFpsArgs[1], "\"Set FPS limit\"");
  assert.equal(maxFpsArgs[2], "1");
  assert.equal(defaultMaxFps, 300, "maxFPS default must be 300");
  assert.equal(maxFpsArgs[4], "CVGxMaxFPSCallback");
  assert.equal(maxFpsArgs[5], "CATEGORY_GRAPHICS");
  assert.equal(maxFpsArgs[6], "false");
  assert.equal(maxFpsArgs[7], "nullptr");
  assert.equal(maxFpsArgs[8], "false");
  assert.equal((cvar.match(/"maxFPS"/g) || []).length, 1, "maxFPS must be registered exactly once");
});

test("r31: maxFPSBk registers with default 60 and unchanged options", () => {
  assert.equal(maxFpsBkArgs.length, 9, "maxFPSBk CVar::Register argument count changed");
  assert.equal(maxFpsBkArgs[0], "\"maxFPSBk\"");
  assert.equal(maxFpsBkArgs[1], "\"Set background FPS limit\"");
  assert.equal(maxFpsBkArgs[2], "1");
  assert.equal(defaultMaxFpsBk, 60, "maxFPSBk default must be 60");
  assert.equal(maxFpsBkArgs[4], "CVGxMaxFPSBkCallback");
  assert.equal(maxFpsBkArgs[5], "CATEGORY_GRAPHICS");
  assert.equal(maxFpsBkArgs[6], "false");
  assert.equal(maxFpsBkArgs[7], "nullptr");
  assert.equal(maxFpsBkArgs[8], "false");
  assert.equal((cvar.match(/"maxFPSBk"/g) || []).length, 1, "maxFPSBk must be registered exactly once");
});

test("r31: callbacks keep clamping and drive the Gx limit setters", () => {
  const fg = blockOf(cvar, "static bool CVGxMaxFPSCallback(");
  assert.ok(fg.includes("uint32_t maxFPS = SStrToInt(value);"), "maxFPS callback no longer parses the CVar value");
  assert.ok(fg.includes("if (maxFPS - 1 <= 6) {"), "maxFPS low-value clamp guard lost");
  assert.ok(fg.includes("maxFPS = 8;"), "maxFPS low-value clamp lost");
  assert.ok(fg.includes("GxSetMaxFPS(maxFPS);"), "maxFPS callback no longer drives GxSetMaxFPS");
  assert.ok(fg.includes("return true;"), "maxFPS callback must accept the value");
  const bg = blockOf(cvar, "static bool CVGxMaxFPSBkCallback(");
  assert.ok(bg.includes("uint32_t maxFPSBk = SStrToInt(value);"), "maxFPSBk callback no longer parses the CVar value");
  assert.ok(bg.includes("if (maxFPSBk - 1 <= 6) {"), "maxFPSBk low-value clamp guard lost");
  assert.ok(bg.includes("maxFPSBk = 8;"), "maxFPSBk low-value clamp lost");
  assert.ok(bg.includes("GxSetMaxFPSBk(maxFPSBk);"), "maxFPSBk callback no longer drives GxSetMaxFPSBk");
  assert.ok(bg.includes("return true;"), "maxFPSBk callback must accept the value");
  const setter = blockOf(cvar, "bool SetGxCVars(const CGxFormat& format)");
  assert.ok(!/maxFPS/.test(setter), "hardware format reset must not overwrite the explicit maxFPS CVars");
});

test("r31: limit chain consumes 300 foreground / 60 background caps", () => {
  assert.match(gx, /void GxSetMaxFPS\(uint32_t maxFPS\) \{\s*s_maxFPS = maxFPS;\s*\}/);
  assert.match(gx, /uint32_t GxGetMaxFPS\(\) \{\s*return s_maxFPS;\s*\}/);
  assert.match(gx, /void GxSetMaxFPSBk\(uint32_t maxFPSBk\) \{\s*s_maxFPSBk = maxFPSBk;\s*\}/);
  assert.match(gx, /uint32_t GxGetMaxFPSBk\(\) \{\s*return s_maxFPSBk;\s*\}/);
  const wait = blockOf(gxdev, "void CGxDevice::WaitForFPSCap()");
  assert.ok(wait.includes("uint32_t maxFps = GxGetMaxFPS() ? GxGetMaxFPS() : 0xFFFFFFFF;"), "foreground cap getter lost");
  assert.ok(wait.includes("uint32_t maxFpsBk = GxGetMaxFPSBk() ? GxGetMaxFPSBk() : 0xFFFFFFFF;"), "background cap getter lost");
  assert.ok(wait.includes("if (!this->m_windowFocus && maxFps >= maxFpsBk) {"), "background cap selection lost");
  const effective = (focus, fg, bg) => {
    let maxFps = fg || 0xFFFFFFFF;
    const maxFpsBk = bg || 0xFFFFFFFF;
    if (!focus && maxFps >= maxFpsBk) maxFps = maxFpsBk;
    if (maxFps <= 8) maxFps = 8;
    else if (maxFps === 0xFFFFFFFF) return null;
    return maxFps;
  };
  assert.equal(effective(true, defaultMaxFps, defaultMaxFpsBk), 300, "focused window should be capped at 300 fps");
  assert.equal(effective(false, defaultMaxFps, defaultMaxFpsBk), 60, "background window should be capped at 60 fps");
  assert.equal(effective(false, defaultMaxFps, 0), 300, "background 0 means unlimited and keeps the 300 foreground cap");
  assert.equal(effective(true, 0, defaultMaxFpsBk), null, "foreground 0 means unlimited when focused");
});

test("r31: defaults apply only when Config.wtf has no value; r30 vsync-off stays", () => {
  const gxArgs = callArgs(cvar, "s_cvGxVSync = CVar::Register");
  assert.equal(gxArgs[3], "\"0\"", "r30 gxVSync default off must stay");
  const formats = sFormats();
  assert.equal(formats.length, 7);
  for (const [index, args] of formats.entries()) assert.equal(args[5].trim(), "0", "s_formats[" + index + "] vsync must stay 0");
  for (const name of ["s_desktopFormat", "s_fallbackFormat"]) assert.equal(namedFormat(name)[5].trim(), "0", name + " vsync must stay 0");
  const clamp = (n) => (n - 1 <= 6 ? 8 : n);
  const resolve = (saved, fallback) => clamp(saved === undefined ? fallback : Number(saved));
  assert.equal(resolve(undefined, defaultMaxFps), 300, "unset maxFPS must use 300");
  assert.equal(resolve(undefined, defaultMaxFpsBk), 60, "unset maxFPSBk must use 60");
  assert.equal(resolve("144", defaultMaxFps), 144, "explicit Config.wtf maxFPS must win over the default");
  assert.equal(resolve("30", defaultMaxFpsBk), 30, "explicit Config.wtf maxFPSBk must win over the default");
  assert.equal(resolve("1", defaultMaxFps), 8, "existing low-value clamp still applies");
});
