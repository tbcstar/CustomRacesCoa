import { test } from "node:test";
import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { dirname, join } from "node:path";
import { existsSync, readFileSync } from "node:fs";

const repoRoot = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
const BASE = "aa446694";
const TASK_PREFIX = "docs/teamflow/20261221-r24/";
// R24_SOURCE_REV lets the same suite read baseline sources for the red proof.
const SOURCE_REV = process.env.R24_SOURCE_REV || null;

const git = (...args) => execFileSync("git", args, { cwd: repoRoot, encoding: "utf8", maxBuffer: 64 * 1024 * 1024 });
const readRepo = (rel) => readFileSync(join(repoRoot, rel), "utf8");
const sourceAt = (rel) => SOURCE_REV ? git("show", SOURCE_REV + ":" + rel) : readRepo(rel);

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

const SLIDER_NAMES = [
  "BreastSize", "ButtSize", "Height", "HeadSize", "NeckLength", "ShoulderWidth",
  "ArmLength", "ArmGirth", "ChestSize", "WaistWidth", "TorsoLength", "HipWidth",
  "LegLength", "LegGirth", "JawSize", "JawLength", "FaceWidth", "FaceLength",
  "BrowHeight", "BrowDepth", "EyeSize", "EyeSpacing", "EyeHeight", "NoseSize",
  "NoseWidth", "NoseLength", "NoseHeight", "MouthWidth", "LipFullness", "MouthHeight",
  "ChinLength", "ChinDepth", "CheekWidth", "CheekHeight", "JawWidth", "EarSize", "EarHeight",
];

const ALLOWED_PATHS = new Set([
  "Engine/Source/Model2/M2Model.cpp",
  "Engine/Source/Model2/M2Shared.cpp",
  "Tools/coa/audit_skin_binding.py",
  "Tools/coa/tests/test_r24_skin_binding_audit.py",
  "Tools/__tests__/r24_body_shape_contract.test.mjs",
  "Tools/__tests__/r22_sky_contract.test.mjs",
  "Tools/comment_budget.json",
  "docs/teamflow/memory.md",
]);
const REQUIRED_T1 = ["Engine/Source/Model2/M2Model.cpp", "Engine/Source/Model2/M2Shared.cpp"];
const REQUIRED_T2 = [
  "Tools/coa/audit_skin_binding.py",
  "Tools/coa/tests/test_r24_skin_binding_audit.py",
  "Tools/__tests__/r24_body_shape_contract.test.mjs",
];
const FORBIDDEN = [
  /^Engine\/Source\/WorldClient\/HD\//,
  /^Engine\/Source\/Gx\//,
  /HdFog|HdStages|Spirv\.inc|WorldFrame\.cpp|CapePhysics|BodyShape\.h|hdPostfxFogRef/,
  /^docs\/teamflow\/2026(1220-r(19|20|21|22)|1221-r23)/,
  /^logs\//,
  /\.(out|log|txt)$/,
];

// Palette semantics: data vertex m_indices are model-global; the shader uploads only
// min(section->m_boneCount, 75) entries from boneCombos[boneComboIndex + i], so the vertex buffer
// must hold the section-local skin->m_bones[j] byte. Dropping that remap leaves global indices.
test("BindBodyShapeVertices remaps data vertex globals to section-local skin bone bytes", () => {
  const model = sourceAt("Engine/Source/Model2/M2Model.cpp");
  const body = blockOf(model, "int32_t CM2Model::BindBodyShapeVertices()");
  assert.match(body, /uint32_t source = skin->m_vertices\[j\];/, "slot vertex lookup missing");
  assert.match(body, /memcpy\(&vertices\[j\], &data->m_vertices\[source\], sizeof\(M2Vertex\)\);/, "vertex copy missing");
  assert.match(body, /vertices\[j\]\.m_position = C3Vector\(shaped\[0\], shaped\[1\], shaped\[2\]\);/, "shaped position missing");
  assert.match(body, /vertices\[j\]\.m_normal = C3Vector\(shaped\[3\], shaped\[4\], shaped\[5\]\);/, "shaped normal missing");
  const remap = "*reinterpret_cast<uint32_t*>(&vertices[j].m_indices) = *reinterpret_cast<uint32_t*>(&skin->m_bones[j]);";
  const at = body.indexOf(remap);
  assert.ok(at >= 0, "shaped path must write the palette-local skin->m_bones[j] index");
  assert.ok(at > body.indexOf("memcpy(&vertices[j], &data->m_vertices[source], sizeof(M2Vertex));"), "remap must follow the vertex copy");
  assert.doesNotMatch(body, /m_indices\.b\[k\]\s*=/, "shaped path must not add an instance offset to copied indices");
});

