// RealID client layer: registration, packet-to-Store routing, events, CoARealID natives and lifecycle hooks (TECHNICAL.md sections 4-5).

#include "CoA/Source/Modules/RealId/RealIdClient.h"
#include "CoA/Source/Modules/RealId/RealIdProtocol.h"
#include "CoA/Source/Modules/RealId/RealIdState.h"
#include "CoA/Source/Runtime/ClientHooks.h"
#include "CoA/Source/Runtime/Events.h"
#include "CoA/Source/Runtime/Lifecycle.h"
#include "CoA/Source/Runtime/LuaReg.h"
#include "CoA/Source/Runtime/Packets.h"
#include "CoA/Tests/Support.h"
#include "CoA/Tests/TestMain.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "WoW/Source/Net/Types.h"
#include <Windows.h>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

namespace {
    namespace R = CoA::RealId;

    void ResetRealIdForTest() {
        CoA::LuaReg::Reset();
        CoA::Packets::Clear();
        CoA::Lifecycle::Reset();
        CoA::ClientHooks::afterEnterWorld.Clear();
        CoA::ClientHooks::leaveWorld.Clear();
        CoA::Events::ResetQueue();
        R::GetStore().Reset();
        CoATest::StopRecordingSignals();
        CoATest::StopRecordingPackets();
    }

    struct ScopedRealId {
        ScopedRealId() {
            ResetRealIdForTest();
            R::Init();
        }

        ~ScopedRealId() {
            ResetRealIdForTest();
        }
    };

    struct LuaGuard {
        lua_State* state;

        explicit LuaGuard(lua_State* L) : state(L) {}
        ~LuaGuard() { lua_close(state); }
    };

    bool PacketsAre(const std::vector<std::vector<uint8_t>>& expected) {
        const std::vector<std::vector<uint8_t>>& got = CoATest::SentPackets();

        if (got == expected) {
            return true;
        }

        std::printf("  packets: got %zu, expected %zu\n", got.size(), expected.size());

        for (size_t i = 0; i < got.size() && i < expected.size(); ++i) {
            if (got[i] != expected[i]) {
                std::printf("  packet %zu: got %zu bytes, expected %zu bytes |", i, got[i].size(), expected[i].size());
                for (uint8_t byte : got[i]) {
                    std::printf(" %02X", byte);
                }
                std::printf(" |");
                for (uint8_t byte : expected[i]) {
                    std::printf(" %02X", byte);
                }
                std::printf("\n");
            }
        }

        return false;
    }

    bool SignalsAre(const std::vector<std::string>& expected) {
        const std::vector<std::string>& got = CoATest::Signals();

        if (got == expected) {
            return true;
        }

        std::printf("  signals: got");
        for (const std::string& line : got) {
            std::printf(" [%s]", line.c_str());
        }
        std::printf(", expected");
        for (const std::string& line : expected) {
            std::printf(" [%s]", line.c_str());
        }
        std::printf("\n");
        return false;
    }

    std::string Eval(lua_State* L, const std::string& expression) {
        const int base = lua_gettop(L);
        const std::string chunk = "return " + expression;

        if (luaL_dostring(L, chunk.c_str()) != 0) {
            const char* message = lua_tostring(L, -1);
            std::string error = std::string("<error:") + (message ? message : "lua error") + ">";
            lua_settop(L, base);
            return error;
        }

        std::string out;
        const int top = lua_gettop(L);

        for (int i = base + 1; i <= top; ++i) {
            if (i > base + 1) {
                out += "|";
            }

            switch (lua_type(L, i)) {
            case LUA_TNIL:
                out += "nil";
                break;
            case LUA_TBOOLEAN:
                out += lua_toboolean(L, i) ? "true" : "false";
                break;
            case LUA_TNUMBER: {
                char buffer[48];
                std::snprintf(buffer, sizeof(buffer), "%.10g", lua_tonumber(L, i));
                out += buffer;
                break;
            }
            case LUA_TSTRING: {
                size_t length = 0;
                const char* text = lua_tolstring(L, i, &length);
                out.append(text, length);
                break;
            }
            default:
                out += lua_typename(L, lua_type(L, i));
                break;
            }
        }

        lua_settop(L, base);
        return out;
    }

    bool ExpectTrue(lua_State* L, const std::string& expression) {
        const std::string got = Eval(L, expression);

        if (got == "true") {
            return true;
        }

        std::printf("  expected true: %s => %s\n", expression.c_str(), got.c_str());
        return false;
    }

    void PutStr(CoATest::Bytes& bytes, const std::string& text) {
        bytes.U32(static_cast<uint32_t>(text.size()));

        if (!text.empty()) {
            bytes.Raw(text.data(), static_cast<uint32_t>(text.size()));
        }
    }

    void PutFriend(CoATest::Bytes& bytes, const R::FriendRecord& record) {
        bytes.U32(record.presenceId);
        PutStr(bytes, record.displayName);
        PutStr(bytes, record.note);
        bytes.U8(record.online ? 1 : 0);

        if (record.online) {
            bytes.U64(record.guid);
            PutStr(bytes, record.charName);
            bytes.U8(record.classId);
            bytes.U8(record.raceId);
            bytes.U8(record.level);
            bytes.U32(record.zoneId);
            bytes.U8(record.flags);
            bytes.U8(record.team);
        }
    }

    void PutInvite(CoATest::Bytes& bytes, const R::Invite& invite) {
        bytes.U32(invite.inviteId);
        PutStr(bytes, invite.displayName);
        PutStr(bytes, invite.note);
        bytes.U32(invite.sentTime);
    }

