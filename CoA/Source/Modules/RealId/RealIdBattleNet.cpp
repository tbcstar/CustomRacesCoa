// RealIdBattleNet.cpp: the BN* alias layer over RealId::Store. Wrappers only unpack lua arguments and push policy
// tuples; "which event when" lives in RealIdBridgePolicy.h so it stays offline-testable.
#include "CoA/Source/Modules/RealId/RealIdBattleNet.h"

#include "CoA/Source/Modules/RealId/RealIdBridgePolicy.h"
#include "CoA/Source/Modules/RealId/RealIdClient.h"
#include "CoA/Source/Modules/RealId/RealIdState.h"
#include "CoA/Source/Runtime/Events.h"
#include "CoA/Source/Runtime/Logger.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "WoW/Source/Ui/BattlenetUI.h"
#include "WoW/Source/Ui/ChatFrame.h"
#include <cstring>
#include <string>
#include <vector>
#include <windows.h>

namespace CoA::RealId::Bridge {
    namespace {
        using BridgePolicy::FriendInfo;
        using BridgePolicy::InviteInfo;
        using BridgePolicy::Mode;
        using BridgePolicy::ToonInfo;

        enum NameIndex : uint32_t {
            kBNConnected = 0,
            kBNFeaturesEnabled,
            kBNFeaturesEnabledAndConnected,
            kBNGetNumFriends,
            kBNGetFriendInfo,
            kBNGetFriendInfoByID,
            kBNGetNumFriendToons,
            kBNGetFriendToonInfo,
            kBNGetToonInfo,
            kBNGetNumFriendInvites,
            kBNGetFriendInviteInfo,
            kBNSendFriendInvite,
            kBNAcceptFriendInvite,
            kBNDeclineFriendInvite,
            kBNRemoveFriend,
            kBNSetFriendNote,
            kBNSendWhisper,
            kBNIsSelf,
            kBNIsFriend,
            kBNSetSelectedFriend,
            kBNGetSelectedFriend,
            kBNGetInfo,
            kBNGetCustomMessageTable,
            kNameCount
        };

        const char* const kNames[kNameCount] = {
            "BNConnected",
            "BNFeaturesEnabled",
            "BNFeaturesEnabledAndConnected",
            "BNGetNumFriends",
            "BNGetFriendInfo",
            "BNGetFriendInfoByID",
            "BNGetNumFriendToons",
            "BNGetFriendToonInfo",
            "BNGetToonInfo",
            "BNGetNumFriendInvites",
            "BNGetFriendInviteInfo",
            "BNSendFriendInvite",
            "BNAcceptFriendInvite",
            "BNDeclineFriendInvite",
            "BNRemoveFriend",
            "BNSetFriendNote",
            "BNSendWhisper",
            "BNIsSelf",
            "BNIsFriend",
            "BNSetSelectedFriend",
            "BNGetSelectedFriend",
            "BNGetInfo",
            "BNGetCustomMessageTable",
        };

        lua_CFunction s_stock[kNameCount] = {};
        BridgePolicy::Ledger s_ledger;
        uint32_t s_selected = 0;
        bool s_installed = false;
        bool s_firstConnect = true;
        bool s_pumping = false;
        bool s_pending = false;

        uint64_t NowMs() {
            return static_cast<uint64_t>(GetTickCount());
        }

        Mode CurrentMode() {
            return BridgePolicy::Classify(GetStore());
        }

        // A stock body pushed its own return count; nothing to add. A missing capture must still leave a usable
        // stack, so callers treat 0 values as the answer.
        int32_t CallStock(lua_State* L, uint32_t index) {
            lua_CFunction stock = s_stock[index];
            return stock != nullptr ? stock(L) : 0;
        }

        bool NumberArg(lua_State* L, int32_t index, double& value) {
            if (lua_type(L, index) != LUA_TNUMBER) {
                // FrameXML can pass nil; the design forbids luaL_error here, so say so once and answer with the empty value.
                CoA::Logger::Write(CoA::Logger::Warning, "RealID bridge: BN* numeric argument was not a number");
                return false;
            }

            value = static_cast<double>(lua_tonumber(L, index));
            return true;
        }

        uint32_t IdArg(lua_State* L, int32_t index) {
            double value = 0.0;

            if (!NumberArg(L, index, value)) {
                return 0;
            }

            return static_cast<uint32_t>(value);
        }

        const char* TextArg(lua_State* L, int32_t index) {
            if (lua_type(L, index) != LUA_TSTRING) {
                return "";
            }

            const char* text = lua_tostring(L, index);
            return text != nullptr ? text : "";
        }

