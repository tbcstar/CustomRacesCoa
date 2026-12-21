#ifndef COA_SOURCE_MODULES_REALID_REALIDBRIDGEPOLICY_H
#define COA_SOURCE_MODULES_REALID_REALIDBRIDGEPOLICY_H

#include "CoA/Source/Modules/RealId/RealIdState.h"
#include <cstdint>
#include <string>
#include <vector>

// Pure BN* policy for the native RealID bridge (r33): three-state gate, stock tuple assembly and the event diff,
// with no Lua/Engine/WoW dependency so CoA/Tests/RealIdBridgeTest.cpp can pin every slot and the event order offline.
namespace CoA::RealId::BridgePolicy {
    // Event names match the stock FrameXML constants (WoW/Source/Ui/Types.h:1394-1403); the adapter maps them to ids.
    inline constexpr const char* kEventConnected = "BN_CONNECTED";
    inline constexpr const char* kEventFriendListSize = "BN_FRIEND_LIST_SIZE_CHANGED";
    inline constexpr const char* kEventInviteListInitialized = "BN_FRIEND_INVITE_LIST_INITIALIZED";
    inline constexpr const char* kEventInviteAdded = "BN_FRIEND_INVITE_ADDED";
    inline constexpr const char* kEventInviteRemoved = "BN_FRIEND_INVITE_REMOVED";
    inline constexpr const char* kEventFriendInfo = "BN_FRIEND_INFO_CHANGED";

    // Forward = 1 feature off (stock passthrough), Waiting = 2 enabled but no list yet, Connected = 3 list loaded.
    enum class Mode { Forward, Waiting, Connected };

    inline Mode Classify(const Store& store) {
        if (!store.Enabled()) {
            return Mode::Forward;
        }

        return store.ListLoaded() ? Mode::Connected : Mode::Waiting;
    }

    inline const char* ModeName(Mode mode) {
        switch (mode) {
        case Mode::Forward:
            return "forward";
        case Mode::Waiting:
            return "waiting";
        default:
            return "connected";
        }
    }

    // BN* friend and invite indices are 1-based; the bridge never raises a Lua error, so callers test the index first.
    inline bool IndexOk(const std::vector<FriendRecord>& friends, int32_t index) {
        return index >= 1 && static_cast<size_t>(index) <= friends.size();
    }

    inline const FriendRecord* FriendAt(const std::vector<FriendRecord>& friends, int32_t index) {
        return IndexOk(friends, index) ? &friends[static_cast<size_t>(index - 1)] : nullptr;
    }

    inline int32_t FindFriendIndex(const std::vector<FriendRecord>& friends, uint32_t presenceId) {
        for (size_t i = 0; i < friends.size(); i++) {
            if (friends[i].presenceId == presenceId) {
                return static_cast<int32_t>(i + 1);
            }
        }

        return -1;
    }

    inline const FriendRecord* FindFriend(const std::vector<FriendRecord>& friends, uint32_t presenceId) {
        const int32_t index = FindFriendIndex(friends, presenceId);
        return index < 0 ? nullptr : &friends[static_cast<size_t>(index - 1)];
    }

    inline uint32_t OnlineCount(const std::vector<FriendRecord>& friends) {
        uint32_t online = 0;

        for (const FriendRecord& rec : friends) {
            if (rec.online) {
                online++;
            }
        }

        return online;
    }

    inline bool InviteIndexOk(const std::vector<Invite>& invites, int32_t index) {
        return index >= 1 && static_cast<size_t>(index) <= invites.size();
    }

    inline const Invite* InviteAt(const std::vector<Invite>& invites, int32_t index) {
        return InviteIndexOk(invites, index) ? &invites[static_cast<size_t>(index - 1)] : nullptr;
    }

    // Field order IS the stock tuple order (BattlenetUI.cpp:526-615); never reorder without updating both.
    struct FriendInfo {
        uint32_t presenceId = 0;
        std::string givenName;
        std::string surname;
        std::string toonName;
        uint32_t toonId = 0;
        bool hasToon = false;
        std::string program;
        bool isOnline = false;
        uint32_t lastOnlineTime = 0;
        bool isAFK = false;
        bool isDND = false;
        std::string customMessage;
        bool hasCustomMessage = false;
        std::string note;
        bool isRIDFriend = true;
        uint32_t broadcastTime = 0;
    };

    inline FriendInfo BuildFriendInfo(const FriendRecord& rec) {
        FriendInfo info;
        info.presenceId = rec.presenceId;
        // The protocol carries one display name; stock splits an account name, so every name lands in givenName.
        info.givenName = rec.displayName;
        info.isOnline = rec.online;
        info.isAFK = rec.Afk();
        info.isDND = rec.Dnd();
        info.note = rec.note;

        if (rec.online) {
            info.hasToon = true;
            info.toonName = rec.charName;
            // One toon per account presence here, so the presence id is also the toon id the UI hands back.
            info.toonId = rec.presenceId;
            info.program = "WoW";
        }

        return info;
    }

    // Field order is the stock BNGetToonInfo tuple order (BattlenetUI.cpp:619-689).
    struct ToonInfo {
        bool isFocused = false;
        std::string toonName;
        std::string program;
        std::string realmName;
        uint32_t faction = 0;
        std::string race;
        std::string classId;
        std::string guild;
        std::string area;
        std::string level;
        std::string gameText;
        std::string broadcast;
        uint32_t broadcastTime = 0;
        bool isOnline = false;
    };

