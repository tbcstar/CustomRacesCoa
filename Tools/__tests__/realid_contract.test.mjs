import { test } from 'node:test';
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { dirname, join, relative, sep } from 'node:path';
import { readFileSync, readdirSync, statSync } from 'node:fs';

const repoRoot = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const read = (...parts) => readFileSync(join(repoRoot, ...parts), 'utf8');
const exists = (...parts) => {
  try { return statSync(join(repoRoot, ...parts)).isFile(); } catch { return false; }
};

// The 16 wire opcodes are the single source of truth (TECHNICAL.md section 2); every other
// layer is checked against this table, so a renumber is caught by one edit here plus a diff.
const OPCODES = {
  CMSG_REALID_HELLO: 0x5ea,
  CMSG_REALID_INVITE: 0x5eb,
  CMSG_REALID_INVITE_RESPOND: 0x5ec,
  CMSG_REALID_REMOVE: 0x5ed,
  CMSG_REALID_SET_NOTE: 0x5ee,
  CMSG_REALID_WHISPER: 0x5ef,
  SMSG_REALID_WHISPER: 0x5cf,
  SMSG_REALID_RESULT: 0x5d0,
  SMSG_REALID_FRIEND_UPDATE: 0x5d6,
  SMSG_REALID_FRIEND_REMOVED: 0x5d7,
  SMSG_REALID_INVITE_ADDED: 0x5d8,
  SMSG_REALID_INVITE_REMOVED: 0x5d9,
  SMSG_REALID_FEATURE: 0x5f0,
  SMSG_REALID_LIST: 0x5f1,
};

const SMSG = Object.keys(OPCODES).filter((name) => name.startsWith('SMSG_'));
const CMSG = Object.keys(OPCODES).filter((name) => name.startsWith('CMSG_'));

const COMPAT_GLOBALS = [
  'BNGetNumFriends',
  'BNGetFriendInfo',
  'BNGetFriendInfoByID',
  'BNGetFriendInviteInfo',
  'BNSendFriendInvite',
  'BNAcceptFriendInvite',
  'BNDeclineFriendInvite',
  'BNRemoveFriend',
  'BNSetFriendNote',
  'BNSendWhisper',
  'BNIsFriend',
  'BNIsSelf',
  'BNSetSelectedFriend',
  'BNGetNumFriendToons',
  'BNGetToonInfo',
  'GetRealIdAccountID',
];

const NATIVES = [
  'GetState', 'Invite', 'AcceptInvite', 'DeclineInvite', 'RemoveFriend',
  'SetNote', 'Whisper', 'CountCodePoints', 'LimitText', 'ValidateTarget',
  // r33: the native BN bridge publishes its own takeover state so Lua can stand down.
  'NativeBridgeActive',
];

const EVENTS = ['COA_REALID_STATE', 'COA_REALID_RESULT', 'COA_REALID_WHISPER'];

// Snapshot keys the Lua addon may read. GetState is the only state bridge, so an undeclared
// key here means the addon reads something the C++ store never publishes.
const SNAPSHOT_TOP = [
  'sessionActive', 'featureKnown', 'enabled', 'listLoaded', 'ownAccountId',
  'friends', 'invites', 'invite', 'respond', 'remove', 'pending', 'result',
];
const SNAPSHOT_RESULT = ['seq', 'kind', 'code', 'targetId', 'text'];
const SNAPSHOT_FRIEND = [
  'presenceId', 'displayName', 'note', 'online', 'guid', 'charName', 'classId',
  'raceId', 'level', 'zoneId', 'afk', 'dnd', 'team',
];
const SNAPSHOT_INVITE = ['inviteId', 'displayName', 'note', 'sentTime'];

const realIdSource = (...parts) => join('CoA', 'Source', 'Modules', 'RealId', ...parts);
const addon = (...parts) => join('client', 'addons', 'CoARealID', ...parts);

function clientSource() {
  return read(realIdSource('RealIdClient.cpp'));
}

