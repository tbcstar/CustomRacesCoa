// RealIdClient.cpp: thin glue only (TECHNICAL.md sections 4-5). Packets go to the Store, Lua only calls actions.
#include "CoA/Source/Modules/RealId/RealIdClient.h"
#include "CoA/Source/Modules/RealId/RealIdProtocol.h"
#include "CoA/Source/Modules/RealId/RealIdState.h"
#include "CoA/Source/Runtime/ClientHooks.h"
#include "CoA/Source/Runtime/Events.h"
#include "CoA/Source/Runtime/Lifecycle.h"
#include "CoA/Source/Runtime/Logger.h"
#include "CoA/Source/Runtime/LuaReg.h"
#include "CoA/Source/Runtime/Packets.h"
#include "CoA/Source/Runtime/Script.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include <cstdio>
#include <string>
#include <utility>
#include <windows.h>

namespace {
    using namespace CoA::RealId;

    uint64_t NowMs() {
        return static_cast<uint64_t>(GetTickCount());
    }

    // Set by Bridge::Install/Uninstall; CoARealID.NativeBridgeActive() reads it.
    bool s_nativeBridgeActive = false;

    void SignalState() {
        CoA::Events::Signal("COA_REALID_STATE", nullptr);
        // The BN bridge reads this same Store; the hook is the only place it learns state moved.
        GetStore().NotifyChanged();
    }

    void SignalResult(uint8_t kind, uint8_t code, uint32_t targetId) {
        CoA::Events::Signal("COA_REALID_RESULT", "%u%u%u",
            static_cast<unsigned>(kind), static_cast<unsigned>(code), static_cast<unsigned>(targetId));
    }

    bool HasInvite(const Store& store, uint32_t inviteId) {
        for (const Invite& invite : store.Invites()) {
            if (invite.inviteId == inviteId) {
                return true;
            }
        }

        return false;
    }

    // Inbound handlers. Decode* already logs its one Warning line, so a false result just leaves the Store alone.
    int32_t OnFeaturePacket(void*, uint32_t, uint32_t, CDataStore* msg) {
        FeaturePacket packet;

        if (!DecodeFeature(*msg, packet)) {
            return 0;
        }

        GetStore().SetFeature(packet.enabled != 0, packet.ownAccountId);
        SignalState();
        return 1;
    }

    int32_t OnListPacket(void*, uint32_t, uint32_t, CDataStore* msg) {
        ListPacket packet;

        if (!DecodeList(*msg, packet)) {
            return 0;
        }

        GetStore().SetList(std::move(packet.friends), std::move(packet.invites));
        SignalState();
        return 1;
    }

    int32_t OnWhisperPacket(void*, uint32_t, uint32_t, CDataStore* msg) {
        WhisperPacket packet;

        if (!DecodeWhisper(*msg, packet)) {
            return 0;
        }

        Store& store = GetStore();
        const size_t before = store.Waits().size();
        // The store feeds the bridge's render hook itself, so calling the bridge again here would print twice.
        store.OnWhisper(packet.presenceId, packet.direction, packet.text);
        const bool settled = store.Waits().size() != before;
        CoA::Events::Signal("COA_REALID_WHISPER", "%u%u%s",
            static_cast<unsigned>(packet.presenceId), static_cast<unsigned>(packet.direction), packet.text.c_str());

        if (settled) {
            SignalState();
        }

        return 1;
    }

    int32_t OnResultPacket(void*, uint32_t, uint32_t, CDataStore* msg) {
        uint8_t code = 0;

        if (!DecodeResult(*msg, code)) {
            return 0;
        }

        Store& store = GetStore();

        if (!store.AttributeResult(code)) {
            char line[96];
            std::snprintf(line, sizeof(line), "RealId: RESULT code %u has no matching wait", static_cast<unsigned>(code));
            CoA::Logger::Write(CoA::Logger::Warning, line);
            return 1;
        }

        const ResultNotice& notice = store.LastResult();
        SignalResult(notice.kind, notice.code, notice.targetId);
        SignalState();
        return 1;
    }

