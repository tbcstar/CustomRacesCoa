import { test } from "node:test";
import assert from "node:assert/strict";
import { execFileSync, spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { dirname, join } from "node:path";
import { createHash } from "node:crypto";
import { existsSync, readFileSync } from "node:fs";

// r44 T4 fixture. T1 concluded: the offline data probe shows ZERO original-ten
// FACE regression vs the previous provider chain, and vs the independent stock-era
// 32-bit client all shared FACE names/payloads match; the 32/64 A1 comparison is
// still pending manual capture, so neither T2 (data fix) nor T3 (code fix) ran.
// This file therefore pins the T1 evidence + the no-change guards, and adds an
// opt-in live MPQ re-read (R44_LIVE_MPQ=1) that checks the pinned rows/hashes
// directly against the client Data directory instead of trusting the artifact.
// Red-before-fix is N/A until a fix layer is actually selected (see TECHNICAL).

const ROOT = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
const TASK_DIR = "docs/teamflow/20261226-r44-original-races-face";
const PROBE_SCRIPT = join(ROOT, TASK_DIR, "scripts", "r44_layer_probe.py");
const EVIDENCE_PATH = process.env.R44_EVIDENCE || join(ROOT, TASK_DIR, "artifacts", "r44_layer_probe.json");
const evidence = existsSync(EVIDENCE_PATH)
  ? JSON.parse(readFileSync(EVIDENCE_PATH, "utf8").replace(/^\uFEFF/, ""))
  : null;

const EXE_FINGERPRINTS = {
  "CoA32.exe": { size: 7694848, sha256: "E7C2A69CB86804EB9E21254B7B45C6A03E532D8B8F94451D9E0855F7535F97C6" },
  "CoA64.exe": { size: 20668928, sha256: "E15BBF3DB911EFA7FFEA0B7A700B7F6CCB78F1516410E2140DC5E63332E216E0" },
};

const DBC_LIVE = {
  mpq: "patch-ZZZZZ.mpq",
  size: 18649951,
  archiveSize: 768491103,
  sha256: "f782b2324d685646233de0540aadcce17df6ab0d554f736ac1a572424c178cec",
};
// r45 rewrote only shared FACE m_flags; group 7 accepts the pre-fix or post-fix live snapshot.
const DBC_LIVE_POST_R45 = {
  mpq: "patch-ZZZZZ.mpq",
  sha256: "d2f61defb72763189ef0a0ef445f4ccd07688f8ea246c7ac0e929165f8d781f2",
};
const DBC_BASELINE = {
  mpq: "patch-ZEZZI.MPQ",
  size: 33296563,
  archiveSize: 15808633,
  sha256: "02f09a5ad2878ff1a30423e05b2e9f7f83f513dd8c76e81f80d531ae5c3ba11f",
};

const ROWS_PER_RACE = { 1: 1560, 2: 2300, 3: 1386, 4: 1965, 5: 980, 6: 756, 7: 560, 8: 1092, 9: 406, 10: 3150, 11: 1320 };
const MISSING_TEXTURES_BY_RACE = { BloodElf: 130, Draenei: 354, Dwarf: 12, Human: 84, NightElf: 42, Orc: 84, Troll: 27 };
const FOUND_TEXTURE_PROVIDERS = { "patch-Q.MPQ": 21747, "patch-CHA.MPQ": 1554 };

// Male, variationIndex 0, colorIndex 0 FACE row per original race: id, flags,
// the three CharSections texture-name slots and the effective BLP fingerprints.
const PINNED_FACE_ROWS = [
  { raceID: 1, id: 27, flags: 1, names: ["Human", "HumanMale"], textures: [
    { suffix: "Lower00_00", size: 44862, sha256: "5c4cbafb33e219e5854be22eb1fb92221ea43271ef729f316ae6730c5ff0ae31" },
    { suffix: "Upper00_00", size: 23016, sha256: "50bbc4685e580565f50e5299367801924fcac164dd19b74b4aaa83e9bd520e3d" } ] },
  { raceID: 2, id: 2861, flags: 1, names: ["Orc", "OrcMale"], textures: [
    { suffix: "Lower00_00", size: 44862, sha256: "4fd44235bca1315e9b298c3107ed546f7477c8b4be26e2846430d7e905016e79" },
    { suffix: "Upper00_00", size: 23016, sha256: "74960d0728bba3d0956dd3bc749f123f72bcd829fbe5144cf219bc38a527f1bd" } ] },
  { raceID: 3, id: 6160, flags: 1, names: ["Dwarf", "DwarfMale"], textures: [
    { suffix: "Lower00_00", size: 44862, sha256: "a795ccd1b7700791c8db7294a7b6b2b2fe4a234d1447f0dde4d55120dac4e0d3" },
    { suffix: "Upper00_00", size: 23016, sha256: "f8afef03ed96fa78d2ceac2e69ddec01a6ba5ea582f6c1133dbe0d59e965bed6" } ] },
  { raceID: 4, id: 8741, flags: 1, names: ["NightElf", "NightElfMale"], textures: [
    { suffix: "Lower00_00", size: 44862, sha256: "799c1abc6b7751467a928e587348891d6adfeaa6894348f2f605d2e38158ff13" },
    { suffix: "Upper00_00", size: 23016, sha256: "d1f36365e5d670f58e68fd419a238f9f68b34496d609baa70000320af92f08d4" } ] },
  { raceID: 5, id: 12489, flags: 1, names: ["Scourge", "ScourgeMale"], textures: [
    { suffix: "Lower00_00", size: 44862, sha256: "8c6300a1bd84981e01ee8da9b528de1b6c8ff27c03d7bbd41e04e7d3bd4bac64" },
    { suffix: "Upper00_00", size: 23016, sha256: "067fd89f65d3379ed5bd75a20cda76c6f490e3f9b2bfa64dd6e06a18c3804df9" } ] },
  { raceID: 6, id: 14852, flags: 1, names: ["Tauren", "TaurenMale"], textures: [
    { suffix: "Lower00_00", size: 44862, sha256: "d2637d88d91154b0aa0b3e935f851a904a630942784599630620f380271219bc" },
    { suffix: "Upper00_00", size: 23016, sha256: "d10343f8f20a929e3f198d01c7a5a6d75a5076ddad064fb65cf5d1271b50352a" } ] },
  { raceID: 7, id: 15854, flags: 1, names: ["Gnome", "GnomeMale"], textures: [
    { suffix: "Lower00_00", size: 44862, sha256: "16a086e7c8a1c6a110de7130807ea7e5306dc768c72cff4d9c9c42d94f4a234a" },
    { suffix: "Upper00_00", size: 23016, sha256: "89d1090ae592be781332fe94e2803a15e9494ebc50cd4691227b134e856298e6" } ] },
  { raceID: 8, id: 17185, flags: 1, names: ["Troll", "TrollMale"], textures: [
    { suffix: "Lower00_00", size: 44862, sha256: "470ba5e1cd70fd686f79521bb48e353d7c6263ba3e3f84293a769ee53f57d014" },
    { suffix: "Upper00_00", size: 23016, sha256: "dd4a1f0749bf8d3f7500b15a150657146f758cdadaae0f1d8b042f36ec124633" } ] },
  { raceID: 9, id: 19374, flags: 1, names: ["Goblin", "GoblinMale"], textures: [
    { suffix: "Lower00_00", size: 88554, sha256: "cc474cc6a5a2f9a66dcfe677af0a086370e3948cddd9430f8457c38de8d1f346" },
    { suffix: "Upper00_00", size: 44866, sha256: "d0819debde2a7e5ff1b1b3ebac2785c9dea6c0bfd26972e86dbcb31e0657259b" } ] },
  { raceID: 10, id: 20594, flags: 1, names: ["BloodElf", "BloodElfMale"], textures: [
    { suffix: "Lower00_00", size: 44862, sha256: "87664b511ac7c4a540c52fed7045503ccdf359f7655b5ddb5b282985b0824fd0" },
    { suffix: "Upper00_00", size: 23016, sha256: "b1cbc13e1f6bb77a6fd0517d2a761df46455b3d87a0668707bed922aba1ba0fb" } ] },
  { raceID: 11, id: 25181, flags: 1, names: ["Draenei", "DraeneiMale"], textures: [
    { suffix: "Lower00_00", size: 44862, sha256: "80ceb6bcea744a7bbe534bef221dbba978db3c7f007a39ba739c25156f293dfc" },
    { suffix: "Upper00_00", size: 23016, sha256: "37bc38b5df72e6d828793b71e5b3c32eb6c93ca729f80506446334416d4dbe77" } ] },
];

function buildPinnedRow(entry) {
  const [race, male] = entry.names;
  const textures = entry.textures.map((t) => ({
    name: "Character\\" + race + "\\Male\\" + male + "Face" + t.suffix + ".blp",
    sha256: t.sha256,
    size: t.size,
    providerMpq: "patch-Q.MPQ",
  }));
  return {
    raceID: entry.raceID,
    id: entry.id,
    flags: entry.flags,
    textureNames: [textures[0].name, textures[1].name, ""],
    textures,
  };
}
const PINNED_ROWS = PINNED_FACE_ROWS.map(buildPinnedRow);

const readText = (rel) => readFileSync(join(ROOT, rel), "utf8").replace(/\r\n/g, "\n");
const git = (...args) => execFileSync("git", args, { cwd: ROOT, encoding: "utf8", maxBuffer: 64 * 1024 * 1024 }).replace(/\r\n/g, "\n");
const sha256File = (p) => createHash("sha256").update(readFileSync(p)).digest("hex");
const count = (text, needle) => text.split(needle).length - 1;

function requireEvidence(t) {
  if (!evidence) {
    t.skip("T1 probe artifact not present at " + EVIDENCE_PATH + "; set R44_EVIDENCE to the probe JSON");
    return false;
  }
  return true;
}

test("group 1: T1 verdict is still undecided (A1 pending) and no fix layer is claimed", (t) => {
  if (!requireEvidence(t)) return;
  assert.equal(evidence.verdictHint, "unknown", "offline probe may only claim a layer after the manual A1 result");
  assert.equal(evidence.manualA1?.inputFlag, "pending", "A1 input must stay pending until 32/64 captures exist");
  assert.ok(String(evidence.manualA1?.status || "").includes("待人工"), "A1 status must read as pending manual verification");
  assert.equal(evidence.manualA1.results.length, 7, "A1 needs 5 original races + Human/Undead controls");
  for (const r of evidence.manualA1.results) {
    assert.equal(r.CoA32, evidence.manualA1.status, "A1 CoA32 cell must stay unverified for " + r.race);
    assert.equal(r.CoA64, evidence.manualA1.status, "A1 CoA64 cell must stay unverified for " + r.race);
  }
  assert.deepEqual(evidence.baselineExclude, ["patch-zzzzz.mpq"], "baseline excludes only the most recent archive");
  for (const [name, want] of Object.entries(EXE_FINGERPRINTS)) {
    const got = evidence.exe.find((e) => e.name === name);
    assert.ok(got, name + " fingerprint missing from T1 evidence");
    assert.equal(got.size, want.size, name + " size drifted");
    assert.equal(got.sha256.toUpperCase(), want.sha256, name + " SHA256 drifted");
  }
});

test("group 2: effective CharSections.dbc provider and summary counters are pinned", (t) => {
  if (!requireEvidence(t)) return;
  const s = evidence.summary;
  assert.equal(s.liveDbcProvider, DBC_LIVE.mpq);
  assert.equal(s.baselineDbcProvider, DBC_BASELINE.mpq);
  const live = evidence.dbcProviders.find((p) => p.mpq === DBC_LIVE.mpq);
  const base = evidence.dbcProviders.find((p) => p.mpq === DBC_BASELINE.mpq);
  assert.ok(live, "live DBC provider missing from dbcProviders");
  assert.ok(base, "baseline DBC provider missing from dbcProviders");
  for (const [got, want] of [[live, DBC_LIVE], [base, DBC_BASELINE]]) {
    assert.equal(got.size, want.size, want.mpq + " raw DBC size");
    assert.equal(got.archiveSize, want.archiveSize, want.mpq + " archive size");
    assert.equal(got.sha256, want.sha256, want.mpq + " archive SHA256");
  }
  assert.deepEqual(s, {
    ...s,
    archiveCount: 97,
    baselineArchiveCount: 96,
    classicFaceRowCount: 15475,
    classicFaceRowsChangedVsBaseline: 0,
    classicFaceKeysMissingInLive: 0,
    classicFaceDuplicates: 0,
    uniqueFaceTextures: 24034,
    texturesMissingInLive: 733,
    texturesChangedVsBaseline: 0,
    texturesProvidedByTopArchive: 0,
    liveDbcProvider: DBC_LIVE.mpq,
    baselineDbcProvider: DBC_BASELINE.mpq,
    baselineRowCount: 700948,
    liveOnlyRows: 201,
    baselineOnlyRows: 366391,
    origTenRowsDiffering: 1,
    origTenRowsLosingBaselineTextures: 0,
    origTenRowsGainingTextures: 1,
    baselineRacesMissingInLiveCount: 72,
  }, "T1 summary counters changed; re-run T1 and update the fixture deliberately");
  assert.deepEqual(evidence.textureScanErrors, [], "probe reported texture scan errors");
});

test("group 3: original-ten FACE rows are unchanged legacy CharSections data", (t) => {
  if (!requireEvidence(t)) return;
  const rows = evidence.classicFaceRows;
  assert.equal(rows.length, 15475);
  const perRace = {};
  const keys = new Set();
  for (const r of rows) {
    assert.ok(Number.isInteger(r.raceID) && r.raceID >= 1 && r.raceID <= 11, "unexpected raceID " + r.raceID);
    assert.ok(r.sexID === 0 || r.sexID === 1, "unexpected sexID " + r.sexID);
    assert.equal(r.baseSection, 1, "classicFaceRows must all be FACE (baseSection 1)");
    assert.equal(r.providerMpq, DBC_LIVE.mpq, "FACE rows must come from the effective DBC provider");
    assert.equal(r.baselineProviderMpq, DBC_BASELINE.mpq);
    assert.equal(r.changed, false, "original-ten FACE row changed at key " + [r.raceID, r.sexID, r.variationIndex, r.colorIndex]);
    assert.equal(r.baselineFlags, r.flags);
    assert.ok([1, 3, 9].includes(r.flags), "unexpected FACE flags " + r.flags);
    assert.equal(r.textureNames.length, 3, "CharSections has 3 texture slots");
    assert.deepEqual(r.baselineTextureNames, r.textureNames, "texture names differ from baseline");
    assert.equal(r.textureName, r.textureNames.find((n) => n) || "", "textureName must be the first non-empty slot");
    const key = [r.raceID, r.sexID, r.baseSection, r.variationIndex, r.colorIndex].join("/");
    assert.ok(!keys.has(key), "duplicate FACE key " + key);
    keys.add(key);
    perRace[r.raceID] = (perRace[r.raceID] || 0) + 1;
  }
  assert.equal(keys.size, rows.length);
  assert.deepEqual(perRace, ROWS_PER_RACE, "FACE rows-per-race counts drifted");
});

test("group 4: FACE BLP payload hashes match baseline; the only original-ten delta is Human male SKIN id 1", (t) => {
  if (!requireEvidence(t)) return;
  const tex = evidence.textureStatus;
  assert.equal(tex.length, 24034);
  const lowerNames = new Set(tex.map((x) => x.textureName.toLowerCase()));
  assert.equal(lowerNames.size, 24034, "texture names must be unique case-insensitively");
  const byName = new Map(tex.map((x) => [x.textureName.toLowerCase(), x]));
  const providers = {};
  const missingByRace = {};
  for (const x of tex) {
    assert.equal(x.changedVsBaseline, false, "FACE BLP changed vs baseline: " + x.textureName);
    if (x.found) {
      assert.equal(x.baselineFound, true);
      assert.equal(x.sha256, x.baselineSha256, "hash drift for " + x.textureName);
      assert.equal(x.size, x.baselineSize, "size drift for " + x.textureName);
      providers[x.providerMpq] = (providers[x.providerMpq] || 0) + 1;
    } else {
      assert.equal(x.baselineFound, false, "texture vanished from live although baseline had it: " + x.textureName);
      const raceFolder = x.textureName.split("\\")[1];
      missingByRace[raceFolder] = (missingByRace[raceFolder] || 0) + 1;
    }
  }
  assert.deepEqual(providers, FOUND_TEXTURE_PROVIDERS, "effective BLP providers drifted");
  assert.deepEqual(missingByRace, MISSING_TEXTURES_BY_RACE, "pre-existing missing FACE textures drifted");
  assert.equal(tex.filter((x) => !x.found).length, 733);

  for (const pin of PINNED_ROWS) {
    const key = [pin.raceID, 0, 1, 0, 0].join("/");
    const found = evidence.classicFaceRows.filter(
      (r) => r.raceID === pin.raceID && r.sexID === 0 && r.baseSection === 1 && r.variationIndex === 0 && r.colorIndex === 0,
    );
    assert.equal(found.length, 1, "expected exactly one pinned FACE row for " + key);
    const row = found[0];
    assert.equal(row.id, pin.id, "DBC row id drifted for " + key);
    assert.equal(row.flags, pin.flags, "DBC flags drifted for " + key);
    assert.deepEqual(row.textureNames, pin.textureNames, "DBC texture slots drifted for " + key);
    for (const want of pin.textures) {
      const got = byName.get(want.name.toLowerCase());
      assert.ok(got, "textureStatus missing pinned BLP " + want.name);
      assert.equal(got.found, true, "pinned BLP missing: " + want.name);
      assert.equal(got.providerMpq, want.providerMpq, "provider drifted for " + want.name);
      assert.equal(got.size, want.size, "size drifted for " + want.name);
      assert.equal(got.sha256, want.sha256, "BLP SHA256 drifted for " + want.name);
    }
  }

  const diffs = evidence.origTenDiffs.rows;
  assert.equal(diffs.length, 1, "exactly one original-ten row may differ from baseline");
  const d = diffs[0];
  assert.equal(d.raceID, 1);
  assert.equal(d.sexID, 0);
  assert.equal(d.baseSection, 0, "the delta must be the SKIN section, not FACE");
  assert.equal(d.flags, 17);
  assert.equal(d.id, 1);
  assert.deepEqual(d.liveTextureNames, ["Character\\Human\\Male\\HumanMaleSkin00_00.blp", "", ""]);
  assert.deepEqual(d.baselineTextureNames, ["", "", ""]);
  assert.deepEqual(d.lostTextures, [], "no original-ten row may lose a baseline texture");
  assert.deepEqual(d.addedTextures, ["Character\\Human\\Male\\HumanMaleSkin00_00.blp"]);
});

test("group 5: legacy CharSections path in source is unchanged in shape (no r44 code fix applied)", () => {
  const cc = readText("WoW/Common/ComponentCore/CharacterComponent.cpp");
  assert.ok(cc.includes("if (RetailRaceActive(this)) {"), "Retail early return missing from LoadBaseVariation");
  const retailAt = cc.indexOf("if (RetailRaceActive(this)) {", cc.indexOf("void CCharacterComponent::LoadBaseVariation("));
  const recAt = cc.indexOf("this->GetSectionsRecord(variation, variationIndex, colorIndex", retailAt);
  assert.ok(retailAt > 0 && recAt > retailAt, "Retail early return must precede the legacy CharSections lookup");
  assert.ok(cc.includes("const char* textureName = rec->m_textureName[textureIndex];"), "legacy texture slot selection drifted");
  assert.ok(cc.includes("texture = TextureCacheCreateTexture(s_path);"), "legacy BLP load call drifted");
  assert.ok(count(cc, "!ComponentRawIndexValid(CCharacterComponent::s_chrVarArray") >= 3, "r36 raw-index gates were removed");

  const cu = readText("WoW/Common/ComponentCore/ComponentUtils.cpp");
  assert.ok(cu.includes("bool ComponentRawIndexValid(st_race* lookup, int32_t raceID, int32_t sexID, CHARTEXTUREVARIATIONS variation, int32_t variationIndex, int32_t colorIndex) {"));
  assert.ok(cu.includes("CharSectionsRec* ComponentGetSectionsRecord(st_race* lookup, int32_t raceID, int32_t sexID, CHARTEXTUREVARIATIONS variation, int32_t variationIndex, int32_t colorIndex, bool* found) {"));
  assert.ok(cu.includes("RetailRaceSectionArguments(raceID, sexID, &variationIndex, &colorIndex);"), "normalisation gate missing in the shared lookup");

  const rr = readText("WoW/Common/ComponentCore/RetailRace.cpp");
  assert.match(
    rr.replace(/\r\n/g, "\n"),
    /void RetailRaceSectionArguments\(int32_t race, int32_t sex, int32_t\* style, int32_t\* color\) \{\s*if \(RetailRaceSectionCount\(race, sex, VARIATION_FACE, false\) < 0\) return;\s*\*style = 0;\s*\*color = 0;\s*\}/,
    "RetailRaceSectionArguments must stay a no-op for non-Retail races",
  );
});

test("group 6: r43 Lua guard, default cvars and AGENTS.md are untouched by r44", () => {
  const guarded = [
    "AGENTS.md",
    "docs/teamflow/20261225-r43-shapeshift-lua-fallback",
    "WoW/Source/ConsoleDevice/ConsoleDevice_CVar.cpp",
    "WoW/Source/ConsoleDevice/ConsoleDevice.cpp",
    "WoW/Source/ConsoleDevice/ConsoleDetect.cpp",
    "Engine/Source/Gx/Gx.cpp",
    "Engine/Source/Gx/CGxDevice/CGxDevice.cpp",
  ];
  assert.equal(git("diff", "--name-only", "HEAD", "--", ...guarded).trim(), "", "r44 modified a guarded path");
  assert.equal(git("status", "--porcelain", "--", ...guarded).trim(), "", "r44 left a guarded path dirty");

  const cvar = readText("WoW/Source/ConsoleDevice/ConsoleDevice_CVar.cpp");
  assert.match(cvar, /s_cvGxVSync = CVar::Register\("gxVSync", "vsync on or off", 3, "0", CVGxVSyncCallback, CATEGORY_GRAPHICS,/, "gxVSync default drifted");
  assert.match(cvar, /s_cvMaxFPS = CVar::Register\("maxFPS", "Set FPS limit", 1, "300", CVGxMaxFPSCallback, CATEGORY_GRAPHICS,/, "maxFPS default drifted");

  const r43Dir = join(ROOT, "docs/teamflow/20261225-r43-shapeshift-lua-fallback/artifacts");
  const patched = join(r43Dir, "UIParent.r43.lua");
  const original = join(r43Dir, "UIParent.patch-B.lua");
  if (existsSync(patched) && existsSync(original)) {
    assert.equal(sha256File(patched).toUpperCase(), "E2B01A24A4F51D4A812BDAB9DFBE5D9B86E8F0CA3ABA2CBFC23200BADF6C0A20", "r43 patched UIParent.lua changed");
    assert.equal(sha256File(original).toUpperCase(), "9004412F464A6622265F45D95CD1E0FF3834ECF61C90D5EAC3636BD30E9CF399", "r43 baseline UIParent.patch-B.lua changed");
    const lua = readFileSync(patched, "utf8");
    assert.equal(count(lua, "if ( normalTexture ) then"), 2, "r43 nil guards were removed");
  }
});

test("group 8: independent stock-era 32-bit baseline pins H1 data exclusion and the 733-missing assessment", (t) => {
  if (!requireEvidence(t)) return;
  const b = evidence.independentBaseline;
  assert.ok(b, "independentBaseline block missing from probe evidence");
  assert.equal(b.exe.find((e) => e.name === "Ascension.exe")?.sha256, EXE_FINGERPRINTS["CoA32.exe"].sha256, "independent baseline exe must be the stock 32-bit client");
  assert.equal(b.dbcProvider.sha256, "e33f3732f5a85046279de03b77cd94836d5d31f9f159ae9c924bc32bcad56a6e");
  assert.equal(b.sharedFaceKeys, 12957);
  assert.equal(b.textureNameDiffsOnSharedKeys, 0, "stock and live original-ten FACE texture names must agree on shared keys");
  assert.equal(b.faceKeysOnlyInIndependent, 0, "live must not drop a stock baseline FACE key");
  assert.equal(b.sharedFaceTextures, 24034);
  assert.equal(b.sharedFaceTexturesSameSha, 23301, "stock-identical FACE BLP payloads drifted");
  assert.equal(b.sharedFaceTexturesDifferentSha, 0, "a shared FACE BLP differs from the stock 32-bit client");
  assert.equal(b.sharedFaceTexturesMissingInIndependent, 733, "the 733 missing names must also be absent in the stock 32-bit client");
  assert.equal(evidence.backup?.usable, true, "evidence must carry a usable known-good data baseline");
  assert.equal(evidence.backup?.kind, "independent-stock-era-32bit-client");
  const m = evidence.missingFaceTextureAssessment;
  assert.equal(m.missingNames, 733);
  assert.equal(m.rowsReferencingMissing, 431);
  assert.equal(m.reachableRowsReferencingMissing, 431, "every row that references a missing BLP is UI-reachable");
  assert.equal(m.rowsPerRaceSex["11/0"], 177, "Draenei male missing-face rows drifted");
  assert.equal(m.rowsPerRaceSex["10/1"], 40, "Blood Elf female missing-face rows drifted");
  assert.equal(evidence.verdictHint, "unknown", "data exclusion alone must not invent an A1 layer verdict");
});

const LIVE_PY = [
  "import hashlib, importlib.util, json, sys",
  "from pathlib import Path",
  "root, probe_path, data_dir, pins_json = sys.argv[1:5]",
  "spec = importlib.util.spec_from_file_location('r44_probe', probe_path)",
  "m = importlib.util.module_from_spec(spec)",
  "spec.loader.exec_module(m)",
  "pins = json.loads(pins_json)",
  "storm = m.load_storm(m.DEFAULT_STORM)",
  "chain = m.archive_list(Path(data_dir), 'enUS')",
  "dbc_raw = None",
  "dbc_mpq = None",
  "for p in chain:",
  "    a = m.Arc(storm, p)",
  "    try:",
  "        raw = a.read(m.DBC_NAME)",
  "    finally:",
  "        a.close()",
  "    if raw is not None:",
  "        dbc_raw, dbc_mpq = raw, p.name",
  "        break",
  "if dbc_raw is None:",
  "    raise SystemExit('no archive provides ' + m.DBC_NAME)",
  "rows = m.parse_charsections(dbc_raw)",
  "out = {'dbcMpq': dbc_mpq, 'dbcSha256': hashlib.sha256(dbc_raw).hexdigest(), 'rows': {}, 'textures': {}}",
  "for key in pins['rowKeys']:",
  "    race, sex, var, col = key",
  "    hit = [r for r in rows if r['raceID'] == race and r['sexID'] == sex and r['baseSection'] == 1 and r['variationIndex'] == var and r['colorIndex'] == col]",
  "    out['rows'][','.join(str(v) for v in key)] = hit",
  "names = sorted(set(pins['textures']))",
  "found = {}",
  "for p in chain:",
  "    a = m.Arc(storm, p)",
  "    try:",
  "        for n in names:",
  "            if n in found:",
  "                continue",
  "            if a.has(n):",
  "                blob = a.read(n)",
  "                if blob is not None:",
  "                    found[n] = {'sha256': hashlib.sha256(blob).hexdigest(), 'size': len(blob), 'providerMpq': p.name}",
  "    finally:",
  "        a.close()",
  "    if len(found) == len(names):",
  "        break",
  "out['textures'] = found",
  "print(json.dumps(out))",
].join("\n");

test("group 7: live MPQ re-read matches the pinned CharSections rows and BLP hashes (R44_LIVE_MPQ=1)", (t) => {
  if (process.env.R44_LIVE_MPQ !== "1") {
    t.skip("opt-in live MPQ check; set R44_LIVE_MPQ=1 with the client Data directory present");
    return;
  }
  const dataDir = process.env.R44_LIVE_DATA || "D:/Game/ascension-live - 副本/Data";
  assert.ok(existsSync(dataDir), "live Data directory not found: " + dataDir);
  assert.ok(existsSync(PROBE_SCRIPT), "probe script missing: " + PROBE_SCRIPT);
  const rowKeys = PINNED_ROWS.map((r) => [r.raceID, 0, 0, 0]);
  const textures = PINNED_ROWS.flatMap((r) => r.textures.map((x) => x.name));
  const pins = JSON.stringify({ rowKeys, textures });
  const res = spawnSync(process.env.R44_PYTHON || "python", ["-c", LIVE_PY, ROOT, PROBE_SCRIPT, dataDir, pins], {
    encoding: "utf8",
    maxBuffer: 32 * 1024 * 1024,
    timeout: 240000,
    windowsHide: true,
  });
  assert.equal(res.status, 0, "live MPQ probe failed (" + res.status + "): " + (res.stderr || "").slice(-2000));
  const live = JSON.parse(res.stdout.trim().split(/\r?\n/).pop());
  const snapshot = [DBC_LIVE, DBC_LIVE_POST_R45].find((s) => s.sha256 === live.dbcSha256);
  assert.ok(snapshot, "effective CharSections.dbc SHA256 drifted: " + live.dbcSha256);
  assert.equal(live.dbcMpq, snapshot.mpq, "effective CharSections.dbc provider drifted");
  for (const pin of PINNED_ROWS) {
    const key = [pin.raceID, 0, 0, 0].join(",");
    const hit = live.rows[key] || [];
    assert.equal(hit.length, 1, "expected exactly one live FACE row for " + key);
    assert.equal(hit[0].id, pin.id, "live DBC row id drifted for " + key);
    assert.equal(hit[0].flags, pin.flags, "live DBC flags drifted for " + key);
    assert.deepEqual(hit[0].textureNames, pin.textureNames, "live DBC texture slots drifted for " + key);
    for (const want of pin.textures) {
      const got = live.textures[want.name];
      assert.ok(got, "live chain cannot resolve pinned BLP " + want.name);
      assert.equal(got.providerMpq, want.providerMpq, "live BLP provider drifted for " + want.name);
      assert.equal(got.size, want.size, "live BLP size drifted for " + want.name);
      assert.equal(got.sha256, want.sha256, "live BLP SHA256 drifted for " + want.name);
    }
  }
});