    CoATest::Bytes ListPayload(const std::vector<R::FriendRecord>& friends, const std::vector<R::Invite>& invites) {
        CoATest::Bytes payload;
        payload.U32(static_cast<uint32_t>(friends.size()));

        for (const R::FriendRecord& record : friends) {
            PutFriend(payload, record);
        }

        payload.U32(static_cast<uint32_t>(invites.size()));

        for (const R::Invite& invite : invites) {
            PutInvite(payload, invite);
        }

        return payload;
    }

    R::FriendRecord MakeFriend(uint32_t presenceId, const std::string& displayName, bool online) {
        R::FriendRecord record;
        record.presenceId = presenceId;
        record.displayName = displayName;
        record.note = "note";
        record.online = online;

        if (online) {
            record.guid = 0x1122334455ULL;
            record.charName = "Annchar";
            record.classId = 2;
            record.raceId = 1;
            record.level = 60;
            record.zoneId = 1519;
            record.flags = 3;
            record.team = 2;
        }

        return record;
    }

    int32_t Deliver(uint32_t opcode, CoATest::Bytes& payload) {
        CDataStore message(payload.data.data(), static_cast<uint32_t>(payload.data.size()));
        int32_t result = -1;
        const bool routed = CoA::Packets::Dispatch(static_cast<int32_t>(opcode), 0, &message, result);
        return routed ? result : -1;
    }

    void DeliverFeature(uint8_t enabled, uint32_t ownAccountId) {
        CoATest::Bytes payload;
        payload.U8(enabled).U32(ownAccountId);
        CHECK(Deliver(R::SMSG_REALID_FEATURE, payload) == 1);
    }

    void DeliverFriend(const R::FriendRecord& record) {
        CoATest::Bytes payload;
        PutFriend(payload, record);
        CHECK(Deliver(R::SMSG_REALID_FRIEND_UPDATE, payload) == 1);
    }

    COA_TEST(RealIdClient_RegistersInboundHandlersEventsAndNatives) {
        static_assert(NUM_MSG_TYPES == 0x51F, "NUM_MSG_TYPES must stay the stock 0x51F: RealID only uses the custom table");

        const uint32_t inbound[] = {
            R::SMSG_REALID_FEATURE, R::SMSG_REALID_LIST, R::SMSG_REALID_WHISPER, R::SMSG_REALID_RESULT,
            R::SMSG_REALID_FRIEND_UPDATE, R::SMSG_REALID_FRIEND_REMOVED, R::SMSG_REALID_INVITE_ADDED, R::SMSG_REALID_INVITE_REMOVED,
        };
        const uint32_t outbound[] = {
            R::CMSG_REALID_HELLO, R::CMSG_REALID_INVITE, R::CMSG_REALID_INVITE_RESPOND,
            R::CMSG_REALID_REMOVE, R::CMSG_REALID_SET_NOTE, R::CMSG_REALID_WHISPER,
        };

        ScopedRealId scoped;

        for (uint32_t opcode : inbound) {
            CHECK(opcode >= static_cast<uint32_t>(CoA::Packets::FIRST_CUSTOM));
            CHECK(CoA::Packets::Has(opcode));
        }

        for (uint32_t opcode : outbound) {
            CHECK(opcode >= static_cast<uint32_t>(CoA::Packets::FIRST_CUSTOM));
            CHECK(!CoA::Packets::Has(opcode));
        }

        std::set<uint32_t> all;

        for (uint32_t opcode : inbound) {
            all.insert(opcode);
        }

        for (uint32_t opcode : outbound) {
            all.insert(opcode);
        }

        CHECK(all.size() == 14);

        const std::vector<const char*>& custom = CoA::Events::CustomNames();
        CHECK(custom.size() == 3);

        for (const char* name : { "COA_REALID_STATE", "COA_REALID_RESULT", "COA_REALID_WHISPER" }) {
            bool found = false;

            for (const char* queued : custom) {
                found = found || std::strcmp(queued, name) == 0;
            }

            CHECK(found);
        }

        lua_State* L = CoATest::NewState(false);
        LuaGuard guard(L);

        for (const char* name : { "GetState", "Invite", "AcceptInvite", "DeclineInvite", "RemoveFriend", "SetNote", "Whisper", "CountCodePoints", "LimitText", "ValidateTarget" }) {
            CHECK(Eval(L, std::string("type(CoARealID.") + name + ")") == "function");
        }
    }

    COA_TEST(RealIdClient_EnterWorldSendsHelloAndLeaveWorldResets) {
        ScopedRealId scoped;
        CoATest::RecordPackets();
        CoATest::RecordSignals();

        CoA::ClientHooks::afterEnterWorld.Run();
        CHECK(PacketsAre({ CoATest::Expected(R::CMSG_REALID_HELLO, CoATest::Bytes()) }));
        CHECK(SignalsAre({ "COA_REALID_STATE" }));
        CHECK(R::GetStore().SessionActive());
        CHECK(!R::GetStore().FeatureKnown());
        CHECK(!R::GetStore().CanSend());

        DeliverFeature(1, 777);
        CHECK(R::GetStore().CanSend());
        CHECK(R::GetStore().OwnAccountId() == 777);

        CoATest::RecordSignals();
        CoA::ClientHooks::leaveWorld.Run();
        CHECK(SignalsAre({ "COA_REALID_STATE" }));
        CHECK(!R::GetStore().SessionActive());
        CHECK(!R::GetStore().FeatureKnown());
        CHECK(!R::GetStore().Enabled());
        CHECK(R::GetStore().Friends().empty());
        CHECK(R::GetStore().Invites().empty());
        CHECK(R::GetStore().Waits().empty());
        CHECK(R::GetStore().OwnAccountId() == 0);
        CHECK(CoATest::SentPackets().size() == 1);
    }

