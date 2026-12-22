// r34: the value-returning BN* globals must answer a full contract tuple, never a bare 0.
// Every pushed slot is positional for FrameXML, so arity (how many values) is the contract here.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { fileURLToPath } from 'node:url';
import { dirname, join, resolve } from 'node:path';
import { existsSync, readdirSync, readFileSync } from 'node:fs';

const repoRoot = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
// Sources are checked out with CRLF on Windows; the parsers below anchor on \n.
const read = (...parts) => readFileSync(resolve(repoRoot, ...parts), 'utf8').replace(/\r\n/g, '\n');
const STOCK_SCRIPTS = join('WoW', 'Source', 'Ui', 'BattlenetUI_Scripts.cpp');
const STOCK_UI = join('WoW', 'Source', 'Ui', 'BattlenetUI.cpp');
const STOCK_UI_H = join('WoW', 'Source', 'Ui', 'BattlenetUI.h');
const BRIDGE = join('CoA', 'Source', 'Modules', 'RealId', 'RealIdBattleNet.cpp');
// FrameXML's source of truth is not in the repo: it is exported from the client's patch-B.MPQ into a
// transient run dir, so the consumption statements are pinned inline below as well as compared when present.
const FRAMEXML_DEFAULT = join('logs', 'teamflow', 'tf-mxy14z90-xsjkwb', 'framexml', 'FriendsFrame.lua');

// Contract arity of every value-returning BN* global (TECH-CHANGE section 4).
const CONTRACT = {
  BNGetCustomMessageTable: 3,
  BNGetInfo: 5,
  BNGetFriendInviteInfo: 5,
  BNGetFriendInfo: 14,
  BNGetFriendInfoByID: 14,
  BNGetFriendToonInfo: 14,
  BNGetToonInfo: 14,
  BNGetNumFOF: 2,
  BNGetFOFInfo: 4,
  BNGetBlockedInfo: 2,
  BNGetBlockedToonInfo: 2,
  BNGetConversationInfo: 1,
  BNGetConversationMemberInfo: 3,
  BNGetMatureLanguageFilter: 1,
  BNRequestFOFInfo: 1,
  BNIsFriend: 1,
  BNIsSelf: 1,
  BNIsToonBlocked: 1,
};

// One returned value may be the table the caller passed in, which never hits `lua_push*`.
const FROM_ARGUMENT = { BNGetCustomMessageTable: 1 };