    int32_t OnFriendUpdatePacket(void*, uint32_t, uint32_t, CDataStore* msg) {
        FriendRecord record;

        if (!DecodeFriendUpdate(*msg, record)) {
            return 0;
        }

        GetStore().UpsertFriend(std::move(record));
        SignalState();
        return 1;
    }

    int32_t OnFriendRemovedPacket(void*, uint32_t, uint32_t, CDataStore* msg) {
        uint32_t presenceId = 0;

        if (!DecodeFriendRemoved(*msg, presenceId)) {
            return 0;
        }

        GetStore().EraseFriend(presenceId);
        SignalState();
        return 1;
    }

    int32_t OnInviteAddedPacket(void*, uint32_t, uint32_t, CDataStore* msg) {
        Invite invite;

        if (!DecodeInviteAdded(*msg, invite)) {
            return 0;
        }

        GetStore().UpsertInvite(invite);
        SignalState();
        return 1;
    }

    int32_t OnInviteRemovedPacket(void*, uint32_t, uint32_t, CDataStore* msg) {
        uint32_t inviteId = 0;

        if (!DecodeInviteRemoved(*msg, inviteId)) {
            return 0;
        }

        GetStore().EraseInvite(inviteId);
        SignalState();
        return 1;
    }

    // ---- Lua argument helpers: missing or mistyped arguments never raise a Lua error.
    bool ArgString(lua_State* L, int index, std::string& out) {
        if (lua_type(L, index) != LUA_TSTRING) {
            return false;
        }

        size_t length = 0;
        const char* text = lua_tolstring(L, index, &length);
        out.assign(text != nullptr ? text : "", length);
        return true;
    }

    bool ArgU32(lua_State* L, int index, uint32_t& out) {
        if (lua_type(L, index) != LUA_TNUMBER) {
            return false;
        }

        const double value = static_cast<double>(lua_tonumber(L, index));

        if (!(value >= 0.0) || value > 4294967295.0) {
            return false;
        }

        out = static_cast<uint32_t>(value);
        return true;
    }

    void SetBoolField(lua_State* L, const char* key, bool value) {
        lua_pushboolean(L, value ? 1 : 0);
        lua_setfield(L, -2, key);
    }

    void SetNumberField(lua_State* L, const char* key, double value) {
        lua_pushnumber(L, value);
        lua_setfield(L, -2, key);
    }

    void SetStringField(lua_State* L, const char* key, const std::string& value) {
        lua_pushlstring(L, value.data(), value.size());
        lua_setfield(L, -2, key);
    }

    // pending.respond / pending.remove: keyed by id, only for waits still inside the 5 s UI window.
    void PushPendingTable(lua_State* L, const Store& store, uint8_t kind) {
        lua_newtable(L);

        for (const Wait& wait : store.Waits()) {
            if (wait.expired || wait.kind != kind) {
                continue;
            }

            lua_pushnumber(L, static_cast<double>(wait.targetId));
            lua_pushboolean(L, 1);
            lua_rawset(L, -3);
        }
    }