    COA_TEST(RealIdClient_FeaturePacketUpdatesStateAndMalformedIsRejected) {
        ScopedRealId scoped;
        CoA::ClientHooks::afterEnterWorld.Run();
        CoATest::RecordSignals();

        CoATest::Bytes good;
        good.U8(1).U32(0x01020304u);
        CHECK(Deliver(R::SMSG_REALID_FEATURE, good) == 1);
        CHECK(SignalsAre({ "COA_REALID_STATE" }));
        CHECK(R::GetStore().SessionActive());
        CHECK(R::GetStore().FeatureKnown());
        CHECK(R::GetStore().Enabled());
        CHECK(R::GetStore().OwnAccountId() == 0x01020304u);
        CHECK(R::GetStore().CanSend());

        CoATest::RecordSignals();
        CoATest::Bytes badEnum;
        badEnum.U8(2).U32(99);
        CHECK(Deliver(R::SMSG_REALID_FEATURE, badEnum) == 0);
        CoATest::Bytes truncated;
        truncated.U8(1).U8(0).U8(0);
        CHECK(Deliver(R::SMSG_REALID_FEATURE, truncated) == 0);
        CHECK(R::GetStore().OwnAccountId() == 0x01020304u);
        CHECK(SignalsAre({}));

        CoATest::Bytes trailing;
        trailing.U8(1).U32(55).U8(9);
        CHECK(Deliver(R::SMSG_REALID_FEATURE, trailing) == 1);
        CHECK(R::GetStore().OwnAccountId() == 55);
        CHECK(SignalsAre({ "COA_REALID_STATE" }));

        CoATest::RecordSignals();
        CoATest::Bytes disable;
        disable.U8(0).U32(55);
        CHECK(Deliver(R::SMSG_REALID_FEATURE, disable) == 1);
        CHECK(SignalsAre({ "COA_REALID_STATE" }));
        CHECK(R::GetStore().FeatureKnown());
        CHECK(!R::GetStore().Enabled());
        CHECK(!R::GetStore().CanSend());
        CHECK(R::GetStore().OwnAccountId() == 0);
    }