        const FriendRecord* FriendAtArg(lua_State* L, int32_t argIndex) {
            double value = 0.0;

            if (!NumberArg(L, argIndex, value)) {
                return nullptr;
            }

            return BridgePolicy::FriendAt(GetStore().Friends(), static_cast<int32_t>(value));
        }

        const FriendRecord* FindFriendArg(lua_State* L, int32_t argIndex) {
            return BridgePolicy::FindFriend(GetStore().Friends(), IdArg(L, argIndex));
        }

        int32_t PushFriend(lua_State* L, const FriendInfo& info) {
            lua_pushnumber(L, static_cast<lua_Number>(info.presenceId));
            lua_pushstring(L, info.givenName.c_str());
            lua_pushstring(L, info.surname.c_str());

            if (info.hasToon) {
                lua_pushstring(L, info.toonName.c_str());
                lua_pushnumber(L, static_cast<lua_Number>(info.toonId));
                lua_pushstring(L, info.program.c_str());
            } else {
                lua_pushnil(L);
                lua_pushnil(L);
                lua_pushnil(L);
            }

            lua_pushboolean(L, info.isOnline ? 1 : 0);
            lua_pushnumber(L, static_cast<lua_Number>(info.lastOnlineTime));
            lua_pushboolean(L, info.isAFK ? 1 : 0);
            lua_pushboolean(L, info.isDND ? 1 : 0);

            if (info.hasCustomMessage) {
                lua_pushstring(L, info.customMessage.c_str());
            } else {
                lua_pushnil(L);
            }

            lua_pushstring(L, info.note.c_str());
            lua_pushboolean(L, info.isRIDFriend ? 1 : 0);
            lua_pushnumber(L, static_cast<lua_Number>(info.broadcastTime));
            return 14;
        }

        int32_t PushToon(lua_State* L, const ToonInfo& info) {
            lua_pushboolean(L, info.isFocused ? 1 : 0);
            lua_pushstring(L, info.toonName.c_str());
            lua_pushstring(L, info.program.c_str());
            lua_pushstring(L, info.realmName.c_str());
            lua_pushnumber(L, static_cast<lua_Number>(info.faction));
            lua_pushstring(L, info.race.c_str());
            lua_pushstring(L, info.classId.c_str());
            lua_pushstring(L, info.guild.c_str());
            lua_pushstring(L, info.area.c_str());
            lua_pushstring(L, info.level.c_str());
            lua_pushstring(L, info.gameText.c_str());
            lua_pushstring(L, info.broadcast.c_str());
            lua_pushnumber(L, static_cast<lua_Number>(info.broadcastTime));
            lua_pushboolean(L, info.isOnline ? 1 : 0);
            return 14;
        }

        int32_t PushInvite(lua_State* L, const InviteInfo& info) {
            lua_pushnumber(L, static_cast<lua_Number>(info.inviteId));
            lua_pushstring(L, info.givenName.c_str());
            lua_pushstring(L, info.surname.c_str());
            lua_pushstring(L, info.message.c_str());
            lua_pushnumber(L, static_cast<lua_Number>(info.time));
            return 5;
        }

        int32_t Script_BNConnected(lua_State* L) {
            const Mode mode = CurrentMode();

            if (mode == Mode::Forward) {
                return CallStock(L, kBNConnected);
            }

            lua_pushboolean(L, mode == Mode::Connected ? 1 : 0);
            return 1;
        }

        int32_t Script_BNFeaturesEnabled(lua_State* L) {
            const Mode mode = CurrentMode();

            if (mode == Mode::Forward) {
                return CallStock(L, kBNFeaturesEnabled);
            }

            lua_pushboolean(L, 1);
            return 1;
        }

        int32_t Script_BNFeaturesEnabledAndConnected(lua_State* L) {
            const Mode mode = CurrentMode();

            if (mode == Mode::Forward) {
                return CallStock(L, kBNFeaturesEnabledAndConnected);
            }

            lua_pushboolean(L, mode == Mode::Connected ? 1 : 0);
            return 1;
        }

        int32_t Script_BNGetNumFriends(lua_State* L) {
            if (CurrentMode() == Mode::Forward) {
                return CallStock(L, kBNGetNumFriends);
            }

            const std::vector<FriendRecord>& friends = GetStore().Friends();
            lua_pushnumber(L, static_cast<lua_Number>(friends.size()));
            lua_pushnumber(L, static_cast<lua_Number>(BridgePolicy::OnlineCount(friends)));
            return 2;
        }

