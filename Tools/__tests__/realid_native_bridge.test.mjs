import { test } from 'node:test';
import assert from 'node:assert/strict';
import { fileURLToPath } from 'node:url';
import { dirname, join } from 'node:path';
import { readFileSync } from 'node:fs';

const repoRoot = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const read = (...parts) => readFileSync(join(repoRoot, ...parts), 'utf8');
const realId = (...parts) => join('CoA', 'Source', 'Modules', 'RealId', ...parts);
const BRIDGE = realId('RealIdBattleNet.cpp');
const POLICY = realId('RealIdBridgePolicy.h');
const STOCK_SCRIPTS = join('WoW', 'Source', 'Ui', 'BattlenetUI_Scripts.cpp');
const STOCK_UI = join('WoW', 'Source', 'Ui', 'BattlenetUI.cpp');

// Stock globals this requirement takes over. The bridge owns exactly these 23, so a name added
// or dropped here is caught by one edit plus a diff.
const TAKEN_NAMES = [
  'BNConnected',
  'BNFeaturesEnabled',
  'BNFeaturesEnabledAndConnected',
  'BNGetNumFriends',
  'BNGetFriendInfo',
  'BNGetFriendInfoByID',
  'BNGetNumFriendToons',
  'BNGetFriendToonInfo',
  'BNGetToonInfo',
  'BNGetNumFriendInvites',
  'BNGetFriendInviteInfo',
  'BNSendFriendInvite',
  'BNAcceptFriendInvite',
  'BNDeclineFriendInvite',
  'BNRemoveFriend',
  'BNSetFriendNote',
  'BNSendWhisper',
  'BNIsSelf',
  'BNIsFriend',
  'BNSetSelectedFriend',
  'BNGetSelectedFriend',
  'BNGetInfo',
  'BNGetCustomMessageTable',
];

// Slot order of each pushed tuple. FrameXML indexes these positionally, so the canonical list is
// checked against BOTH the bridge and the stock body it replaces: a reorder on either side fails.
const FRIEND_SLOTS = [
  'presenceId', 'givenName', 'surname', 'toonName', 'toonId', 'program', 'isOnline',
  'lastOnlineTime', 'isAFK', 'isDND', 'customMessage', 'note', 'isRIDFriend', 'broadcastTime',
];
const TOON_SLOTS = [
  'isFocused', 'toonName', 'program', 'realmName', 'faction', 'race', 'class', 'guild', 'area',
  'level', 'gameText', 'broadcast', 'broadcastTime', 'isOnline',
];
const INVITE_SLOTS = ['inviteId', 'givenName', 'surname', 'message', 'time'];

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

// Top-level C++ bodies in the stock/WoW tree close at column 0, which keeps this cheap and exact.
function topLevel(text, signature) {
  const start = text.indexOf(signature);
  assert.ok(start >= 0, `missing ${signature}`);
  const end = text.indexOf('\n}', start);
  assert.ok(end > start, `${signature} never closes`);
  return text.slice(start, end + 2);
}

function assertOrder(target, anchors, label) {
  let at = -1;
  for (const anchor of anchors) {
    const next = target.indexOf(anchor, at + 1);
    assert.ok(next > at, `${label}: ${anchor} is out of order`);
    at = next;
  }
}

function braceList(text, marker) {
  const start = text.indexOf(marker);
  assert.ok(start >= 0, `missing ${marker}`);
  const open = text.indexOf('{', start);
  const close = text.indexOf('};', open);
  assert.ok(close > open, `${marker} never closes`);
  return text.slice(open, close);
}

