// RealID in-memory store: unique source of friends/invites, ordered wait tickets and RESULT attribution.
#include "CoA/Source/Modules/RealId/RealIdState.h"
#include <algorithm>
#include <utility>

namespace CoA::RealId {
    namespace {
        // GetTickCount wraps every 49.7 days; modular uint32 subtraction keeps elapsed time valid across the wrap.
        uint32_t Elapsed(uint64_t nowMs, uint64_t thenMs) {
            return static_cast<uint32_t>(static_cast<uint32_t>(nowMs) - static_cast<uint32_t>(thenMs));
        }

        // Offline records carry no online-only fields; clear them here so stale fields never reach GetState.
        void Normalize(FriendRecord& rec) {
            if (rec.online) {
                return;
            }
            rec.guid = 0;
            rec.charName.clear();
            rec.classId = 0;
            rec.raceId = 0;
            rec.level = 0;
            rec.zoneId = 0;
            rec.flags = 0;
            rec.team = 0;
        }

        // Candidate table of TECHNICAL.md section 3.5: which wait kind can produce a given RESULT code.
        bool ResultAllowed(uint8_t code, uint8_t kind, size_t friendCount) {
            switch (code) {
            case 0:
            case 1:
                return kind == kWaitInvite;
            case 2:
                return kind == kWaitInvite || kind == kWaitWhisper;
            case 3:
                return friendCount >= 100 && (kind == kWaitInvite || kind == kWaitRespond);
            case 4:
            case 5:
            case 6:
            case 7:
                return kind == kWaitWhisper;
            default:
                return false;
            }
        }
    }

    void Store::Reset() {
        sessionActive_ = false;
        featureKnown_ = false;
        enabled_ = false;
        listLoaded_ = false;
        helloRetrySent_ = false;
        ownAccountId_ = 0;
        helloStartedAt_ = 0;
        nextSeq_ = 0;
        resultSeq_ = 0;
        friends_.clear();
        invites_.clear();
        waits_.clear();
        lastResult_ = ResultNotice{};
    }

    void Store::StartSession(uint64_t nowMs) {
        Reset();
        sessionActive_ = true;
        helloStartedAt_ = nowMs;
    }

    void Store::SetFeature(bool enabled, uint32_t ownAccountId) {
        featureKnown_ = true;
        enabled_ = enabled;
        if (enabled) {
            ownAccountId_ = ownAccountId;
            return;
        }
        ownAccountId_ = 0;
        friends_.clear();
        invites_.clear();
        waits_.clear();
        listLoaded_ = false;
        lastResult_ = ResultNotice{};
    }

    void Store::SetList(std::vector<FriendRecord> friends, std::vector<Invite> invites) {
        friends_.clear();
        invites_.clear();
        for (FriendRecord& rec : friends) {
            Normalize(rec);
            bool replaced = false;
            for (FriendRecord& existing : friends_) {
                if (existing.presenceId == rec.presenceId) {
                    existing = std::move(rec);
                    replaced = true;
                    break;
                }
            }
            if (!replaced) {
                friends_.push_back(std::move(rec));
            }
        }
        for (const Invite& inv : invites) {
            bool replaced = false;
            for (Invite& existing : invites_) {
                if (existing.inviteId == inv.inviteId) {
                    existing = inv;
                    replaced = true;
                    break;
                }
            }
            if (!replaced) {
                invites_.push_back(inv);
            }
        }
        listLoaded_ = true;
    }

    void Store::UpsertFriend(FriendRecord rec) {
        Normalize(rec);
        if (FriendRecord* existing = FindFriend(rec.presenceId)) {
            *existing = std::move(rec);
            return;
        }
        friends_.push_back(std::move(rec));
    }

    void Store::EraseFriend(uint32_t presenceId) {
        friends_.erase(std::remove_if(friends_.begin(), friends_.end(),
            [presenceId](const FriendRecord& rec) { return rec.presenceId == presenceId; }), friends_.end());
        waits_.erase(std::remove_if(waits_.begin(), waits_.end(),
            [presenceId](const Wait& wait) { return wait.kind == kWaitRemove && wait.targetId == presenceId; }), waits_.end());
    }

    void Store::UpsertInvite(const Invite& inv) {
        for (Invite& existing : invites_) {
            if (existing.inviteId == inv.inviteId) {
                existing = inv;
                return;
            }
        }
        invites_.push_back(inv);
    }

    void Store::EraseInvite(uint32_t inviteId) {
        invites_.erase(std::remove_if(invites_.begin(), invites_.end(),
            [inviteId](const Invite& inv) { return inv.inviteId == inviteId; }), invites_.end());
        waits_.erase(std::remove_if(waits_.begin(), waits_.end(),
            [inviteId](const Wait& wait) { return wait.kind == kWaitRespond && wait.targetId == inviteId; }), waits_.end());
    }

