#ifndef COA_SOURCE_MODULES_REALID_REALIDSTATE_H
#define COA_SOURCE_MODULES_REALID_REALIDSTATE_H

#include "CoA/Source/Modules/RealId/RealIdProtocol.h"
#include <cstdint>
#include <string>
#include <vector>

namespace CoA::RealId {
    inline constexpr uint8_t kWaitInvite = 1;
    inline constexpr uint8_t kWaitRespond = 2;
    inline constexpr uint8_t kWaitWhisper = 3;
    inline constexpr uint8_t kWaitRemove = 4;

    inline constexpr uint64_t kWaitTimeoutMs = 5000;
    inline constexpr uint64_t kWaitRetainMs = 30000;
    inline constexpr uint64_t kHelloRetryMs = 6000;

    struct Wait {
        uint32_t seq = 0;
        uint8_t kind = 0;
        uint32_t targetId = 0;
        std::string text;
        uint64_t sentAt = 0;
        bool expired = false;
    };

    struct ResultNotice {
        uint64_t seq = 0;
        uint8_t kind = 0;
        uint8_t code = 0;
        uint32_t targetId = 0;
        std::string text;
    };

    // Single-subscriber change hook: the native BN bridge reads the Store after every mutation. A raw function
    // pointer keeps notification allocation-free and ownership-free; the Store stays the only writer of state.
    using ChangeHook = void (*)();

    // Same shape for inbound whispers: the bridge renders them, the Store still owns the send tickets. Kept in the
    // Store so CoA.lib never has to name a WoW-side symbol, which is what CoATests links against.
    using WhisperHook = void (*)(uint32_t presenceId, uint8_t direction, const std::string& text);

    // In-memory authority for RealID state. SMSG_RESULT has no request id, so attribution goes through the wait
    // tickets; rules live in docs/teamflow/20261219-r5-realid-friends-client/TECHNICAL.md section 3.5.
    class Store {
    public:
        void Reset();
        void StartSession(uint64_t nowMs);
        void SetFeature(bool enabled, uint32_t ownAccountId);
        void SetList(std::vector<FriendRecord> friends, std::vector<Invite> invites);
        void UpsertFriend(FriendRecord rec);
        void EraseFriend(uint32_t presenceId);
        void UpsertInvite(const Invite& inv);
        void EraseInvite(uint32_t inviteId);
        void OnWhisper(uint32_t presenceId, uint8_t direction, const std::string& text);
        bool AttributeResult(uint8_t code);
        // Local validation failure (e.g. invalid invite target) reuses the RESULT path without consuming a wait.
        bool RecordLocalResult(uint8_t kind, uint8_t code, uint32_t targetId = 0, const std::string& text = {});
        void AddWait(uint8_t kind, uint32_t targetId, const std::string& text, uint64_t nowMs);
        bool Tick(uint64_t nowMs);
        bool CanSend() const;
        bool HelloRetryDue(uint64_t nowMs) const;
        void MarkHelloRetry();
        void SetChangeHook(ChangeHook hook);
        void SetWhisperHook(WhisperHook hook);
        // No-op when nothing subscribes, so the Store stays free for Lua-only callers.
        void NotifyChanged();

        bool Enabled() const;
        bool SessionActive() const;
        bool FeatureKnown() const;
        bool ListLoaded() const;
        uint32_t OwnAccountId() const;
        const std::vector<FriendRecord>& Friends() const;
        const std::vector<Invite>& Invites() const;
        const std::vector<Wait>& Waits() const;
        const ResultNotice& LastResult() const;
        FriendRecord* FindFriend(uint32_t presenceId);
        const FriendRecord* FindFriend(uint32_t presenceId) const;

    private:
        bool sessionActive_ = false;
        bool featureKnown_ = false;
        bool enabled_ = false;
        bool listLoaded_ = false;
        bool helloRetrySent_ = false;
        uint32_t ownAccountId_ = 0;
        uint64_t helloStartedAt_ = 0;
        uint32_t nextSeq_ = 0;
        uint64_t resultSeq_ = 0;
        std::vector<FriendRecord> friends_;
        std::vector<Invite> invites_;
        std::vector<Wait> waits_;
        ResultNotice lastResult_;
        ChangeHook changeHook_ = nullptr;
        WhisperHook whisperHook_ = nullptr;
    };

    Store& GetStore();
}

#endif