// A return may unpack a pusher/helper instead of listing slots; it inherits that width.
const INHERITED = [
  [/^BattlenetUI::PushEmptyFriendInfo\(L\)$/, 14],
  [/^BattlenetUI::PushEmptyToonInfo\(L\)$/, 14],
  [/^BattlenetUI::PushEmptyInviteInfo\(L\)$/, 5],
  [/^BattlenetUI::BNGetFriendInfoHelper\(/, 14],
  [/^BattlenetUI::BNGetToonInfoHelper\(/, 14],
];

const statedArity = (value) => {
  if (/^\d+$/.test(value)) return Number(value);
  const hit = INHERITED.find(([pattern]) => pattern.test(value));
  return hit === undefined ? undefined : hit[1];
};

const PUSHERS = { PushEmptyFriendInfo: 14, PushEmptyToonInfo: 14, PushEmptyInviteInfo: 5 };

// Stock sources close at column 0; the bridge nests its helpers inside a namespace.
function topLevel(text, signature) {
  const start = text.indexOf(signature);
  assert.ok(start >= 0, `missing ${signature}`);
  const end = text.indexOf('\n}', start);
  assert.ok(end > start, `${signature} never closes`);
  return text.slice(start, end + 2);
}

function span(text, signature) {
  const start = text.indexOf(signature);
  assert.ok(start >= 0, `missing ${signature}`);
  let depth = 0;
  for (let i = text.indexOf('{', start); i < text.length; i += 1) {
    if (text[i] === '{') depth += 1;
    else if (text[i] === '}') { depth -= 1; if (depth === 0) return text.slice(start, i + 1); }
  }
  assert.fail(`${signature} never closes`);
}

const pushes = (body) => [...body.matchAll(/^\s+lua_push\w+\(/gm)].length;

// Early-out guards are the defect site: they pushed nothing and returned 0, so Lua saw nils.
function guardBlocks(body) {
  const blocks = [];
  const re = /^( {4,})if \(([^\n]*)\) \{\n([\s\S]*?)^\1\}/gm;
  let match = re.exec(body);
  while (match !== null) {
    blocks.push({ condition: match[2], content: match[3] });
    match = re.exec(body);
  }
  return blocks;
}

test('every value-returning BN* global answers its full contract tuple', () => {
  const text = read(STOCK_SCRIPTS);
  for (const [name, arity] of Object.entries(CONTRACT)) {
    const body = topLevel(text, `static int32_t Script_${name}(lua_State* L) {`);
    const returns = [...body.matchAll(/return\s+([^;]+);/g)];
    assert.ok(returns.length > 0, `${name} never returns`);
    for (const match of returns) {
      const value = match[1].trim();
      const stated = statedArity(value);
      assert.notEqual(stated, undefined, `${name} returns an unrecognised arity: ${value}`);
      assert.equal(stated, arity, `${name} must answer ${arity} values, not ${stated}`);
    }
    // A guard may answer the tuple inline or through a pusher; either way it must answer all of it.
    const guards = guardBlocks(body).filter((block) => /return\s+/.test(block.content));
    assert.ok(guards.length > 0, `${name} must guard an unavailable Battlenet`);
    for (const guard of guards) {
      const pushed = pushes(guard.content);
      const answers = [...guard.content.matchAll(/return\s+(\d+);/g)].map((m) => Number(m[1]));
      for (const answer of answers) {
        const allowed = [answer, answer - (FROM_ARGUMENT[name] ?? 0)];
        assert.ok(allowed.includes(pushed), `${name}: guard [${guard.condition}] must push the ${answer} values it returns, pushed ${pushed}`);
      }
      assert.ok(!/return 0;/.test(guard.content), `${name}: guard [${guard.condition}] must not answer a bare 0`);
    }
  }
});

test('the empty tuples have exactly one author: the BattlenetUI pushers', () => {
  const ui = read(STOCK_UI);
  const header = read(STOCK_UI_H);
  const scripts = read(STOCK_SCRIPTS);
  const bridge = read(BRIDGE);
  for (const [name, arity] of Object.entries(PUSHERS)) {
    assert.match(header, new RegExp(`static int32_t ${name}\\(lua_State\\* L\\);`), `${name} must be declared beside the stock helpers`);
    const body = topLevel(ui, `int32_t BattlenetUI::${name}(lua_State* L) {`);
    assert.equal(pushes(body), arity, `${name} must push ${arity} slots`);
    assert.equal(Number([...body.matchAll(/return (\d+);/g)].pop()[1]), arity, `${name} must return its own width`);
  }
  assert.ok(!/return 14;/.test(scripts), 'the stock script layer must not inline the 14-slot tuple');
  for (const name of Object.keys(CONTRACT)) {
    for (const [label, text, open] of [['stock scripts', scripts, topLevel], ['bridge', bridge, span]]) {
      const signature = `${label === 'bridge' ? 'int32_t ' : 'static int32_t '}Script_${name}(lua_State* L) {`;
      if (!text.includes(signature)) continue;
      const body = open(text, signature);
      assert.ok(!/return 0;/.test(body), `${label}: ${name} must not answer a bare 0`);
      assert.ok(!/return 14;/.test(body), `${label}: ${name} must not inline the 14-slot tuple`);
    }
  }
});

test('the bridge takeover stays a superset of the stock registry', () => {
  const bridge = read(BRIDGE);
  const stock = read(STOCK_SCRIPTS);
  const table = stock.slice(stock.indexOf('static FrameScript_Method s_ScriptFunctions[] ='));
  const stockNames = [...table.slice(0, table.indexOf('};')).matchAll(/\{ "(\w+)",/g)].map((m) => m[1]);
  const list = bridge.slice(bridge.indexOf('const char* const kNames[kNameCount] ='));
  const names = [...list.slice(0, list.indexOf('};')).matchAll(/"(\w+)"/g)].map((m) => m[1]);
  assert.equal(names.length, 23, 'the takeover table owns 23 names');
  for (const name of ['BNGetInfo', 'BNGetCustomMessageTable']) {
    assert.ok(names.includes(name), `${name} must be taken over`);
  }
  for (const name of names) {
    assert.equal(stockNames.filter((entry) => entry === name).length, 1, `${name} must exist once in the stock registry`);
  }
});

// The exact client statements this contract exists for (patch-B.MPQ FriendsFrame.lua:1252, :365, :368, :436).
// Pinned so the shape is still asserted once this run's export has been archived away.
const CONSUMPTION = [
  'BNetBroadcasts, numOnlineBroadcasts, numOfflineBroadcasts = BNGetCustomMessageTable(BNetBroadcasts);',
  'if(not BNetBroadcasts) then',
  'totalScrollHeight = totalScrollHeight + (numBNetOnline + numWoWOnline) * FRIENDS_BUTTON_NORMAL_HEIGHT + numOnlineBroadcasts * (FRIENDS_BUTTON_LARGE_HEIGHT - FRIENDS_BUTTON_NORMAL_HEIGHT);',
  'totalScrollHeight = totalScrollHeight + (numBNetOffline + numWoWOffline) * FRIENDS_BUTTON_NORMAL_HEIGHT + numOfflineBroadcasts * (FRIENDS_BUTTON_LARGE_HEIGHT - FRIENDS_BUTTON_NORMAL_HEIGHT);',
  'if ( not givenName or not surname ) then',
];

// The export lives in whichever run dir is current; probe them instead of pinning one run id.
function framexmlExport() {
  if (process.env.R34_FRAMEXML !== undefined) return resolve(repoRoot, process.env.R34_FRAMEXML);
  const runs = join(repoRoot, 'logs', 'teamflow');
  const candidates = [join(repoRoot, FRAMEXML_DEFAULT)];
  if (existsSync(runs)) {
    for (const entry of readdirSync(runs, { withFileTypes: true })) {
      if (entry.isDirectory()) candidates.push(join(runs, entry.name, 'framexml', 'FriendsFrame.lua'));
    }
  }
  return candidates.find((path) => existsSync(path)) ?? candidates[0];
}

test('FrameXML still destructures the tuples the contract promises', (t) => {
  const exportPath = framexmlExport();
  const available = existsSync(exportPath);
  if (!available) t.diagnostic('no patch-B.MPQ export here; the pinned statements cover the shape');
  const lua = available ? read(exportPath) : CONSUMPTION.join('\n');
  assert.match(lua, /BNetBroadcasts, numOnlineBroadcasts, numOfflineBroadcasts = BNGetCustomMessageTable\(BNetBroadcasts\)/, 'the broadcast counters come from a 3-value call');
  assert.match(lua, /if\(not BNetBroadcasts\) then/, 'a nil table is tolerated');
  assert.match(lua, /numOnlineBroadcasts \* \(FRIENDS_BUTTON_LARGE_HEIGHT/, 'the online counter is multiplied, so nil is fatal');
  assert.match(lua, /numOfflineBroadcasts \* \(FRIENDS_BUTTON_LARGE_HEIGHT/, 'the offline counter is multiplied, so nil is fatal');
  assert.match(lua, /if \( not givenName or not surname \) then/, 'an absent friend is detected by nil names');
});

test('the stock friend helper answers a tuple even when the index is out of range', () => {
  const body = topLevel(read(STOCK_UI), 'int32_t BattlenetUI::BNGetFriendInfoHelper(lua_State* L, uint32_t index) {');
  assert.match(body, /if \(index >= BattlenetUI::m_friends\.m_count\) \{\s*return BattlenetUI::PushEmptyFriendInfo\(L\);/, 'the out-of-range branch must push the tuple');
  assert.ok(!/return 0;/.test(body), 'no branch of the helper may answer a bare 0');
});

test('the bridge reports its own presence without inventing a toon', () => {
  const bridge = read(BRIDGE);
  const info = span(bridge, 'int32_t Script_BNGetInfo(lua_State* L) {');
  assert.equal(pushes(info), 5, 'the presence tuple pushes five values');
  assert.match(info, /return 5;/);
  assert.match(info, /return CallStock\(L, kBNGetInfo\);/, 'forward mode stays a passthrough');
  const messages = span(bridge, 'int32_t Script_BNGetCustomMessageTable(lua_State* L) {');
  assert.match(messages, /lua_pushnil\(L\);/, 'no cached broadcast is reported as an empty table');
  assert.match(messages, /return 3;/);
});