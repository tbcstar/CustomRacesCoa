import { test } from "node:test";
import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { dirname, join } from "node:path";
import { existsSync, readFileSync } from "node:fs";
import { longestRun, LIMIT } from "../comment_budget.mjs";

const repoRoot = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (...parts) => readFileSync(join(repoRoot, ...parts), "utf8");
const git = (...args) => execFileSync("git", args, { cwd: repoRoot, encoding: "utf8", maxBuffer: 64 * 1024 * 1024 });

// The commit r21 is measured against; the change stays uncommitted until acceptance.
const BASE = "304a19b2";
const TASK_PREFIX = "docs/teamflow/20261220-r21-spring-cloak-physics/";

const FILES = {
  cape: ["Engine", "Source", "Retail", "CapePhysics.h"],
  rig: ["Engine", "Source", "Retail", "CapePhysicsRig.h"],
  model: ["Engine", "Source", "Model2", "M2Model.h"],
  unit: ["WoW", "Source", "Object", "ObjectClient", "Unit_C.cpp"],
  cvar: ["WoW", "Source", "Client_CVar.cpp"],
  client: ["WoW", "Source", "Client.cpp"],
  tests: ["CoA", "Tests", "CapePhysicsTests.cpp"],
};
const cape = read(...FILES.cape);
const rig = read(...FILES.rig);
const modelH = read(...FILES.model);
const unit = read(...FILES.unit);
const cvar = read(...FILES.cvar);
const client = read(...FILES.client);
const tests = read(...FILES.tests);

const NAMES = ["enabled", "hz1", "hz2", "hz3", "hz4", "hz5", "zeta", "gain", "heightPower", "maxBack", "maxForward", "maxSide", "windMix", "windMax", "worldMix", "turnMix", "flare", "customFlare"];
const DEFAULTS = {
  enabled: true,
  hz: [3.2, 2.8, 2.4, 2.1, 1.9],
  zeta: 0.42,
  gain: 2.0,
  heightPower: 1.6,
  maxBack: 0.30,
  maxForward: 0.012,
  maxSide: 0.10,
  windMix: 0.045,
  windMax: 0.22,
  worldMix: 0.10,
  turnMix: 0.6,
  flare: 0.0,
  customFlare: 0.82,
};

const TESTS = ["DefaultsMatchUpstream", "DetectChainOk", "DetectRequiresFiveKeys", "DetectRejectsBrokenParent", "DetectRejectsPivotGeometry", "DetectFirstDuplicateKeyWins", "NoChainNoWrites", "ReleaseClearsOnly0x80", "ReleaseResetsSprings", "BoneCountChangeReDetects", "ModelSwapResetsState", "HardLimitsForwardBack", "PerLinkAngleAtMost07", "FramerateIndependence", "LongFrameNoKick", "ZeroInputStatic", "NoNanOnExtremeInput", "AppendedGetsCustomFlare", "PlainChainFlareZero", "DepthWeighting", "WindSignAndTurnKick", "WithinRangeBoundary", "VisiblePredicateTable", "SetCommandBadInputKeepsState", "SetCommandApplies"].map((name) => "CapePhysics" + name);

const ALLOWED = new Set([
  "Engine/Source/Retail/CapePhysics.h",
  "Engine/Source/Retail/CapePhysicsRig.h",
  "Engine/Source/Model2/M2Model.h",
  "WoW/Source/Object/ObjectClient/Unit_C.cpp",
  "WoW/Source/Client_CVar.cpp",
  "WoW/Source/Client.cpp",
  "CoA/Tests/CapePhysicsTests.cpp",
  "Tools/coa/audit_cape_chains.py",
  "Tools/coa/tests/test_cape_audit.py",
  "Tools/__tests__/cape_r21_contract.test.mjs",
  "Tools/comment_budget.json",
]);
const REQUIRED = [
  ...ALLOWED,
  TASK_PREFIX + "PRD.md",
  TASK_PREFIX + "TECHNICAL.md",
  TASK_PREFIX + "CAPE-AUDIT.md",
  TASK_PREFIX + "cape-audit.json",
  TASK_PREFIX + "VERIFY-GUIDE.md",
];
const FORBIDDEN = /(^|\/)HD\/|Engine\/Source\/Gx\/|WorldFrame\.cpp$|HdStages|hdPostfxFogRef|(^|\/)Shaders\/|(^|\/)ThirdParty\/|\.(mpq|m2|blp|skin)$/i;