    COA_TEST(RealIdClient_ListPacketFillsStoreAndGetStateSnapshot) {
        ScopedRealId scoped;
        CoA::ClientHooks::afterEnterWorld.Run();
        DeliverFeature(1, 4242);

        R::FriendRecord ann = MakeFriend(11, "Ann", true);
        ann.note = "best";
        R::FriendRecord bob = MakeFriend(22, "Bob", false);
        bob.note = "offline note";
        R::Invite invite;
        invite.inviteId = 5;
        invite.displayName = "Carl";
        invite.note = "please";
        invite.sentTime = 1700000000u;

        CoATest::RecordSignals();
        CoATest::Bytes list = ListPayload({ ann, bob }, { invite });
        CHECK(Deliver(R::SMSG_REALID_LIST, list) == 1);
        CHECK(SignalsAre({ "COA_REALID_STATE" }));
        CHECK(R::GetStore().ListLoaded());
        CHECK(R::GetStore().Friends().size() == 2);
        CHECK(R::GetStore().Invites().size() == 1);
        CHECK(R::GetStore().Friends()[0].Afk());
        CHECK(R::GetStore().Friends()[0].Dnd());

        lua_State* L = CoATest::NewState(false);
        LuaGuard guard(L);

        CHECK(ExpectTrue(L, "CoARealID.GetState().listLoaded == true"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().ownAccountId == 4242"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().sessionActive == true"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().enabled == true"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().featureKnown == true"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().friends[1].presenceId == 11"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().friends[1].displayName == 'Ann'"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().friends[1].note == 'best'"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().friends[1].online == true"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().friends[1].guid == 73588229205"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().friends[1].charName == 'Annchar'"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().friends[1].classId == 2"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().friends[1].raceId == 1"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().friends[1].level == 60"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().friends[1].zoneId == 1519"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().friends[1].afk == true"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().friends[1].dnd == true"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().friends[1].team == 2"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().friends[2].presenceId == 22"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().friends[2].displayName == 'Bob'"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().friends[2].note == 'offline note'"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().friends[2].online == false"));

        for (const char* key : { "guid", "charName", "classId", "raceId", "level", "zoneId", "afk", "dnd", "team" }) {
            CHECK(ExpectTrue(L, std::string("CoARealID.GetState().friends[2].") + key + " == nil"));
        }

        CHECK(ExpectTrue(L, "CoARealID.GetState().invites[1].inviteId == 5"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().invites[1].displayName == 'Carl'"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().invites[1].note == 'please'"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().invites[1].sentTime == 1700000000"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().pending.invite == false"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().result.kind == 0"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().result.seq == 0"));

        CoATest::RecordSignals();
        DeliverFeature(0, 0);
        CHECK(SignalsAre({ "COA_REALID_STATE" }));
        CHECK(!R::GetStore().ListLoaded());
        CHECK(R::GetStore().Friends().empty());
        CHECK(R::GetStore().Invites().empty());
        CHECK(!R::GetStore().Enabled());
        CHECK(R::GetStore().OwnAccountId() == 0);

        CoATest::RecordSignals();
        CoATest::Bytes truncatedList;
        truncatedList.U32(1);
        CHECK(Deliver(R::SMSG_REALID_LIST, truncatedList) == 0);
        CoATest::Bytes tooMany;
        tooMany.U32(R::kMaxFriends + 1);
        CHECK(Deliver(R::SMSG_REALID_LIST, tooMany) == 0);
        CHECK(SignalsAre({}));
        CHECK(!R::GetStore().ListLoaded());
    }

    COA_TEST(RealIdClient_FriendUpdateAndRemovedMaintainStore) {
        ScopedRealId scoped;
        CoA::ClientHooks::afterEnterWorld.Run();
        DeliverFeature(1, 1);

        R::FriendRecord ann = MakeFriend(11, "Ann", true);
        CoATest::RecordSignals();
        DeliverFriend(ann);
        CHECK(SignalsAre({ "COA_REALID_STATE" }));
        CHECK(R::GetStore().Friends().size() == 1);
        CHECK(R::GetStore().FindFriend(11) != nullptr);

        ann.note = "changed";
        ann.online = false;
        DeliverFriend(ann);
        CHECK(R::GetStore().Friends().size() == 1);
        CHECK(R::GetStore().FindFriend(11)->note == "changed");
        CHECK(!R::GetStore().FindFriend(11)->online);
        CHECK(R::GetStore().FindFriend(11)->guid == 0);

        CoATest::RecordSignals();
        CoATest::Bytes bad;
        bad.U32(99);
        PutStr(bad, "X");
        PutStr(bad, "");
        bad.U8(1);
        CHECK(Deliver(R::SMSG_REALID_FRIEND_UPDATE, bad) == 0);
        CHECK(R::GetStore().FindFriend(99) == nullptr);
        CHECK(SignalsAre({}));

        CoATest::Bytes badRemoved;
        badRemoved.U8(11).U8(0);
        CHECK(Deliver(R::SMSG_REALID_FRIEND_REMOVED, badRemoved) == 0);
        CHECK(R::GetStore().FindFriend(11) != nullptr);
        CHECK(SignalsAre({}));

        CoATest::Bytes removed;
        removed.U32(11);
        CHECK(Deliver(R::SMSG_REALID_FRIEND_REMOVED, removed) == 1);
        CHECK(R::GetStore().FindFriend(11) == nullptr);
        CHECK(R::GetStore().Friends().empty());
        CHECK(SignalsAre({ "COA_REALID_STATE" }));
    }

    COA_TEST(RealIdClient_InviteAddedAndRemovedMaintainStore) {
        ScopedRealId scoped;
        CoA::ClientHooks::afterEnterWorld.Run();
        DeliverFeature(1, 1);

        R::Invite invite;
        invite.inviteId = 77;
        invite.displayName = "Dana";
        invite.note = "join";
        invite.sentTime = 1234;

        CoATest::RecordSignals();
        CoATest::Bytes added;
        PutInvite(added, invite);
        CHECK(Deliver(R::SMSG_REALID_INVITE_ADDED, added) == 1);
        CHECK(SignalsAre({ "COA_REALID_STATE" }));
        CHECK(R::GetStore().Invites().size() == 1);
        CHECK(R::GetStore().Invites()[0].inviteId == 77);

        invite.note = "again";
        CoATest::Bytes addedAgain;
        PutInvite(addedAgain, invite);
        CHECK(Deliver(R::SMSG_REALID_INVITE_ADDED, addedAgain) == 1);
        CHECK(R::GetStore().Invites().size() == 1);
        CHECK(R::GetStore().Invites()[0].note == "again");

        CoATest::RecordSignals();
        CoATest::Bytes badAdded;
        badAdded.U32(78).U8(1);
        CHECK(Deliver(R::SMSG_REALID_INVITE_ADDED, badAdded) == 0);
        CHECK(R::GetStore().Invites().size() == 1);
        CHECK(SignalsAre({}));

        CoATest::Bytes badRemoved;
        badRemoved.U8(77);
        CHECK(Deliver(R::SMSG_REALID_INVITE_REMOVED, badRemoved) == 0);
        CHECK(R::GetStore().Invites().size() == 1);
        CHECK(SignalsAre({}));

        R::GetStore().AddWait(R::kWaitRespond, 77, "", 0);
        CoATest::Bytes removed;
        removed.U32(77);
        CHECK(Deliver(R::SMSG_REALID_INVITE_REMOVED, removed) == 1);
        CHECK(R::GetStore().Invites().empty());
        CHECK(R::GetStore().Waits().empty());
        CHECK(SignalsAre({ "COA_REALID_STATE" }));
    }

    COA_TEST(RealIdClient_WhisperPacketSignalsAndSettlesEchoWait) {
        ScopedRealId scoped;
        CoA::ClientHooks::afterEnterWorld.Run();
        DeliverFeature(1, 9);
        DeliverFriend(MakeFriend(11, "Ann", true));

        lua_State* L = CoATest::NewState(false);
        LuaGuard guard(L);
        CHECK(CoATest::Call(L, "CoARealID", "Whisper", { "n:11", "s:hello" }) == std::vector<std::string>{ "true" });
        CHECK(R::GetStore().Waits().size() == 1);

        CoATest::RecordSignals();
        CoATest::Bytes echo;
        echo.U32(11).U8(1);
        PutStr(echo, "hello");
        CHECK(Deliver(R::SMSG_REALID_WHISPER, echo) == 1);
        CHECK(SignalsAre({ "COA_REALID_WHISPER:11,1,hello", "COA_REALID_STATE" }));
        CHECK(R::GetStore().Waits().empty());

        CHECK(CoATest::Call(L, "CoARealID", "Whisper", { "n:11", "s:second" }) == std::vector<std::string>{ "true" });
        CHECK(R::GetStore().Waits().size() == 1);
        CoATest::RecordSignals();
        CoATest::Bytes incoming;
        incoming.U32(11).U8(0);
        PutStr(incoming, "second");
        CHECK(Deliver(R::SMSG_REALID_WHISPER, incoming) == 1);
        CHECK(SignalsAre({ "COA_REALID_WHISPER:11,0,second" }));
        CHECK(R::GetStore().Waits().size() == 1);

        CoATest::RecordSignals();
        CoATest::Bytes other;
        other.U32(11).U8(1);
        PutStr(other, "something else");
        CHECK(Deliver(R::SMSG_REALID_WHISPER, other) == 1);
        CHECK(SignalsAre({ "COA_REALID_WHISPER:11,1,something else" }));
        CHECK(R::GetStore().Waits().size() == 1);

        CoATest::RecordSignals();
        CoATest::Bytes bad;
        bad.U32(11).U8(2);
        PutStr(bad, "second");
        CHECK(Deliver(R::SMSG_REALID_WHISPER, bad) == 0);
        CHECK(SignalsAre({}));
        CHECK(R::GetStore().Waits().size() == 1);
    }

    COA_TEST(RealIdClient_ResultPacketAttributesOldestMatchingWaitAndSignals) {
        ScopedRealId scoped;
        CoA::ClientHooks::afterEnterWorld.Run();
        DeliverFeature(1, 1);

        lua_State* L = CoATest::NewState(false);
        LuaGuard guard(L);

        CHECK(CoATest::Call(L, "CoARealID", "Invite", { "s:42", "s:" }) == std::vector<std::string>{ "0" });
        CHECK(R::GetStore().Waits().size() == 1);
        CoATest::RecordSignals();
        CoATest::Bytes ok;
        ok.U8(0);
        CHECK(Deliver(R::SMSG_REALID_RESULT, ok) == 1);
        CHECK(SignalsAre({ "COA_REALID_RESULT:1,0,0", "COA_REALID_STATE" }));
        CHECK(R::GetStore().LastResult().kind == R::kWaitInvite);
        CHECK(R::GetStore().LastResult().code == 0);
        CHECK(R::GetStore().LastResult().targetId == 0);
        CHECK(R::GetStore().LastResult().seq == 1);
        CHECK(R::GetStore().Waits().empty());
        CHECK(ExpectTrue(L, "CoARealID.GetState().result.kind == 1"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().result.code == 0"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().result.seq == 1"));

        R::Invite invite;
        invite.inviteId = 42;
        invite.displayName = "Dana";
        invite.sentTime = 1;
        CoATest::Bytes added;
        PutInvite(added, invite);
        CHECK(Deliver(R::SMSG_REALID_INVITE_ADDED, added) == 1);
        CHECK(CoATest::Call(L, "CoARealID", "AcceptInvite", { "n:42" }) == std::vector<std::string>{ "true" });
        CoATest::RecordSignals();
        CoATest::Bytes code2;
        code2.U8(2);
        CHECK(Deliver(R::SMSG_REALID_RESULT, code2) == 1);
        // THROTTLED matches Invite or Whisper only, so a lone respond wait must not take it.
        CHECK(SignalsAre({}));
        CHECK(R::GetStore().LastResult().seq == 1);
        CHECK(R::GetStore().Waits().size() == 1);

        DeliverFriend(MakeFriend(11, "Ann", true));
        CHECK(CoATest::Call(L, "CoARealID", "Whisper", { "n:11", "s:hey" }) == std::vector<std::string>{ "true" });
        CoATest::RecordSignals();
        CoATest::Bytes code5;
        code5.U8(5);
        CHECK(Deliver(R::SMSG_REALID_RESULT, code5) == 1);
        CHECK(SignalsAre({ "COA_REALID_RESULT:3,5,11", "COA_REALID_STATE" }));
        CHECK(R::GetStore().LastResult().kind == R::kWaitWhisper);
        CHECK(R::GetStore().LastResult().targetId == 11);
        CHECK(R::GetStore().LastResult().seq == 2);

        CoATest::RecordSignals();
        CoATest::Bytes code4;
        code4.U8(4);
        CHECK(Deliver(R::SMSG_REALID_RESULT, code4) == 1);
        CHECK(SignalsAre({}));
        CHECK(R::GetStore().LastResult().seq == 2);

        CoATest::Bytes bad;
        bad.U8(8);
        CHECK(Deliver(R::SMSG_REALID_RESULT, bad) == 0);
        CHECK(SignalsAre({}));

        R::Invite invite2;
        invite2.inviteId = 43;
        invite2.displayName = "Eve";
        invite2.sentTime = 2;
        CoATest::Bytes added2;
        PutInvite(added2, invite2);
        CHECK(Deliver(R::SMSG_REALID_INVITE_ADDED, added2) == 1);
        CHECK(CoATest::Call(L, "CoARealID", "DeclineInvite", { "n:43" }) == std::vector<std::string>{ "true" });
        CoATest::RecordSignals();
        CoATest::Bytes code3;
        code3.U8(3);
        CHECK(Deliver(R::SMSG_REALID_RESULT, code3) == 1);
        // FRIEND_LIMIT needs 100 friends; with one friend the code belongs to no wait.
        CHECK(SignalsAre({}));
        CHECK(R::GetStore().Waits().size() == 2);

        std::vector<R::FriendRecord> many;
        for (uint32_t i = 0; i < 100; ++i) {
            many.push_back(MakeFriend(1000 + i, "Bulk", false));
        }
        CoATest::Bytes list = ListPayload(many, {});
        CHECK(Deliver(R::SMSG_REALID_LIST, list) == 1);
        CoATest::RecordSignals();
        CoATest::Bytes code3AtLimit;
        code3AtLimit.U8(3);
        CHECK(Deliver(R::SMSG_REALID_RESULT, code3AtLimit) == 1);
        CHECK(SignalsAre({ "COA_REALID_RESULT:2,3,42", "COA_REALID_STATE" }));
        CHECK(R::GetStore().LastResult().kind == R::kWaitRespond);
        CHECK(R::GetStore().LastResult().targetId == 42);
        CHECK(R::GetStore().LastResult().seq == 3);
        CHECK(R::GetStore().Waits().size() == 1);
    }

    COA_TEST(RealIdClient_ActionsFailWithoutTrafficWhenUnavailableOrUnknown) {
        ScopedRealId scoped;
        lua_State* L = CoATest::NewState(false);
        LuaGuard guard(L);

        CoATest::RecordPackets();
        CoATest::RecordSignals();
        CHECK(CoATest::Call(L, "CoARealID", "Invite", { "s:42", "s:hi" }) == std::vector<std::string>{ "2" });
        CHECK(CoATest::Call(L, "CoARealID", "AcceptInvite", { "n:1" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "DeclineInvite", { "n:1" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "RemoveFriend", { "n:11" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "SetNote", { "n:11", "s:x" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "Whisper", { "n:11", "s:hi" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::SentPackets().empty());
        CHECK(SignalsAre({}));
        CHECK(R::GetStore().Waits().empty());

        CoA::ClientHooks::afterEnterWorld.Run();
        DeliverFeature(1, 1);
        CoATest::RecordPackets();
        CoATest::RecordSignals();
        CHECK(CoATest::Call(L, "CoARealID", "AcceptInvite", { "n:1" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "DeclineInvite", { "n:1" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "RemoveFriend", { "n:11" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "SetNote", { "n:11", "s:x" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "Whisper", { "n:11", "s:hi" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::SentPackets().empty());
        CHECK(SignalsAre({}));
        CHECK(R::GetStore().Waits().empty());
    }

    COA_TEST(RealIdClient_InviteValidatesLocallyAndSendsCodePointLimitedNote) {
        ScopedRealId scoped;
        CoA::ClientHooks::afterEnterWorld.Run();
        DeliverFeature(1, 9);
        lua_State* L = CoATest::NewState(false);
        LuaGuard guard(L);

        CoATest::RecordPackets();
        CoATest::RecordSignals();
        CHECK(CoATest::Call(L, "CoARealID", "Invite", { "s:bad target", "s:hi" }) == std::vector<std::string>{ "1" });
        CHECK(CoATest::SentPackets().empty());
        CHECK(R::GetStore().Waits().empty());
        CHECK(SignalsAre({ "COA_REALID_RESULT:1,1,0", "COA_REALID_STATE" }));
        CHECK(R::GetStore().LastResult().kind == R::kWaitInvite);
        CHECK(R::GetStore().LastResult().code == 1);
        CHECK(R::GetStore().LastResult().targetId == 0);
        CHECK(ExpectTrue(L, "CoARealID.GetState().result.kind == 1"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().result.code == 1"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().result.targetId == 0"));
        CHECK(ExpectTrue(L, "CoARealID.GetState().pending.invite == false"));

        for (const char* bad : { "", "abc", "0", "4294967296", "12345678901" }) {
            CHECK(CoATest::Call(L, "CoARealID", "Invite", { std::string("s:") + bad, "s:hi" }) == std::vector<std::string>{ "1" });
        }

        CHECK(CoATest::SentPackets().empty());
        CoATest::RecordSignals();
        const std::string longNote(140, 'z');
        CHECK(CoATest::Call(L, "CoARealID", "Invite", { "s:42", "s:" + longNote }) == std::vector<std::string>{ "0" });
        CoATest::Bytes payload;
        PutStr(payload, "42");
        PutStr(payload, std::string(127, 'z'));
        CHECK(PacketsAre({ CoATest::Expected(R::CMSG_REALID_INVITE, payload) }));
        CHECK(SignalsAre({ "COA_REALID_STATE" }));
        CHECK(R::GetStore().Waits().size() == 1);
        CHECK(R::GetStore().Waits()[0].kind == R::kWaitInvite);
        CHECK(R::GetStore().Waits()[0].targetId == 0);
        CHECK(!R::GetStore().Waits()[0].expired);
        CHECK(ExpectTrue(L, "CoARealID.GetState().pending.invite == true"));
    }

    COA_TEST(RealIdClient_AcceptAndDeclineSendRespondPacketsAndTrackPending) {
        ScopedRealId scoped;
        CoA::ClientHooks::afterEnterWorld.Run();
        DeliverFeature(1, 9);
        lua_State* L = CoATest::NewState(false);
        LuaGuard guard(L);

        R::Invite invite;
        invite.inviteId = 42;
        invite.displayName = "Dana";
        invite.sentTime = 10;
        CoATest::Bytes added;
        PutInvite(added, invite);
        CHECK(Deliver(R::SMSG_REALID_INVITE_ADDED, added) == 1);

        CoATest::RecordPackets();
        CoATest::RecordSignals();
        CHECK(CoATest::Call(L, "CoARealID", "AcceptInvite", { "n:42" }) == std::vector<std::string>{ "true" });
        CoATest::Bytes acceptBytes;
        acceptBytes.U32(42).U8(1);
        CHECK(PacketsAre({ CoATest::Expected(R::CMSG_REALID_INVITE_RESPOND, acceptBytes) }));
        CHECK(SignalsAre({ "COA_REALID_STATE" }));
        CHECK(R::GetStore().Waits().size() == 1);
        CHECK(R::GetStore().Waits()[0].kind == R::kWaitRespond);
        CHECK(R::GetStore().Waits()[0].targetId == 42);
        CHECK(ExpectTrue(L, "CoARealID.GetState().pending.respond[42] == true"));

        CoATest::RecordPackets();
        CoATest::RecordSignals();
        CHECK(CoATest::Call(L, "CoARealID", "AcceptInvite", { "n:99" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "DeclineInvite", { "n:99" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::SentPackets().empty());
        CHECK(SignalsAre({}));

        CHECK(CoATest::Call(L, "CoARealID", "DeclineInvite", { "n:42" }) == std::vector<std::string>{ "true" });
        CoATest::Bytes declineBytes;
        declineBytes.U32(42).U8(0);
        CHECK(PacketsAre({ CoATest::Expected(R::CMSG_REALID_INVITE_RESPOND, declineBytes) }));
        CHECK(SignalsAre({ "COA_REALID_STATE" }));
        CHECK(R::GetStore().Waits().size() == 2);

        const uint64_t later = static_cast<uint64_t>(GetTickCount()) + R::kWaitTimeoutMs + 1;
        CHECK(R::GetStore().Tick(later));
        CHECK(ExpectTrue(L, "CoARealID.GetState().pending.respond[42] == nil"));
        CHECK(R::GetStore().Waits().size() == 2);
        CHECK(R::GetStore().Waits()[0].expired);
    }

    COA_TEST(RealIdClient_RemoveFriendSendsPacketAndTracksPending) {
        ScopedRealId scoped;
        CoA::ClientHooks::afterEnterWorld.Run();
        DeliverFeature(1, 9);
        lua_State* L = CoATest::NewState(false);
        LuaGuard guard(L);

        DeliverFriend(MakeFriend(11, "Ann", true));

        CoATest::RecordPackets();
        CoATest::RecordSignals();
        CHECK(CoATest::Call(L, "CoARealID", "RemoveFriend", { "n:11" }) == std::vector<std::string>{ "true" });
        CoATest::Bytes payload;
        payload.U32(11);
        CHECK(PacketsAre({ CoATest::Expected(R::CMSG_REALID_REMOVE, payload) }));
        CHECK(SignalsAre({ "COA_REALID_STATE" }));
        CHECK(R::GetStore().Waits().size() == 1);
        CHECK(R::GetStore().Waits()[0].kind == R::kWaitRemove);
        CHECK(R::GetStore().Waits()[0].targetId == 11);
        CHECK(ExpectTrue(L, "CoARealID.GetState().pending.remove[11] == true"));
        CHECK(R::GetStore().FindFriend(11) != nullptr);

        CoATest::RecordPackets();
        CoATest::RecordSignals();
        CHECK(CoATest::Call(L, "CoARealID", "RemoveFriend", { "n:999" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::SentPackets().empty());
        CHECK(SignalsAre({}));
        CHECK(R::GetStore().Waits().size() == 1);

        CoATest::Bytes removed;
        removed.U32(11);
        CHECK(Deliver(R::SMSG_REALID_FRIEND_REMOVED, removed) == 1);
        CHECK(R::GetStore().FindFriend(11) == nullptr);
        CHECK(R::GetStore().Waits().empty());
        CHECK(ExpectTrue(L, "CoARealID.GetState().pending.remove[11] == nil"));
    }

    COA_TEST(RealIdClient_SetNoteSkipsSameValueAndUpdatesOptimistically) {
        ScopedRealId scoped;
        CoA::ClientHooks::afterEnterWorld.Run();
        DeliverFeature(1, 9);
        lua_State* L = CoATest::NewState(false);
        LuaGuard guard(L);

        R::FriendRecord ann = MakeFriend(11, "Ann", true);
        ann.note = "old";
        DeliverFriend(ann);

        CoATest::RecordPackets();
        CoATest::RecordSignals();
        CHECK(CoATest::Call(L, "CoARealID", "SetNote", { "n:11", "s:old" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::SentPackets().empty());
        CHECK(SignalsAre({}));

        CHECK(CoATest::Call(L, "CoARealID", "SetNote", { "n:11", "s:new note" }) == std::vector<std::string>{ "true" });
        CoATest::Bytes payload;
        payload.U32(11);
        PutStr(payload, "new note");
        CHECK(PacketsAre({ CoATest::Expected(R::CMSG_REALID_SET_NOTE, payload) }));
        CHECK(SignalsAre({ "COA_REALID_STATE" }));
        CHECK(R::GetStore().FindFriend(11)->note == "new note");
        CHECK(ExpectTrue(L, "CoARealID.GetState().friends[1].note == 'new note'"));

        const std::string longNote(140, 'n');
        CoATest::RecordPackets();
        CoATest::RecordSignals();
        CHECK(CoATest::Call(L, "CoARealID", "SetNote", { "n:11", "s:" + longNote }) == std::vector<std::string>{ "true" });
        const std::string limited(127, 'n');
        CoATest::Bytes payload2;
        payload2.U32(11);
        PutStr(payload2, limited);
        CHECK(PacketsAre({ CoATest::Expected(R::CMSG_REALID_SET_NOTE, payload2) }));
        CHECK(R::GetStore().FindFriend(11)->note == limited);

        CoATest::RecordPackets();
        CoATest::RecordSignals();
        const std::string longer(150, 'n');
        CHECK(CoATest::Call(L, "CoARealID", "SetNote", { "n:11", "s:" + longer }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::SentPackets().empty());
        CHECK(SignalsAre({}));
        CHECK(CoATest::Call(L, "CoARealID", "SetNote", { "n:999", "s:x" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::SentPackets().empty());
    }

    COA_TEST(RealIdClient_WhisperActionSendsTruncatedTextAndAddsWait) {
        ScopedRealId scoped;
        CoA::ClientHooks::afterEnterWorld.Run();
        DeliverFeature(1, 9);
        lua_State* L = CoATest::NewState(false);
        LuaGuard guard(L);

        DeliverFriend(MakeFriend(11, "Ann", true));

        CoATest::RecordPackets();
        CoATest::RecordSignals();
        CHECK(CoATest::Call(L, "CoARealID", "Whisper", { "n:11", "s:" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "Whisper", { "n:999", "s:hi" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::SentPackets().empty());
        CHECK(SignalsAre({}));
        CHECK(R::GetStore().Waits().empty());

        const std::string longText(300, 'w');
        CHECK(CoATest::Call(L, "CoARealID", "Whisper", { "n:11", "s:" + longText }) == std::vector<std::string>{ "true" });
        const std::string limited(255, 'w');
        CoATest::Bytes payload;
        payload.U32(11);
        PutStr(payload, limited);
        CHECK(PacketsAre({ CoATest::Expected(R::CMSG_REALID_WHISPER, payload) }));
        CHECK(SignalsAre({ "COA_REALID_STATE" }));
        CHECK(R::GetStore().Waits().size() == 1);
        CHECK(R::GetStore().Waits()[0].kind == R::kWaitWhisper);
        CHECK(R::GetStore().Waits()[0].targetId == 11);
        CHECK(R::GetStore().Waits()[0].text == limited);
    }

    COA_TEST(RealIdClient_TextNativesAndBadArgumentsNeverRaiseLuaErrors) {
        ScopedRealId scoped;
        CoATest::RecordPackets();
        CoATest::RecordSignals();
        lua_State* L = CoATest::NewState(false);
        LuaGuard guard(L);
        const std::string chinese = "\xE4\xB8\xAD\xE6\x96\x87";

        CHECK(CoATest::Call(L, "CoARealID", "CountCodePoints", { "s:abc" }) == std::vector<std::string>{ "3" });
        CHECK(CoATest::Call(L, "CoARealID", "CountCodePoints", { "s:" }) == std::vector<std::string>{ "0" });
        CHECK(CoATest::Call(L, "CoARealID", "CountCodePoints", { "s:" + chinese }) == std::vector<std::string>{ "2" });
        CHECK(CoATest::Call(L, "CoARealID", "LimitText", { "s:abcdef", "n:3" }) == (std::vector<std::string>{ "abc", "3" }));
        CHECK(CoATest::Call(L, "CoARealID", "LimitText", { "s:" + chinese, "n:1" }) == (std::vector<std::string>{ "\xE4\xB8\xAD", "1" }));
        CHECK(CoATest::Call(L, "CoARealID", "LimitText", { "s:abcdef", "n:0" }) == (std::vector<std::string>{ "", "0" }));
        CHECK(CoATest::Call(L, "CoARealID", "ValidateTarget", { "s:42" }) == std::vector<std::string>{ "true" });
        CHECK(CoATest::Call(L, "CoARealID", "ValidateTarget", { "s:4294967295" }) == std::vector<std::string>{ "true" });
        CHECK(CoATest::Call(L, "CoARealID", "ValidateTarget", { "s:4294967296" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "ValidateTarget", { "s:0" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "ValidateTarget", { "s:a@b" }) == std::vector<std::string>{ "true" });
        CHECK(CoATest::Call(L, "CoARealID", "ValidateTarget", { "s:" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "ValidateTarget", { "nil" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "ValidateTarget", { "n:5" }) == std::vector<std::string>{ "false" });

        CHECK(CoATest::Call(L, "CoARealID", "Invite", {}) == std::vector<std::string>{ "nil" });
        CHECK(CoATest::Call(L, "CoARealID", "Invite", { "s:a@b" }) == std::vector<std::string>{ "nil" });
        CHECK(CoATest::Call(L, "CoARealID", "Invite", { "n:5", "s:x" }) == std::vector<std::string>{ "nil" });
        CHECK(CoATest::Call(L, "CoARealID", "AcceptInvite", {}) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "AcceptInvite", { "s:42" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "AcceptInvite", { "n:-1" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "AcceptInvite", { "n:4294967296" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "DeclineInvite", {}) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "RemoveFriend", { "nil" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "RemoveFriend", { "n:-1" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "SetNote", { "n:11" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "SetNote", { "s:11", "s:x" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "Whisper", { "n:11" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "Whisper", { "n:11", "n:5" }) == std::vector<std::string>{ "false" });
        CHECK(CoATest::Call(L, "CoARealID", "CountCodePoints", {}) == std::vector<std::string>{ "nil" });
        CHECK(CoATest::Call(L, "CoARealID", "CountCodePoints", { "n:5" }) == std::vector<std::string>{ "nil" });
        CHECK(CoATest::Call(L, "CoARealID", "LimitText", { "s:abc" }) == std::vector<std::string>{ "nil" });
        CHECK(CoATest::Call(L, "CoARealID", "LimitText", { "s:abc", "n:-1" }) == std::vector<std::string>{ "nil" });
        CHECK(CoATest::Call(L, "CoARealID", "GetState", {}) == std::vector<std::string>{ "table" });

        CHECK(CoATest::SentPackets().empty());
        CHECK(SignalsAre({}));
    }

    COA_TEST(RealIdClient_TickRetriesHelloOnceAndExpiresWaits) {
        ScopedRealId scoped;
        R::Store& store = R::GetStore();
        const uint64_t now = static_cast<uint64_t>(GetTickCount());
        store.StartSession(now - 7000);
        CHECK(store.SessionActive());
        CHECK(!store.FeatureKnown());
        CHECK(store.HelloRetryDue(now));

        CoATest::RecordPackets();
        CoATest::RecordSignals();
        CoA::Lifecycle::RunAfterIdle();
        CHECK(PacketsAre({ CoATest::Expected(R::CMSG_REALID_HELLO, CoATest::Bytes()) }));
        CHECK(SignalsAre({}));
        CHECK(!store.HelloRetryDue(now));

        CoA::Lifecycle::RunAfterIdle();
        CHECK(CoATest::SentPackets().size() == 1);

        const uint64_t now2 = static_cast<uint64_t>(GetTickCount());
        store.AddWait(R::kWaitInvite, 0, "", now2 - R::kWaitTimeoutMs - 50);
        CoATest::RecordSignals();
        CoA::Lifecycle::RunAfterIdle();
        CHECK(SignalsAre({ "COA_REALID_STATE" }));
        CHECK(store.Waits().size() == 1);
        CHECK(store.Waits()[0].expired);

        store.AddWait(R::kWaitRemove, 11, "", now2 - R::kWaitRetainMs - 50);
        CoATest::RecordSignals();
        CoA::Lifecycle::RunAfterIdle();
        CHECK(SignalsAre({ "COA_REALID_STATE" }));
        CHECK(store.Waits().size() == 1);
        CHECK(store.Waits()[0].kind == R::kWaitInvite);
    }
}
