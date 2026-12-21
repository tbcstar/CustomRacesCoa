import { test } from "node:test";
import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { dirname, join } from "node:path";
import { readFileSync } from "node:fs";

const ROOT = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
// R32_SOURCE_REV lets the same suite prove the contract is red on the pre-r32 baseline.
const SOURCE_REV = process.env.R32_SOURCE_REV || null;
const POLICY_H = "WoW/Source/ConsoleDevice/DisplayFallbackPolicy.h";
const POLICY_CPP = "WoW/Source/ConsoleDevice/DisplayFallbackPolicy.cpp";
const DETECT = "WoW/Source/ConsoleDevice/ConsoleDetect.cpp";
const GX_H = "Engine/Source/Gx/Gx.h";
const GX_CPP = "Engine/Source/Gx/Gx.cpp";
const CVAR = "WoW/Source/ConsoleDevice/ConsoleDevice_CVar.cpp";
const TEST_CPP = "CoA/Tests/DisplayFallbackPolicyTest.cpp";
const TESTS_CMAKE = "CoA/Tests/CMakeLists.txt";

const git = (...args) => execFileSync("git", args, { cwd: ROOT, encoding: "utf8", maxBuffer: 64 * 1024 * 1024 });
const readRepo = (rel) => readFileSync(join(ROOT, rel), "utf8").replace(/\r\n/g, "\n");
function sourceAt(rel) {
  if (!SOURCE_REV) return readRepo(rel);
  try {
    return git("show", SOURCE_REV + ":" + rel).replace(/\r\n/g, "\n");
  } catch {
    assert.fail(rel + " is missing at " + SOURCE_REV + " (r32 module not present on the baseline)");
  }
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

test("policy module exposes the pure decision contract with no OS or Gx dependency", () => {
  const h = sourceAt(POLICY_H);
  for (const needle of [
    "enum EDisplayPolicyDecision : int32_t {",
    "DisplayPolicy_DbHit = 0,", "DisplayPolicy_InferHit = 1,", "DisplayPolicy_Fallback = 2,", "DisplayPolicy_Fatal = 3,",
    "struct DisplayPolicyInput {", "bool adapterIdOk;", "bool adapterInferOk;", "bool displayAdapterPresent;", "bool exactHit;", "bool inferHit;",
    "struct DisplayPolicyDecision {", "EDisplayPolicyDecision decision;", "const char* branch;",
    "struct DisplayProbeLog {",
    "DisplayPolicyDecision DisplayFallbackDecide(const DisplayPolicyInput& input);",
    "bool DisplayVideoHwRecordSafe(const VideoHardwareRec& rec);",
    "void DisplayBuildSyntheticVideoHw(VideoHardwareRec& out);",
    "uint32_t DisplayFallbackVideoId();",
    "void DisplayFormatProbeLog(const DisplayProbeLog& probe, char* out, uint32_t size);",
  ]) {
    assert.ok(h.includes(needle), "policy header lost: " + needle);
  }
  const cpp = sourceAt(POLICY_CPP);
  assert.ok(cpp.includes(POLICY_H), "policy cpp must include its own header");
  assert.doesNotMatch(cpp, /#include[^\n]*(?:windows\.h|vulkan|Gx\.h|CGxDevice)/i, "policy module must stay free of Windows/Vulkan/Gx headers");
  assert.doesNotMatch(cpp, /\bGxLog\b|GxLogFlush|CGxDevice/, "policy module must not touch the Gx log implementation");
});

test("policy decision order is exact -> infer -> fallback -> fatal", () => {
  const cpp = sourceAt(POLICY_CPP);
  const decide = blockOf(cpp, "DisplayPolicyDecision DisplayFallbackDecide(");
  const iExact = decide.indexOf("if (input.exactHit)");
  const iInfer = decide.indexOf("if (input.inferHit)");
  const iFallbackOk = decide.indexOf("if (input.adapterIdOk || input.adapterInferOk || input.displayAdapterPresent)");
  const iFatal = decide.indexOf("return { DisplayPolicy_Fatal, \"fatal_no_device\" };");
  const iDbHit = decide.indexOf("return { DisplayPolicy_DbHit, \"db_hit\" };");
  const iInferHit = decide.indexOf("return { DisplayPolicy_InferHit, \"infer_hit\" };");
  assert.ok(iExact >= 0 && iDbHit > iExact, "exactHit must return DbHit/db_hit");
  assert.ok(iInfer >= 0 && iInferHit > iInfer, "inferHit must return InferHit/infer_hit");
  assert.ok(iExact < iInfer, "exactHit must be checked before inferHit");
  assert.ok(iFallbackOk > iInfer, "fallback must be checked after the two hit levels");
  assert.ok(iFatal > iFallbackOk, "fatal must be the last branch");
  assert.ok(decide.includes("return { DisplayPolicy_Fallback, \"fallback\" };"));
});

test("policy validates fallback record bounds and builds a safe synthetic record", () => {
  const cpp = sourceAt(POLICY_CPP);
  const safe = blockOf(cpp, "bool DisplayVideoHwRecordSafe(");
  for (const bound of ["rec.m_farclipIdx, 0, 4", "rec.m_detailDoodadDensityIdx, 0, 3", "rec.m_animatingDoodadIdx, 0, 1", "rec.m_waterLodidx, 0, 1", "rec.m_particleDensityIdx, 0, 3", "rec.m_unitDrawDistIdx, 0, 3", "rec.m_smallCullDistIdx, 0, 3", "rec.m_resolutionIdx, 0, 6"]) {
    assert.ok(safe.includes(bound), "record safety bound missing: " + bound);
  }
  assert.ok(safe.includes("rec.m_oglOverrides != nullptr") && safe.includes("rec.m_d3DOverrides != nullptr"));
  const synth = blockOf(cpp, "void DisplayBuildSyntheticVideoHw(");
  assert.ok(synth.includes("out.m_id = 1;"));
  assert.ok(synth.includes("out.m_vendorID = 0xFFFF;"));
  assert.ok(synth.includes("out.m_resolutionIdx = 4;"));
  assert.ok(synth.includes("out.m_oglOverrides = \"\";") && synth.includes("out.m_d3DOverrides = \"\";"));
  for (const field of ["m_id", "m_vendorID", "m_deviceID", "m_farclipIdx", "m_terrainLoddistIdx", "m_terrainShadowLod", "m_detailDoodadDensityIdx", "m_detailDoodadAlpha", "m_animatingDoodadIdx", "m_trilinear", "m_numLights", "m_specularity", "m_waterLodidx", "m_particleDensityIdx", "m_unitDrawDistIdx", "m_smallCullDistIdx", "m_resolutionIdx", "m_baseMipLevel", "m_oglOverrides", "m_d3DOverrides", "m_fixLag", "m_multisample", "m_atlasdisable"]) {
    assert.ok(synth.includes("out." + field + " ="), "synthetic record leaves field unset: " + field);
  }
  assert.match(cpp, /uint32_t DisplayFallbackVideoId\(\) \{\s*return 1;\s*\}/, "fallback video id must stay fixed at 1 (genericVideo convention)");
});

test("DisplayProbe log carries the full fixed field set with hex ids", () => {
  const cpp = sourceAt(POLICY_CPP);
  const fmt = blockOf(cpp, "void DisplayFormatProbeLog(");
  assert.ok(fmt.includes("DisplayProbe: branch=%s"));
  for (const field of ["branch=%s", "adapterIdRet=%d", "vid=0x%04X", "did=0x%04X", "dverHi=0x%08X", "dverLo=0x%08X", "driverSource=%s", "displayAdapterCount=%d", "displayPrimary=%d", "rawDeviceId=\\\"%s\\\"", "rawDeviceIdStatus=%s", "inferRet=%d", "inferVendor=0x%04X", "inferDid=0x%04X", "dbLoaded=%d", "dbNumRecords=%d", "dbReadFailed=%d", "setVideoIdxHit=%d", "matchStage=%s", "matchedVideoId=%u", "finalVideoId=%u", "videoHwSource=%s"]) {
    assert.ok(fmt.includes(field), "DisplayProbe format lost field: " + field);
  }
  assert.ok(fmt.includes("if (!out || size == 0)"), "formatter must guard null/short output buffers");
  const detect = sourceAt(DETECT);
  assert.ok(!detect.includes("DisplayProbe: branch="), "field formatting may only live in the policy module");
});

test("ConsoleDetect keeps SetVideoIdx semantics and the two-stage hit order", () => {
  const detect = sourceAt(DETECT);
  const setVideo = blockOf(detect, "static void SetVideoIdx(");
  assert.ok(setVideo.includes("if (hardware.m_videoDevice.m_vendorID == rec->m_vendorID && hardware.m_videoDevice.m_deviceID == rec->m_deviceID) {"));
  assert.ok(setVideo.includes("hardware.m_videoID = rec->m_id;"));
  assert.ok(!/0xFFFF|DisplayFallback|DisplayPolicy|vendorID\s*==\s*0x/i.test(setVideo), "SetVideoIdx must keep exact matching only");
  assert.equal((detect.match(/SetVideoIdx\(hardware\);/g) || []).length, 2, "SetVideoIdx must still be called exactly twice (exact then infer)");
  const adapterIdAt = detect.indexOf("GxAdapterID(hardware.m_videoDevice.m_vendorID");
  const firstSet = detect.indexOf("SetVideoIdx(hardware);");
  const inferAt = detect.indexOf("GxAdapterInfer(hardware.m_videoDevice.m_deviceID);");
  const secondSet = detect.indexOf("SetVideoIdx(hardware);", firstSet + 1);
  assert.ok(adapterIdAt >= 0 && adapterIdAt < firstSet, "exact SetVideoIdx must run after GxAdapterID");
  assert.ok(firstSet < inferAt && inferAt < secondSet, "infer SetVideoIdx must run after GxAdapterInfer");
  assert.ok(detect.includes("in.exactHit = true;") && detect.includes("in.inferHit = true;"));
  assert.ok(detect.includes("DisplayFallbackDecide(in)"));
});

test("fatal box is reachable only from the Fatal branch after GxLogFlush", () => {
  const detect = sourceAt(DETECT);
  assert.equal((detect.match(/ShowFatalMessageBox\(11,/g) || []).length, 1, "the r32 display fatal box must have exactly one call site");
  const fatal = blockOf(detect, "if (decision.decision == DisplayPolicy_Fatal)");
  assert.ok(fatal.includes('ShowFatalMessageBox(11, "Failed to find a suitable display device.  Exiting program.");'), "fatal wording changed");
  const logAt = fatal.indexOf("LogDisplayProbe(probe);");
  const flushAt = fatal.indexOf("GxLogFlush();");
  const boxAt = fatal.indexOf("ShowFatalMessageBox(11,");
  assert.ok(logAt >= 0, "fatal branch must log DisplayProbe first");
  assert.ok(flushAt > logAt, "fatal branch must flush after writing DisplayProbe");
  assert.ok(boxAt > flushAt, "fatal box must come after the explicit log flush");
  const idx = detect.indexOf("if (decision.decision == DisplayPolicy_Fatal)");
  const prior = detect.slice(Math.max(0, idx - 400), idx);
  assert.ok(prior.includes("DisplayFallbackDecide(in)"), "fatal branch must be driven by the pure policy decision");
});

test("fallback assigns the generic/synthetic record, logs, flushes and suppresses the changed prompt", () => {
  const detect = sourceAt(DETECT);
  const fb = blockOf(detect, "else if (decision.decision == DisplayPolicy_Fallback)");
  assert.ok(fb.includes("PickFallbackRecord(&fallbackId, &source);"));
  assert.ok(fb.includes("hardware.m_videoID = fallbackId;"));
  assert.ok(fb.includes("hardware.m_videoHw = const_cast<VideoHardwareRec*>(rec);"));
  assert.ok(fb.includes("s_usedDisplayFallback = true;"));
  assert.ok(fb.includes("LogDisplayProbe(probe);") && fb.includes("GxLogFlush();"));
  assert.ok(!fb.includes("ShowFatalMessageBox"), "fallback must not show the fatal box");
  assert.ok(fb.indexOf("LogDisplayProbe(probe);") < fb.indexOf("GxLogFlush();"), "fallback flush must follow the probe log");
  assert.ok(fb.includes("probe.finalVideoId = hardware.m_videoID;"));
  const pick = blockOf(detect, "static const VideoHardwareRec* PickFallbackRecord(");
  assert.ok(pick.includes("{ 1, 168, 169, 170 }"), "generic fallback ids must be 1/168/169/170");
  assert.ok(pick.includes("rec->m_vendorID == 0xFFFF"), "DB generic record must be the 0xFFFF generic vendor");
  assert.ok(pick.includes("DisplayVideoHwRecordSafe(*rec)"), "DB fallback candidates must pass the record safety check");
  assert.ok(pick.includes("DisplayFallbackVideoId()") && pick.includes("DisplayBuildSyntheticVideoHw(s_synthetic)") && pick.includes('"synthetic"'));
  const save = blockOf(detect, "void ConsoleDetectSaveHardware(");
  assert.ok(save.includes("if (s_usedDisplayFallback) {\n        changed = false;\n    } else if ("), "fallback must bypass the Hardware changed prompt");
  const skipAt = save.indexOf("if (s_usedDisplayFallback)");
  const promptAt = save.indexOf("OsGuiMessageBox");
  assert.ok(skipAt >= 0 && skipAt < promptAt, "fallback suppression must precede the prompt");
  const normal = blockOf(detect, "} else {\n        probe.branch = decision.branch;");
  assert.ok(normal.includes("hardware.m_videoHw = hit;"), "normal hit must keep assigning the DB record");
});

test("r27 read-failure hook is observation-only and forwarded verbatim", () => {
  const detect = sourceAt(DETECT);
  const installAt = detect.indexOf("g_sfileReadFailedHook = VideoDbReadFailedHook;");
  const loadAt = detect.indexOf("g_videoHardwareDB.Load(__FILE__, __LINE__);");
  const restoreAt = detect.indexOf("g_sfileReadFailedHook = s_prevReadFailedHook;");
  assert.ok(installAt >= 0 && loadAt > installAt && restoreAt > loadAt, "hook must wrap only the VideoHardware.dbc Load window");
  const hook = blockOf(detect, "static void VideoDbReadFailedHook(");
  assert.ok(hook.includes("ContainsVideoHardwareDbc(name) && !s_videoDbReadFailed"));
  assert.ok(hook.includes("DisplayProbe: dbReadFailed file=VideoHardware.dbc archive="));
  assert.ok(hook.includes("GxLogFlush();"));
  assert.equal((hook.match(/s_videoDbReadFailed = true;/g) || []).length, 1, "read-failure flag must be set once");
  assert.ok(hook.includes("if (s_prevReadFailedHook) {\n        s_prevReadFailedHook(name, archive);\n    }"), "previous hook must be forwarded verbatim and unconditionally");
  const prevAt = hook.indexOf("s_prevReadFailedHook(name, archive);");
  assert.ok(hook.indexOf("s_videoDbReadFailed = true;") < prevAt, "observation must run before forwarding");
  assert.ok(!/return\s*;/.test(hook.slice(0, hook.indexOf("if (s_prevReadFailedHook)"))), "hook must never swallow the failure");
  assert.ok(detect.includes("s_videoDbReadFailed = false;") && detect.includes("s_usedDisplayFallback = false;"), "per-detect flags must reset");
});

test("GxLogFlush forwards SLogFlushAll and r30/r31 defaults are intact", () => {
  const gxh = sourceAt(GX_H);
  assert.equal((gxh.match(/void GxLogFlush\(\);/g) || []).length, 1, "Gx.h must declare GxLogFlush exactly once");
  const gx = sourceAt(GX_CPP);
  const flush = blockOf(gx, "void GxLogFlush()");
  assert.ok(flush.includes("SLogFlushAll();"), "GxLogFlush must forward to the storm flush");
  const cvar = sourceAt(CVAR);
  assert.ok(cvar.includes('s_cvGxVSync = CVar::Register("gxVSync", "vsync on or off", 3, "0", CVGxVSyncCallback, CATEGORY_GRAPHICS, false, nullptr, false);'), "r30 gxVSync default 0 reverted");
  assert.ok(cvar.includes('s_cvMaxFPS = CVar::Register("maxFPS", "Set FPS limit", 1, "300", CVGxMaxFPSCallback, CATEGORY_GRAPHICS, false, nullptr, false);'), "r31 maxFPS default 300 reverted");
  assert.ok(cvar.includes('s_cvMaxFPSBk = CVar::Register("maxFPSBk", "Set background FPS limit", 1, "60", CVGxMaxFPSBkCallback, CATEGORY_GRAPHICS, false, nullptr, false);'), "r31 maxFPSBk default 60 reverted");
  assert.doesNotMatch(cvar, /"gxVSync", "vsync on or off", 3, "1"/, "old gxVSync default 1 still present");
});

test("CoATests registers the nine offline DisplayFallback policy tests", () => {
  const testCpp = sourceAt(TEST_CPP);
  for (const name of ["DisplayFallback_ExactHit", "DisplayFallback_InferHit", "DisplayFallback_UnknownVideoCardStillStarts", "DisplayFallback_AdapterIdZeroButDisplayPresent", "DisplayFallback_InferOkNoHit", "DisplayFallback_NoDeviceIsFatal", "DisplayFallback_SyntheticRecordIsSafe", "DisplayFallback_RejectsUnsafeRecord", "DisplayFallback_ProbeLogFields"]) {
    assert.ok(testCpp.includes("COA_TEST(" + name + ")"), "missing offline test: " + name);
  }
  const cmake = sourceAt(TESTS_CMAKE);
  assert.ok(cmake.includes("WoW/Source/ConsoleDevice/DisplayFallbackPolicy.cpp"), "CoATests must compile the pure policy module directly");
});

test("DisplayProbe is written once per branch and never inside a frame loop", () => {
  const detect = sourceAt(DETECT);
  assert.equal((detect.match(/LogDisplayProbe\(probe\);/g) || []).length, 3, "probe logging must sit only in the fatal/fallback/normal hit branches");
  const logger = blockOf(detect, "static void LogDisplayProbe(");
  assert.ok(logger.includes("char line[2048];"));
  assert.ok(logger.includes("DisplayFormatProbeLog(probe, line, sizeof(line));"));
  assert.ok(logger.includes('GxLog("%s", line);'));
  assert.ok(!/for\s*\(|while\s*\(|OnUpdate|Frame/.test(logger), "probe logger must not loop per frame");
});