// Allman-formatted C++ closes a top-level definition with a lone column-0 brace.
function blockOf(source, signature) {
  const escaped = signature.replace(/[.*+?^{}()|[\]\\$]/g, "\\$&");
  const match = new RegExp(escaped + "\\s*\\{").exec(source);
  assert.ok(match, "missing definition: " + signature);
  const open = source.indexOf("{", match.index);
  const end = source.indexOf("\n}", open);
  assert.ok(end > open, "unclosed definition: " + signature);
  return source.slice(open, end + 2);
}

function changedPaths() {
  const tracked = git("diff", "--name-only", BASE).split(/\r?\n/).filter(Boolean);
  const untracked = git("ls-files", "--others", "--exclude-standard").split(/\r?\n/).filter(Boolean);
  return [...new Set([...tracked, ...untracked])].sort();
}

test("coaCapePhysics is a flags=0 cvar defaulting to 0, registered after HD fog", () => {
  assert.match(rig, /CVar::Register\("coaCapePhysics",\s*"(?:[^"\\]|\\.)*",\s*0,\s*"0",/);
  assert.ok(!/Config\.wtf/.test(rig + cape), "cape controls must not write Config.wtf");
  const body = blockOf(cvar, "void ClientRegisterConsoleCommands()");
  const fog = body.indexOf("HD::Fog::RegisterCVars();");
  const reg = body.indexOf("CapePhysics::RegisterCVar();");
  assert.ok(fog >= 0, "HD::Fog::RegisterCVars() must remain in ClientRegisterConsoleCommands");
  assert.ok(reg > fog, "CapePhysics::RegisterCVar() must follow HD::Fog::RegisterCVars()");
  const master = rig.slice(rig.indexOf("inline bool MasterEnabled()"));
  assert.match(master, /CVar::LookupRegistered\("coaCapePhysics"\)/);
  assert.match(master, /m_intValue\s*!=\s*0/);
});

