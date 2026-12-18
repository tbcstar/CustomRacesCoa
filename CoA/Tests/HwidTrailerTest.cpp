#include "CoA/Tests/TestMain.h"
#include "WoW/Source/WowServices/HwidTrailer.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {
    // Mirror of the auth server's Acore::Hwid::ParseTrailer (HwidTrailer.cpp:68-111) plus IsTrailerAccepted, so the
    // client's bytes are checked by the same rules the server applies to them.
    enum class Parse {
        NoTrailer,
        Ok,
        Malformed,
    };

    struct Decoded {
        uint8_t m_version = 0;
        uint8_t m_platform = 0;
        std::vector<Hwid::Component> m_components;
    };

    constexpr size_t kPayloadHeaderSize = 3;
    constexpr size_t kComponentSize = 33;
    constexpr size_t kFooterSize = 6;
    constexpr size_t kMaxComponents = 8;
    constexpr size_t kMaxTrailerSize = kPayloadHeaderSize + kMaxComponents * kComponentSize + kFooterSize;
    constexpr uint8_t kMagic[4] = { 'C', 'H', 'W', '1' };

    bool AllZero(std::array<uint8_t, Hwid::HashSize> const& hash) {
        return std::all_of(hash.begin(), hash.end(), [](uint8_t byte) { return byte == 0; });
    }

    Parse ParseTrailer(std::vector<uint8_t> const& tail, Decoded& out) {
        if (tail.empty()) {
            return Parse::NoTrailer;
        }

        if (tail.size() < kPayloadHeaderSize + kFooterSize || tail.size() > kMaxTrailerSize) {
            return Parse::Malformed;
        }

        size_t const magicPos = tail.size() - 4;

        for (size_t i = 0; i < 4; ++i) {
            if (tail[magicPos + i] != kMagic[i]) {
                return Parse::Malformed;
            }
        }

        size_t const lenPos = magicPos - 2;
        size_t const payloadLen = size_t(tail[lenPos]) | (size_t(tail[lenPos + 1]) << 8);

        if (payloadLen + kFooterSize != tail.size()) {
            return Parse::Malformed;
        }

        if (tail[0] != 1) {
            return Parse::Malformed;
        }

        size_t const count = tail[2];

        if (count > kMaxComponents || payloadLen != kPayloadHeaderSize + count * kComponentSize) {
            return Parse::Malformed;
        }

        Decoded parsed;
        parsed.m_version = tail[0];
        parsed.m_platform = tail[1];
        std::vector<uint8_t> seen;

        for (size_t i = 0, cursor = kPayloadHeaderSize; i < count; ++i, cursor += kComponentSize) {
            Hwid::Component component;
            component.kind = tail[cursor];
            std::copy(tail.begin() + cursor + 1, tail.begin() + cursor + kComponentSize, component.hash.begin());

            if (component.kind < 1 || component.kind > 7 || AllZero(component.hash) ||
                std::find(seen.begin(), seen.end(), component.kind) != seen.end()) {
                return Parse::Malformed;
            }

            seen.push_back(component.kind);
            parsed.m_components.push_back(component);
        }

        out = parsed;
        return Parse::Ok;
    }

    // IsTrailerAccepted with required=true: a trailer without components is only usable from a Wine platform.
    bool AcceptedWhenRequired(Parse result, Decoded const& decoded) {
        if (result != Parse::Ok) {
            return false;
        }

        if (!decoded.m_components.empty()) {
            return true;
        }

        return decoded.m_platform >= 1 && decoded.m_platform <= 3;
    }

    Hwid::Component Component(uint8_t kind, uint8_t seed) {
        Hwid::Component component;
        component.kind = kind;

        for (size_t i = 0; i < Hwid::HashSize; ++i) {
            component.hash[i] = uint8_t(seed + i);
        }

        return component;
    }

    std::vector<Hwid::Component> Sample() {
        return { Component(Hwid::KindSystemUuid, 0x01), Component(Hwid::KindBaseboard, 0x21),
                 Component(Hwid::KindSystemDisk, 0x41), Component(Hwid::KindPrimaryMac, 0x61) };
    }

    bool SameHash(Hwid::Component const& left, Hwid::Component const& right) {
        return left.kind == right.kind && left.hash == right.hash;
    }
}

