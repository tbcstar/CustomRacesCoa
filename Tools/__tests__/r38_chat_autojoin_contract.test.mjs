import { test } from "node:test";
import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { dirname, join } from "node:path";
import { existsSync, readFileSync } from "node:fs";

const ROOT = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
// R38_SOURCE_REV=HEAD replays the suite on the pre-fix tree (must be red).
const SOURCE_REV = process.env.R38_SOURCE_REV || null;
const CHAT_FRAME = "WoW/Source/Ui/ChatFrame.cpp";
const POLICY_H = "WoW/Source/Ui/ChatChannelAutoJoin.h";
const POLICY_CPP = "WoW/Source/Ui/ChatChannelAutoJoin.cpp";
const POLICY_TEST = "CoA/Tests/ChatAutoJoinTest.cpp";
const TESTS_CMAKE = "CoA/Tests/CMakeLists.txt";

const git = (...args) => execFileSync("git", args, { cwd: ROOT, encoding: "utf8", maxBuffer: 64 * 1024 * 1024 });
function readSource(rel) {
  if (!SOURCE_REV) {
    assert.ok(existsSync(join(ROOT, rel)), rel + " is missing from the working tree");
    return readFileSync(join(ROOT, rel), "utf8").replace(/\r\n/g, "\n");
  }
  try {
    return git("show", SOURCE_REV + ":" + rel).replace(/\r\n/g, "\n");
  } catch {
    assert.fail(rel + " does not exist at " + SOURCE_REV + " (pre-fix baseline)");
  }
}

// Comments are stripped so prose can neither satisfy nor break an anchor.
function stripComments(src) {
  let out = "";
  for (let i = 0; i < src.length; i += 1) {
    const ch = src[i];
    const next = src[i + 1];
    if (ch === "\"" || ch === "'") {
      out += ch;
      i += 1;
      for (; i < src.length; i += 1) {
        const c = src[i];
        out += c;
        if (c === "\\") { out += src[i + 1] ?? ""; i += 1; continue; }
        if (c === ch) break;
      }
      continue;
    }
    if (ch === "/" && next === "/") {
      while (i < src.length && src[i] !== "\n") { out += " "; i += 1; }
      continue;
    }
    if (ch === "/" && next === "*") {
      i += 2;
      while (i < src.length && !(src[i] === "*" && src[i + 1] === "/")) { out += src[i] === "\n" ? "\n" : " "; i += 1; }
      out += " ";
      i += 1;
      continue;
    }
    out += ch;
  }
  return out;
}

const norm = (text) => text.replace(/\s+/g, " ").trim();
const count = (text, needle) => text.split(needle).length - 1;

// Body of the first function whose signature occurs in text (brace matched, strings skipped).
function bodyOf(text, signature) {
  const start = text.indexOf(signature);
  assert.ok(start >= 0, "missing signature: " + signature);
  const open = text.indexOf("{", start);
  assert.ok(open >= 0, "missing body for: " + signature);
  let depth = 0;
  let quote = null;
  for (let i = open; i < text.length; i += 1) {
    const ch = text[i];
    if (quote) {
      if (ch === "\\") i += 1;
      else if (ch === quote) quote = null;
      continue;
    }
    if (ch === "\"" || ch === "'") { quote = ch; continue; }
    if (ch === "{") depth += 1;
    else if (ch === "}") { depth -= 1; if (depth === 0) return text.slice(open + 1, i); }
  }
  assert.fail("unbalanced braces for " + signature);
}

function joinedChannel() {
  const raw = readSource(CHAT_FRAME);
  const code = stripComments(raw);
  return { raw, code, body: bodyOf(code, "void CGChat::JoinedChannel(") };
}

test("group 1: JoinedChannel drops the missing-record early return and runs the policy steps in order", () => {
  const { body } = joinedChannel();
  const flat = norm(body);
  assert.doesNotMatch(flat, /if \(!channel \|\| !channel->m_channelNumber\)/, "JoinedChannel still drops YOU_JOINED when the record is missing");
  const order = [
    "ChatAutoJoin::IsValidNotify(",
    "AddChatChannel(",
    "ChatAutoJoin::FindWindowEntry(",
    "s_chatWindows[0].AddChannel(",
    "OnChannelsUpdated()",
  ];
  const at = order.map((needle) => flat.indexOf(needle));
  order.forEach((needle, i) => assert.ok(at[i] >= 0, "JoinedChannel lost step: " + needle));
  for (let i = 1; i < at.length; i += 1) {
    assert.ok(at[i - 1] < at[i], order[i - 1] + " must run before " + order[i]);
  }
  assert.match(flat, /channel->m_channelNumber = slot \+ 1;/, "existing record without a channel number must take the first free slot");
});

