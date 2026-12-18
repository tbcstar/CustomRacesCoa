#ifndef WOW_SOURCE_WOWSERVICES_HWIDTRAILER_H
#define WOW_SOURCE_WOWSERVICES_HWIDTRAILER_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

// Hardware ID trailer for AUTH_LOGON_CHALLENGE. The auth server reads every byte past the account name as this tail
// (AuthSession.cpp:509 evaluates it against HWID.Required), so the packet length field has to cover it.
namespace Hwid {
    enum Kind : uint8_t {
        KindSystemUuid = 1,  // SMBIOS type 1 UUID, else the Windows MachineGuid
        KindBaseboard = 2,   // SMBIOS type 2 "manufacturer|product|serial"
        KindSystemDisk = 3,  // physical disk behind the system volume, serial or volume id
        KindTpm = 4,         // platform crypto provider endorsement public key, only where one is exposed
        KindPrimaryMac = 5,  // MAC of the adapter holding the default route
        KindHostDisk = 6,    // Wine/VM host disk, not readable on native Windows
        KindHostMac = 7,     // Wine/VM host MAC, not readable on native Windows
    };

    constexpr size_t HashSize = 32;
    constexpr size_t ComponentSize = 1 + HashSize;
    constexpr size_t TrailerHeaderSize = 3;     // version, platform, count
    constexpr size_t TrailerFooterSize = 2 + 4; // payload length LE16, "CHW1"
    constexpr uint8_t TrailerVersion = 1;
    constexpr uint8_t PlatformWindows = 0;
    constexpr size_t MaxComponents = 8;
    constexpr size_t MaxTrailerSize = TrailerHeaderSize + MaxComponents * ComponentSize + TrailerFooterSize;

    struct Component {
        uint8_t kind = 0;
        std::array<uint8_t, HashSize> hash{};
    };

    // Reads what this machine exposes and hashes each identity; kinds that fail are dropped, nothing at all is empty.
    std::vector<Component> CollectComponents();

    // [ver][platform][count] + count * (kind + HMAC-SHA256(kHmacKey, kind || identity)) + [payloadLen LE16]"CHW1",
    // byte-identical to the server's EncodeTrailer (HwidTrailer.cpp:113-134). The HMAC is computed here, with the
    // key embedded in this client; the server then seals these digests again with its own HWID.Secret. Empty when no
    // component survives; unknown kinds, all-zero hashes and repeated kinds are dropped by both sides, and the count
    // stops at MaxComponents.
    std::vector<uint8_t> EncodeTrailer(std::vector<Component> const& components, uint8_t platform = PlatformWindows);

    // Trailer for this process: hardware does not change under a running client, and reconnect packs it again.
    std::vector<uint8_t> const& Trailer();

    void Sha256(void const* data, size_t length, uint8_t* digest);
}

#endif