    inline ToonInfo BuildToonInfo(const FriendRecord& rec) {
        ToonInfo info;
        // Focus means "this is the toon the presence shows", which for a single-toon record is just being online.
        info.isFocused = rec.online;
        info.toonName = rec.charName;
        info.faction = rec.team;
        info.level = std::to_string(static_cast<uint32_t>(rec.level));
        info.isOnline = rec.online;
        return info;
    }

    // Field order is the stock BNGetFriendInviteInfo tuple order (BattlenetUI_Scripts.cpp:223-276).
    struct InviteInfo {
        uint32_t inviteId = 0;
        std::string givenName;
        std::string surname;
        std::string message;
        uint32_t time = 0;
    };

    inline InviteInfo BuildInviteInfo(const Invite& inv) {
        InviteInfo info;
        info.inviteId = inv.inviteId;
        info.givenName = inv.displayName;
        info.message = inv.note;
        info.time = inv.sentTime;
        return info;
    }

    // Snapshot the bridge diffs against: the state at the previous pump, plus the mode it was in.
    struct Ledger {
        Mode mode = Mode::Forward;
        std::vector<FriendRecord> friends;
        std::vector<Invite> invites;
    };

    inline Ledger FromStore(const Store& store) {
        Ledger ledger;
        ledger.mode = Classify(store);

        if (ledger.mode == Mode::Connected) {
            ledger.friends = store.Friends();
            ledger.invites = store.Invites();
        }

        return ledger;
    }

    // One stock event: index is the 1-based friend/invite slot, id the invite id, count the invite count (%d params).
    struct Event {
        const char* name = nullptr;
        int32_t index = 0;
        uint32_t id = 0;
        uint32_t count = 0;
    };

    inline bool SameFriend(const FriendRecord& a, const FriendRecord& b) {
        return a.presenceId == b.presenceId && a.displayName == b.displayName && a.note == b.note
            && a.online == b.online && a.charName == b.charName && a.classId == b.classId
            && a.raceId == b.raceId && a.level == b.level && a.zoneId == b.zoneId && a.flags == b.flags
            && a.team == b.team;
    }

    // Order is part of the contract: connect, list size, invite list, friend info (list order), invite adds, invite removals.
    // Forward emits nothing so the bridge can hand the call back to stock without a stale CoA event.
    inline std::vector<Event> Diff(Ledger& previous, const Ledger& current, bool firstConnect) {
        std::vector<Event> events;

        if (current.mode == Mode::Forward) {
            return events;
        }

        const bool connected = current.mode == Mode::Connected;
        const bool enteringWaiting = current.mode == Mode::Waiting && previous.mode != Mode::Waiting;
        const bool enteringConnected = connected && (firstConnect || previous.mode != Mode::Connected);

        if (enteringWaiting) {
            events.push_back({ kEventFriendListSize, 0, 0, 0 });
        }

        if (enteringConnected) {
            events.push_back({ kEventConnected, 0, 0, 0 });
            events.push_back({ kEventFriendListSize, 0, 0, 0 });
            events.push_back({ kEventInviteListInitialized, 0, 0, static_cast<uint32_t>(current.invites.size()) });
        }

        if (!connected) {
            return events;
        }

        // A fresh connection has no usable prior list; treating it as empty reports every entry as new.
        static const std::vector<FriendRecord> kNoFriends;
        static const std::vector<Invite> kNoInvites;
        const std::vector<FriendRecord>& priorFriends = enteringConnected ? kNoFriends : previous.friends;
        const std::vector<Invite>& priorInvites = enteringConnected ? kNoInvites : previous.invites;

        // Membership changes shift every later index, so the list size event is the refresh the UI acts on.
        if (!enteringConnected) {
            bool sameMembers = priorFriends.size() == current.friends.size();

            for (size_t i = 0; sameMembers && i < current.friends.size(); i++) {
                sameMembers = priorFriends[i].presenceId == current.friends[i].presenceId;
            }

            if (!sameMembers) {
                events.push_back({ kEventFriendListSize, 0, 0, 0 });
            }
        }

        for (size_t i = 0; i < current.friends.size(); i++) {
            const FriendRecord* prior = FindFriend(priorFriends, current.friends[i].presenceId);

            if (!prior || !SameFriend(*prior, current.friends[i])) {
                events.push_back({ kEventFriendInfo, static_cast<int32_t>(i + 1), 0, 0 });
            }
        }

        for (const Invite& inv : current.invites) {
            bool known = false;

            for (const Invite& prior : priorInvites) {
                known = known || prior.inviteId == inv.inviteId;
            }

            if (!known) {
                events.push_back({ kEventInviteAdded, 0, inv.inviteId, 0 });
            }
        }

        for (size_t i = 0; i < priorInvites.size(); i++) {
            bool present = false;

            for (const Invite& inv : current.invites) {
                present = present || inv.inviteId == priorInvites[i].inviteId;
            }

            if (!present) {
                events.push_back({ kEventInviteRemoved, static_cast<int32_t>(i + 1), priorInvites[i].inviteId, 0 });
            }
        }

        return events;
    }
}

#endif