test("SetVertices remaps skin bone slots and keeps the per-instance byte offset", () => {
  const shared = sourceAt("Engine/Source/Model2/M2Shared.cpp");
  const body = blockOf(shared, "int32_t CM2Shared::SetVertices(uint32_t texCoordIndex, bool bind)");
  assert.match(body, /uint32_t boneOffset = 0x01010101 \* instance \* section->m_boneCount;/, "byte-splatted per-instance bone offset missing");
  assert.match(
    body,
    /memcpy\(&vertices\[j\], &this->m_data->m_vertices\[this->m_skinData->m_vertices\[j\]\], sizeof\(M2Vertex\)\);/ ,
    "shared vertex copy missing",
  );
  const remap = "*reinterpret_cast<uint32_t*>(&vertices[j].m_indices) = boneOffset + *reinterpret_cast<uint32_t*>(&this->m_skinData->m_bones[j]);";
  const at = body.indexOf(remap);
  assert.ok(at >= 0, "shared path must write the palette-local skin->m_bones[j] index plus the instance offset");
  assert.ok(at > body.indexOf("memcpy(&vertices[j], &this->m_data->m_vertices[this->m_skinData->m_vertices[j]], sizeof(M2Vertex));"), "remap must follow the vertex copy");
  assert.doesNotMatch(body, /m_indices\.b\[k\]\s*=/, "shared path must not shift the copied data-global indices");
  assert.match(body, /for \(uint32_t instance = 0; instance < this->m_instances; instance\+\+\)/, "instance loop missing");
});