// C++ field names reach Lua only through the Set*Field helpers; anything else stays invisible.
function publishedSnapshotFields() {
  const src = clientSource();
  const fields = new Set();
  for (const m of src.matchAll(/Set(?:Bool|Number|String)Field\(L, "(\w+)"/g)) fields.add(m[1]);
  for (const m of src.matchAll(/lua_setfield\(L, -2, "(\w+)"\)/g)) fields.add(m[1]);
  return fields;
}

function walk(dir) {
  const out = [];
  for (const entry of readdirSync(join(repoRoot, dir), { withFileTypes: true })) {
    const rel = join(dir, entry.name);
    if (entry.isDirectory()) out.push(...walk(rel));
    else out.push(rel.split(sep).join('/'));
  }
  return out;
}

test('the 16 RealId opcodes keep their assigned values and distinct slots', () => {
  const header = read(realIdSource('RealIdProtocol.h'));
  const declared = {};
  for (const m of header.matchAll(/constexpr\s+uint16_t\s+(\w+)\s*=\s*(0x[0-9A-Fa-f]+)\s*;/g)) {
    declared[m[1]] = Number(m[2]);
  }
  assert.deepEqual(declared, OPCODES);
  const values = Object.values(OPCODES);
  assert.equal(new Set(values).size, values.length, 'opcode values must be pairwise distinct');
});

test('the stock handler table and the custom table boundary stay untouched', () => {
  const packets = read(join('CoA', 'Source', 'Runtime', 'Packets.h'));
  const stockTable = Number(packets.match(/STOCK_TABLE_SIZE\s*=\s*(0x[0-9A-Fa-f]+)/)[1]);
  const firstCustom = Number(packets.match(/FIRST_CUSTOM\s*=\s*(0x[0-9A-Fa-f]+)/)[1]);
  assert.equal(stockTable, 0x51f);
  assert.equal(firstCustom, 0x55f);
  assert.match(read(join('WoW', 'Source', 'Net', 'Types.h')), /NUM_MSG_TYPES\s*=\s*0x51F\b/);
  for (const [name, value] of Object.entries(OPCODES)) {
    assert.ok(value >= firstCustom, `${name} (0x${value.toString(16)}) must sit in the CoA custom table`);
    assert.ok(value >= stockTable, `${name} must not land below the stock handler table`);
  }
});

test('no RealId opcode collides with the original opcode roster or another constant', () => {
  const roster = [...read(join('CoA', 'Source', 'Runtime', 'OpcodeNames.generated.inc'))
    .matchAll(/^\s*"([^"]*)",?\s*$/gm)].map((m) => m[1]);
  assert.ok(roster.length >= 0x9d5, 'opcode roster must keep all 0x9D5 entries');
  for (const [name, value] of Object.entries(OPCODES)) {
    assert.equal(roster[value], 'unknown', `${name} (0x${value.toString(16)}) must be a free roster slot`);
  }
  const taken = new Set(Object.values(OPCODES));
  const assignment = /=\s*0x([0-9A-Fa-f]{1,4})\b/g;
  for (const file of walk('CoA/Source')) {
    if (file.includes('/RealId/')) continue;
    if (!/\.(cpp|h|inc)$/.test(file)) continue;
    for (const m of read(file).matchAll(assignment)) {
      assert.ok(!taken.has(Number(`0x${m[1]}`)), `${file} assigns a RealId opcode value`);
    }
  }
});

test('Init registers every inbound opcode, event and native exactly once', () => {
  const src = clientSource();
  const packets = [...src.matchAll(/COA_PACKET\(\s*(\w+),/g)].map((m) => m[1]);
  assert.deepEqual([...packets].sort(), [...SMSG].sort());
  for (const name of SMSG) assert.equal(packets.filter((p) => p === name).length, 1, `${name} registered once`);
  for (const event of EVENTS) {
    assert.equal(src.split(`COA_EVENT("${event}")`).length - 1, 1, `${event} signalled once`);
    assert.equal(src.split(`CoA::Events::Queue("${event}")`).length - 1, 1, `${event} queued once`);
  }
  const natives = [...src.matchAll(/COA_NATIVE\("CoARealID", "(\w+)"/g)].map((m) => m[1]);
  assert.deepEqual([...natives].sort(), [...NATIVES].sort());
  for (const native of NATIVES) assert.equal(natives.filter((n) => n === native).length, 1, `${native} once`);
});

test('every send-only opcode is built by its own Send function', () => {
  const proto = read(realIdSource('RealIdProtocol.cpp'));
  for (const name of CMSG) {
    const uses = [...proto.matchAll(new RegExp(`\\b${name}\\b`, 'g'))].length;
    assert.equal(uses, 1, `${name} must be constructed exactly once`);
  }
  const src = clientSource();
  const sendOnly = src.match(/const uint16_t sendOnly\[\] = \{([\s\S]*?)\};/);
  assert.ok(sendOnly, 'init must list the send-only CMSG values');
  assert.deepEqual([...sendOnly[1].matchAll(/CMSG_\w+/g)].map((m) => m[0]).sort(), [...CMSG].sort());
});

test('the module is wired into CoA.cpp and Modules.h', () => {
  assert.match(read(join('CoA', 'Source', 'CoA.cpp')), /\{\s*"RealId",\s*CoA::RealId::Init\s*\},/);
  assert.match(read(join('CoA', 'Source', 'Modules', 'Modules.h')), /namespace\s+CoA::RealId\s*\{\s*void\s+Init\(\);\s*\}/);
  assert.ok(exists(realIdSource('RealIdClient.h')), 'RealIdClient.h must stay the module entry point');
});

test('the stock Battle.net UI scripts carry no bridge wiring and keep their Lua surface', () => {
  const stock = join('WoW', 'Source', 'Ui', 'BattlenetUI_Scripts.cpp');
  const src = read(stock);
  for (const marker of ['CoARealID', 'CoA::RealId', 'REALID_HELLO', 'REALID_LIST']) {
    assert.ok(!src.includes(marker), `${stock} must not reference ${marker}`);
  }
  // r34 restates the stock BN* early returns in place, so the file is edited by design; what must
  // not move is the surface it exposes: same registry entries, same script functions as HEAD.
  const baseline = execFileSync('git', ['show', `HEAD:${stock.split(sep).join('/')}`],
    { cwd: repoRoot, encoding: 'utf8' });
  // Rows, not bytes: HEAD's blob is LF and the worktree is CRLF, so a raw compare would be noise.
  const registry = (text) => text.match(/static FrameScript_Method s_ScriptFunctions\[\] = \{([\s\S]*?)\n\};/)[1]
    .split('\n').map((row) => row.trim()).filter(Boolean);
  assert.deepEqual(registry(src), registry(baseline), `${stock} must keep its registered BN* surface`);
  const scriptFns = (text) => [...text.matchAll(/^static int32_t (Script_\w+)\(/gm)].map((m) => m[1]);
  assert.deepEqual(scriptFns(src), scriptFns(baseline), `${stock} must keep every script function`);
});

test('the store keeps the design timelines and result-kind numbering', () => {
  const state = read(realIdSource('RealIdState.h'));
  const constant = (name) => Number(state.match(new RegExp(`${name}\\s*=\\s*(\\d+)`))[1]);
  assert.deepEqual(
    [constant('kWaitInvite'), constant('kWaitRespond'), constant('kWaitWhisper'), constant('kWaitRemove')],
    [1, 2, 3, 4],
  );
  assert.equal(constant('kWaitTimeoutMs'), 5000);
  assert.equal(constant('kWaitRetainMs'), 30000);
  assert.equal(constant('kHelloRetryMs'), 6000);
  const protocol = read(realIdSource('RealIdProtocol.h'));
  assert.match(protocol, /kMaxFriends\s*=\s*128/);
  assert.match(read(realIdSource('RealIdState.cpp')), />= 100/, 'code 3 only attributes once the list is full');
  const core = read(addon('Core.lua'));
  for (const [name, value] of [['KIND_INVITE', 1], ['KIND_RESPOND', 2], ['KIND_WHISPER', 3]]) {
    assert.match(core, new RegExp(`UI\\.${name} = ${value}\\b`), `Core.lua ${name} must match kWait${name.split('_')[1][0]}*`);
  }
});

test('the addon ships exactly the files its toc lists', () => {
  const toc = read(addon('CoARealID.toc'));
  assert.match(toc, /^## Interface: 30300$/m);
  assert.ok(!/^## SavedVariables/m.test(toc), 'the store lives in C++; the addon persists nothing');
  const files = toc.split(/\r?\n/).map((line) => line.trim())
    .filter((line) => line && !line.startsWith('##'));
  assert.deepEqual(files, ['Core.lua', 'UI.lua', 'Dialogs.lua', 'Chat.lua', 'Compat.lua']);
  for (const file of files) assert.ok(exists(addon(file)), `client/addons/CoARealID/${file} must exist`);
  assert.ok(exists(addon('README.md')), 'the addon ships install notes');
  assert.match(read(join('client', 'README.md')), /addons\/CoARealID\//);
  const readme = read(addon('README.md'));
  assert.match(readme, /CoARealID\.toc/);
});

test('the AC-30 compat layer shadows exactly the stock Battle.net globals', () => {
  const compat = read(addon('Compat.lua'));
  const table = compat.match(/local COMPAT_NAMES = \{([\s\S]*?)\}/);
  assert.ok(table, 'Compat.lua must keep a single COMPAT_NAMES table');
  const names = [...table[1].matchAll(/"(\w+)"/g)].map((m) => m[1]);
  assert.deepEqual(names, COMPAT_GLOBALS);
  assert.match(compat, /function UI\.InstallCompat\(\)/);
  assert.match(compat, /function UI\.RestoreCompat\(\)/);
  const known = new Set(NATIVES);
  for (const m of compat.matchAll(/CoARealID\.(\w+)/g)) {
    assert.ok(known.has(m[1]), `Compat.lua calls undecleared native CoARealID.${m[1]}`);
  }
});

test('the addon reads only snapshot fields the C++ store publishes', () => {
  const published = publishedSnapshotFields();
  for (const key of [...SNAPSHOT_TOP, ...SNAPSHOT_RESULT, ...SNAPSHOT_FRIEND, ...SNAPSHOT_INVITE]) {
    assert.ok(published.has(key), `GetState never publishes ${key}`);
  }
  const scopes = {
    st: SNAPSHOT_TOP,
    result: SNAPSHOT_RESULT,
    inv: SNAPSHOT_INVITE,
    friend: SNAPSHOT_FRIEND,
  };
  const seen = new Set();
  for (const file of ['Core.lua', 'UI.lua', 'Dialogs.lua', 'Chat.lua', 'Compat.lua']) {
    for (const m of read(addon(file)).matchAll(/\b(st|result|inv|friend)\.(\w+)/g)) {
      const allowed = scopes[m[1]];
      if (!allowed) continue;
      seen.add(`${m[1]}.${m[2]}`);
      assert.ok(allowed.includes(m[2]), `${file} reads ${m[1]}.${m[2]} which GetState does not publish`);
    }
  }
  assert.ok(seen.size > 10, 'the snapshot scan must actually match the addon reads');
});

test('the RealId unit suites stay in the CoATests build', () => {
  for (const file of ['RealIdProtocolTest.cpp', 'RealIdStateTest.cpp', 'RealIdClientTest.cpp']) {
    assert.ok(exists(join('CoA', 'Tests', file)), `CoA/Tests/${file} must exist`);
  }
  assert.match(read(join('CoA', 'Tests', 'CMakeLists.txt')), /GLOB TEST_SOURCES/);
});