    int LuaGetState(lua_State* L) {
        const Store& store = GetStore();
        lua_newtable(L);
        SetBoolField(L, "sessionActive", store.SessionActive());
        SetBoolField(L, "featureKnown", store.FeatureKnown());
        SetBoolField(L, "enabled", store.Enabled());
        SetBoolField(L, "listLoaded", store.ListLoaded());
        SetNumberField(L, "ownAccountId", static_cast<double>(store.OwnAccountId()));

        lua_newtable(L);
        int index = 0;

        for (const FriendRecord& friendRecord : store.Friends()) {
            lua_newtable(L);
            SetNumberField(L, "presenceId", static_cast<double>(friendRecord.presenceId));
            SetStringField(L, "displayName", friendRecord.displayName);
            SetStringField(L, "note", friendRecord.note);
            SetBoolField(L, "online", friendRecord.online);

            if (friendRecord.online) {
                SetNumberField(L, "guid", static_cast<double>(friendRecord.guid));
                SetStringField(L, "charName", friendRecord.charName);
                SetNumberField(L, "classId", static_cast<double>(friendRecord.classId));
                SetNumberField(L, "raceId", static_cast<double>(friendRecord.raceId));
                SetNumberField(L, "level", static_cast<double>(friendRecord.level));
                SetNumberField(L, "zoneId", static_cast<double>(friendRecord.zoneId));
                SetBoolField(L, "afk", friendRecord.Afk());
                SetBoolField(L, "dnd", friendRecord.Dnd());
                SetNumberField(L, "team", static_cast<double>(friendRecord.team));
            }

            lua_rawseti(L, -2, ++index);
        }

        lua_setfield(L, -2, "friends");
        lua_newtable(L);
        index = 0;

        for (const Invite& invite : store.Invites()) {
            lua_newtable(L);
            SetNumberField(L, "inviteId", static_cast<double>(invite.inviteId));
            SetStringField(L, "displayName", invite.displayName);
            SetStringField(L, "note", invite.note);
            SetNumberField(L, "sentTime", static_cast<double>(invite.sentTime));
            lua_rawseti(L, -2, ++index);
        }

        lua_setfield(L, -2, "invites");
        lua_newtable(L);
        bool invitePending = false;

        for (const Wait& wait : store.Waits()) {
            if (!wait.expired && wait.kind == kWaitInvite) {
                invitePending = true;
                break;
            }
        }

        SetBoolField(L, "invite", invitePending);
        PushPendingTable(L, store, kWaitRespond);
        lua_setfield(L, -2, "respond");
        PushPendingTable(L, store, kWaitRemove);
        lua_setfield(L, -2, "remove");
        lua_setfield(L, -2, "pending");
        lua_newtable(L);
        const ResultNotice& result = store.LastResult();
        SetNumberField(L, "seq", static_cast<double>(result.seq));
        SetNumberField(L, "kind", static_cast<double>(result.kind));
        SetNumberField(L, "code", static_cast<double>(result.code));
        SetNumberField(L, "targetId", static_cast<double>(result.targetId));
        SetStringField(L, "text", result.text);
        lua_setfield(L, -2, "result");
        return 1;
    }

    int LuaInvite(lua_State* L) {
        std::string target;
        std::string note;

        if (!ArgString(L, 1, target) || !ArgString(L, 2, note)) {
            lua_pushnil(L);
            return 1;
        }

        lua_pushnumber(L, static_cast<double>(CommandInvite(target, note, NowMs())));
        return 1;
    }

    int LuaRespond(lua_State* L, bool accept) {
        uint32_t inviteId = 0;

        if (!ArgU32(L, 1, inviteId)) {
            lua_pushboolean(L, 0);
            return 1;
        }

        lua_pushboolean(L, CommandRespond(inviteId, accept, NowMs()) ? 1 : 0);
        return 1;
    }

    int LuaAcceptInvite(lua_State* L) {
        return LuaRespond(L, true);
    }

    int LuaDeclineInvite(lua_State* L) {
        return LuaRespond(L, false);
    }

    int LuaRemoveFriend(lua_State* L) {
        uint32_t presenceId = 0;

        if (!ArgU32(L, 1, presenceId)) {
            lua_pushboolean(L, 0);
            return 1;
        }

        lua_pushboolean(L, CommandRemove(presenceId, NowMs()) ? 1 : 0);
        return 1;
    }

    int LuaSetNote(lua_State* L) {
        uint32_t presenceId = 0;
        std::string note;

        if (!ArgU32(L, 1, presenceId) || !ArgString(L, 2, note)) {
            lua_pushboolean(L, 0);
            return 1;
        }

        lua_pushboolean(L, CommandSetNote(presenceId, note, NowMs()) ? 1 : 0);
        return 1;
    }

    int LuaWhisper(lua_State* L) {
        uint32_t presenceId = 0;
        std::string text;

        if (!ArgU32(L, 1, presenceId) || !ArgString(L, 2, text)) {
            lua_pushboolean(L, 0);
            return 1;
        }

        lua_pushboolean(L, CommandWhisper(presenceId, text, NowMs()) ? 1 : 0);
        return 1;
    }

