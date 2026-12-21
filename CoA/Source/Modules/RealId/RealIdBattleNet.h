#ifndef COA_SOURCE_MODULES_REALID_REALIDBATTLENET_H
#define COA_SOURCE_MODULES_REALID_REALIDBATTLENET_H

#include <cstdint>
#include <string>

// The 21 stock BN* globals, re-registered on top of the client's own after LoadScriptFunctions has run.
// Install captures the stock bodies first, so Uninstall puts today's behaviour back without touching the registry.
namespace CoA::RealId::Bridge {
    void Install();
    void Uninstall();
    bool Active();
    // The replaced global names in registration order; the source-level contract test diffs this list.
    const char* const* Names();
    uint32_t NameCount();
    // Called by the whisper packet handler: renders what the stock BN whisper path would have rendered.
    void OnWhisper(uint32_t presenceId, uint8_t direction, const std::string& text);
}

#endif