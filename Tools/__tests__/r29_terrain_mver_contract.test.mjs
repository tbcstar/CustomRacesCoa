// r29: WoW ADT chunk ids are byte-reversed on disk ("MVER" is "REVM" = 0x4D564552 LE),
// so the IFF token must be compared numerically, never with a string memcmp.
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const root = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (rel) => readFileSync(join(root, rel), "utf8").replace(/\r\n/g, "\n");

const MVER_TOKEN = 0x4D564552; // little-endian bytes 52 45 56 4d = on-disk "REVM"
const IFF_HEADER_SIZE = 8; // offsetof(SIffChunk, m_data)
const AREA_HEADER_SIZE = 64; // sizeof(SMAreaHeader), layout in MapArea.h
const ADT_FILE_SIZE = 460992;

// First 148 bytes of World\Maps\Kalimdor\Kalimdor_19_12.adt from common-2.MPQ (460992 bytes):
// MVER header at 0 (size 4, version 18), MHDR header at 12 (size 64), MCIN header at 84.
const ADT_HEADER_HEX = [
  "5245564d0400000012000000",
  "5244484d40000000",
  "000000004000000048100000741000007c100000841000008c100000941000009c10000000000000a41000000000000000000000000000000000000000000000",
  "4e49434d00100000c0340000d40600000000000000000000943b0000d4060000000000000000000068420000d406000000000000000000003c490000d4060000",
].join("");
const FIXTURE = Buffer.from(ADT_HEADER_HEX, "hex");

const u32 = (buf, offset) => buf.readUInt32LE(offset);
const areaNeed = (versionSize) => IFF_HEADER_SIZE * 2 + versionSize + AREA_HEADER_SIZE;

// Mirrors the r29 CMapArea::ProcessIffChunks predicate: !version -> numeric token -> fileSize < need.
function acceptedByR29(buf, fileSize) {
  const version = buf && buf.length >= IFF_HEADER_SIZE ? { token: u32(buf, 0), size: u32(buf, 4) } : null;
  const need = IFF_HEADER_SIZE * 2 + (version ? version.size : 0) + AREA_HEADER_SIZE;
  return Boolean(version) && version.token === MVER_TOKEN && fileSize >= need;
}

// The predicate r27 shipped: byte-wise comparison of the raw disk bytes against ASCII "MVER".
function acceptedByLegacyMemcmp(buf) {
  return Boolean(buf) && buf.subarray(0, 4).equals(Buffer.from("MVER", "latin1"));
}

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

test("r29: real ADT MVER header bytes are accepted by numeric token", () => {
  assert.equal(FIXTURE.length, 148);
  assert.equal(FIXTURE.subarray(0, 4).toString("latin1"), "REVM");
  assert.equal(FIXTURE.subarray(12, 16).toString("latin1"), "RDHM");
  assert.equal(FIXTURE.subarray(84, 88).toString("latin1"), "NICM");
  assert.equal(u32(FIXTURE, 0), MVER_TOKEN);
  assert.equal(u32(FIXTURE, 4), 4);
  assert.equal(u32(FIXTURE, 8), 18);
  assert.equal(u32(FIXTURE, 16), 64);
  const need = areaNeed(u32(FIXTURE, 4));
  assert.equal(need, 84);
  assert.ok(need <= ADT_FILE_SIZE);
  assert.equal(acceptedByR29(FIXTURE, ADT_FILE_SIZE), true);
  assert.equal(acceptedByLegacyMemcmp(FIXTURE), false, "the r27 string compare must reject the real tile");
  // The source compares the very constant the fixture yields, not a second hand-typed value.
  const cpp = read("WoW/Source/WorldClient/MapArea.cpp");
  const m = cpp.match(/version->m_token\s*!=\s*(0x[0-9A-Fa-f]+)u\b/);
  assert.ok(m, "ProcessIffChunks must compare m_token numerically");
  assert.equal(Number.parseInt(m[1], 16) >>> 0, u32(FIXTURE, 0));
});

