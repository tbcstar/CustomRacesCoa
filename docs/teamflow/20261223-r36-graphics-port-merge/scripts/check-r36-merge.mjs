#!/usr/bin/env node
// r36 merge gate: a merge has no behaviour test to run, so pin its adjudications as re-runnable asserts.
// Two parents + zero conflict markers + the decisions of TECHNICAL.md SS4 as symbol checks.
import { execFileSync } from "node:child_process";
import { readFileSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), "../../../..");
const UPSTREAM_TIP_SUBJECT = "Dreamtalon: draw only what armour items paint, seat hip weapons on the body";
const SELF_TEST = process.argv.includes("--self-test");

// The conflicted files of this merge: none may keep a marker of any kind.
const CONFLICTED = [
    "Engine/Source/Model2/M2Model.cpp",
    "WoW/Common/ComponentCore/RetailRace.cpp",
    "WoW/Common/ComponentCore/CharacterComponent.cpp",
    "WoW/Source/ConsoleDevice/ConsoleDetect.cpp",
    "WoW/Source/Glue/CharacterSelectionDisplay.cpp",
    "CoA/Source/Modules/AppearanceInternal.h",
    "CoA/Source/Modules/ClientDbcPatchClient.cpp",
    "CoA/Source/Modules/VanityCollection.cpp",
    "WoW/Source/Glue/CharacterCreation_Scripts.cpp",
];
// Upstream blood-line data accepted verbatim this round: rewriting a table needs its own tech ticket.
const UPSTREAM_VERBATIM = [
    "Engine/Source/Model2/CollectionFit.h",
    "Engine/Source/Model2/CollectionLimbs.inc",
    "Engine/Source/Model2/CollectionHeads.inc",
    "Engine/Source/Model2/CollectionBigHelms.inc",
    "Engine/Source/Model2/CollectionSeats.inc",
];