    int LuaNativeBridgeActive(lua_State* L) {
        lua_pushboolean(L, NativeBridgeActive() ? 1 : 0);
        return 1;
    }

    int LuaCountCodePoints(lua_State* L) {
        std::string text;

        if (!ArgString(L, 1, text)) {
            lua_pushnil(L);
            return 1;
        }

        lua_pushnumber(L, static_cast<double>(CountCodePoints(text)));
        return 1;
    }

    int LuaLimitText(lua_State* L) {
        std::string text;
        uint32_t maxCodePoints = 0;

        if (!ArgString(L, 1, text) || !ArgU32(L, 2, maxCodePoints)) {
            lua_pushnil(L);
            return 1;
        }

        const std::string limited = TruncateCodePoints(text, maxCodePoints);
        lua_pushlstring(L, limited.data(), limited.size());
        lua_pushnumber(L, static_cast<double>(CountCodePoints(limited)));
        return 2;
    }

    int LuaValidateTarget(lua_State* L) {
        std::string target;
        lua_pushboolean(L, ArgString(L, 1, target) && IsValidTarget(target) ? 1 : 0);
        return 1;
    }

    void OnEnterWorld() {
        GetStore().StartSession(NowMs());
        SendHello();
        SignalState();
    }

    void OnLeaveWorld() {
        GetStore().Reset();
        SignalState();
    }

    void Tick() {
        const uint64_t now = NowMs();
        Store& store = GetStore();

        if (store.HelloRetryDue(now)) {
            SendHello();
            store.MarkHelloRetry();
        }

        if (store.Tick(now)) {
            SignalState();
        }
    }

    const CoA::Binding s_bindings[] = {
        COA_NATIVE("CoARealID", "GetState", LuaGetState),
        COA_NATIVE("CoARealID", "Invite", LuaInvite),
        COA_NATIVE("CoARealID", "AcceptInvite", LuaAcceptInvite),
        COA_NATIVE("CoARealID", "DeclineInvite", LuaDeclineInvite),
        COA_NATIVE("CoARealID", "RemoveFriend", LuaRemoveFriend),
        COA_NATIVE("CoARealID", "SetNote", LuaSetNote),
        COA_NATIVE("CoARealID", "Whisper", LuaWhisper),
        COA_NATIVE("CoARealID", "CountCodePoints", LuaCountCodePoints),
        COA_NATIVE("CoARealID", "LimitText", LuaLimitText),
        COA_NATIVE("CoARealID", "ValidateTarget", LuaValidateTarget),
        COA_NATIVE("CoARealID", "NativeBridgeActive", LuaNativeBridgeActive),
    };
}


// ---- Command layer: the Lua natives above and the native Battle.net bridge share exactly one
// validate -> send -> wait-ticket -> notify path, so AC-24 attribution cannot drift into two rules.
uint8_t CoA::RealId::CommandInvite(const std::string& target, const std::string& note, uint64_t nowMs) {
    Store& store = GetStore();

    if (!store.CanSend()) {
        return kInviteUnavailable;
    }

    if (!IsValidTarget(target)) {
        store.RecordLocalResult(kWaitInvite, 1);
        SignalResult(kWaitInvite, 1, 0);
        SignalState();
        return kInviteInvalid;
    }

    SendInvite(target, TruncateCodePoints(note, 127));
    store.AddWait(kWaitInvite, 0, "", nowMs);
    SignalState();
    return kInviteSent;
}

bool CoA::RealId::CommandRespond(uint32_t inviteId, bool accept, uint64_t nowMs) {
    Store& store = GetStore();

    if (!store.CanSend() || !HasInvite(store, inviteId)) {
        return false;
    }

    SendInviteRespond(inviteId, accept);
    store.AddWait(kWaitRespond, inviteId, "", nowMs);
    SignalState();
    return true;
}