// The server seals the hash it receives with HMAC-SHA256, so the raw 32 bytes have to be a real SHA-256; the client
// ships no SHA-256 of its own. Vectors are the FIPS 180-4 ones.
COA_TEST(HwidTrailer_Sha256Vectors) {
    struct Vector {
        char const* m_text;
        char const* m_digest;
    };

    static Vector const vectors[] = {
        { "", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855" },
        { "abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" },
        { "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq",
            "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1" },
        { "abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmnoijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu",
            "cf5b16a778af8380036ce59e7b0492370b249b11e8f07a51afac45037afee9d1" },
    };

    for (Vector const& vector : vectors) {
        uint8_t digest[Hwid::HashSize] = {};
        Hwid::Sha256(vector.m_text, strlen(vector.m_text), digest);
        char hex[Hwid::HashSize * 2 + 1] = {};

        for (size_t i = 0; i < Hwid::HashSize; ++i) {
            snprintf(hex + i * 2, 3, "%02x", digest[i]);
        }

        CHECK(std::string(hex) == vector.m_digest);
    }
}

COA_TEST(HwidTrailer_EncodeMatchesServerDecoder) {
    std::vector<uint8_t> const bytes = Hwid::EncodeTrailer(Sample());
    CHECK(bytes.size() == kPayloadHeaderSize + 4 * kComponentSize + kFooterSize);  // 141
    CHECK(bytes.size() == 141);
    CHECK(bytes[0] == 1);                        // version
    CHECK(bytes[1] == Hwid::PlatformWindows);    // platform
    CHECK(bytes[2] == 4);                        // count

    Decoded decoded;
    CHECK(ParseTrailer(bytes, decoded) == Parse::Ok);
    CHECK(AcceptedWhenRequired(ParseTrailer(bytes, decoded), decoded));
    CHECK(decoded.m_version == 1);
    CHECK(decoded.m_platform == 0);
    CHECK(decoded.m_components.size() == 4);

    std::vector<Hwid::Component> const sample = Sample();

    for (size_t i = 0; i < decoded.m_components.size() && i < sample.size(); ++i) {
        CHECK(SameHash(decoded.m_components[i], sample[i]));
    }

    // [payloadLen LE16]["CHW1"] sits at the end and counts only the payload.
    size_t const payload = bytes.size() - kFooterSize;
    CHECK(bytes[payload] == uint8_t(payload & 0xFF));
    CHECK(bytes[payload + 1] == uint8_t(payload >> 8));
    CHECK(memcmp(bytes.data() + payload + 2, "CHW1", 4) == 0);
}

// One component still has to be a valid trailer: the counts, not a fixed size, describe the packet.
COA_TEST(HwidTrailer_DegradesPerComponent) {
    for (size_t count = 0; count <= 7; ++count) {
        std::vector<Hwid::Component> components;
        uint8_t seeds[] = { 0x01, 0x21, 0x41, 0x61, 0x81, 0xA1, 0xC1 };

        for (size_t i = 0; i < count; ++i) {
            components.push_back(Component(uint8_t(Hwid::KindSystemUuid + i), seeds[i]));
        }

        std::vector<uint8_t> const bytes = Hwid::EncodeTrailer(components);
        Decoded decoded;

        if (!count) {
            CHECK(bytes.empty());
            CHECK(ParseTrailer(bytes, decoded) == Parse::NoTrailer);
            CHECK(!AcceptedWhenRequired(ParseTrailer(bytes, decoded), decoded));
            continue;
        }

        CHECK(bytes.size() == kPayloadHeaderSize + count * kComponentSize + kFooterSize);
        CHECK(ParseTrailer(bytes, decoded) == Parse::Ok);
        CHECK(decoded.m_components.size() == count);
    }
}

// The server calls the whole trailer malformed for an unknown kind, an all-zero hash or a repeated kind, which would
// refuse the login outright, so the encoder drops those instead.
COA_TEST(HwidTrailer_DropsUnusableComponents) {
    std::vector<Hwid::Component> components = Sample();
    components.push_back(Component(0, 0x91));                                        // below MinKind
    components.push_back(Component(9, 0xB1));                                        // above MaxKind
    components.push_back([] { Hwid::Component zero = Component(4, 0); zero.hash.fill(0); return zero; }());
    components.push_back(Component(Hwid::KindSystemUuid, 0xD1));                     // repeated kind

    std::vector<uint8_t> const bytes = Hwid::EncodeTrailer(components);
    Decoded decoded;
    CHECK(ParseTrailer(bytes, decoded) == Parse::Ok);
    CHECK(decoded.m_components.size() == 4);
    CHECK(decoded.m_components[0].kind == Hwid::KindSystemUuid);
    CHECK(decoded.m_components[0].hash[0] == 0x01);
}

COA_TEST(HwidTrailer_StopsAtMaxComponents) {
    std::vector<Hwid::Component> components;

    for (uint8_t kind = 1; kind <= 7; ++kind) {
        components.push_back(Component(kind, uint8_t(kind * 7)));
    }

    components.push_back(Component(1, 0x11));  // repeated, dropped
    std::vector<uint8_t> const bytes = Hwid::EncodeTrailer(components);

    // Seven kinds is the real ceiling (no repeats allowed), well under the protocol's 8-slot 273 bytes.
    CHECK(bytes.size() == 3 + 7 * 33 + 6);
    CHECK(bytes.size() == 240);
    CHECK(bytes.size() < Hwid::MaxTrailerSize);

    Decoded decoded;
    CHECK(ParseTrailer(bytes, decoded) == Parse::Ok);
    CHECK(decoded.m_components.size() == 7);
}

// AuthSession.cpp:509 reads the tail as size - 30 - I_len, so PackLogon's size field has to include the trailer.
COA_TEST(HwidTrailer_PacketSizeCoversTail) {
    size_t const fixedFields = 4 + 3 + 2 + 4 + 4 + 4 + 4 + 4 + 1;  // program, version, build, platform, os, locale,
                                                                   // timezone, ip, account length
    CHECK(fixedFields == 30);

    std::vector<uint8_t> const tail = Hwid::EncodeTrailer(Sample());
    std::string const account = "TESTACCOUNT";  // upper-cased by LogonNewSession before packing
    std::vector<uint8_t> packet;
    packet.push_back(0);  // cmd
    packet.push_back(8);  // error
    packet.push_back(0);  // size LE16, back-filled like msg.Set(start, ...)
    packet.push_back(0);

    for (size_t i = 0; i < fixedFields; ++i) {
        packet.push_back(uint8_t(i));
    }

    packet.insert(packet.end(), account.begin(), account.end());
    packet.insert(packet.end(), tail.begin(), tail.end());

    size_t const size = packet.size() - 4;  // everything after cmd, error and the size field
    packet[2] = uint8_t(size & 0xFF);
    packet[3] = uint8_t(size >> 8);
    CHECK(size == fixedFields + account.size() + tail.size());

    // The server's own arithmetic, then the decode it runs on exactly those bytes.
    size_t const iLen = account.size();
    int32_t const tailLength = int32_t(size) - int32_t(fixedFields) - int32_t(iLen);
    CHECK(size_t(tailLength) == tail.size());
    CHECK(size_t(tailLength) <= Hwid::MaxTrailerSize);

    std::vector<uint8_t> const received(packet.end() - tailLength, packet.end());
    Decoded decoded;
    CHECK(ParseTrailer(received, decoded) == Parse::Ok);
    CHECK(AcceptedWhenRequired(ParseTrailer(received, decoded), decoded));
    CHECK(std::memcmp(received.data(), tail.data(), tail.size()) == 0);
}

// Runs on whatever machine the tests are built on: nothing may crash, and whatever comes out must be a valid trailer.
COA_TEST(HwidTrailer_CollectsThisMachine) {
    std::vector<Hwid::Component> const components = Hwid::CollectComponents();
    CHECK(components.size() <= Hwid::MaxComponents);

    std::vector<uint8_t> const bytes = Hwid::EncodeTrailer(components);
    CHECK(bytes.size() <= Hwid::MaxTrailerSize);

    Decoded decoded;

    if (bytes.empty()) {
        CHECK(ParseTrailer(bytes, decoded) == Parse::NoTrailer);
    } else {
        CHECK(ParseTrailer(bytes, decoded) == Parse::Ok);
        CHECK(decoded.m_components.size() == components.size());
        CHECK(AcceptedWhenRequired(ParseTrailer(bytes, decoded), decoded));
    }

    // Collected once per process and reused on reconnect.
    CHECK(Hwid::Trailer() == bytes);
}
