import { test } from "node:test";
import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { dirname, join } from "node:path";
import { existsSync, readFileSync } from "node:fs";

const repoRoot = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
const BASE = "aa446694";
// Task folders of this lineage: r24, its r25 rework, and later requirements that extend the face.
const PREFIXES = [
  "docs/teamflow/20261221-r24/",
  "docs/teamflow/20261221-r25-r24-anchor-rework/",
  "docs/teamflow/20261221-r26-hairtex-nullguard/",
  "docs/teamflow/20261221-r27-mpq-read-nonfatal/",
  "docs/teamflow/20261221-r28-r27-login-av-regression/",
  "docs/teamflow/20261221-r29-r28-terrain-missing-fix/",
  "docs/teamflow/20261221-r30-vsync-default-off/",
  "docs/teamflow/20261221-r31-maxfps-defaults-300-60/",
  "docs/teamflow/20261221-r32-display-device-fallback/",
  "docs/teamflow/20261221-r33-realid-native-bridge/",
];
const inTaskFolder = (rel) => PREFIXES.some((pre) => rel.startsWith(pre));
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

// Authoritative face shared with the r25 gate: later requirements append their exact paths here.
const ALLOWED_PATHS = new Set([
  "Engine/Source/Model2/M2Model.cpp",
  "Engine/Source/Model2/M2Model.h",
  "Engine/Source/Model2/M2Shared.cpp",
  "Engine/Source/Retail/BodyShape.h",
  "Tools/coa/audit_skin_binding.py",
  "Tools/coa/tests/test_r24_skin_binding_audit.py",
  "Tools/coa/tests/test_character_component_null_guards.py",
  "Tools/__tests__/r24_body_shape_contract.test.mjs",
  "Tools/__tests__/r22_sky_contract.test.mjs",
  "Tools/comment_budget.json",
  "Tools/coa/check.bat",
  "Tools/WowClient/CMakeLists.txt",
  "docs/teamflow/memory.md",
  "WoW/Common/ComponentCore/CharacterComponent.cpp",
  // r27 mpq-read-nonfatal: only the read-failure degradation face.
  "CoA/Source/Modules/AttachFixes.cpp",
  "CoA/Source/Modules/AttachFixes.h",
  "CoA/Source/Modules/AttachFixesClient.cpp",
  "CoA/Source/Runtime/Logger.cpp",
  // r28 login-av regression: only the shared Gx log ABI boundary and its source test.
  "Engine/Source/Gx/CGxDevice/CGxDevice.h",
  "Engine/Source/Gx/CGxDevice/CGxDevice.cpp",
  "Engine/Source/Gx/CGxDeviceVulkan/CGxDeviceVulkan.cpp",
  "Engine/Source/Gx/CGxDeviceD3d9Ex/CGxDeviceD3d9Ex.cpp",
  "Engine/Source/Gx/CGxDeviceD3d/CGxDeviceD3d.cpp",
  "Tools/__tests__/r28_gxlog_noinline.test.mjs",
  // r28 closure: the HdSky call cast and the two r23 gates that re-pin that call line.
  "WoW/Source/WorldClient/HD/HdSky.cpp",
  "Tools/__tests__/r23_sky_fogfast_contract.test.mjs",
  "docs/teamflow/20261221-r23-hd-sky-fogfast-rework/scripts/check-r23-contract.mjs",
  "Engine/Source/BlizzardCore/SFile2-Core.cpp",
  "Engine/Source/BlizzardCore/SFile2-Core.h",
  "Engine/Source/BLPFile/blp.cpp",
  "Engine/Source/Services/AsyncFile.cpp",
  "WoW/Source/WorldClient/Map.cpp",
  "WoW/Source/WorldClient/MapArea.cpp",
  "WoW/Source/WorldClient/MapArea.h",
  "WoW/Source/WorldClient/MapLowDetail.cpp",
  "Tools/coa/tests/test_sfile_read_nonfatal.py",
  // r29 terrain missing: the real ADT header regression test (the gate lives under the task-folder prefix).
  "Tools/__tests__/r29_terrain_mver_contract.test.mjs",
  // r30 vsync default off: ConsoleDevice default seeds and the hwDetect preserve line only.
  "WoW/Source/ConsoleDevice/ConsoleDevice.cpp",
  "WoW/Source/ConsoleDevice/ConsoleDevice_CVar.cpp",
  "WoW/Source/ConsoleDevice/ConsoleDetect.cpp",
  "Tools/__tests__/r30_vsync_default_off.test.mjs",
  // r31 maxFPS/maxFPSBk default values: only the two registration defaults change.
  "Tools/__tests__/r31_maxfps_defaults.test.mjs",
  // r32 display-device fallback: pure policy module, its offline tests, GxLogFlush and console test wiring.
  "CoA/Tests/CMakeLists.txt",
  "CoA/Tests/DisplayFallbackPolicyTest.cpp",
  "Engine/Source/Gx/Gx.h",
  "Engine/Source/Gx/Gx.cpp",
  "WoW/Source/ConsoleDevice/DisplayFallbackPolicy.h",
  "WoW/Source/ConsoleDevice/DisplayFallbackPolicy.cpp",
  "Tools/__tests__/r32_display_fallback_contract.test.mjs",
  // r33 Real ID native bridge: Store change hook, command layer, pure policy, thin BN adapter + its offline tests,
  // the single GameUI mount point, and the addon's optional fallback layer.
  "CoA/Source/Modules/RealId/RealIdState.h",
  "CoA/Source/Modules/RealId/RealIdState.cpp",
  "CoA/Source/Modules/RealId/RealIdClient.h",
  "CoA/Source/Modules/RealId/RealIdClient.cpp",
  "CoA/Source/Modules/RealId/RealIdBridgePolicy.h",
  "CoA/Source/Modules/RealId/RealIdBattleNet.h",
  "CoA/Source/Modules/RealId/RealIdBattleNet.cpp",
  "CoA/Tests/RealIdBridgeTest.cpp",
  "WoW/Source/Ui/GameUI.cpp",
  "client/addons/CoARealID/Compat.lua",
  "client/addons/CoARealID/Chat.lua",
  "Tools/__tests__/realid_contract.test.mjs",
  "Tools/__tests__/realid_native_bridge.test.mjs",
]);
const REQUIRED_T1 = ["Engine/Source/Model2/M2Model.cpp", "Engine/Source/Model2/M2Shared.cpp"];
const REQUIRED_T2 = [
  "Tools/coa/audit_skin_binding.py",
  "Tools/coa/tests/test_r24_skin_binding_audit.py",
  "Tools/__tests__/r24_body_shape_contract.test.mjs",
];
const FORBIDDEN = [
  /^Engine\/Source\/WorldClient\/HD\//,
  /^(?!Engine\/Source\/Gx\/(?:CGxDevice\/(?:CGxDevice\.h|CGxDevice\.cpp)|CGxDeviceVulkan\/CGxDeviceVulkan\.cpp|CGxDeviceD3d9Ex\/CGxDeviceD3d9Ex\.cpp|CGxDeviceD3d\/CGxDeviceD3d\.cpp|Gx\.h|Gx\.cpp)$)Engine\/Source\/Gx\//,
  // BodyShape.h is no longer banned outright: r25 pins it to the twist anchor lines instead (see its own test).
  /HdFog|HdStages|Spirv\.inc|WorldFrame\.cpp|CapePhysics|hdPostfxFogRef/,
  /^(?!docs\/teamflow\/20261221-r23-hd-sky-fogfast-rework\/scripts\/check-r23-contract\.mjs$)docs\/teamflow\/2026(1220-r(19|20|21|22)|1221-r23)/,
  /^logs\//,
  /\.(out|log)$/,
  // Tools/WowClient/CMakeLists.txt (Lumenveil link fix) and CoA/Tests/CMakeLists.txt (r32 test wiring) are the allowed .txt sources; other .txt stay banned.
  /^(?!Tools\/WowClient\/CMakeLists\.txt$|CoA\/Tests\/CMakeLists\.txt$).*\.txt$/,
];