bool CoA::RealId::CommandRemove(uint32_t presenceId, uint64_t nowMs) {
    Store& store = GetStore();

    if (!store.CanSend() || store.FindFriend(presenceId) == nullptr) {
        return false;
    }

    SendRemove(presenceId);
    store.AddWait(kWaitRemove, presenceId, "", nowMs);
    SignalState();
    return true;
}

// Notes take no wait ticket: the server echoes the final value in FRIEND_UPDATE.
bool CoA::RealId::CommandSetNote(uint32_t presenceId, const std::string& note, uint64_t) {
    Store& store = GetStore();
    FriendRecord* friendRecord = store.CanSend() ? store.FindFriend(presenceId) : nullptr;

    if (friendRecord == nullptr) {
        return false;
    }

    const std::string limited = TruncateCodePoints(note, 127);

    if (limited == friendRecord->note) {
        return false;
    }

    SendSetNote(presenceId, limited);
    friendRecord->note = limited;   // optimistic; a later FRIEND_UPDATE carries the final value.
    SignalState();
    return true;
}

bool CoA::RealId::CommandWhisper(uint32_t presenceId, const std::string& text, uint64_t nowMs) {
    Store& store = GetStore();

    if (!store.CanSend() || store.FindFriend(presenceId) == nullptr) {
        return false;
    }

    const std::string limited = TruncateCodePoints(text, 255);

    if (limited.empty()) {
        return false;
    }

    SendWhisper(presenceId, limited);
    store.AddWait(kWaitWhisper, presenceId, limited, nowMs);
    SignalState();
    return true;
}

void CoA::RealId::SetNativeBridgeActive(bool active) {
    s_nativeBridgeActive = active;
}

bool CoA::RealId::NativeBridgeActive() {
    return s_nativeBridgeActive;
}
void CoA::RealId::Init() {
    COA_PACKET(SMSG_REALID_FEATURE, OnFeaturePacket);
    COA_PACKET(SMSG_REALID_LIST, OnListPacket);
    COA_PACKET(SMSG_REALID_WHISPER, OnWhisperPacket);
    COA_PACKET(SMSG_REALID_RESULT, OnResultPacket);
    COA_PACKET(SMSG_REALID_FRIEND_UPDATE, OnFriendUpdatePacket);
    COA_PACKET(SMSG_REALID_FRIEND_REMOVED, OnFriendRemovedPacket);
    COA_PACKET(SMSG_REALID_INVITE_ADDED, OnInviteAddedPacket);
    COA_PACKET(SMSG_REALID_INVITE_REMOVED, OnInviteRemovedPacket);

    // Send-only CMSG values must never collide with an inbound slot; report a clash instead of overwriting it.
    const uint16_t sendOnly[] = {
        CMSG_REALID_HELLO, CMSG_REALID_INVITE, CMSG_REALID_INVITE_RESPOND,
        CMSG_REALID_REMOVE, CMSG_REALID_SET_NOTE, CMSG_REALID_WHISPER,
    };
    for (uint16_t opcode : sendOnly) {
        if (CoA::Packets::Has(opcode)) {
            char message[96];
            std::snprintf(message, sizeof(message), "RealId: send-only opcode 0x%X is already registered as inbound", static_cast<unsigned>(opcode));
            CoA::Logger::Write(CoA::Logger::Warning, message);
        }
    }

    CoA::Events::Queue("COA_REALID_STATE");
    CoA::Events::Queue("COA_REALID_RESULT");
    CoA::Events::Queue("COA_REALID_WHISPER");
    COA_EVENT("COA_REALID_STATE");
    COA_EVENT("COA_REALID_RESULT");
    COA_EVENT("COA_REALID_WHISPER");

    CoA::LuaReg::AddModule(s_bindings, sizeof(s_bindings) / sizeof(s_bindings[0]));

    // No afterUiReload hook: the Store lives in C++, so /reload only needs a fresh GetState().
    CoA::ClientHooks::afterEnterWorld.Add(OnEnterWorld);
    CoA::ClientHooks::leaveWorld.Add(OnLeaveWorld);
    CoA::Lifecycle::OnAfterIdle(Tick);
}
