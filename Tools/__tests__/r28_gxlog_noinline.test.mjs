import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync, readdirSync, statSync } from "node:fs";
import { basename, dirname, join, relative } from "node:path";
import { fileURLToPath } from "node:url";

const root = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (rel) => readFileSync(join(root, rel), "utf8").replace(/\r\n/g, "\n");

function blockOf(text, signature) {
  const start = text.indexOf(signature);
  assert.ok(start >= 0, "missing signature: " + signature);
  const open = text.indexOf("{", start);
  let depth = 0;
  for (let i = open; i < text.length; i++) {
    if (text[i] === "{") depth++;
    else if (text[i] === "}") {
      depth--;
      if (depth === 0) return text.slice(start, i + 1);
    }
  }
  assert.fail("unbalanced braces for " + signature);
}

const header = read("Engine/Source/Gx/CGxDevice/CGxDevice.h");
const cpp = read("Engine/Source/Gx/CGxDevice/CGxDevice.cpp");
const sky = read("WoW/Source/WorldClient/HD/HdSky.cpp");
const fog = read("WoW/Source/WorldClient/HD/HdFog.cpp");

test("r28: both CGxDevice::Log overloads are noinline in declaration and definition", () => {
  assert.match(header, /^\s*static\s+__declspec\(noinline\)\s+void\s+Log\(const char\*\s+format,\s*\.\.\.\)\s*;\s*$/m);
  assert.match(header, /^\s*static\s+__declspec\(noinline\)\s+void\s+Log\(const char\*\s+format,\s*va_list\s+args\)\s*;\s*$/m);
  assert.doesNotMatch(header, /static\s+void\s+Log\(const char\*\s+format,/, "a Log declaration lost noinline");
  assert.match(cpp, /^__declspec\(noinline\)\s+void\s+CGxDevice::Log\(const char\*\s+format,\s*va_list\s+args\)\s*\{/m);
  assert.match(cpp, /^__declspec\(noinline\)\s+void\s+CGxDevice::Log\(const char\*\s+format,\s*\.\.\.\)\s*\{/m);
  const defs = cpp.match(/void\s+CGxDevice::Log\(const char\*\s+format,/g) || [];
  assert.equal(defs.length, 2, "the two Log definitions must remain");
  const unmarked = defs.filter((d) => !cpp.includes("__declspec(noinline) " + d));
  assert.deepEqual(unmarked, [], "every Log definition needs noinline");
});

test("r28: Log bodies keep the varargs forwarding, formatting, and 2 MiB budget", () => {
  const va = blockOf(cpp, "CGxDevice::Log(const char* format, va_list args)");
  assert.ok(va.includes("_vsnprintf(buffer, sizeof(buffer), format, args);"));
  assert.ok(va.includes("if (CGxDevice::m_logBytes < 0x200000) {"));
  assert.ok(va.includes("SLogWrite(CGxDevice::m_log, buffer);"));
  assert.ok(va.includes("CGxDevice::m_logBytes += static_cast<uint32_t>(strlen(buffer));"));
  const variadic = blockOf(cpp, "CGxDevice::Log(const char* format, ...)");
  assert.ok(variadic.includes("va_start(args, format);"));
  assert.ok(variadic.includes("if (CGxDevice::m_log) {"));
  assert.ok(variadic.includes("CGxDevice::Log(format, args);"));
  assert.ok(variadic.includes("va_end(args);"));
});

test("r28: HdSky and HdFog diagnostics still call the shared varargs Log entry", () => {
  const skyDiag = blockOf(sky, "void LogSkyDiag() {");
  assert.ok(skyDiag.includes("HD::SkyDiagText(text, sizeof text);"));
  assert.equal((sky.match(/CGxDevice::Log\("hdSkyDiag %s\\n", static_cast<const char\*>\(text\)\);/g) || []).length, 1);
  const fogDiag = blockOf(fog, "void LogFogDiag() {");
  assert.ok(fogDiag.includes("HD::SkyDiagText(sky, sizeof sky);"));
  assert.ok(fogDiag.includes('CGxDevice::Log("hdFogDiag hdFog=%d hdPostfxFogRef=%d flags.x=%d hdFogFast=absent sky=%s\\n",'));
  assert.ok(fogDiag.includes("fog, ref, fog ? ref : 0, sky);"));
});

test("r28: r26 CharSections guards stay before every rec dereference", () => {
  const comp = read("WoW/Common/ComponentCore/CharacterComponent.cpp");
  const guards = [
    "void CCharacterComponent::ReplaceExtraSkinTexture(",
    "void CCharacterComponent::ReplaceHairTexture(",
    "void CCharacterComponent::LoadBaseVariation(",
  ];
  for (const sig of guards) {
    const body = blockOf(comp, sig);
    const guard = body.indexOf("if (!rec) {");
    const deref = body.indexOf("rec->");
    assert.ok(guard >= 0, sig + " lost the null guard");
    assert.ok(deref > guard, sig + " dereferences rec before the null guard");
    assert.match(body, /if \(!rec\) \{\s*\n\s*DebugLog\("\*\*\*\* CharSections hole: race %d sex %d var %d color %d\\n"/);
  }
  assert.equal((comp.match(/DebugLog\("\*\*\*\* CharSections hole:/g) || []).length, 3);
  assert.ok(comp.includes("if (keepRec && ComponentFlagsMatch(keepRec->m_flags, selection)) {"));
});

test("r28: r25 pivot anchor stays wired through the procedural flag", () => {
  const model = read("Engine/Source/Model2/M2Model.cpp");
  const shape = read("Engine/Source/Retail/BodyShape.h");
  const setter = blockOf(model, "void CM2Model::SetBoneProceduralTransformByIndex(");
  assert.ok(setter.includes("bone->m_proceduralFlags = anchorPivot ? 1u : 0u;"));
  assert.ok(model.includes("C3Vector joint = (restPivot * animLinear + (offset - restPivot)) * *parentMatrix;"));
  assert.ok(model.includes("if (bindAxisScale || anchorJoint) {"));
  assert.ok(shape.includes("anchorPivot = true;"));
  assert.ok(shape.includes("model->SetBoneProceduralTransformByIndex(index, matrix, anchorPivot);"));
});

test("r28: r27 read failure still degrades to the log hook without a fatal dialog", () => {
  const core = read("Engine/Source/BlizzardCore/SFile2-Core.cpp");
  const fn = blockOf(core, "int32_t STORMAPI SFileReadFile(");
  assert.ok(fn.includes("g_sfileReadFailedHook(file->m_name, Blizzard::Debug::ErrorStackAsText(stack));"));
  const start = fn.indexOf("if (Blizzard::Mopaq::SFileReadFile(file->m_file, buffer, count, &read)) {");
  const end = fn.indexOf("SErrSetLastError(38);", start);
  assert.ok(start >= 0 && end > start, "compressed/PAQ read branch not found");
  assert.ok(!fn.slice(start, end).includes("SErrDisplayAppFatal"), "read failure must not be fatal");
});

// Class gate: on x64 MSVC va_list is char*, so a bare char*/char[] second argument silently binds the
// va_list overload and the string bytes are read as an argument list. Only an explicit cast may select varargs.
function topLevelArgs(text, open) {
  let depth = 0;
  let inStr = false;
  let inChr = false;
  let start = open + 1;
  const out = [];
  for (let i = open; i < text.length; i++) {
    const c = text[i];
    if (inStr) { if (c === "\\") i++; else if (c === '"') inStr = false; continue; }
    if (inChr) { if (c === "\\") i++; else if (c === "'") inChr = false; continue; }
    if (c === '"') inStr = true;
    else if (c === "'") inChr = true;
    else if (c === "(") { if (depth === 0) start = i + 1; depth++; }
    else if (c === ")") { depth--; if (depth === 0) { out.push(text.slice(start, i).trim()); return out; } }
    else if (c === "," && depth === 1) { out.push(text.slice(start, i)); start = i + 1; }
  }
  return null;
}

function sourceFiles(dir, out) {
  for (const entry of readdirSync(dir)) {
    const full = join(dir, entry);
    if (statSync(full).isDirectory()) sourceFiles(full, out);
    else if (/\.(cpp|h|hpp|cc)$/.test(entry)) out.push(full);
  }
  return out;
}

test("r28: no two-argument CGxDevice::Log call passes a bare char* to the va_list overload", () => {
  const files = ["Engine/Source/Gx", "WoW/Source", "CoA/Source"].flatMap((rel) => sourceFiles(join(root, rel), []));
  const hits = [];
  for (const file of files) {
    const name = basename(file);
    if (name === "CGxDevice.cpp" || name === "Gx.cpp") continue; // explicit va_list forwarding / wrapper
    const text = readFileSync(file, "utf8");
    let idx = 0;
    while ((idx = text.indexOf("CGxDevice::Log(", idx)) >= 0) {
      const args = topLevelArgs(text, idx + "CGxDevice::Log".length);
      idx += "CGxDevice::Log(".length;
      if (!args || args.length !== 2) continue;
      const second = args[1].trim();
      if (!/^[A-Za-z_][A-Za-z0-9_]*$/.test(second)) continue;
      hits.push(relative(root, file).replace(/\\/g, "/") + ": " + second);
    }
  }
  assert.deepEqual(hits, [], "bare char* second argument binds Log(const char*, va_list)");
});