    void Store::OnWhisper(uint32_t presenceId, uint8_t direction, const std::string& text) {
        // Rendering is not settlement: both directions reach the window, only the echo settles a ticket.
        if (whisperHook_ != nullptr) {
            whisperHook_(presenceId, direction, text);
        }
        if (direction != 1) {
            return;
        }
        for (auto it = waits_.begin(); it != waits_.end(); ++it) {
            if (it->kind == kWaitWhisper && it->targetId == presenceId && it->text == text) {
                waits_.erase(it);
                return;
            }
        }
    }

    bool Store::AttributeResult(uint8_t code) {
        // Oldest live ticket wins; an expired one is only a fallback, and then the newest, because a result that
        // outlived every timeout belongs to the request sent last, not to whichever stale ticket came first.
        size_t chosen = waits_.size();
        for (size_t i = 0; i < waits_.size(); ++i) {
            if (!ResultAllowed(code, waits_[i].kind, friends_.size())) {
                continue;
            }
            chosen = i;
            if (!waits_[i].expired) {
                break;
            }
        }
        if (chosen == waits_.size()) {
            return false;
        }

        lastResult_.seq = ++resultSeq_;
        lastResult_.kind = waits_[chosen].kind;
        lastResult_.code = code;
        lastResult_.targetId = waits_[chosen].targetId;
        lastResult_.text = waits_[chosen].text;

        // Drop every same-class ticket the result passed over: the server answered them silently (or never), and
        // keeping them lets the next RESULT attach to the wrong contact again.
        std::vector<Wait> kept;
        kept.reserve(waits_.size());
        for (size_t i = 0; i < waits_.size(); ++i) {
            if (i <= chosen && ResultAllowed(code, waits_[i].kind, friends_.size())) {
                continue;
            }
            kept.push_back(std::move(waits_[i]));
        }
        waits_.swap(kept);
        return true;
    }

    bool Store::RecordLocalResult(uint8_t kind, uint8_t code, uint32_t targetId, const std::string& text) {
        lastResult_.seq = ++resultSeq_;
        lastResult_.kind = kind;
        lastResult_.code = code;
        lastResult_.targetId = targetId;
        lastResult_.text = text;
        return true;
    }

    void Store::AddWait(uint8_t kind, uint32_t targetId, const std::string& text, uint64_t nowMs) {
        if (kind < kWaitInvite || kind > kWaitRemove) {
            return;
        }
        Wait wait;
        wait.seq = ++nextSeq_;
        wait.kind = kind;
        wait.targetId = targetId;
        wait.text = text;
        wait.sentAt = nowMs;
        wait.expired = false;
        waits_.push_back(std::move(wait));
    }

    bool Store::Tick(uint64_t nowMs) {
        bool changed = false;
        for (auto it = waits_.begin(); it != waits_.end();) {
            const uint32_t elapsed = Elapsed(nowMs, it->sentAt);
            if (elapsed >= kWaitRetainMs) {
                it = waits_.erase(it);
                changed = true;
                continue;
            }
            if (!it->expired && elapsed >= kWaitTimeoutMs) {
                it->expired = true;
                changed = true;
            }
            ++it;
        }
        return changed;
    }

    bool Store::CanSend() const {
        return sessionActive_ && featureKnown_ && enabled_;
    }

    bool Store::HelloRetryDue(uint64_t nowMs) const {
        return sessionActive_ && !featureKnown_ && !helloRetrySent_ && Elapsed(nowMs, helloStartedAt_) >= kHelloRetryMs;
    }

    void Store::MarkHelloRetry() {
        helloRetrySent_ = true;
    }

    void Store::SetChangeHook(ChangeHook hook) {
        changeHook_ = hook;
    }

    void Store::SetWhisperHook(WhisperHook hook) {
        whisperHook_ = hook;
    }

    // Callers notify on every mutation; the null check keeps the Lua-only path at one branch.
    void Store::NotifyChanged() {
        if (changeHook_ == nullptr) {
            return;
        }
        changeHook_();
    }

    bool Store::Enabled() const { return enabled_; }
    bool Store::SessionActive() const { return sessionActive_; }
    bool Store::FeatureKnown() const { return featureKnown_; }
    bool Store::ListLoaded() const { return listLoaded_; }
    uint32_t Store::OwnAccountId() const { return ownAccountId_; }
    const std::vector<FriendRecord>& Store::Friends() const { return friends_; }
    const std::vector<Invite>& Store::Invites() const { return invites_; }
    const std::vector<Wait>& Store::Waits() const { return waits_; }
    const ResultNotice& Store::LastResult() const { return lastResult_; }

    FriendRecord* Store::FindFriend(uint32_t presenceId) {
        for (FriendRecord& rec : friends_) {
            if (rec.presenceId == presenceId) {
                return &rec;
            }
        }
        return nullptr;
    }

    const FriendRecord* Store::FindFriend(uint32_t presenceId) const {
        for (const FriendRecord& rec : friends_) {
            if (rec.presenceId == presenceId) {
                return &rec;
            }
        }
        return nullptr;
    }

    Store& GetStore() {
        static Store store;
        return store;
    }
}
