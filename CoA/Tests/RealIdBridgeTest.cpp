#include "CoA/Source/Modules/RealId/RealIdBridgePolicy.h"
#include "CoA/Source/Modules/RealId/RealIdState.h"
#include "CoA/Tests/TestMain.h"

#include <string>
#include <vector>

using namespace CoA::RealId;
using namespace CoA::RealId::BridgePolicy;

namespace {
    FriendRecord MakeFriend(uint32_t presenceId, const char* name, const char* note = "note", bool online = true) {
        FriendRecord rec;
        rec.presenceId = presenceId;
        rec.displayName = name;
        rec.note = note;
        rec.online = online;
        rec.guid = online ? 0x1000 + presenceId : 0;
        rec.charName = online ? "Char" : "";
        rec.classId = online ? 1 : 0;
        rec.raceId = online ? 2 : 0;
        rec.level = online ? 60 : 0;
        rec.zoneId = online ? 1519 : 0;
        rec.flags = 0;
        rec.team = online ? 1 : 0;
        return rec;
    }

    Invite MakeInvite(uint32_t inviteId, const char* name = "Inviter") {
        Invite inv;
        inv.inviteId = inviteId;
        inv.displayName = name;
        inv.note = "note";
        inv.sentTime = 1234;
        return inv;
    }

    Store& ReadyStore() {
        static Store store;
        store.Reset();
        store.StartSession(1000);
        store.SetFeature(true, 42);
        return store;
    }

    Ledger MakeLedger(Mode mode, std::vector<FriendRecord> friends, std::vector<Invite> invites = {}) {
        Ledger ledger;
        ledger.mode = mode;
        ledger.friends = friends;
        ledger.invites = invites;
        return ledger;
    }

    const Event* FindEvent(const std::vector<Event>& events, const char* name) {
        for (const Event& ev : events) {
            if (ev.name == name || std::string(ev.name) == name) {
                return &ev;
            }
        }

        return nullptr;
    }

    size_t CountEvents(const std::vector<Event>& events, const char* name) {
        size_t count = 0;

        for (const Event& ev : events) {
            if (std::string(ev.name) == name) {
                count++;
            }
        }

        return count;
    }
}

COA_TEST(RealIdBridgeClassifyThreeStates) {
    Store& store = ReadyStore();

    store.SetFeature(false, 0);
    CHECK(Classify(store) == Mode::Forward);
    CHECK(FromStore(store).mode == Mode::Forward);
    CHECK(FromStore(store).friends.empty());

    store.SetFeature(true, 42);
    CHECK(Classify(store) == Mode::Waiting);

    store.SetList({ MakeFriend(7, "Friend") }, {});
    CHECK(Classify(store) == Mode::Connected);

    const Ledger ledger = FromStore(store);
    CHECK(ledger.mode == Mode::Connected);
    CHECK(ledger.friends.size() == 1);
    CHECK(ledger.friends[0].presenceId == 7);

    store.Reset();
    CHECK(Classify(store) == Mode::Forward);
}

COA_TEST(RealIdBridgeFriendTupleSlots) {
    // Stock BNGetFriendInfo order (BattlenetUI.cpp:526-615): 14 slots, never reorder.
    const FriendRecord rec = MakeFriend(7, "Friend", "memo");
    const FriendInfo info = BuildFriendInfo(rec);

    CHECK(info.presenceId == 7);
    CHECK(info.givenName == "Friend");
    CHECK(info.surname.empty());
    CHECK(info.toonName == "Char");
    CHECK(info.toonId == 7);
    CHECK(info.hasToon);
    CHECK(info.program == "WoW");
    CHECK(info.isOnline);
    CHECK(info.lastOnlineTime == 0);
    CHECK(!info.isAFK);
    CHECK(!info.isDND);
    CHECK(info.customMessage.empty());
    CHECK(!info.hasCustomMessage);
    CHECK(info.note == "memo");
    CHECK(info.isRIDFriend);
    CHECK(info.broadcastTime == 0);

    FriendRecord afk = MakeFriend(8, "Afk", "", true);
    afk.flags = 0x1;
    CHECK(BuildFriendInfo(afk).isAFK);

    FriendRecord dnd = MakeFriend(9, "Dnd", "", true);
    dnd.flags = 0x2;
    CHECK(BuildFriendInfo(dnd).isDND);

    // An offline record carries no toon: stock returns nil for toonName/toonId/program.
    FriendRecord offline = MakeFriend(10, "Gone", "memo", false);
    const FriendInfo offlineInfo = BuildFriendInfo(offline);
    CHECK(!offlineInfo.isOnline);
    CHECK(!offlineInfo.hasToon);
    CHECK(offlineInfo.toonName.empty());
    CHECK(offlineInfo.toonId == 0);
    CHECK(offlineInfo.program.empty());
    CHECK(offlineInfo.note == "memo");
}