        int32_t Script_BNGetFriendInfo(lua_State* L) {
            if (CurrentMode() == Mode::Forward) {
                return CallStock(L, kBNGetFriendInfo);
            }

            const FriendRecord* record = FriendAtArg(L, 1);

            if (record == nullptr) {
                return BattlenetUI::PushEmptyFriendInfo(L);
            }

            return PushFriend(L, BridgePolicy::BuildFriendInfo(*record));
        }

        int32_t Script_BNGetFriendInfoByID(lua_State* L) {
            if (CurrentMode() == Mode::Forward) {
                return CallStock(L, kBNGetFriendInfoByID);
            }

            const FriendRecord* record = FindFriendArg(L, 1);

            if (record == nullptr) {
                return BattlenetUI::PushEmptyFriendInfo(L);
            }

            return PushFriend(L, BridgePolicy::BuildFriendInfo(*record));
        }

        int32_t Script_BNGetNumFriendToons(lua_State* L) {
            if (CurrentMode() == Mode::Forward) {
                return CallStock(L, kBNGetNumFriendToons);
            }

            const FriendRecord* record = FriendAtArg(L, 1);
            lua_pushnumber(L, record != nullptr && record->online ? 1 : 0);
            return 1;
        }

        int32_t Script_BNGetFriendToonInfo(lua_State* L) {
            if (CurrentMode() == Mode::Forward) {
                return CallStock(L, kBNGetFriendToonInfo);
            }

            const FriendRecord* record = FriendAtArg(L, 1);
            const uint32_t toonIndex = IdArg(L, 2);

            // The RealID protocol carries one toon per friend, so only toon 1 can exist.
            if (record == nullptr || toonIndex != 1) {
                return BattlenetUI::PushEmptyToonInfo(L);
            }

            return PushToon(L, BridgePolicy::BuildToonInfo(*record));
        }

        int32_t Script_BNGetToonInfo(lua_State* L) {
            if (CurrentMode() == Mode::Forward) {
                return CallStock(L, kBNGetToonInfo);
            }

            const FriendRecord* record = FindFriendArg(L, 1);

            if (record == nullptr) {
                return BattlenetUI::PushEmptyToonInfo(L);
            }

            return PushToon(L, BridgePolicy::BuildToonInfo(*record));
        }

        int32_t Script_BNGetNumFriendInvites(lua_State* L) {
            if (CurrentMode() == Mode::Forward) {
                return CallStock(L, kBNGetNumFriendInvites);
            }

            lua_pushnumber(L, static_cast<lua_Number>(GetStore().Invites().size()));
            return 1;
        }

        int32_t Script_BNGetFriendInviteInfo(lua_State* L) {
            if (CurrentMode() == Mode::Forward) {
                return CallStock(L, kBNGetFriendInviteInfo);
            }

            double value = 0.0;

            if (!NumberArg(L, 1, value)) {
                return BattlenetUI::PushEmptyInviteInfo(L);
            }

            const Invite* invite = BridgePolicy::InviteAt(GetStore().Invites(), static_cast<int32_t>(value));

            if (invite == nullptr) {
                return BattlenetUI::PushEmptyInviteInfo(L);
            }

            return PushInvite(L, BridgePolicy::BuildInviteInfo(*invite));
        }

        int32_t Script_BNSendFriendInvite(lua_State* L) {
            if (CurrentMode() == Mode::Forward) {
                return CallStock(L, kBNSendFriendInvite);
            }

            CommandInvite(TextArg(L, 1), TextArg(L, 2), NowMs());
            return 0;
        }

        int32_t Script_BNAcceptFriendInvite(lua_State* L) {
            if (CurrentMode() == Mode::Forward) {
                return CallStock(L, kBNAcceptFriendInvite);
            }

            CommandRespond(IdArg(L, 1), true, NowMs());
            return 0;
        }

        int32_t Script_BNDeclineFriendInvite(lua_State* L) {
            if (CurrentMode() == Mode::Forward) {
                return CallStock(L, kBNDeclineFriendInvite);
            }

            CommandRespond(IdArg(L, 1), false, NowMs());
            return 0;
        }

        int32_t Script_BNRemoveFriend(lua_State* L) {
            if (CurrentMode() == Mode::Forward) {
                return CallStock(L, kBNRemoveFriend);
            }

            CommandRemove(IdArg(L, 1), NowMs());
            return 0;
        }