test("group 2: JoinedChannel never sends CMSG_CHAT_JOIN_CHANNEL and the file keeps exactly one send site", () => {
  const { code, body } = joinedChannel();
  assert.ok(!body.includes("CMSG_CHAT_JOIN_CHANNEL"), "JoinedChannel must not send the join request");
  assert.equal(count(code, "CMSG_CHAT_JOIN_CHANNEL"), 1, "ChatFrame.cpp must keep exactly one CMSG_CHAT_JOIN_CHANNEL site");
});

test("group 3: JoinedChannel does not hardcode channel names", () => {
  const { body } = joinedChannel();
  assert.ok(!/["']World["']/.test(body), "JoinedChannel must not hardcode the World channel name");
  assert.ok(!/["']Newcomers["']/.test(body), "JoinedChannel must not hardcode the Newcomers channel name");
  assert.ok(!/[\u4e00-\u9fff]/.test(body), "JoinedChannel must not embed localized channel names");
});

test("group 4: pure policy module exposes six functions and three constants and is wired into CoATests", () => {
  const flatH = norm(stripComments(readSource(POLICY_H)));
  for (const sig of [
    "bool IsValidNotify(uint32_t zoneChannelID, const char* channelName);",
    "uint32_t ZoneBit(uint32_t zoneChannelID);",
    "int32_t FirstFreeSlot(const bool* occupied, int32_t count);",
    "int32_t FindWindowEntry(const char* const* names, const int32_t* ids, int32_t count, const char* entryName, int32_t entryId);",
    "const char* WindowEntryName(const char* shortcut, const char* notifiedName);",
    "uint32_t WindowZoneBits(const int32_t* ids, int32_t count, uint32_t joinedBits);",
  ]) {
    assert.ok(flatH.includes(sig), "policy header lost: " + sig);
  }
  for (const constant of [
    "constexpr int32_t kMaxChannels = 10;",
    "constexpr uint32_t kMaxZoneChannelID = 32;",
    "constexpr int32_t kMaxChannelNameBytes = 127;",
  ]) {
    assert.ok(flatH.includes(constant), "policy constant lost: " + constant);
  }
  const cpp = stripComments(readSource(POLICY_CPP));
  assert.ok(cpp.includes("WoW/Source/Ui/ChatChannelAutoJoin.h"), "policy cpp must include its own header");
  assert.doesNotMatch(cpp, /#include[^\n]*(windows\.h|vulkan|Gx\.h|CGxDevice|ChatFrame\.h)/i, "policy module must stay engine-free");
  const cmake = norm(readSource(TESTS_CMAKE));
  assert.ok(cmake.includes("target_sources(CoATests PRIVATE ${CMAKE_SOURCE_DIR}/WoW/Source/Ui/ChatChannelAutoJoin.cpp)"), "CoATests must compile the policy cpp directly");
  const policyTest = stripComments(readSource(POLICY_TEST));
  for (const fn of ["IsValidNotify", "ZoneBit", "FirstFreeSlot", "FindWindowEntry", "WindowEntryName", "WindowZoneBits"]) {
    assert.ok(policyTest.includes("ChatAutoJoin::" + fn + "("), "ChatAutoJoinTest.cpp does not exercise " + fn);
  }
});

test("group 5: the window subscription is one AddChannel call inside JoinedChannel on window 0 only", () => {
  const { body } = joinedChannel();
  const flat = norm(body);
  assert.equal(count(flat, "s_chatWindows[0].AddChannel("), 1, "JoinedChannel must add exactly one window entry (no duplicate subscription)");
  assert.ok(!/s_chatWindows\s*\[\s*(?!0\s*\])/.test(flat), "JoinedChannel must only touch the default window (index 0)");
  assert.ok(!flat.includes("InternalJoinChannel("), "JoinedChannel must not call InternalJoinChannel (it sends CMSG_CHAT_JOIN_CHANNEL)");
  assert.ok(flat.includes("s_chatWindows[0].m_channelIDs.m_data[existing] == 0"), "legacy cached window entry with id=0 is not repaired");
  assert.ok(flat.includes("s_chatWindows[0].m_channelIDs.m_data[existing] = static_cast<int32_t>(zoneChannelID);"), "legacy cached window entry must receive its zone channel id");
  assert.ok(flat.includes("s_chatSettingsDirty = 1;"), "a window subscription change must mark chat settings dirty");
});

test("group 6: cache contract stays untouched (top-level and per-window ZONECHANNELS)", () => {
  const { code } = joinedChannel();
  const flat = norm(code);
  assert.ok(flat.includes("zoneChannels & s_joinedZoneChannels"), "per-window ZONECHANNELS write lost");
  assert.match(flat, /SStrPrintf\(line, sizeof\(line\), "ZONECHANNELS %d[^"]*", s_joinedZoneChannels\);/, "top-level ZONECHANNELS write lost");
  assert.ok(flat.includes("s_joinedZoneChannels = SStrToInt(value) & allChannels;"), "top-level ZONECHANNELS load lost");
  assert.ok(flat.includes("s_joinedZoneChannels |= bit;"), "zone bit update for a joined channel lost");
});