// [re, n] = exactly n matches; [re, {min}] at least n; [re, {max}] at most n; {re, min|max, why} same, bare.
const RULES = [
    { file: UPSTREAM_VERBATIM[0], why: "seating stays a header-only layer over the 4 blood-line tables",
        expect: [[/[Bb]eltOf\(/, 1], [/[Hh]eadOf\(/, 2], [/SocketSeatOf\(/, 1], [/Seat Place\(/, 1],
            [/enum class Seat/, 1], [/^inline constexpr/m, 3],
            [/#include "Engine\/Source\/Model2\/Collection/, 4]] },
    { file: "Engine/Source/Model2/M2Model.cpp", why: "draw-time resolution is the only seating authority",
        expect: [[/bool ResolveCollectionFrame\(CM2Model\* child, CM2Model\* parent, AttachmentFrame& frame\)/, 1],
            [/void ApplyAttachmentFrame\(CM2Model\* child, CM2Model\* parent, C44Matrix& matrix\)/, 1],
            [/CollectionFit::Place\(body,/, 1], [/HoldOf\(parent\)/, 1],
            [/C4Quaternion MakeTurn\(float x, float y, float z, float w\)/, 1],
            [/std::map<const CM2Model\*, AttachmentFrame> s_attachmentFrames/, 1]] },
    { file: "WoW/Common/ComponentCore/RetailRace.cpp", why: "component layer keeps the 7/8/9/10 sockets only",
        expect: [[/void FitLowerAttachments\(CCharacterComponent\* character\)/, 1],
            [/id != 7 && id != 8 && id != 9 && id != 10/, 1],
            [/float RetailRacePreviewScale\(uint32_t race, uint32_t sex\)/, 1],
            [/bool RetailRaceMapped\(uint32_t race\)/, 1],
            { re: /kKulTiranRace|kKulTiranTwinRace/, max: 0, why: "its only user was the deleted removal block" },
            { re: /IsLegCollectionPiece/, max: 0, why: "CollectionFit::Piece is the only leg judgement now" }] },
    { file: "WoW/Common/ComponentCore/CharacterComponent.cpp", why: "the strict superset index check is wired in",
        expect: [[/ComponentValidateBase\(/, { min: 1 }], [/ComponentRawIndexValid\(/, { min: 2 }]] },
    { file: "WoW/Source/ConsoleDevice/ConsoleDetect.cpp", why: "r32 fallback policy kept, upstream generic loop dropped",
        expect: [[/static const VideoHardwareRec\* PickFallbackRecord\(uint32_t\* outId, const char\*\* outSource\)/, 1],
            [/PickFallbackRecord\(&fallbackId, &source\)/, 1], [/DisplayFallbackDecide\(in\)/, 1],
            [/for \(uint32_t id : kGenericIds\)/, 1],
            { re: /ShowFatalMessageBox\([0-9]+,/, max: 2, why: "RDP + unsuitable display; the upstream extra dialog was not re-added" }] },
    { file: "WoW/Source/Glue/CharacterSelectionDisplay.cpp", why: "2-arg scale accepted, twin Kul Tiran 0.8 kept",
        expect: [[/float KulTiranPreviewScale\(\)/, 1], [/constexpr uint32_t kBrotherKulTiran = 2/, 1],
            [/constexpr uint8_t kKulTiranTwinRace = 124/, 1],
            [/brotherKulTiran \? KulTiranPreviewScale\(\) : RetailRacePreviewScale\(display\.m_characterInfo\.m_raceID, display\.m_characterInfo\.m_sexID\)/, 1]] },
    { file: "CoA/Source/Modules/AppearanceInternal.h", why: "ours comments keep the triple-opcode causality",
        expect: [[/void MarkCollectionStale\(\);/, 1], [/0x69B/, { min: 1 }], [/0x69C/, { min: 1 }]] },
    { file: "CoA/Source/Modules/ClientDbcPatchClient.cpp", why: "sound restart debounce kept with its 500 ms floor",
        expect: [[/kSoundRestartQuietMs = 500/, 1], [/SoundRestartTimer/, { min: 2 }], [/g_soundRestartPending/, { min: 2 }]] },
    { file: "CoA/Source/Modules/VanityCollection.cpp", why: "login first frame must not replay the owned set",
        expect: [[/previous\.empty\(\)/, { min: 1 }]] },
    { file: "WoW/Source/Glue/CharacterCreation_Scripts.cpp", why: "class-showcase commands survive the port",
        expect: [[/Script_CycleCharCustomization/, 3], [/EA_ANIM/, { min: 1 }], [/EA_FX/, { min: 2 }],
            [/EA_KIT/, { min: 1 }], [/"CycleCharCustomization"/, 1]] },
    // Not a conflict file: upstream's hunk applied cleanly onto our deque and only broke at compile
    // time (deque has no Reserve), which is exactly what a marker-only gate would miss.
    { file: "WoW/Source/SoundInterface/SoundInterface2Emotes.cpp", why: "deque keeps the lookup pointers stable, so upstream's Reserve has no user here",
        expect: [[/static std::deque<TEXTEMOTELOOKUP> s_textEmoteLookups/, 1],
            [/\*slot = &s_textEmoteLookups\.emplace_back\(\);/, 1],
            { re: /s_textEmoteLookups\.(Reserve|New|Clear)\(/, max: 0, why: "TSGrowableArray-only API; a deque never reallocates its existing elements" }] },
];

const failures = [];
let passed = 0;
const pass = (label, detail) => { passed++; console.log("[r36] " + label + " ..... PASS" + (detail ? " (" + detail + ")" : "")); };
const fail = (label, detail) => { failures.push(label + ": " + detail); console.log("[r36] " + label + " ..... FAIL (" + detail + ")"); };
const read = (rel) => readFileSync(join(ROOT, rel), "utf8").replace(/\r\n/g, "\n");
const git = (...args) => execFileSync("git", args, { cwd: ROOT, encoding: "utf8", maxBuffer: 1 << 28 }).trim();
// git rev-parse --verify -q exits 1 for a ref that is legitimately absent (MERGE_HEAD once the merge is committed).
const tryGit = (...args) => { try { return git(...args); } catch { return ""; } };

// A marker is git's own line: 7 angle brackets, 7 bars, or a bare 7-equality separator.
const CONFLICT_MARKER = /^(<<<<<<<|>>>>>>>|\|\|\|\|\|\|\||=======[ \t]*$)/m;

function countHits(content, re) {
    const g = new RegExp(re.source, re.flags.includes("g") ? re.flags : re.flags + "g");
    return (content.match(g) || []).length;
}

function ruleProblems(file, content, rule) {
    const problems = [];
    if (CONFLICT_MARKER.test(content)) problems.push(file + ": conflict marker left behind");
    const entries = rule.expect.map((item) => (Array.isArray(item) ? { re: item[0], want: item[1] } : { re: item.re, want: item }));
    for (const { re, want } of entries) {
        const hits = countHits(content, re);
        if (typeof want === "number" && hits !== want) problems.push(file + ": " + re.source + " expected " + want + ", got " + hits);
        else if (want && typeof want === "object") {
            if (want.min != null && hits < want.min) problems.push(file + ": " + re.source + " expected at least " + want.min + ", got " + hits);
            if (want.max != null && hits > want.max) problems.push(file + ": " + re.source + " expected at most " + want.max + ", got " + hits + (want.why ? " (" + want.why + ")" : ""));
        }
    }
    return problems;
}

function mergeProblems() {
    const problems = [];
    const mergeHead = tryGit("rev-parse", "--verify", "-q", "MERGE_HEAD");
    if (!mergeHead) {
        const parents = git("rev-list", "--parents", "-n", "1", "HEAD").split(/\s+/);
        if (parents.length !== 3) problems.push("committed merge has " + (parents.length - 1) + " parents, expected 2");
        return { problems, mode: "committed merge, 2 parents" };
    }
    // Pre-commit: the commit will record HEAD + MERGE_HEAD, i.e. exactly two parents.
    if (!git("rev-parse", "--verify", "HEAD^1")) problems.push("HEAD is not a resolvable commit");
    if (mergeHead === git("rev-parse", "HEAD")) problems.push("MERGE_HEAD equals HEAD: no second parent");
    if (tryGit("show", "-s", "--format=%s", "MERGE_HEAD") !== UPSTREAM_TIP_SUBJECT) problems.push("upstream parent is not the ported graphics-port tip");
    // Whole-index, not CONFLICTED-only: a clean-applying hunk can still leave a semantic conflict.
    const unmerged = tryGit("status", "--porcelain").split(/\r?\n/).filter((l) => /^(UU|AA|DU|UD|DD|AU|UA) /.test(l));
    if (unmerged.length) problems.push("conflicted index entries not resolved with git add: " + unmerged.length);
    return { problems, mode: "pre-commit merge: HEAD + MERGE_HEAD == 2 parents, upstream " + mergeHead.slice(0, 8) };
}

function upstreamRef() {
    return tryGit("rev-parse", "--verify", "-q", "MERGE_HEAD") || git("rev-parse", "HEAD^2");
}

function verbatimProblems() {
    const ref = upstreamRef();
    const problems = [];
    const diff = tryGit("diff", "--name-only", ref, "--", ...UPSTREAM_VERBATIM).split(/\r?\n/);
    for (const rel of UPSTREAM_VERBATIM) if (diff.includes(rel)) problems.push(rel + ": rewritten relative to upstream " + ref.slice(0, 8));
    if (tryGit("diff", "--name-only", "HEAD", "--", "Tools/comment_budget.json")) {
        problems.push("Tools/comment_budget.json: baseline moved instead of lowering the comment to 2 lines");
    }
    return problems;
}

function run() {
    const merge = mergeProblems();
    merge.problems.length ? fail("two-parent merge", merge.problems.join("; ")) : pass("two-parent merge", merge.mode);
    const marked = CONFLICTED.filter((rel) => CONFLICT_MARKER.test(read(rel)));
    marked.length ? fail("conflict markers", marked.join(", ")) : pass("conflict markers", CONFLICTED.length + " files, 0 markers");
    for (const rule of RULES) {
        const problems = ruleProblems(rule.file, read(rule.file), rule);
        const label = rule.file.split("/").pop();
        problems.length ? fail(label, problems.join("; ")) : pass(label, rule.why);
    }
    const verbatim = verbatimProblems();
    verbatim.length ? fail("upstream tables verbatim", verbatim.join("; ")) : pass("upstream tables verbatim", UPSTREAM_VERBATIM.length + " files equal upstream");
    console.log("[r36] " + passed + " passed, " + failures.length + " failed");
    if (failures.length) { for (const f of failures) console.log("  - " + f); process.exit(1); }
}

// Negative control: a gate that cannot fail proves nothing.
function selfTest() {
    const problems = [];
    const rule = RULES[1];
    const clean = read(rule.file);
    if (ruleProblems(rule.file, clean, rule).length) problems.push("clean M2Model content was rejected");
    if (!ruleProblems(rule.file, clean + "\n<<<<<<< HEAD\n", rule).some((p) => p.includes("marker"))) problems.push("a conflict marker was not detected");
    if (!ruleProblems(rule.file, clean.replace(/CollectionFit::Place\(body,/, "CollectionFit::Fit(body,"), rule).some((p) => p.includes("Place"))) problems.push("a missing CollectionFit::Place was not detected");
    const raceRule = RULES[2];
    const raced = read(raceRule.file) + "\nconst uint32_t kKulTiranRace = 14;\n";
    if (!ruleProblems(raceRule.file, raced, raceRule).some((p) => p.includes("kKulTiranRace"))) problems.push("a re-added kKulTiranRace was not detected");
    console.log(problems.length ? "[r36:self-test] FAIL: " + problems.join("; ") : "[r36:self-test] PASS: every rule fires on mutated input");
    process.exit(problems.length ? 1 : 0);
}

SELF_TEST ? selfTest() : run();