test("coaCapeSet exposes exactly the 18 upstream names in table order", () => {
  assert.match(rig, /SettingCount\s*=\s*18;/);
  const block = rig.match(/static const SettingRow rows\[SettingCount\]\s*=\s*\{([\s\S]*?)\n\s*\};/);
  assert.ok(block, "coaCapeSet setting table not found");
  const names = [...block[1].matchAll(/\{\s*"([A-Za-z0-9]+)"/g)].map((m) => m[1]);
  assert.deepEqual(names, NAMES);
  assert.equal(new Set(names).size, 18);
  assert.match(rig, /ConsoleCommandRegister\("coaCapeSet",\s*&CommandCapeSet,\s*CATEGORY_DEBUG/);
});

test("coaCapeSet is registered after timingInfo in InitializeGlobal", () => {
  const body = blockOf(client, "bool InitializeGlobal()");
  const timing = body.indexOf('ConsoleCommandRegister("timingInfo"');
  const command = body.indexOf("CapePhysics::RegisterCommands();");
  assert.ok(timing >= 0, "timingInfo registration must remain");
  assert.ok(command > timing, "CapePhysics::RegisterCommands() must follow timingInfo");
  assert.equal(client.split("CapePhysics::RegisterCommands();").length - 1, 1);
});

test("CapePhysics defaults match the upstream table", () => {
  const block = cape.match(/struct Settings\s*\{([\s\S]*?)\n\};/);
  assert.ok(block, "Settings struct not found");
  const parsed = {};
  for (const line of block[1].split(/\r?\n/)) {
    const m = line.match(/\b(?:float|bool)\s+(\w+)(?:\[5\])?\s*=\s*([^;]+);/);
    if (!m) continue;
    const token = m[2].trim().replace(/f$/, "");
    if (m[1] === "hz") parsed.hz = token.replace(/[{}]/g, "").split(",").map((v) => Number(v.trim().replace(/f$/, "")));
    else if (token === "true" || token === "false") parsed[m[1]] = token === "true";
    else parsed[m[1]] = Number(token);
  }
  assert.deepEqual(parsed, DEFAULTS);
  assert.match(cape, /inline constexpr uint32_t Links = 5;/);
  assert.match(cape, /inline constexpr uint32_t FirstKey = 36;/);
  assert.match(cape, /inline constexpr uint32_t ProcedurallyDriven = 0x80;/);
  assert.match(cape, /inline constexpr float RangeYards = 45\.0f;/);
});

test("CapePhysics core stays pure and never touches culled, 0x100, or BodyShape state", () => {
  for (const [name, text] of [["CapePhysics.h", cape], ["CapePhysicsRig.h", rig]]) {
    assert.ok(!/m_culled|QueryObjectVisible/.test(text), name + " must not use culling as invisibility");
    assert.ok(!/0x100(?![0-9a-fA-F])/.test(text), name + " must not claim the 0x100 bone flag");
    assert.ok(!/Appliers|#include\s*[<"][^">]*BodyShape/.test(text), name + " must keep its own State table");
    assert.ok(!/Config\.wtf/.test(text), name + " must not write Config.wtf");
  }
  assert.ok(!/#include\s+"[^"]*Console/.test(cape), "CapePhysics.h must stay free of console headers");
  assert.ok(!/\bCVar\b|\bConsoleCommandRegister\b/.test(cape), "CapePhysics.h must stay a pure algorithm header");
  assert.match(rig, /inline std::map<CM2Model\*, State>& States\(\)/);
  assert.match(rig, /inline void Forget\(CM2Model\* model\)/);
});

test("cape writes only the 0x80 procedural slot and Release clears only that flag", () => {
  const relStart = cape.indexOf("inline void Release(Model* model, State& s)");
  assert.ok(relStart > 0, "Release not found");
  const release = cape.slice(relStart, cape.indexOf("\n}", relStart) + 2);
  assert.match(release, /SetBoneFlagsByIndex\(s\.bone\[k\], 0, ProcedurallyDriven\)/);
  assert.ok(!release.includes("SetBoneProceduralTransformByIndex"), "Release must not write a transform");
  assert.match(cape, /SetBoneProceduralTransformByIndex\(s\.bone\[k\], RotationMatrix\(w\[k\]\)\)/);
  assert.match(cape, /SetBoneFlagsByIndex\(s\.bone\[k\], ProcedurallyDriven, ProcedurallyDriven\)/);
});

test("the per-unit hook gates on master switch, range, and visibility without m_culled", () => {
  const body = blockOf(unit, "void CapePhysics::OnUnitPreAnimate(CGUnit_C* unit, const C44Matrix* spineTwist)");
  assert.match(body, /if \(!MasterEnabled\(\) && States\(\)\.empty\(\)\) return;/);
  assert.match(body, /WithinRange\(/);
  assert.match(body, /TYPE_PLAYER/);
  assert.match(body, /VisibleForPhysics\(/);
  assert.match(body, /m_staticFlags\s*&\s*0x4\b/);
  assert.match(body, /m_modelFlags\s*&\s*0x100000\b/);
  assert.match(body, /m_alpha\b/);
  assert.match(body, /m_alphaScale\b/);
  assert.match(body, /m_fadeAlpha\b/);
  assert.match(body, /SecondsNow\(\)/);
  assert.match(body, /Config\(\)\.enabled/);
  assert.match(body, /Update\(model, s, run/);
  assert.match(body, /Release\(model,/);
  assert.ok(!/m_culled|QueryObjectVisible/.test(body), "visibility must not use m_culled");
});

test("PreAnimate runs the cape hook once for all units, after BodyShape and before RotateWheels", () => {
  const pre = blockOf(unit, "void CGUnit_C::PreAnimate(CGWorldFrame* frame)");
  const shape = pre.indexOf("BodyShape::ApplyEdited(");
  const hook = pre.indexOf("CapePhysics::OnUnitPreAnimate(this,");
  const wheels = pre.indexOf("this->RotateWheels();");
  assert.ok(shape >= 0 && hook > shape && wheels > hook, "hook must sit between BodyShape and RotateWheels");
  assert.match(pre.slice(shape, hook), /\}\s*$/, "hook must be outside the local-player BodyShape block");
  const call = pre.slice(hook, pre.indexOf(";", hook) + 1);
  assert.match(call, /CapePhysics::OnUnitPreAnimate\(this,\s*twistSet\[0\]\s*\?\s*&twistBase\[0\]\s*:\s*nullptr\)/);
  assert.equal(pre.split("CapePhysics::OnUnitPreAnimate(").length - 1, 1);
});

test("M2Model exposes one animated-matrix accessor reading m_boneMatrices", () => {
  assert.equal(modelH.split("GetBoneAnimatedMatrix").length - 1, 1);
  const body = blockOf(modelH, "bool GetBoneAnimatedMatrix(uint32_t index, C44Matrix& out)");
  assert.match(body, /index >= GetBoneCount\(\)/);
  assert.match(body, /m_boneMatrices == nullptr/);
  assert.match(body, /out = m_boneMatrices\[index\];/);
  assert.match(body, /return true;/);
  const diff = git("diff", "--unified=0", BASE, "--", "Engine/Source/Model2/M2Model.h");
  const added = diff.split(/\r?\n/).filter((l) => l.startsWith("+") && !l.startsWith("+++")).map((l) => l.slice(1));
  assert.equal(added.filter((l) => l.includes("m_boneMatrices")).length, 2, "only the accessor may read m_boneMatrices");
  assert.ok(!added.some((l) => /Animate\(|static\s+std::/.test(l)), "no extra matrix table or Animate call");
});

test("CapePhysicsTests covers the technical test roster", () => {
  const actual = [...tests.matchAll(/COA_TEST\((\w+)\)/g)].map((m) => m[1]);
  for (const name of TESTS) assert.ok(actual.includes(name), "missing COA_TEST " + name);
  assert.equal(new Set(actual).size, actual.length, "duplicate COA_TEST names");
});

test("the r21 diff stays on the whitelist and leaves HD, Vulkan, r18-r20 and assets untouched", () => {
  const changed = changedPaths();
  const stray = changed.filter((f) => !ALLOWED.has(f) && !f.startsWith(TASK_PREFIX));
  assert.deepEqual(stray, [], "paths outside the r21 whitelist: " + stray.join(", "));
  const banned = changed.filter((f) => FORBIDDEN.test(f));
  assert.deepEqual(banned, [], "forbidden r21 surface: " + banned.join(", "));
  const missing = REQUIRED.filter((f) => !changed.includes(f));
  assert.deepEqual(missing, [], "expected r21 change missing: " + missing.join(", "));
});

test("no new model or archive assets enter the diff", () => {
  const assets = changedPaths().filter((f) => /\.(mpq|m2|blp|skin)$/i.test(f));
  assert.deepEqual(assets, []);
});

test("the AC-5 audit artifacts stay machine-readable and name eligible models", () => {
  assert.ok(existsSync(join(repoRoot, TASK_PREFIX, "CAPE-AUDIT.md")));
  const audit = JSON.parse(read(TASK_PREFIX, "cape-audit.json"));
  assert.ok(Array.isArray(audit.rows) && audit.rows.length > 0);
  assert.ok(Array.isArray(audit.eligible));
  assert.equal(audit.eligible.length, audit.summary.eligibleCount);
  assert.equal(audit.rows.filter((r) => r.kind === "model").length, audit.summary.modelsScanned);
  assert.equal(audit.rows.filter((r) => r.eligible === true).length, audit.eligible.length);
  const guide = read(TASK_PREFIX, "VERIFY-GUIDE.md");
  assert.match(guide, /Slime Giant|Venthyr|Thin Human/);
  assert.match(guide, /待人工实机验证/);
});

test("VERIFY-GUIDE has at most six reversible steps ending back at the default", () => {
  const guide = read(TASK_PREFIX, "VERIFY-GUIDE.md");
  const steps = [...guide.matchAll(/^## 步骤\s*(\d+)/gm)].map((m) => Number(m[1]));
  assert.ok(steps.length >= 1 && steps.length <= 6, "expected 1..6 steps, got " + steps.length);
  assert.deepEqual(steps, steps.map((_, i) => i + 1), "steps must be numbered 1..N");
  for (const needle of ["/console coaCapePhysics 1", "/console coaCapePhysics 0", "/console coaCapeSet", "0.82", "Config.wtf"]) {
    assert.ok(guide.includes(needle), "VERIFY-GUIDE must mention " + needle);
  }
});

test("new r21 sources fit the comment budget and are not grandfathered", () => {
  const budget = JSON.parse(read("Tools", "comment_budget.json"));
  const newFiles = [
    "Engine/Source/Retail/CapePhysics.h",
    "Engine/Source/Retail/CapePhysicsRig.h",
    "CoA/Tests/CapePhysicsTests.cpp",
    "Tools/__tests__/cape_r21_contract.test.mjs",
  ];
  for (const file of newFiles) {
    const source = file.startsWith("Tools/__tests__/") ? readFileSync(fileURLToPath(import.meta.url), "utf8") : read(file);
    const run = longestRun(source);
    assert.ok(run.max <= LIMIT, file + ":" + run.at + " has a " + run.max + "-line comment run (limit " + LIMIT + ")");
    assert.equal(budget[file], undefined, file + " must not be grandfathered in Tools/comment_budget.json");
  }
});