function stockNames() {
  const table = braceList(read(STOCK_SCRIPTS), 'static FrameScript_Method s_ScriptFunctions[] =');
  return [...table.matchAll(/\{ "(\w+)",/g)].map((m) => m[1]);
}

// The bridge's push sites, in tuple order: each anchor occurs once inside its own push function.
const BRIDGE_ANCHORS = {
  friend: ['info.presenceId', 'info.givenName', 'info.surname', 'info.toonName', 'info.toonId', 'info.program', 'info.isOnline', 'info.lastOnlineTime', 'info.isAFK', 'info.isDND', 'info.hasCustomMessage', 'info.note', 'info.isRIDFriend', 'info.broadcastTime'],
  toon: ['info.isFocused', 'info.toonName', 'info.program', 'info.realmName', 'info.faction', 'info.race', 'info.classId', 'info.guild', 'info.area', 'info.level', 'info.gameText', 'info.broadcast', 'info.broadcastTime', 'info.isOnline'],
  invite: ['info.inviteId', 'info.givenName', 'info.surname', 'info.message', 'info.time'],
};

// Same slots as the stock bodies push, anchored on the push statement (reads may come earlier).
const STOCK_ANCHORS = {
  friend: ['lua_pushnumber(L, presenceId)', 'm_givenName.m_data', 'm_surname.m_data', 'lua_pushstring(L, toonName)', 'lua_pushnumber(L, toonId)', 'program.ToString(', 'lua_pushboolean(L, isOnline)', 'lua_pushnumber(L, lastOnlineTime)', 'lua_pushboolean(L, isAFK)', 'lua_pushboolean(L, isDND)', 'broadcast.m_tag == 13', 'note.m_tag == 13', 'IsRIDFriend(presenceId)', 'BN_PRESENCE_BROADCAST_TIME'],
  toon: ['GetFocusedToon', 'lua_pushstring(L, toonName)', 's_programString', 'realm.m_tag == 13', 'm_tag == 1 ? value.m_bool : -1.0', 'race.m_tag == 13', 'classValue.m_tag == 13', 'guild.m_tag == 13', 'area.m_tag == 13', 'SStrPrintf(level', 'gameText.m_tag == 13', 'broadcast.m_tag == 13', 'BN_PRESENCE_BROADCAST_TIME', 'lua_pushboolean(L, isOnline)'],
  invite: ['lua_pushnumber(L, presenceId)', 'givenName', 'surname', 'lua_pushstring(L, message)', 'lua_pushnumber(L, time)'],
};

test('the bridge takes over exactly the 23 stock BN* globals', () => {
  const bridge = read(BRIDGE);
  const names = [...braceList(bridge, 'const char* const kNames[kNameCount] =').matchAll(/"(\w+)"/g)].map((m) => m[1]);
  assert.deepEqual(names, TAKEN_NAMES, 'the takeover table must be these 23 names in this order');
  assert.equal(new Set(names).size, names.length, 'no duplicate registrations');

  const enumBody = braceList(bridge, 'enum NameIndex : uint32_t {');
  const indexes = [...enumBody.matchAll(/(kBN\w+)/g)].map((m) => m[1]);
  assert.equal(indexes.length, TAKEN_NAMES.length, 'one enum slot per name');
  assert.deepEqual(indexes.map((name) => `BN${name.slice(3)}`), TAKEN_NAMES, 'enum slot i must name entry i');

  const stock = stockNames();
  assert.equal(stock.length, 57, 'the stock table is the 57-entry reference');
  for (const name of TAKEN_NAMES) {
    assert.equal(stock.filter((entry) => entry === name).length, 1, `${name} must already be a stock global`);
  }
  assert.ok(!stock.includes('NativeBridgeActive'), 'the handshake is a CoA native, never a BN* global');
});

test('every registered name is paired with the script of the same suffix', () => {
  const bridge = read(BRIDGE);
  const scripts = [...braceList(bridge, 'lua_CFunction const kScripts[kNameCount] =').matchAll(/(Script_\w+)/g)].map((m) => m[1]);
  assert.deepEqual(scripts, TAKEN_NAMES.map((name) => `Script_${name}`));
  for (const fn of scripts) {
    const defined = [...bridge.matchAll(new RegExp(`int32_t ${fn}\\(lua_State\\* L\\)`, 'g'))].length;
    assert.equal(defined, 1, `${fn} must be defined exactly once`);
  }
  const install = span(bridge, 'void Install() {');
  assert.match(install, /FrameScript_RegisterFunction\(kNames\[i\], kScripts\[i\]\)/, 'only the paired row is registered');
});

// Width is the success path's return: stock helpers return 0 first when the index is out of range.
const width = (body, kind) => {
  const returns = [...body.matchAll(/return (\d+);/g)].map((match) => Number(match[1]));
  assert.ok(returns.length > 0, `${kind} tuple must state its width`);
  return returns[returns.length - 1];
};

test('BNGetFriendInfo pushes the 14 friend slots in stock order', () => {
  const bridge = read(BRIDGE);
  const ours = span(bridge, 'int32_t PushFriend(lua_State* L, const FriendInfo& info) {');
  const stock = topLevel(read(STOCK_UI), 'int32_t BattlenetUI::BNGetFriendInfoHelper(lua_State* L, uint32_t index) {');
  assert.equal(FRIEND_SLOTS.length, 14);
  assert.equal(width(ours, 'friend'), 14);
  assert.equal(width(stock, 'stock friend'), 14);
  assertOrder(ours, BRIDGE_ANCHORS.friend, 'bridge PushFriend');
  assertOrder(stock, STOCK_ANCHORS.friend, 'stock BNGetFriendInfoHelper');
  // Stock answers nil for an absent toon/message and an absent note; the bridge keeps those nils
  // except for note, which the RealID protocol always carries, so it is always a string.
  assert.match(ours, /if \(info\.hasToon\) \{\s*lua_pushstring\(L, info\.toonName\.c_str\(\)\);\s*lua_pushnumber\(L, static_cast<lua_Number>\(info\.toonId\)\);\s*lua_pushstring\(L, info\.program\.c_str\(\)\);\s*\} else \{\s*lua_pushnil\(L\);\s*lua_pushnil\(L\);\s*lua_pushnil\(L\);/, 'an absent toon leaves three nils, as stock does');
  assert.match(ours, /if \(info\.hasCustomMessage\) \{\s*lua_pushstring\(L, info\.customMessage\.c_str\(\)\);\s*\} else \{\s*lua_pushnil\(L\);/, 'an absent custom message is nil');
  assert.match(ours, /lua_pushstring\(L, info\.note\.c_str\(\)\);/, 'note is always a string');
  assert.match(stock, /lua_pushnil\(L\);/, 'stock leaves absent slots nil');
});

test('BNGetFriendToonInfo and BNGetToonInfo push the 14 toon slots in stock order', () => {
  const bridge = read(BRIDGE);
  const ours = span(bridge, 'int32_t PushToon(lua_State* L, const ToonInfo& info) {');
  const stock = topLevel(read(STOCK_UI), 'int32_t BattlenetUI::BNGetToonInfoHelper(lua_State* L, uint32_t presenceId) {');
  assert.equal(TOON_SLOTS.length, 14);
  assert.equal(width(ours, 'toon'), 14);
  assert.equal(width(stock, 'stock toon'), 14);
  assertOrder(ours, BRIDGE_ANCHORS.toon, 'bridge PushToon');
  assertOrder(stock, STOCK_ANCHORS.toon, 'stock BNGetToonInfoHelper');
  // The RealID protocol carries one toon per friend, so only toon 1 can answer.
  assert.match(span(bridge, 'int32_t Script_BNGetFriendToonInfo(lua_State* L) {'), /toonIndex != 1/, 'a second toon cannot exist');
});

test('BNGetFriendInviteInfo pushes the 5 invite slots in stock order', () => {
  const bridge = read(BRIDGE);
  const ours = span(bridge, 'int32_t PushInvite(lua_State* L, const InviteInfo& info) {');
  const stock = topLevel(read(STOCK_SCRIPTS), 'static int32_t Script_BNGetFriendInviteInfo(lua_State* L) {');
  assert.equal(INVITE_SLOTS.length, 5);
  assert.equal(width(ours, 'invite'), 5);
  assert.equal(width(stock, 'stock invite'), 5);
  assert.match(span(bridge, 'int32_t Script_BNGetFriendInviteInfo(lua_State* L) {'), /PushInvite\(/, 'the script only unpacks the index');
  assertOrder(ours, BRIDGE_ANCHORS.invite, 'bridge PushInvite');
  assertOrder(stock, STOCK_ANCHORS.invite, 'stock Script_BNGetFriendInviteInfo');
  // Both indexes are 1-based: stock subtracts one, the policy header does it for the bridge.
  assert.match(stock, /number - 1/, 'stock indexes invites from 1');
  assert.match(span(read(POLICY), 'inline const FriendRecord* FriendAt('), /index - 1/, 'the policy keeps the stock 1-based accessor');
  assert.ok(!/static_cast<int32_t>\(value\) - 1/.test(bridge), 'the bridge must hand the raw 1-based index to the policy');
});

test('stock bodies are captured before the takeover and restored on uninstall', () => {
  const bridge = read(BRIDGE);
  const install = span(bridge, 'void Install() {');
  const uninstall = span(bridge, 'void Uninstall() {');
  const capture = span(bridge, 'void CaptureStock(lua_State* L) {');
  const restore = span(bridge, 'void RestoreStock() {');
  assert.ok(!/lua_State\*\s+s_\w+/.test(bridge), 'no lua_State may outlive one InitializeFrameXML');
  assert.ok(install.indexOf('FrameScript_GetContext()') < install.indexOf('CaptureStock(L)'));
  assert.ok(install.indexOf('CaptureStock(L)') < install.indexOf('FrameScript_RegisterFunction(kNames[i], kScripts[i])'), 'capture precedes the takeover');
  assert.match(install, /if \(L == nullptr\) \{/, 'a missing context aborts the install');
  assert.match(capture, /lua_getglobal\(L, kNames\[i\]\)/);
  assert.match(capture, /lua_tocfunction\(L, -1\)/);
  assert.match(capture, /captured != kScripts\[i\]/, 'a reinstall must not capture its own wrapper');
  assert.match(restore, /s_stock\[i\] != nullptr/, 'only captured names are restored');
  assert.match(restore, /FrameScript_RegisterFunction\(kNames\[i\], s_stock\[i\]\)/);
  assert.ok(uninstall.indexOf('SetChangeHook(nullptr)') < uninstall.indexOf('RestoreStock()'));
  assert.ok(uninstall.indexOf('RestoreStock()') < uninstall.indexOf('SetNativeBridgeActive(false)'));
  assert.ok(!install.includes('CoA::Events::Signal'), 'Install runs before FrameScript_CreateEvents, so it signals nothing');
});

test('the bridge is mounted inside InitializeFrameXML right after LoadScriptFunctions', () => {
  const gameui = read('WoW', 'Source', 'Ui', 'GameUI.cpp');
  const mount = 'CoA::RealId::Bridge::Install();';
  assert.equal(gameui.split(mount).length - 1, 1, 'exactly one mount point');
  const initialize = topLevel(gameui, 'void CGGameUI::InitializeFrameXML() {');
  const at = initialize.indexOf(mount);
  assert.ok(at > 0, 'Install sits inside InitializeFrameXML');
  assert.ok(at > initialize.lastIndexOf('LoadScriptFunctions();'), 'stock BN* are registered by LoadScriptFunctions');
  assert.ok(at < initialize.indexOf('FrameScript_CreateEvents('), 'events exist by the time the bridge could signal');
  assert.ok(initialize.indexOf('FrameScript_Destroy();') < initialize.indexOf('FrameScript_Initialize('), 'a fresh lua_State precedes every install');
});

test('the bridge reuses the RealId command layer instead of a second send path', () => {
  const bridge = read(BRIDGE);
  const header = read(realId('RealIdClient.h'));
  for (const command of ['CommandInvite', 'CommandRespond', 'CommandRemove', 'CommandSetNote', 'CommandWhisper']) {
    assert.ok(bridge.includes(`${command}(`), `the bridge must call ${command}`);
    assert.match(header, new RegExp(`${command}\\(`), `RealIdClient.h must declare ${command}`);
  }
  assert.match(bridge, /#include "CoA\/Source\/Modules\/RealId\/RealIdClient\.h"/);
  for (const banned of ['AddWait', 'SendRealId', 'CDataStore', 'SendPacket', 'COA_PACKET']) {
    assert.ok(!bridge.includes(banned), `the bridge must not carry a second send/ticket path: ${banned}`);
  }
});

test('whisper packets are rendered through the store render hook while the bridge owns the globals', () => {
  const client = read(realId('RealIdClient.cpp'));
  assert.doesNotMatch(client, /RealIdBattleNet\.h|Bridge::OnWhisper/, 'CoA.lib must not name a WoW-side symbol, or CoATests cannot link');
  const handler = topLevel(client, 'int32_t OnWhisperPacket(');
  assert.match(handler, /store\.OnWhisper\(packet\.presenceId, packet\.direction, packet\.text\)/, 'the packet still enters the store');

  const header = read(realId('RealIdState.h'));
  assert.match(header, /using WhisperHook = void \(\*\)\(uint32_t presenceId, uint8_t direction, const std::string& text\);/, 'the store owns the render hook');
  assert.match(header, /void SetWhisperHook\(WhisperHook hook\);/, 'the bridge registers itself, not the other way round');

  const state = span(read(realId('RealIdState.cpp')), 'void Store::OnWhisper(uint32_t presenceId, uint8_t direction, const std::string& text) {');
  assert.match(state, /if \(whisperHook_ != nullptr\) \{\s*whisperHook_\(presenceId, direction, text\);/, 'both directions reach the renderer');
  assert.ok(state.indexOf('whisperHook_(presenceId') < state.indexOf('if (direction != 1)'), 'rendering happens before the echo early-return');

  const battle = read(BRIDGE);
  assert.match(span(battle, 'void Install() {'), /GetStore\(\)\.SetWhisperHook\(&OnWhisper\)/, 'install subscribes the render hook');
  assert.match(span(battle, 'void Uninstall() {'), /GetStore\(\)\.SetWhisperHook\(nullptr\)/, 'uninstall restores stock rendering');

  const bridge = span(battle, 'void OnWhisper(uint32_t presenceId, uint8_t direction, const std::string& text) {');
  assert.match(bridge, /if \(!s_installed\) \{\s*return;/, 'stock behaviour stays untouched while the bridge is off');
  assert.match(bridge, /direction != 0 \? CHAT_MSG_BN_WHISPER_INFORM : CHAT_MSG_BN_WHISPER/, 'incoming and outgoing keep the stock message types');
  assert.match(bridge, /FilterChatLinks\(text\.c_str\(\), filtered, 1021\)/, 'what is rendered is the filtered text, as stock does');
  assert.match(bridge, /CGChat::AddChatMessage\(filtered, type, name/, 'the render goes through CGChat, not a private chat window');
});

test('the Lua layers step aside while the native bridge owns the globals', () => {
  const compat = read('client', 'addons', 'CoARealID', 'Compat.lua');
  const chat = read('client', 'addons', 'CoARealID', 'Chat.lua');
  for (const [file, source, signature] of [
    ['Compat.lua', compat, 'function UI.InstallCompat()'],
    ['Chat.lua', chat, 'function UI.OnWhisperEvent(presenceId, direction, text)'],
  ]) {
    const body = source.slice(source.indexOf(signature), source.indexOf('\nend', source.indexOf(signature)));
    const first = body.split('\n').slice(1).map((line) => line.trim()).filter(Boolean)[0];
    assert.equal(first, 'if BridgeActive() then return end', `${file} must bail out before rendering when the bridge is live`);
    assert.match(source, /CoARealID\.NativeBridgeActive/, `${file} and the bridge must share one判据`);
  }
  const client = read(realId('RealIdClient.cpp'));
  assert.match(client, /COA_NATIVE\("CoARealID", "NativeBridgeActive", LuaNativeBridgeActive\)/);
  const install = span(read(BRIDGE), 'void Install() {');
  assert.match(install, /SetNativeBridgeActive\(true\)/, 'the handshake flips with the takeover');
});

test('state changes reach the bridge from the single inbound tail', () => {
  const stateHeader = read(realId('RealIdState.h'));
  assert.match(stateHeader, /using ChangeHook = void \(\*\)\(\);/, 'the hook is a bare function pointer, no allocation per notification');
  assert.match(stateHeader, /void SetChangeHook\(ChangeHook hook\);/);
  assert.match(stateHeader, /void NotifyChanged\(\);/);
  const client = read(realId('RealIdClient.cpp'));
  const signal = topLevel(client, 'void SignalState() {');
  assert.match(signal, /GetStore\(\)\.NotifyChanged\(\)/, 'one notification tail covers every inbound handler');
  assert.equal(client.split('GetStore().NotifyChanged()').length - 1, 1, 'exactly one notification site');
  const bridge = read(BRIDGE);
  assert.match(span(bridge, 'void Install() {'), /GetStore\(\)\.SetChangeHook\(&OnStoreChanged\)/);
  assert.match(span(bridge, 'void Uninstall() {'), /GetStore\(\)\.SetChangeHook\(nullptr\)/);
});

test('the policy header stays free of Lua, Engine and WoW so CoATests can link it', () => {
  const policy = read(POLICY);
  const includes = policy.split('\n').map((line) => line.trim()).filter((line) => line.startsWith('#include'));
  assert.deepEqual(includes, [
    '#include "CoA/Source/Modules/RealId/RealIdState.h"',
    '#include <cstdint>',
    '#include <string>',
    '#include <vector>',
  ], 'the policy leans only on the in-memory state header and three standard headers');
  assert.ok(!/lua_State|lua_/.test(policy), 'no Lua coupling: CoATests links CoA, not Engine');
  for (const event of ['BN_CONNECTED', 'BN_FRIEND_LIST_SIZE_CHANGED', 'BN_FRIEND_INVITE_LIST_INITIALIZED', 'BN_FRIEND_INVITE_ADDED', 'BN_FRIEND_INVITE_REMOVED', 'BN_FRIEND_INFO_CHANGED']) {
    assert.ok(policy.includes(event), `${event} must be the stock event name`);
    assert.ok(read('WoW', 'Source', 'Ui', 'Types.h').includes(`EVENT(${event},`), `${event} must exist in the stock event table`);
  }
});