        int32_t Script_BNSetFriendNote(lua_State* L) {
            if (CurrentMode() == Mode::Forward) {
                return CallStock(L, kBNSetFriendNote);
            }

            CommandSetNote(IdArg(L, 1), TextArg(L, 2), NowMs());
            return 0;
        }

        int32_t Script_BNSendWhisper(lua_State* L) {
            if (CurrentMode() == Mode::Forward) {
                return CallStock(L, kBNSendWhisper);
            }

            CommandWhisper(IdArg(L, 1), TextArg(L, 2), NowMs());
            return 0;
        }

        int32_t Script_BNIsSelf(lua_State* L) {
            if (CurrentMode() == Mode::Forward) {
                return CallStock(L, kBNIsSelf);
            }

            const uint32_t presenceId = IdArg(L, 1);
            const uint32_t own = GetStore().OwnAccountId();
            lua_pushboolean(L, presenceId != 0 && presenceId == own ? 1 : 0);
            return 1;
        }

        int32_t Script_BNIsFriend(lua_State* L) {
            if (CurrentMode() == Mode::Forward) {
                return CallStock(L, kBNIsFriend);
            }

            lua_pushboolean(L, FindFriendArg(L, 1) != nullptr ? 1 : 0);
            return 1;
        }

        int32_t Script_BNSetSelectedFriend(lua_State* L) {
            if (CurrentMode() == Mode::Forward) {
                return CallStock(L, kBNSetSelectedFriend);
            }

            const FriendRecord* record = FriendAtArg(L, 1);

            // Out-of-range stays silent instead of stock's luaL_error: FrameXML never passes a bad index, and an
            // error here would break the whole frame update.
            if (record != nullptr) {
                s_selected = record->presenceId;
            }

            return 0;
        }

        int32_t Script_BNGetSelectedFriend(lua_State* L) {
            if (CurrentMode() == Mode::Forward) {
                return CallStock(L, kBNGetSelectedFriend);
            }

            const int32_t index = s_selected != 0
                ? BridgePolicy::FindFriendIndex(GetStore().Friends(), s_selected)
                : -1;
            lua_pushnumber(L, static_cast<lua_Number>(index >= 0 ? index + 1 : 0));
            return 1;
        }

        // Own toon id is not part of the RealID state, so the tuple reports account-only presence.
        int32_t Script_BNGetInfo(lua_State* L) {
            if (CurrentMode() == Mode::Forward) {
                return CallStock(L, kBNGetInfo);
            }

            lua_pushnumber(L, static_cast<lua_Number>(GetStore().OwnAccountId()));
            lua_pushnumber(L, 0.0);
            lua_pushnil(L);
            lua_pushboolean(L, 0);
            lua_pushboolean(L, 0);
            return 5;
        }

        int32_t Script_BNGetCustomMessageTable(lua_State* L) {
            if (CurrentMode() == Mode::Forward) {
                return CallStock(L, kBNGetCustomMessageTable);
            }

            // No friend broadcast is cached yet; FrameXML treats a nil table as empty.
            lua_pushnil(L);
            lua_pushnumber(L, 0.0);
            lua_pushnumber(L, 0.0);
            return 3;
        }

        lua_CFunction const kScripts[kNameCount] = {
            Script_BNConnected,
            Script_BNFeaturesEnabled,
            Script_BNFeaturesEnabledAndConnected,
            Script_BNGetNumFriends,
            Script_BNGetFriendInfo,
            Script_BNGetFriendInfoByID,
            Script_BNGetNumFriendToons,
            Script_BNGetFriendToonInfo,
            Script_BNGetToonInfo,
            Script_BNGetNumFriendInvites,
            Script_BNGetFriendInviteInfo,
            Script_BNSendFriendInvite,
            Script_BNAcceptFriendInvite,
            Script_BNDeclineFriendInvite,
            Script_BNRemoveFriend,
            Script_BNSetFriendNote,
            Script_BNSendWhisper,
            Script_BNIsSelf,
            Script_BNIsFriend,
            Script_BNSetSelectedFriend,
            Script_BNGetSelectedFriend,
            Script_BNGetInfo,
            Script_BNGetCustomMessageTable,
        };