// Palette semantics: data m_indices are model-global; the shader uploads only min(boneCount, 75) boneCombos
// entries, so the vertex buffer must hold the section-local skin->m_bones[j] byte (dropping it leaves globals).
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

test("BodyShape sliders and AutoMesh coefficients are unchanged and only the twist anchor/comment lines differ", { skip: !!SOURCE_REV }, () => {
  // r25 adds one anchor flag, so the file cannot be byte-pinned: a changed line must be an anchor line or a
  // comment trim (touching the file spends its grandfathering, so pre-existing 3-line runs come down to 2).
  const headerDiff = git("diff", "-U0", "--no-renames", BASE, "--", "Engine/Source/Retail/BodyShape.h").replace(/\r/g, "");
  const changed = headerDiff.split("\n").filter((l) => /^[+-]/.test(l) && !/^(\+\+\+|---)/.test(l));
  const ALLOWED_LINES = [
    /^[+-]\s*bool anchorPivot = false;\s*$/,
    /^[+-]\s*anchorPivot = true;\s*$/,
    /^[+-]\s*model->SetBoneProceduralTransformByIndex\(index, matrix(, anchorPivot)?\);\s*$/,
    /^[+-]\s*\/\//,
  ];
  const forced = changed.filter((l) => !ALLOWED_LINES.some((re) => re.test(l)));
  assert.deepEqual(forced, [], "BodyShape.h may only differ on the r25 twist anchor lines");
  assert.ok(changed.some((l) => /^\+\s*anchorPivot = true;\s*$/.test(l)), "the twist branch must ask for the anchor weld");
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
  const allowed = (rel) => ALLOWED_PATHS.has(rel) || inTaskFolder(rel);
  const stray = delivered.filter((rel) => !allowed(rel));
  assert.deepEqual(stray, [], "delivered files outside the registered r24 face");
  const banned = delivered.filter((rel) => FORBIDDEN.some((re) => re.test(rel)));
  assert.deepEqual(banned, [], "unrelated HD/Gx/render files must have zero diff");
  const untracked = git("ls-files", "--others", "--exclude-standard", "--", "Engine", "WoW", "Tools", "docs")
    .split(/\r?\n/).filter(Boolean);
  const untrackedStray = untracked.filter((rel) => !allowed(rel));
  assert.deepEqual(untrackedStray, [], "untracked product files outside the registered r24 face");
  const modelDiff = git("diff", "--name-only", "--no-renames", BASE, "--", "Engine/Source/Model2")
    .split(/\r?\n/).filter(Boolean).sort();
  assert.deepEqual(modelDiff, ["Engine/Source/Model2/M2Model.cpp", "Engine/Source/Model2/M2Model.h"],
    "only M2Model.cpp (anchor + twist weld) and its header (anchor intent slot) may differ; the reverted vertex-index edits stay reverted");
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
  // r24 anchored at `joint` and re-applied the parent chain; the rest pivot's image is the weld point.
  assert.ok(
    body.includes("C3Vector at = restPivot * boneMatrix;"),
    "the anchor must be the rest pivot's image, never the joint's",
  );
  assert.doesNotMatch(body, /C3Vector at = joint \* boneMatrix;/, "the r24 joint anchor is the defect being reverted");
  assert.match(body, /boneMatrix\.d0 \+= joint\.x - at\.x;/, "fixed-point translation correction missing");
  assert.ok(
    body.indexOf("if (bindAxisScale || anchorJoint)") > body.indexOf("boneMatrix = local * *parentMatrix;"),
    "correction must shift the final bone matrix translation after the parent multiply",
  );
});