COA_TEST(RealIdBridgeToonTupleSlots) {
    // Stock BNGetToonInfo order (BattlenetUI.cpp:619-689): 14 slots, level is a string.
    const ToonInfo info = BuildToonInfo(MakeFriend(7, "Friend"));

    CHECK(info.isFocused);
    CHECK(info.toonName == "Char");
    CHECK(info.faction == 1);
    CHECK(info.level == "60");
    CHECK(info.isOnline);
    CHECK(info.program.empty());
    CHECK(info.realmName.empty());
    CHECK(info.race.empty());
    CHECK(info.classId.empty());
    CHECK(info.guild.empty());
    CHECK(info.area.empty());
    CHECK(info.gameText.empty());
    CHECK(info.broadcast.empty());
    CHECK(info.broadcastTime == 0);

    // Offline records are normalized to zeros by Store::Normalize, so the tuple must not leak a stale level.
    const ToonInfo offline = BuildToonInfo(MakeFriend(8, "Gone", "note", false));
    CHECK(!offline.isFocused);
    CHECK(!offline.isOnline);
    CHECK(offline.toonName.empty());
    CHECK(offline.level == "0");
    CHECK(offline.faction == 0);
}

COA_TEST(RealIdBridgeInviteTupleSlots) {
    // Stock BNGetFriendInviteInfo order (BattlenetUI_Scripts.cpp:223-276): 5 slots.
    const InviteInfo info = BuildInviteInfo(MakeInvite(3, "Inviter"));

    CHECK(info.inviteId == 3);
    CHECK(info.givenName == "Inviter");
    CHECK(info.surname.empty());
    CHECK(info.message == "note");
    CHECK(info.time == 1234);

    const InviteInfo empty = BuildInviteInfo(MakeInvite(4, ""));
    CHECK(empty.inviteId == 4);
    CHECK(empty.givenName.empty());
}

COA_TEST(RealIdBridgeIndexGuards) {
    const std::vector<FriendRecord> friends = { MakeFriend(7, "A"), MakeFriend(8, "B") };

    CHECK(!IndexOk(friends, 0));
    CHECK(IndexOk(friends, 1));
    CHECK(IndexOk(friends, 2));
    CHECK(!IndexOk(friends, 3));
    CHECK(!IndexOk(friends, -1));
    CHECK(FriendAt(friends, 1) != nullptr);
    CHECK(FriendAt(friends, 2)->presenceId == 8);
    CHECK(FriendAt(friends, 3) == nullptr);
    CHECK(FriendAt(friends, 0) == nullptr);

    const std::vector<FriendRecord> none;
    CHECK(!IndexOk(none, 1));
    CHECK(FriendAt(none, 1) == nullptr);
    CHECK(OnlineCount(none) == 0);

    CHECK(FindFriendIndex(friends, 7) == 1);
    CHECK(FindFriendIndex(friends, 8) == 2);
    CHECK(FindFriendIndex(friends, 99) == -1);
    CHECK(FindFriend(friends, 99) == nullptr);

    const std::vector<FriendRecord> mixed = { MakeFriend(7, "A"), MakeFriend(8, "B", "note", false) };
    CHECK(OnlineCount(mixed) == 1);

    const std::vector<Invite> invites = { MakeInvite(3), MakeInvite(4) };
    CHECK(!InviteIndexOk(invites, 0));
    CHECK(InviteIndexOk(invites, 2));
    CHECK(InviteAt(invites, 2)->inviteId == 4);
    CHECK(InviteAt(invites, 3) == nullptr);
    CHECK(InviteAt(std::vector<Invite>(), 1) == nullptr);
}