        void EmitEvents(const std::vector<BridgePolicy::Event>& events) {
            for (const BridgePolicy::Event& event : events) {
                if (std::strcmp(event.name, BridgePolicy::kEventFriendInfo) == 0) {
                    CoA::Events::Signal(event.name, "%d", event.index);
                } else if (std::strcmp(event.name, BridgePolicy::kEventInviteListInitialized) == 0) {
                    CoA::Events::Signal(event.name, "%d", static_cast<int32_t>(event.count));
                } else if (std::strcmp(event.name, BridgePolicy::kEventInviteAdded) == 0) {
                    CoA::Events::Signal(event.name, "%u", static_cast<unsigned>(event.id));
                } else if (std::strcmp(event.name, BridgePolicy::kEventInviteRemoved) == 0) {
                    CoA::Events::Signal(event.name, "%d%u", event.index, static_cast<unsigned>(event.id));
                } else {
                    CoA::Events::Signal(event.name, nullptr);
                }
            }
        }

        // One pass over the diff is enough unless a Lua handler mutates the Store; then the outer loop runs again.
        void Pump() {
            if (!s_installed) {
                return;
            }

            if (s_pumping) {
                s_pending = true;
                return;
            }

            s_pumping = true;

            do {
                s_pending = false;
                const BridgePolicy::Ledger current = BridgePolicy::FromStore(GetStore());
                const std::vector<BridgePolicy::Event> events = BridgePolicy::Diff(s_ledger, current, s_firstConnect);
                s_firstConnect = false;
                s_ledger = current;
                EmitEvents(events);
            } while (s_pending);

            s_pumping = false;
        }

        void OnStoreChanged() {
            Pump();
        }

        void CaptureStock(lua_State* L) {
            for (uint32_t i = 0; i < kNameCount; ++i) {
                lua_getglobal(L, kNames[i]);
                lua_CFunction captured = lua_tocfunction(L, -1);
                lua_pop(L, 1);

                // Reinstalling without a state rebuild would capture our own wrapper; keep the stock body it replaced.
                if (captured != nullptr && captured != kScripts[i]) {
                    s_stock[i] = captured;
                }
            }
        }

        void RestoreStock() {
            for (uint32_t i = 0; i < kNameCount; ++i) {
                if (s_stock[i] != nullptr) {
                    FrameScript_RegisterFunction(kNames[i], s_stock[i]);
                }
            }
        }
    }

    void Install() {
        lua_State* L = FrameScript_GetContext();

        if (L == nullptr) {
            return;
        }

        // Each InitializeFrameXML builds a fresh lua_State, so nothing may survive from the previous install.
        if (s_installed) {
            GetStore().SetChangeHook(nullptr);
            s_installed = false;
        }

        CaptureStock(L);

        for (uint32_t i = 0; i < kNameCount; ++i) {
            FrameScript_RegisterFunction(kNames[i], kScripts[i]);
        }

        s_installed = true;
        s_selected = 0;
        s_firstConnect = true;
        s_ledger = BridgePolicy::FromStore(GetStore());

        // Called from InitializeFrameXML before FrameScript_CreateEvents, so installing must not signal anything.
        SetNativeBridgeActive(true);
        GetStore().SetChangeHook(&OnStoreChanged);
        GetStore().SetWhisperHook(&OnWhisper);
    }

    void Uninstall() {
        if (!s_installed) {
            return;
        }

        GetStore().SetChangeHook(nullptr);
        GetStore().SetWhisperHook(nullptr);
        RestoreStock();
        SetNativeBridgeActive(false);
        s_installed = false;
    }

    bool Active() {
        return s_installed;
    }

    const char* const* Names() {
        return kNames;
    }

    uint32_t NameCount() {
        return kNameCount;
    }

    void OnWhisper(uint32_t presenceId, uint8_t direction, const std::string& text) {
        if (!s_installed) {
            return;
        }

        const FriendRecord* record = BridgePolicy::FindFriend(GetStore().Friends(), presenceId);
        const char* name = record != nullptr ? record->displayName.c_str() : "";
        const char* flags = nullptr;

        if (record != nullptr && record->Afk()) {
            flags = "AFK";
        } else if (record != nullptr && record->Dnd()) {
            flags = "DND";
        }

        char filtered[1024];
        FilterChatLinks(text.c_str(), filtered, 1021);

        ChatConversation conversation = {};
        conversation.m_presenceID = presenceId;
        conversation.m_inactive = 1;

        const int32_t type = direction != 0 ? CHAT_MSG_BN_WHISPER_INFORM : CHAT_MSG_BN_WHISPER;
        CGChat::AddChatMessage(filtered, type, name, 0, nullptr, nullptr, flags, WOWGUID(), 0, WOWGUID(), 0, false, &conversation);
    }
}