test("BodyShape sliders and AutoMesh coefficients are unchanged", { skip: !!SOURCE_REV }, () => {
  const baselineHash = git("rev-parse", BASE + ":Engine/Source/Retail/BodyShape.h").trim();
  const currentHash = git("hash-object", "Engine/Source/Retail/BodyShape.h").trim();
  assert.equal(currentHash, baselineHash, "BodyShape.h must be byte-identical to baseline");
  const header = readRepo("Engine/Source/Retail/BodyShape.h");
  const start = header.indexOf("inline const std::vector<Slider>& Sliders() {");
  const end = header.indexOf("return table;", start);
  assert.ok(start >= 0 && end > start, "Sliders() table not found");
  const table = header.slice(start, end);
  const names = [];
  for (const match of table.matchAll(/^\s*\{ "([A-Za-z]+)"/gm)) names.push(match[1]);
  assert.deepEqual(names, SLIDER_NAMES, "slider list/order changed");
  assert.ok(header.includes("if (!s.meshProfile && FemaleHint() && count) {"), "AutoMesh gate changed");
  assert.ok(header.includes("head.z > spine.z + 0.05f"), "AutoMesh head/spine gate changed");
  assert.ok(header.includes("const float k = (head.z - spine.z) / (1.712f - 1.213f);"), "AutoMesh scale changed");
  assert.ok(
    header.includes(
      'a.profile = body_shape::Profile{ "auto", { offset, { k, k, k } }, { offset, { k, k, k } }, { -2, -2, -0.3f }, { 2, 2, 2.5f } };',
    ),
    "AutoMesh profile coefficients changed",
  );
  assert.ok(header.includes("float breast = std::max(0.0f, vals.Get(\"BreastSize\"));"), "BreastSize floor changed");
  assert.ok(header.includes("float butt = std::max(0.0f, vals.Get(\"ButtSize\"));"), "ButtSize floor changed");
});

test("T2 deliverables stay inside the whitelist and only the pivot fix differs in Model2", { skip: !!SOURCE_REV }, () => {
  const delivered = git("diff", "--name-only", "--no-renames", BASE).split(/\r?\n/).filter(Boolean);
  for (const rel of REQUIRED_T2) {
    assert.ok(existsSync(join(repoRoot, rel)), rel + " must exist");
  }
  const stray = delivered.filter((rel) => !ALLOWED_PATHS.has(rel) && !rel.startsWith(TASK_PREFIX));
  assert.deepEqual(stray, [], "delivered files outside the r24 whitelist");
  const banned = delivered.filter((rel) => FORBIDDEN.some((re) => re.test(rel)));
  assert.deepEqual(banned, [], "unrelated HD/Gx/render files must have zero diff");
  const untracked = git("ls-files", "--others", "--exclude-standard", "--", "Engine", "WoW", "Tools", "docs")
    .split(/\r?\n/).filter(Boolean);
  const untrackedStray = untracked.filter((rel) => !ALLOWED_PATHS.has(rel) && !rel.startsWith(TASK_PREFIX));
  assert.deepEqual(untrackedStray, [], "untracked product files outside the r24 whitelist");
  const modelDiff = git("diff", "--name-only", "--no-renames", BASE, "--", "Engine/Source/Model2")
    .split(/\r?\n/).filter(Boolean).sort();
  assert.deepEqual(modelDiff, ["Engine/Source/Model2/M2Model.cpp"],
    "only M2Model.cpp (BindAxisScale pivot fix) may differ; the reverted vertex-index edits stay reverted");
});

// BodyShape BindAxisScale scales about the rest pivot, which the already-scaled parent chain moved away
// from: child joints compound and blended seams tear. The fix pins the joint's animated world position.
test("BindAxisScale scales about the animated joint position, not the rest pivot", () => {
  const model = sourceAt("Engine/Source/Model2/M2Model.cpp");
  const body = blockOf(model, "void CM2Model::AnimateMTUnsafe(");
  assert.match(body, /bool bindAxisScale = false;/, "bindAxisScale marker missing");
  assert.match(body, /animLinear = local;/, "animation-only local matrix must be captured before procedural");
  assert.match(body, /bindAxisScale = true;/, "bindAxisScale marker must be set in the 0x100 branch");
  assert.ok(
    body.includes("C3Vector joint = (restPivot * animLinear + (offset - restPivot)) * *parentMatrix;"),
    "joint world position (animated pivot through the parent chain) missing",
  );
  assert.ok(
    body.includes("C3Vector at = joint * boneMatrix;"),
    "current world position of the joint missing",
  );
  assert.match(body, /boneMatrix\.d0 \+= joint\.x - at\.x;/, "fixed-point translation correction missing");
  assert.ok(
    body.indexOf("if (bindAxisScale)") > body.indexOf("boneMatrix = local * *parentMatrix;"),
    "correction must shift the final bone matrix translation after the parent multiply",
  );
});


test("Esteria geometry bin carries 28 skins and all skin bone bytes are local", () => {
  const bin = readFileSync(join(repoRoot, "races-extras", "assets", "client_root", "EsteriaAppearanceGeometry.bin"));
  assert.equal(bin.toString("latin1", 0, 4), "EAGM");
  const count = bin.readUInt32LE(8);
  assert.equal(count, 28, "geometry bin entry count");
  const rows = [];
  let off = 12;
  let maxByte = 0;
  for (let i = 0; i < count; i++) {
    const name = bin.toString("latin1", off, off + 128).split("\0")[0];
    off += 128;
    const length = bin.readUInt32LE(off);
    off += 4;
    assert.ok(off + length <= bin.length, "truncated geometry skin " + name);
    const skin = bin.subarray(off, off + length);
    off += length;
    assert.equal(skin.toString("latin1", 0, 4), "SKIN", name + " magic");
    const vertexCount = skin.readUInt32LE(4);
    const boneCount = skin.readUInt32LE(20);
    const boneOffset = skin.readUInt32LE(24);
    assert.equal(boneCount, vertexCount, name + " slot/bone count");
    assert.ok(boneOffset >= 44 && boneOffset + boneCount * 4 <= skin.length, name + " bone table bounds");
    let rowMax = 0;
    for (let k = 0; k < boneCount * 4; k++) rowMax = Math.max(rowMax, skin[boneOffset + k]);
    rows.push({ name, slots: boneCount, maxByte: rowMax });
    maxByte = Math.max(maxByte, rowMax);
  }
  assert.equal(off, bin.length, "geometry bin trailing bytes");
  assert.equal(new Set(rows.map((r) => r.name)).size, 28, "geometry entry names must be unique");
  assert.deepEqual(rows.filter((r) => /highmountaintauren/i.test(r.name)).map((r) => [r.name.split("\\").pop().replace(/\.m2$/, ""), r.slots, r.maxByte]),
    [["highmountaintaurenmale", 59613, 65], ["highmountaintaurenfemale", 51697, 64]]);
  assert.ok(rows.every((r) => r.maxByte < 128 && r.maxByte <= 73), "every local skin bone byte must stay <= 73");
  assert.equal(maxByte, 73, "drakonid holds the documented ceiling");
  assert.equal(rows.find((r) => /drakonid/i.test(r.name)).maxByte, 73);
});

test("audit_skin_binding exposes the read-only public API and reuse parse_m2", () => {
  const py = readRepo("Tools/coa/audit_skin_binding.py");
  for (const fn of ["load_m2", "load_skin_from_geometry_bin", "load_skin_file", "audit_skin", "main"]) {
    assert.match(py, new RegExp("^def " + fn + "\\(", "m"), "missing public function " + fn);
  }
  assert.match(py, /--self-test/, "self-test flag missing");
  assert.match(py, /from \.audit_cape_chains import parse_m2|from audit_cape_chains import parse_m2/, "must reuse audit_cape_chains.parse_m2");
  assert.doesNotMatch(py, /def parse_m2\(/, "must not duplicate the M2 parser");
  assert.doesNotMatch(py, /^\s*(import|from)\s+(ctypes|requests|numpy|PIL)\b/m, "standard library only");
  assert.doesNotMatch(py, /open\([^)]*,\s*["'][wax+]/, "audit tool must be read-only");
  assert.match(py, /pairedMismatch/, "audit output field pairedMismatch missing");
  assert.match(py, /maxSkinByte/, "audit output field maxSkinByte missing");
  assert.ok(
    existsSync(join(repoRoot, "Tools/coa/tests/test_r24_skin_binding_audit.py")),
    "python regression test must exist",
  );
});
