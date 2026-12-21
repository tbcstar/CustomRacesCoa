#ifndef COA_SOURCE_MODULES_REALID_REALIDCLIENT_H
#define COA_SOURCE_MODULES_REALID_REALIDCLIENT_H

#include <cstdint>
#include <string>

// RealID client layer entry point (TECHNICAL.md section 4): inbound packets, events, CoARealID natives and lifecycle hooks.
namespace CoA::RealId {
    void Init();

    // Invite outcome handed back to Lua: 0 sent, 1 target rejected locally, 2 not connected yet.
    inline constexpr uint8_t kInviteSent = 0;
    inline constexpr uint8_t kInviteInvalid = 1;
    inline constexpr uint8_t kInviteUnavailable = 2;

    // One command path for the Lua natives below and the native Battle.net bridge: validate, send, wait ticket,
    // notify. A second copy of these rules would make AC-24 attribution ambiguous.
    uint8_t CommandInvite(const std::string& target, const std::string& note, uint64_t nowMs);
    bool CommandRespond(uint32_t inviteId, bool accept, uint64_t nowMs);
    bool CommandRemove(uint32_t presenceId, uint64_t nowMs);
    bool CommandSetNote(uint32_t presenceId, const std::string& note, uint64_t nowMs);
    bool CommandWhisper(uint32_t presenceId, const std::string& text, uint64_t nowMs);

    // Bridge handshake: Bridge::Install/Uninstall report takeover here and CoARealID.NativeBridgeActive() answers it,
    // so the addon's Compat/Chat guards and this translation unit share one flag without a bridge-header dependency.
    void SetNativeBridgeActive(bool active);
    bool NativeBridgeActive();
}

#endif
