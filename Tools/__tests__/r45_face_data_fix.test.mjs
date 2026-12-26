import { test } from "node:test";
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { createHash } from "node:crypto";
import { createReadStream, existsSync, mkdtempSync, readFileSync, rmSync, statSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
const TASK_DIR = "docs/teamflow/20261226-r45-r44-face-data-fix";
const R44_DIR = "docs/teamflow/20261226-r44-original-races-face";
const R43_DIR = "docs/teamflow/20261225-r43-shapeshift-lua-fallback";
const PROBE_SCRIPT = join(ROOT, TASK_DIR, "scripts", "r45_face_flags_probe.py");
const GATE_SCRIPT = join(ROOT, TASK_DIR, "scripts", "r45_face_flags_gate.py");
const APPLY_SCRIPT = join(ROOT, TASK_DIR, "scripts", "r45_apply_face_flags.py");
const PROBE_ARTIFACT = join(ROOT, TASK_DIR, "artifacts", "r45_face_flags_probe.json");
const LAYER_ARTIFACT = join(ROOT, TASK_DIR, "artifacts", "r45_layer_probe.json");
const R44_ARTIFACT = join(ROOT, R44_DIR, "artifacts", "r44_layer_probe.json");

const PYTHON = process.env.R45_PYTHON || "python";
const LIVE_DATA = process.env.R45_LIVE_DATA || "D:/Game/ascension-live - 副本/Data";
const BASELINE_DATA = process.env.R45_BASELINE_DATA || "D:/Game/ascension-live/Data";
const LIVE_ARCHIVE = process.env.R45_LIVE_ARCHIVE || join(LIVE_DATA, "patch-ZZZZZ.mpq");

const BASELINE_DBC_SHA = "e33f3732f5a85046279de03b77cd94836d5d31f9f159ae9c924bc32bcad56a6e";
const PRE_FIX_ARCHIVE_SHA = "ce3f0a11d929010f9d748f038aae7496ef113e6f542e7ccb5a51eb5aa4b089c3";
const POST_FIX_ARCHIVE_SHA = "85c8ddb52739a96a4e31917a6c38f24aa5873275f07556b8217e8f02124973e7";
const R44_FROZEN_SHA = "56abb25175cc2bdb73941849b11fb77fdfb16cc3f8057d1257f7065337cd451f";
const R43_UIPARENT_SHA = "e2b01a24a4f51d4a812bdab9dfbe5d9b86e8f0ca3aba2cbfc23200badf6c0a20";
const R43_UIPARENT_BASELINE_SHA = "9004412f464a6622265f45d95cd1e0ff3834ecf61c90d5eac3636bd30e9cf399";
const UIPARENT_MEMBER_SIZE = 129270;

const BASELINE_HISTOGRAM = { "0": 214, "1": 6682, "2": 17, "4": 174, "5": 5765, "6": 29, "8": 26, "9": 30, "13": 20 };
const BASELINE_SELECTION = { "0": 6682, "1": 5765, "2": 6699, "3": 5794, "4": 12957, "5": 6913, "6": 5968 };
const NON_FACE_DIGEST = {
  live: "25e59abd47ec8b41aa678c9d5a3e4f6c72fc39bb137c119389254eb82e96407a",
  baseline: "1acb3dccb828ce29d567654393008a2ac321cf469b1f766b1ca0631d2ebb2600",
  equal: false,
};
const PRE_FIX = {
  verdict: "red",
  liveDbcSha256: "f782b2324d685646233de0540aadcce17df6ab0d554f736ac1a572424c178cec",
  liveHistogram: { "1": 15327, "3": 46, "9": 102 },
  liveSelection: { "0": 12881, "1": 0, "2": 12881, "3": 0, "4": 12957, "5": 12881, "6": 0 },
  migration: { "0->1": 214, "1->1": 6682, "13->9": 20, "2->3": 17, "4->1": 174, "5->1": 5765, "6->3": 29, "8->9": 26, "9->9": 30 },
  flagDiffsOnSharedKeys: 6245,
  selectionPassEqualsBaseline: false,
};
const POST_FIX = {
  verdict: "green",
  liveDbcSha256: "d2f61defb72763189ef0a0ef445f4ccd07688f8ea246c7ac0e929165f8d781f2",
  liveHistogram: BASELINE_HISTOGRAM,
  liveSelection: BASELINE_SELECTION,
  migration: { "0->0": 214, "1->1": 6682, "13->13": 20, "2->2": 17, "4->4": 174, "5->5": 5765, "6->6": 29, "8->8": 26, "9->9": 30 },
  flagDiffsOnSharedKeys: 0,
  selectionPassEqualsBaseline: true,
};

const readJson = (p) => JSON.parse(readFileSync(p, "utf8").replace(/^\uFEFF/, ""));
const sha256 = (buf) => createHash("sha256").update(buf).digest("hex");
const sumValues = (obj) => Object.values(obj).reduce((a, b) => a + b, 0);
const tail = (r) => ((r.stderr || "") + "\n" + (r.stdout || "")).slice(-2000);

function sha256File(path) {
  return new Promise((resolve, reject) => {
    const h = createHash("sha256");
    const s = createReadStream(path);
    s.on("error", reject);
    s.on("data", (chunk) => h.update(chunk));
    s.on("end", () => resolve(h.digest("hex")));
  });
}

function runPy(script, args, timeout = 300000) {
  return spawnSync(PYTHON, [script, ...args], {
    cwd: ROOT,
    encoding: "utf8",
    maxBuffer: 64 * 1024 * 1024,
    timeout,
    windowsHide: true,
  });
}

function gateArgs(extra) {
  return ["--live-data-dir", LIVE_DATA, "--baseline-data-dir", BASELINE_DATA, ...extra];
}

test("S1 probe artifact pins shared FACE flag analysis for its red or green snapshot", (t) => {
  if (!existsSync(PROBE_ARTIFACT)) {
    t.skip("r45 face flags probe artifact missing: " + PROBE_ARTIFACT);
    return;
  }
  const p = readJson(PROBE_ARTIFACT);
  assert.equal(p.tool, "r45_face_flags_probe");
  assert.equal(p.sources.live.mpq, "patch-ZZZZZ.mpq");
  assert.equal(p.sources.live.rawSize, 18649951);
  assert.equal(p.sources.baseline.mpq, "patch-M.MPQ");
  assert.equal(p.sources.baseline.rawSize, 4187665);
  assert.equal(p.sources.baseline.rawSha256, BASELINE_DBC_SHA);
  assert.equal(p.live.totalRows, 334758);
  assert.equal(p.live.classicFaceRows, 15475);
  assert.equal(p.baseline.totalRows, 42354);
  assert.equal(p.baseline.classicFaceRows, 12957);
  assert.equal(p.sharedFaceKeys, 12957);
  assert.deepEqual(p.otherFieldDiffsOnSharedKeys, { id: 12957, textureNames: 0, keyFields: 0 });
  assert.deepEqual(p.baseline.flagsHistogram, BASELINE_HISTOGRAM);
  assert.deepEqual(p.baseline.selectionPassCounts, BASELINE_SELECTION);
  assert.deepEqual(p.classicNonFaceDigest, NON_FACE_DIGEST);
  assert.ok(p.verdict === "red" || p.verdict === "green", "unexpected verdict: " + p.verdict);
  const want = p.verdict === "red" ? PRE_FIX : POST_FIX;
  assert.equal(p.sources.live.rawSha256, want.liveDbcSha256, "live DBC sha256 does not match the pinned " + p.verdict + " snapshot");
  assert.deepEqual(p.live.flagsHistogram, want.liveHistogram, "live flags histogram drifted for the " + p.verdict + " snapshot");
  assert.deepEqual(p.live.selectionPassCounts, want.liveSelection, "live selection pass counts drifted for the " + p.verdict + " snapshot");
  assert.deepEqual(p.migration, want.migration, "flags migration table drifted for the " + p.verdict + " snapshot");
  assert.equal(p.flagDiffsOnSharedKeys, want.flagDiffsOnSharedKeys);
  assert.equal(p.selectionPassEqualsBaseline, want.selectionPassEqualsBaseline);
  assert.equal(sumValues(p.live.flagsHistogram), 15475, "flags histogram must cover every live classic FACE row");
  assert.equal(sumValues(p.baseline.flagsHistogram), 12957, "flags histogram must cover every baseline classic FACE row");
});

test("S1 r44 probe recomputed after r45: verdict data, inputFlag both_present, independent flagDiffs 6245 -> 0", () => {
  const frozenBuf = readFileSync(R44_ARTIFACT);
  assert.equal(sha256(frozenBuf), R44_FROZEN_SHA, "r44 frozen evidence artifact changed");
  const frozen = JSON.parse(frozenBuf.toString("utf8").replace(/^\uFEFF/, ""));
  assert.equal(frozen.verdictHint, "unknown", "frozen r44 verdictHint must stay unknown");
  assert.equal(frozen.manualA1.inputFlag, "pending", "frozen r44 A1 input must stay pending");
  assert.equal(frozen.independentBaseline.sharedFaceKeys, 12957);
  assert.equal(frozen.independentBaseline.flagDiffsOnSharedKeys, 6245, "pre-fix independent baseline flag diffs must stay pinned at 6245");
  assert.equal(frozen.independentBaseline.textureNameDiffsOnSharedKeys, 0);
  assert.equal(frozen.independentBaseline.dbcProvider.sha256, BASELINE_DBC_SHA);

  assert.ok(existsSync(LAYER_ARTIFACT), "r45 layer probe artifact missing: " + LAYER_ARTIFACT);
  const layer = readJson(LAYER_ARTIFACT);
  assert.equal(layer.verdictHint, "data");
  assert.equal(layer.manualA1.inputFlag, "both_present");
  assert.equal(layer.manualA1.status, "both_present");
  for (const row of layer.manualA1.results) {
    assert.equal(row.CoA32, "待人工实机验证", "A1 CoA32 cell must stay pending manual verification for " + row.race);
    assert.equal(row.CoA64, "待人工实机验证", "A1 CoA64 cell must stay pending manual verification for " + row.race);
  }
  const ib = layer.independentBaseline;
  assert.equal(ib.dbcProvider.mpq, "patch-M.MPQ");
  assert.equal(ib.dbcProvider.sha256, BASELINE_DBC_SHA);
  assert.equal(ib.sharedFaceKeys, 12957);
  assert.equal(ib.flagDiffsOnSharedKeys, 0, "post-fix independent baseline flag diffs must recompute to 0");
  assert.equal(ib.textureNameDiffsOnSharedKeys, 0);
  assert.equal(ib.faceKeysOnlyInIndependent, 0);
  assert.equal(ib.faceKeysOnlyInLive, 2518);
  assert.equal(ib.sharedFaceTextures, 24034);
  assert.equal(ib.sharedFaceTexturesSameSha, 23301);
  assert.equal(ib.sharedFaceTexturesDifferentSha, 0);
  assert.equal(ib.sharedFaceTexturesMissingInIndependent, 733);
  const s = layer.summary;
  assert.equal(s.liveDbcProvider, "patch-ZZZZZ.mpq");
  assert.equal(s.baselineDbcProvider, "patch-ZEZZI.MPQ");
  assert.equal(s.classicFaceRowCount, 15475);
  assert.equal(s.classicFaceRowsChangedVsBaseline, 6245, "r44 chain-comparison summary must not be conflated with the independent baseline diff");
  assert.equal(s.origTenRowsLosingBaselineTextures, 6245);
  assert.equal(s.origTenRowsGainingTextures, 6246);
  assert.equal(s.origTenRowsDiffering, 12491);
  assert.equal(s.independentBaselineSharedFaceKeys, 12957);
  assert.equal(s.independentBaselineFaceNameDiffs, 0);
});

test("S2 gate on live effective DBC exits 0 (green) and --mutate-one-flag is the in-memory red negative control", async (t) => {
  if (!existsSync(GATE_SCRIPT) || !existsSync(LIVE_ARCHIVE) || !existsSync(BASELINE_DATA)) {
    t.skip("gate inputs unavailable: " + GATE_SCRIPT + " / " + LIVE_ARCHIVE + " / " + BASELINE_DATA);
    return;
  }
  const tmp = mkdtempSync(join(tmpdir(), "r45-gate-"));
  const archiveBefore = await sha256File(LIVE_ARCHIVE);
  try {
    const usage = runPy(GATE_SCRIPT, [], 30000);
    assert.equal(usage.status, 2, "gate without --check-live must be a usage error (exit 2) instead of reading the MPQ");
    assert.match((usage.stderr || "") + (usage.stdout || ""), /--check-live is required/);

    const out = join(tmp, "gate.json");
    const run = runPy(GATE_SCRIPT, gateArgs(["--check-live", "--json-out", out]));
    assert.equal(run.status, 0, "gate must be green on the fixed live archive (" + run.status + "): " + tail(run));
    assert.match(run.stdout || "", /verdict=green/);
    const g = readJson(out);
    assert.equal(g.tool, "r45_face_flags_gate");
    assert.equal(g.mode, "check-live");
    assert.equal(g.ok, true);
    assert.equal(g.verdict, "green");
    assert.deepEqual(g.failures, []);
    const m = g.metrics;
    assert.equal(m.totalRows, 334758);
    assert.equal(m.classicFaceRows, 15475);
    assert.equal(m.sharedFaceKeys, 12957);
    assert.equal(m.flagDiffsOnSharedKeys, 0);
    assert.equal(m.selectionPassEqualsBaseline, true);
    assert.equal(m.textureNameDiffsOnSharedKeys, 0);
    assert.deepEqual(m.otherFieldDiffsOnSharedKeys, { id: 12957, textureNames: 0, keyFields: 0 });
    assert.equal(m.baselineTotalRows, 42354, "gate must report baseline total separately and never compare totals");
    assert.equal(m.baselineClassicFaceRows, 12957);
    assert.deepEqual(m.liveSelectionPassCounts, BASELINE_SELECTION);
    assert.deepEqual(m.baselineSelectionPassCounts, BASELINE_SELECTION);
    assert.equal(g.sources.live.mpq, "patch-ZZZZZ.mpq");
    assert.equal(g.sources.live.rawSize, 18649951);
    assert.equal(g.sources.live.rawSha256, POST_FIX.liveDbcSha256);
    assert.equal(g.sources.live.judgedRawSha256, POST_FIX.liveDbcSha256);
    assert.equal(g.sources.baseline.mpq, "patch-M.MPQ");
    assert.equal(g.sources.baseline.rawSize, 4187665);
    assert.equal(g.sources.baseline.rawSha256, BASELINE_DBC_SHA);

    const mutatedOut = join(tmp, "gate-mutated.json");
    const mutatedRun = runPy(GATE_SCRIPT, gateArgs(["--check-live", "--mutate-one-flag", "--json-out", mutatedOut]));
    assert.equal(mutatedRun.status, 1, "mutating one flag in memory must turn the gate red (exit 1): " + tail(mutatedRun));
    assert.match(mutatedRun.stdout || "", /verdict=red/);
    assert.match(mutatedRun.stdout || "", /mutation key=/);
    const r = readJson(mutatedOut);
    assert.equal(r.mode, "mutate-one-flag");
    assert.equal(r.ok, false);
    assert.equal(r.verdict, "red");
    assert.ok(Array.isArray(r.mutation?.key) && r.mutation.key.length === 5, "mutation must name one five-tuple FACE key");
    const [race, sex, baseSection, variation, color] = r.mutation.key;
    assert.ok(race >= 1 && race <= 11, "mutation race must be an original race: " + race);
    assert.ok(sex === 0 || sex === 1, "mutation sex must be 0/1: " + sex);
    assert.equal(baseSection, 1, "mutation must hit a FACE row");
    assert.ok(variation >= 0 && color >= 0);
    assert.equal((r.mutation.oldFlags ^ r.mutation.newFlags) >>> 0, 1, "negative control must flip exactly one flag bit");
    assert.equal(r.mutation.byteOffset, 20 + r.mutation.recordIndex * 40 + 0x1c, "mutation offset must be the +0x1C m_flags field of its record");
    assert.equal(r.metrics.flagDiffsOnSharedKeys, 1, "the single in-memory mutation must yield exactly one flags diff");
    assert.ok(
      r.failures.some((f) => f === "flags differ from baseline on 1 shared FACE keys"),
      "gate must report the mutated flags failure: " + JSON.stringify(r.failures),
    );
    assert.equal(r.metrics.totalRows, 334758);
    assert.equal(r.metrics.classicFaceRows, 15475);
    assert.equal(r.metrics.sharedFaceKeys, 12957);
    assert.equal(r.sources.live.rawSha256, POST_FIX.liveDbcSha256);
    assert.notEqual(r.sources.live.judgedRawSha256, r.sources.live.rawSha256, "negative control must judge the mutated copy, not the archive bytes");
    assert.equal(r.sources.baseline.rawSha256, BASELINE_DBC_SHA);

    const archiveAfter = await sha256File(LIVE_ARCHIVE);
    assert.equal(archiveAfter, archiveBefore, "gate (normal and --mutate-one-flag) must never write the live archive");
    assert.equal(archiveAfter, POST_FIX_ARCHIVE_SHA, "live archive must be the post-fix archive (pre-apply sha was ce3f0a11...)");
    assert.notEqual(archiveAfter, PRE_FIX_ARCHIVE_SHA);
  } finally {
    rmSync(tmp, { recursive: true, force: true });
  }
});

test("S3 apply dry-run is the default and leaves archive bytes, mtime and backup dir untouched", async (t) => {
  if (!existsSync(APPLY_SCRIPT) || !existsSync(LIVE_ARCHIVE) || !existsSync(BASELINE_DATA)) {
    t.skip("apply inputs unavailable: " + APPLY_SCRIPT + " / " + LIVE_ARCHIVE + " / " + BASELINE_DATA);
    return;
  }
  const tmp = mkdtempSync(join(tmpdir(), "r45-apply-dry-"));
  const backupDir = join(tmp, "backup-must-not-exist");
  const before = await sha256File(LIVE_ARCHIVE);
  const beforeStat = statSync(LIVE_ARCHIVE);
  try {
    const run = runPy(APPLY_SCRIPT, ["--live-archive", LIVE_ARCHIVE, "--baseline-data-dir", BASELINE_DATA, "--backup-dir", backupDir]);
    assert.equal(run.status, 0, "dry-run must exit 0 (" + run.status + "): " + tail(run));
    const out = run.stdout || "";
    assert.match(out, /\[r45-apply\] mode=dry-run /);
    assert.match(out, /rows=334758 classicFaceRows=15475 sharedFaceKeys=12957 liveOnlyFaceKeys=2518 changedRows=(0|6245) unchangedRows=(12957|6712)\b/);
    const changed = Number(/changedRows=(\d+)/.exec(out)[1]);
    if (changed === 0) {
      assert.match(out, /already fixed: 0 shared FACE rows need a flags change; no-op \(no writes\)/, "fixed live archive must report idempotent no-op");
    } else {
      assert.equal(changed, 6245, "pre-fix dry-run must report the pinned 6245 rows to change");
      assert.match(out, /dry-run OK: would rewrite 1 member/, "pre-fix dry-run must stop at the dry-run OK message");
    }
    assert.equal(existsSync(backupDir), false, "dry-run must not create the backup dir");
    const after = await sha256File(LIVE_ARCHIVE);
    const afterStat = statSync(LIVE_ARCHIVE);
    assert.equal(after, before, "dry-run must not change live archive bytes");
    assert.equal(afterStat.size, beforeStat.size, "dry-run must not change archive size");
    assert.equal(afterStat.mtimeMs, beforeStat.mtimeMs, "dry-run must not touch the archive mtime");
    assert.equal(before, POST_FIX_ARCHIVE_SHA, "live archive must be the post-fix archive (pre-apply sha was ce3f0a11...)");
  } finally {
    rmSync(tmp, { recursive: true, force: true });
  }
});

test("S1/S3 r43 UIParent.lua member and artifacts keep their pinned SHA256 in the post-fix archive", (t) => {
  const patched = join(ROOT, R43_DIR, "artifacts", "UIParent.r43.lua");
  const original = join(ROOT, R43_DIR, "artifacts", "UIParent.patch-B.lua");
  assert.ok(existsSync(patched) && existsSync(original), "r43 UIParent artifacts missing");
  assert.equal(sha256(readFileSync(patched)), R43_UIPARENT_SHA, "r43 patched UIParent artifact changed");
  assert.equal(sha256(readFileSync(original)), R43_UIPARENT_BASELINE_SHA, "r43 baseline UIParent artifact changed");
  if (!existsSync(LIVE_ARCHIVE)) {
    t.skip("live archive unavailable for UIParent member hash: " + LIVE_ARCHIVE);
    return;
  }
  const py = [
    "import hashlib, importlib.util, json, sys",
    "from pathlib import Path",
    "spec = importlib.util.spec_from_file_location('r45_apply_member_probe', sys.argv[1])",
    "m = importlib.util.module_from_spec(spec)",
    "spec.loader.exec_module(m)",
    "storm = m.r44.load_storm(m.r44.DEFAULT_STORM)",
    "raw = m.extract_member(storm, Path(sys.argv[2]), m.UIPARENT_NAME)",
    "print(json.dumps({'size': None if raw is None else len(raw), 'sha256': None if raw is None else hashlib.sha256(raw).hexdigest()}))",
  ].join("\n");
  const res = spawnSync(PYTHON, ["-c", py, APPLY_SCRIPT, LIVE_ARCHIVE], {
    cwd: ROOT,
    encoding: "utf8",
    maxBuffer: 16 * 1024 * 1024,
    timeout: 300000,
    windowsHide: true,
  });
  assert.equal(res.status, 0, "UIParent member extraction failed (" + res.status + "): " + tail(res));
  const member = JSON.parse((res.stdout || "").trim().split(/\r?\n/).pop());
  assert.equal(member.sha256, R43_UIPARENT_SHA, "r43 UIParent.lua member inside patch-ZZZZZ.mpq changed");
  assert.equal(member.size, UIPARENT_MEMBER_SIZE, "r43 UIParent.lua member size drifted");
});

test("S1/S3 shared mpq_tool.py stays untouched and r44 frozen task folder has no tracked edits", () => {
  const g = spawnSync("git", ["status", "--porcelain", "--", "client/scripts/mpq_tool.py", R44_DIR], { cwd: ROOT, encoding: "utf8", windowsHide: true });
  assert.equal(g.status, 0, "git status failed: " + tail(g));
  const lines = (g.stdout || "").split(/\r?\n/).filter(Boolean);
  assert.deepEqual(lines.filter((l) => l.includes("client/scripts/mpq_tool.py")), [], "r45 must not modify shared client/scripts/mpq_tool.py");
  assert.deepEqual(lines.filter((l) => !l.startsWith("?? ")), [], "r45 must not modify tracked files under the frozen r44 task folder");
});