// The twist frame is a post-multiplied procedural as well, so it leaves the parent chain exactly like the
// 0x100 scale path does. The writer declares the weld intent; cape and wheel writers keep the default.
test("the post-multiplied procedural path welds the joint only when the writer asks", () => {
  const model = sourceAt("Engine/Source/Model2/M2Model.cpp");
  const body = blockOf(model, "void CM2Model::AnimateMTUnsafe(");
  assert.match(body, /bool anchorJoint = false;/, "anchorJoint marker missing");
  assert.match(body, /animLinear = local;[\s\S]*?local \*= procedural;/,
    "the animation-only local matrix must be captured before the post multiply");
  assert.match(body, /anchorJoint = \(bone->m_proceduralFlags & 1\) != 0;/,
    "the post-multiplied path must honour the anchor intent bit");
  assert.doesNotMatch(body, /anchorJoint = true;/, "the engine may not infer the intent from the matrix");

  const header = readRepo("Engine/Source/Model2/M2Model.h");
  assert.match(header, /void SetBoneProceduralTransformByIndex\(uint32_t index, const C44Matrix& matrix, bool anchorPivot = false\);/,
    "the intent must default to false so every existing writer clears it");
  assert.match(header, /uint32_t m_proceduralFlags;/,
    "the intent lives in the procedural slot, not in the data-copied bone flags");

  const setter = blockOf(model, "void CM2Model::SetBoneProceduralTransformByIndex(");
  assert.match(setter, /bone->m_proceduralFlags = anchorPivot \? 1u : 0u;/,
    "the intent must be written together with the matrix, never inherited");
  const legacy = blockOf(model, "void CM2Model::SetBoneProceduralTransform(uint32_t boneId");
  assert.match(legacy, /bone->m_proceduralFlags = 0;/, "the boneId entry point must clear any stale intent");

  const shape = readRepo("Engine/Source/Retail/BodyShape.h");
  const twist = shape.slice(shape.indexOf("twistBase[t] * matrix"));
  assert.match(twist, /anchorPivot = true;/, "only the twist frame asks for the weld");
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