COA_TEST(RealIdBridgeEventDiff) {
    // Forward passthrough emits nothing, so stock keeps the event surface.
    Ledger previous = MakeLedger(Mode::Forward, {});
    CHECK(Diff(previous, MakeLedger(Mode::Forward, {}), true).empty());

    // Entering Waiting (feature on, list not loaded) only announces the list size.
    previous = MakeLedger(Mode::Forward, {});
    std::vector<Event> events = Diff(previous, MakeLedger(Mode::Waiting, {}), false);
    CHECK(events.size() == 1);
    CHECK(std::string(events[0].name) == kEventFriendListSize);

    // First connect: BN_CONNECTED, list size, invite list initialized (count), then one info event per friend.
    previous = MakeLedger(Mode::Waiting, {});
    const Ledger connected = MakeLedger(Mode::Connected,
        { MakeFriend(7, "A"), MakeFriend(8, "B") }, { MakeInvite(3), MakeInvite(4) });
    events = Diff(previous, connected, false);

    CHECK(events.size() == 7);
    CHECK(std::string(events[0].name) == kEventConnected);
    CHECK(std::string(events[1].name) == kEventFriendListSize);
    CHECK(std::string(events[2].name) == kEventInviteListInitialized);
    CHECK(events[2].count == 2);
    CHECK(std::string(events[3].name) == kEventFriendInfo);
    CHECK(events[3].index == 1);
    CHECK(std::string(events[4].name) == kEventFriendInfo);
    CHECK(events[4].index == 2);
    CHECK(std::string(events[5].name) == kEventInviteAdded);
    CHECK(events[5].id == 3);
    CHECK(std::string(events[6].name) == kEventInviteAdded);
    CHECK(events[6].id == 4);

    // A first connect with no friends and no invites still announces the empty lists.
    Ledger emptyPrior = MakeLedger(Mode::Waiting, {});
    events = Diff(emptyPrior, MakeLedger(Mode::Connected, {}), true);
    CHECK(events.size() == 3);
    CHECK(std::string(events[0].name) == kEventConnected);
    CHECK(std::string(events[1].name) == kEventFriendListSize);
    CHECK(events[2].count == 0);

    // Identical snapshot: nothing to emit.
    Ledger steady = MakeLedger(Mode::Connected, { MakeFriend(7, "A") });
    CHECK(Diff(steady, MakeLedger(Mode::Connected, { MakeFriend(7, "A") }), false).empty());

    // One friend changing state emits exactly one info event at its 1-based slot.
    Ledger changed = MakeLedger(Mode::Connected, { MakeFriend(7, "A"), MakeFriend(8, "B", "note", false) });
    Ledger priorTwo = MakeLedger(Mode::Connected, { MakeFriend(7, "A"), MakeFriend(8, "B") });
    events = Diff(priorTwo, changed, false);
    CHECK(events.size() == 1);
    CHECK(std::string(events[0].name) == kEventFriendInfo);
    CHECK(events[0].index == 2);

    // A note-only edit is still a change.
    Ledger priorNote = MakeLedger(Mode::Connected, { MakeFriend(7, "A", "old") });
    events = Diff(priorNote, MakeLedger(Mode::Connected, { MakeFriend(7, "A", "new") }), false);
    CHECK(events.size() == 1);
    CHECK(events[0].index == 1);

    // Membership change emits the list size event before the per-friend info events.
    Ledger priorAdd = MakeLedger(Mode::Connected, { MakeFriend(7, "A") });
    events = Diff(priorAdd, MakeLedger(Mode::Connected, { MakeFriend(7, "A"), MakeFriend(8, "B") }), false);
    CHECK(events.size() == 2);
    CHECK(std::string(events[0].name) == kEventFriendListSize);
    CHECK(std::string(events[1].name) == kEventFriendInfo);
    CHECK(events[1].index == 2);

    // Removal keeps the info event for the survivors and reports the new size once.
    Ledger priorRemove = MakeLedger(Mode::Connected, { MakeFriend(7, "A"), MakeFriend(8, "B") });
    events = Diff(priorRemove, MakeLedger(Mode::Connected, { MakeFriend(7, "A") }), false);
    CHECK(CountEvents(events, kEventFriendListSize) == 1);
    CHECK(CountEvents(events, kEventFriendInfo) == 0);

    // Invite removal carries the 1-based prior slot and the invite id.
    Ledger priorInvite = MakeLedger(Mode::Connected, { MakeFriend(7, "A") }, { MakeInvite(3), MakeInvite(4) });
    Ledger oneInvite = MakeLedger(Mode::Connected, { MakeFriend(7, "A") }, { MakeInvite(4) });
    events = Diff(priorInvite, oneInvite, false);
    CHECK(events.size() == 1);
    CHECK(std::string(events[0].name) == kEventInviteRemoved);
    CHECK(events[0].index == 1);
    CHECK(events[0].id == 3);

    // A brand new invite only announces the add.
    events = Diff(oneInvite, priorInvite, false);
    CHECK(CountEvents(events, kEventInviteAdded) == 1);
    CHECK(FindEvent(events, kEventInviteAdded)->id == 3);
    CHECK(CountEvents(events, kEventInviteRemoved) == 0);

    // Going back to Forward is silent: stock traffic takes the surface again.
    Ledger priorConnected = MakeLedger(Mode::Connected, { MakeFriend(7, "A") });
    CHECK(Diff(priorConnected, MakeLedger(Mode::Forward, {}), false).empty());
}