test("r29: rejected header leaves CMapArea empty (zero buffer / truncated file)", () => {
  const zero = Buffer.alloc(148);
  assert.equal(u32(zero, 0), 0);
  assert.equal(acceptedByR29(zero, ADT_FILE_SIZE), false);
  assert.equal(acceptedByR29(null, ADT_FILE_SIZE), false);
  // A literal "MVER" at offset 0 has the wrong numeric value (0x5245564D).
  const swapped = Buffer.from(FIXTURE);
  swapped.write("MVER", 0, "latin1");
  assert.equal(u32(swapped, 0), 0x5245564D);
  assert.equal(acceptedByR29(swapped, ADT_FILE_SIZE), false);
  // Boundary: need = 84, so 83 must be rejected and 84 is the first accepted size.
  assert.equal(acceptedByR29(FIXTURE, 83), false);
  assert.equal(acceptedByR29(FIXTURE, 84), true);
  const cpp = read("WoW/Source/WorldClient/MapArea.cpp");
  const body = blockOf(cpp, "void CMapArea::ProcessIffChunks()");
  const guard = body.search(/if \(!version \|\| version->m_token != 0x4D564552u \|\| static_cast<int64_t>\(this->m_fileSize\) < need\) \{/);
  assert.ok(guard >= 0, "ProcessIffChunks guard changed");
  const fail = body.slice(guard, body.indexOf("return;", guard) + "return;".length);
  for (const line of ["this->m_header = nullptr;", "this->m_chunkInfo = nullptr;", "this->m_doodadDefCount = 0;", "this->m_mapObjDefCount = 0;"]) {
    assert.ok(fail.includes(line), "empty-tile branch lost " + line);
  }
});

test("r29: source keeps numeric MVER check before m_chunkInfo and keeps r26/r27/r28 guards", () => {
  const cpp = read("WoW/Source/WorldClient/MapArea.cpp");
  const body = blockOf(cpp, "void CMapArea::ProcessIffChunks()");
  assert.ok(!/memcmp\s*\([^;\n]*m_token/.test(cpp), "no string memcmp on m_token may remain");
  assert.ok(!cpp.includes('memcmp(&version->m_token, "MVER", 4)'));
  const tokenAt = body.indexOf("version->m_token != 0x4D564552u");
  const headerAt = body.indexOf("this->m_header = reinterpret_cast<SMAreaHeader*>");
  const chunkAt = body.indexOf("this->m_chunkInfo = reinterpret_cast<SMChunkInfo*>");
  assert.ok(tokenAt >= 0, "numeric MVER check missing");
  assert.ok(headerAt > tokenAt, "numeric MVER check must precede the header pointer assignment");
  assert.ok(chunkAt > tokenAt, "numeric MVER check must precede m_chunkInfo assignment");
  assert.ok(body.includes("if (!version || version->m_token != 0x4D564552u"), "!version must stay ahead of the token check");
  assert.ok(body.includes("static_cast<int64_t>(this->m_fileSize) < need"), "fileSize boundary check missing");
  assert.equal((cpp.match(/m_loadFailed = 1;/g) || []).length, 1, "m_loadFailed must be set exactly once");
  const load = blockOf(cpp, "void CMapArea::Load(const char* fileName)");
  assert.ok(load.includes("m_loadFailed = 1;"), "m_loadFailed must be set by Load");
  assert.ok(read("WoW/Source/WorldClient/MapArea.h").includes("/* 008C */ int32_t m_loadFailed;"));
  const emptyGuard = "if (!this->m_chunkInfo || !this->m_fileBuffer) {";
  const prepare = blockOf(cpp, "CMapChunk* CMapArea::PrepareChunk(");
  assert.ok(prepare.indexOf(emptyGuard) >= 0 && prepare.indexOf(emptyGuard) < prepare.indexOf("this->m_chunkInfo[index]"), "PrepareChunk guard must stay before its m_chunkInfo use");
  const update = blockOf(cpp, "void CMapArea::Update(int32_t addToScene, CiRect* chunkRect)");
  assert.ok(update.indexOf(emptyGuard) >= 0 && update.indexOf(emptyGuard) < update.indexOf("this->PrepareChunk("), "Update guard must stay before PrepareChunk");
  const comp = read("WoW/Common/ComponentCore/CharacterComponent.cpp");
  assert.ok((comp.match(/if \(!rec\) \{/g) || []).length >= 3, "r26 !rec guards missing");
  assert.ok(comp.includes("if (keepRec && ComponentFlagsMatch(keepRec->m_flags, selection)) {"));
  const core = read("Engine/Source/BlizzardCore/SFile2-Core.cpp");
  assert.ok(core.includes("g_sfileReadFailedHook(file->m_name, Blizzard::Debug::ErrorStackAsText(stack));"));
  const gxH = read("Engine/Source/Gx/CGxDevice/CGxDevice.h");
  const gxCpp = read("Engine/Source/Gx/CGxDevice/CGxDevice.cpp");
  assert.equal((gxH.match(/static __declspec\(noinline\) void Log\(const char\* format, (?:\.\.\.|va_list args)\);/g) || []).length, 2);
  assert.equal((gxCpp.match(/^__declspec\(noinline\) void CGxDevice::Log\(const char\* format, (?:va_list args|\.\.\.)\) \{/gm) || []).length, 2);
});
