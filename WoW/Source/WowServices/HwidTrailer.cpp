#include "HwidTrailer.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <windows.h>
#include <winioctl.h>  // the disk extents and storage descriptor; windows.h drops it under WIN32_LEAN_AND_MEAN
#include <iphlpapi.h>
// The 32-bit client (Extensions.dll) ships these digests; a 64-bit client only matches its bans when it reproduces the
// same bytes, so every identity string and the HMAC below are byte-for-byte copies of that binary.
namespace {
    // ---- SHA-256 (the HMAC below builds on it; the server only ever sees the final 32 bytes per component) ----

    constexpr uint32_t K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
    };

    // Extensions.dll keeps this key in .rdata; without it the digests never line up with the bans already in the DB.
    constexpr uint8_t kHmacKey[32] = {
        0x27, 0x90, 0x39, 0x05, 0xD8, 0x5A, 0x4D, 0x78, 0xF5, 0x0C, 0x76, 0x13, 0x6F, 0x6F, 0x05, 0x3B,
        0x4D, 0xF0, 0x6F, 0x9A, 0xAF, 0xBF, 0x5F, 0xBC, 0xB1, 0xB5, 0x65, 0x32, 0x16, 0x88, 0xC5, 0xD7,
    };

    inline uint32_t Rotr(uint32_t value, int bits) { return (value >> bits) | (value << (32 - bits)); }

    void Sha256Block(uint32_t* state, uint8_t const* block) {
        uint32_t w[64];

        for (int i = 0; i < 16; ++i) {
            w[i] = (uint32_t(block[i * 4]) << 24) | (uint32_t(block[i * 4 + 1]) << 16) |
                   (uint32_t(block[i * 4 + 2]) << 8) | uint32_t(block[i * 4 + 3]);
        }

        for (int i = 16; i < 64; ++i) {
            uint32_t s0 = Rotr(w[i - 15], 7) ^ Rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            uint32_t s1 = Rotr(w[i - 2], 17) ^ Rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
        uint32_t e = state[4], f = state[5], g = state[6], h = state[7];

        for (int i = 0; i < 64; ++i) {
            uint32_t t1 = h + (Rotr(e, 6) ^ Rotr(e, 11) ^ Rotr(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
            uint32_t t2 = (Rotr(a, 2) ^ Rotr(a, 13) ^ Rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            h = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }

        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
        state[4] += e;
        state[5] += f;
        state[6] += g;
        state[7] += h;
    }

    // ---- identity text helpers ----

    std::string Trim(std::string text) {
        size_t const first = text.find_first_not_of(" \t\r\n");

        if (first == std::string::npos) {
            return {};
        }

        size_t const last = text.find_last_not_of(" \t\r\n");
        return text.substr(first, last - first + 1);
    }

    std::string Upper(std::string text) {
        for (char& character : text) {
            if (character >= 'a' && character <= 'z') {
                character = char(character - 'a' + 'A');
            }
        }

        return text;
    }

    // Firmware fills these in when it has nothing to say; hashing them would fingerprint a whole board model.
    bool IsPlaceholder(std::string const& value) {
        static char const* const kUnusable[] = {
            "TO BE FILLED BY O.E.M.", "TO BE FILLED BY OEM", "DEFAULT STRING", "SYSTEM SERIAL NUMBER",
            "CHASSIS SERIAL NUMBER", "BASE BOARD SERIAL NUMBER", "NOT SPECIFIED", "NOT APPLICABLE",
            "NONE", "N/A", "OEM", "UNKNOWN", "0", "123456789",
        };

        std::string const upper = Upper(value);

        for (char const* unusable : kUnusable) {
            if (upper == unusable) {
                return true;
            }
        }

        return false;
    }

    size_t BoundedLength(char const* text, size_t available) {
        size_t length = 0;

        while (length < available && text[length]) {
            ++length;
        }

        return length;
    }

    std::string Narrow(wchar_t const* text) {
        if (!text) {
            return {};
        }

        int const size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);

        if (size <= 1) {
            return {};
        }

        std::string out(size_t(size), '\0');

        if (!WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), size, nullptr, nullptr)) {
            return {};
        }

        out.resize(size_t(size - 1));
        return out;
    }

    std::string HexUpper(uint8_t const* bytes, size_t length) {
        static char const kDigits[] = "0123456789ABCDEF";
        std::string text;
        text.reserve(length * 2);

        for (size_t i = 0; i < length; ++i) {
            text.push_back(kDigits[bytes[i] >> 4]);
            text.push_back(kDigits[bytes[i] & 0x0F]);
        }

        return text;
    }

    // Kind byte plus the identity, keyed: Extensions.dll hashes `kind || ascii identity` with the shared key.
    void HmacIdentity(uint8_t kind, std::string const& identity, uint8_t* digest) {
        uint8_t message[512];
        size_t const length = std::min(identity.size(), sizeof(message) - 1);

        message[0] = kind;
        memcpy(message + 1, identity.data(), length);

        uint8_t inner[64] = {};
        uint8_t outer[64] = {};

        for (size_t i = 0; i < 64; ++i) {
            uint8_t const byte = i < sizeof(kHmacKey) ? kHmacKey[i] : 0;
            inner[i] = uint8_t(byte ^ 0x36);
            outer[i] = uint8_t(byte ^ 0x5C);
        }

        uint8_t pool[64 + 512];
        memcpy(pool, inner, 64);
        memcpy(pool + 64, message, length + 1);
        uint8_t first[32];
        Hwid::Sha256(pool, 64 + length + 1, first);

        memcpy(pool, outer, 64);
        memcpy(pool + 64, first, 32);
        Hwid::Sha256(pool, 96, digest);
    }
}

void Hwid::Sha256(void const* data, size_t length, uint8_t* digest) {
    uint32_t state[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                          0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    uint8_t const* bytes = static_cast<uint8_t const*>(data);
    size_t offset = 0;

    for (; offset + 64 <= length; offset += 64) {
        Sha256Block(state, bytes + offset);
    }

    uint8_t tail[128] = {};
    size_t const remaining = length - offset;

    if (remaining) {
        memcpy(tail, bytes + offset, remaining);
    }

    tail[remaining] = 0x80;
    size_t const padded = remaining + 1 + 8 <= 64 ? 64 : 128;
    uint64_t const bits = uint64_t(length) * 8;

    for (int i = 0; i < 8; ++i) {
        tail[padded - 1 - i] = uint8_t(bits >> (i * 8));
    }

    Sha256Block(state, tail);

    if (padded == 128) {
        Sha256Block(state, tail + 64);
    }

    for (int i = 0; i < 8; ++i) {
        digest[i * 4] = uint8_t(state[i] >> 24);
        digest[i * 4 + 1] = uint8_t(state[i] >> 16);
        digest[i * 4 + 2] = uint8_t(state[i] >> 8);
        digest[i * 4 + 3] = uint8_t(state[i]);
    }
}

namespace {
    // ---- SMBIOS (type 1 UUID, type 2 board) ----

    std::vector<uint8_t> const& SmbiosTable() {
        static std::vector<uint8_t> const table = [] {
            std::vector<uint8_t> bytes;
            DWORD const size = GetSystemFirmwareTable('RSMB', 0, nullptr, 0);

            if (size < 0x0A) {
                return bytes;
            }

            bytes.resize(size);
            DWORD const read = GetSystemFirmwareTable('RSMB', 0, bytes.data(), size);

            if (read < 0x0A || read > size) {
                bytes.clear();
                return bytes;
            }

            bytes.resize(read);
            return bytes;
        }();

        return table;
    }

    struct SmbiosStructure {
        uint8_t const* m_data = nullptr;
        size_t m_length = 0;
        size_t m_offset = 0;
    };

    bool FindSmbios(uint8_t type, SmbiosStructure& out) {
        std::vector<uint8_t> const& table = SmbiosTable();

        if (table.size() < 0x0A) {
            return false;
        }

        size_t pos = 0x08;  // RawSMBIOSData header: calling method, version, revision, length

        while (pos + 4 <= table.size()) {
            uint8_t const structureType = table[pos];
            size_t const length = table[pos + 1];

            if (length < 4 || pos + length > table.size()) {
                return false;
            }

            size_t next = pos + length;

            if (next + 1 < table.size() && table[next] == 0 && table[next + 1] == 0) {
                next += 2;
            } else {
                while (next + 1 < table.size() && !(table[next] == 0 && table[next + 1] == 0)) {
                    ++next;
                }

                next = next + 1 < table.size() ? next + 2 : table.size();
            }

            if (structureType == type) {
                out.m_data = table.data() + pos;
                out.m_length = length;
                out.m_offset = pos;
                return true;
            }

            if (structureType == 127) {
                return false;
            }

            pos = next;
        }

        return false;
    }

    std::string SmbiosText(SmbiosStructure const& structure, size_t fieldOffset) {
        if (fieldOffset >= structure.m_length) {
            return {};
        }

        uint8_t const index = structure.m_data[fieldOffset];

        if (!index) {
            return {};
        }

        std::vector<uint8_t> const& table = SmbiosTable();
        size_t pos = structure.m_offset + structure.m_length;

        for (size_t current = 1; pos < table.size(); ++current) {
            char const* text = reinterpret_cast<char const*>(table.data() + pos);
            size_t const length = BoundedLength(text, table.size() - pos);

            if (!length) {
                return {};  // end of the string set, so the index does not exist
            }

            if (current == index) {
                return Trim(std::string(text, length));
            }

            pos += length + 1;
        }

        return {};
    }

    bool SystemUuidIdentity(std::string& identity) {
        SmbiosStructure system;

        if (FindSmbios(1, system) && system.m_length >= 0x18) {
            uint8_t const* uuid = system.m_data + 0x08;
            bool zeros = true;
            bool ones = true;

            for (int i = 0; i < 16; ++i) {
                zeros = zeros && uuid[i] == 0x00;
                ones = ones && uuid[i] == 0xFF;
            }

            // 32-bit Extensions.dll renders the four RFC-4122 fields little-endian (WMI's GUID text) and drops the
            // dashes, so the byte order below is the machine's, not the raw SMBIOS one.
            if (!zeros && !ones) {
                char text[33];
                snprintf(text, sizeof(text), "%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X",
                    uuid[3], uuid[2], uuid[1], uuid[0], uuid[5], uuid[4], uuid[7], uuid[6],
                    uuid[8], uuid[9], uuid[10], uuid[11], uuid[12], uuid[13], uuid[14], uuid[15]);
                identity = text;
                return true;
            }
        }

        // Windows install id, stable until Windows is reinstalled, when the firmware carries no UUID.
        HKEY key = nullptr;

        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", 0,
                KEY_READ | KEY_WOW64_64KEY, &key) != ERROR_SUCCESS) {
            return false;
        }

        wchar_t value[64] = {};
        DWORD size = sizeof(value) - sizeof(wchar_t);
        DWORD type = 0;
        LONG const status = RegQueryValueExW(key, L"MachineGuid", nullptr, &type,
            reinterpret_cast<LPBYTE>(value), &size);
        RegCloseKey(key);

        if (status != ERROR_SUCCESS || type != REG_SZ) {
            return false;
        }

        identity = Upper(Trim(Narrow(value)));
        return !identity.empty();
    }

    bool BaseboardIdentity(std::string& identity) {
        SmbiosStructure board;

        if (!FindSmbios(2, board) || board.m_length < 0x08) {
            return false;
        }

        identity = SmbiosText(board, 0x07);

        // Without a serial the board model alone would match every machine of that model.
        if (identity.empty() || IsPlaceholder(identity)) {
            identity.clear();
            return false;
        }

        return true;
    }

    // ---- system disk ----

    // Serial the storage descriptor reports for the disk behind a handle; the 32-bit client reads it off the volume.
    bool DiskSerial(HANDLE device, std::string& serial) {
        STORAGE_PROPERTY_QUERY query = {};
        query.PropertyId = StorageDeviceProperty;
        query.QueryType = PropertyStandardQuery;
        std::vector<uint8_t> descriptor(1024, 0);
        DWORD bytes = 0;

        if (!DeviceIoControl(device, IOCTL_STORAGE_QUERY_PROPERTY, &query, sizeof(query), descriptor.data(),
                DWORD(descriptor.size()), &bytes, nullptr)) {
            return false;
        }

        STORAGE_DEVICE_DESCRIPTOR const* device_ = reinterpret_cast<STORAGE_DEVICE_DESCRIPTOR const*>(descriptor.data());

        if (!device_->SerialNumberOffset || device_->SerialNumberOffset >= descriptor.size()) {
            return false;
        }

        serial = Trim(reinterpret_cast<char const*>(descriptor.data() + device_->SerialNumberOffset));
        return !serial.empty() && !IsPlaceholder(serial);
    }

    bool SystemDiskIdentity(std::string& identity) {
        // The volume answers with the descriptor of the disk under it, which needs no PhysicalDrive handle.
        HANDLE const volume = CreateFileW(L"\\\\.\\C:", 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
            OPEN_EXISTING, 0, nullptr);

        if (volume != INVALID_HANDLE_VALUE) {
            std::string serial;

            if (DiskSerial(volume, serial)) {
                CloseHandle(volume);
                identity = serial;
                return true;
            }

            CloseHandle(volume);
        }

        DWORD diskNumber = 0;
        bool haveDisk = false;
        HANDLE const extents = CreateFileW(L"\\\\.\\C:", 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
            OPEN_EXISTING, 0, nullptr);

        if (extents != INVALID_HANDLE_VALUE) {
            // The extent array runs past the struct when a volume spans several disks; one page covers that.
            union {
                VOLUME_DISK_EXTENTS m_extents;
                uint8_t m_bytes[4096];
            } buffer = {};
            DWORD returned = 0;

            if (DeviceIoControl(extents, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, nullptr, 0,
                    &buffer.m_extents, sizeof(buffer), &returned, nullptr) &&
                buffer.m_extents.NumberOfDiskExtents > 0) {
                diskNumber = buffer.m_extents.Extents[0].DiskNumber;
                haveDisk = true;
            }

            CloseHandle(extents);
        }

        if (haveDisk) {
            wchar_t path[64];
            swprintf_s(path, _countof(path), L"\\\\.\\PhysicalDrive%lu", diskNumber);
            HANDLE const disk = CreateFileW(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                OPEN_EXISTING, 0, nullptr);

            if (disk != INVALID_HANDLE_VALUE) {
                std::string serial;

                if (DiskSerial(disk, serial)) {
                    CloseHandle(disk);
                    identity = serial;
                    return true;
                }

                CloseHandle(disk);
            }
        }

        // Volume id: survives reboots, needs no rights, and it is the only value left on locked-down machines.
        DWORD serial = 0;

        if (GetVolumeInformationW(L"C:\\", nullptr, 0, &serial, nullptr, nullptr, nullptr, 0) && serial) {
            char text[16];
            snprintf(text, sizeof(text), "VOL%08X", serial);
            identity = text;
            return true;
        }

        return false;
    }

    // ---- network adapter ----

    // netioapi.h hides MIB_IF_ROW2 from this project's SDK target, so the row prefix the 32-bit client reads
    // (InterfaceAndOperStatusFlags at +1152) is mirrored here and GetIfEntry2 is resolved at run time.
    struct IfEntryRow {
        uint64_t m_luid;
        uint32_t m_index;
        uint8_t m_guid[16];
        wchar_t m_alias[257];
        wchar_t m_description[257];
        uint32_t m_physicalAddressLength;
        uint8_t m_physicalAddress[32];
        uint8_t m_permanentPhysicalAddress[32];
        uint32_t m_mtu;
        uint32_t m_type;
        uint32_t m_tunnelType;
        uint32_t m_mediaType;
        uint32_t m_physicalMediumType;
        uint32_t m_accessType;
        uint32_t m_directionType;
        uint8_t m_flags; // bit0 HardwareInterface, bit1 FilterInterface, bit2 ConnectorPresent
    };

    bool IsPhysicalAdapter(IP_ADAPTER_ADDRESSES const* adapter) {
        using GetIfEntry2Fn = uint32_t(WINAPI*)(void*);
        static GetIfEntry2Fn const getIfEntry2 = []() {
            HMODULE const module = LoadLibraryW(L"iphlpapi.dll");
            return module ? reinterpret_cast<GetIfEntry2Fn>(GetProcAddress(module, "GetIfEntry2")) : nullptr;
        }();

        if (!getIfEntry2) {
            return false;
        }

        struct {
            IfEntryRow m_row;
            uint8_t m_tail[1024];
        } buffer = {};
        buffer.m_row.m_index = adapter->IfIndex;

        if (getIfEntry2(&buffer.m_row) != 0) {
            return false;
        }

        return (buffer.m_row.m_flags & 0x01) && (buffer.m_row.m_flags & 0x04);
    }

    bool PrimaryMacIdentity(std::string& identity) {
        ULONG const flags = GAA_FLAG_SKIP_UNICAST | GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
                            GAA_FLAG_SKIP_DNS_SERVER;
        ULONG size = 0;

        if (GetAdaptersAddresses(AF_UNSPEC, flags, nullptr, nullptr, &size) != ERROR_BUFFER_OVERFLOW || !size) {
            return false;
        }

        std::vector<uint8_t> storage(size, 0);
        IP_ADAPTER_ADDRESSES* adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(storage.data());

        if (GetAdaptersAddresses(AF_UNSPEC, flags, nullptr, adapters, &size) != NO_ERROR) {
            return false;
        }

        std::string fallback;

        for (IP_ADAPTER_ADDRESSES* adapter = adapters; adapter; adapter = adapter->Next) {
            if (!adapter->PhysicalAddressLength) {
                continue;
            }

            std::string mac;

            for (ULONG i = 0; i < adapter->PhysicalAddressLength; ++i) {
                char hex[3];
                snprintf(hex, sizeof(hex), "%02X", adapter->PhysicalAddress[i]);
                mac += hex;
            }

            // Extensions.dll wants a soldered NIC with a real socket: the TAP driver and Bluetooth are virtual, and a
            // Wi-Fi card that is down still shows up as "operational up", so the interface flags are the only filter.
            if (IsPhysicalAdapter(adapter)) {
                identity = mac;
                return true;
            }

            if (fallback.empty() && adapter->IfType != IF_TYPE_SOFTWARE_LOOPBACK &&
                adapter->OperStatus == IfOperStatusUp) {
                fallback = mac;
            }
        }

        if (fallback.empty()) {
            return false;
        }

        identity = fallback;
        return true;
    }

    // ---- TPM (the platform crypto provider's endorsement public key) ----

    using NcryptOpenStorageProviderFn = uint32_t(WINAPI*)(uintptr_t*, wchar_t const*, uint32_t);
    using NcryptGetPropertyFn = uint32_t(WINAPI*)(uintptr_t, wchar_t const*, uint8_t*, uint32_t, uint32_t*, uint32_t);
    using NcryptFreeObjectFn = uint32_t(WINAPI*)(uintptr_t);

    struct NcryptApi {
        NcryptOpenStorageProviderFn m_open = nullptr;
        NcryptGetPropertyFn m_get = nullptr;
        NcryptFreeObjectFn m_free = nullptr;
    };

    // Loaded on demand: a machine without the platform provider must still send the other four kinds.
    NcryptApi const& Ncrypt() {
        static NcryptApi const api = [] {
            NcryptApi loaded;
            HMODULE const module = LoadLibraryW(L"ncrypt.dll");

            if (!module) {
                return loaded;
            }

            loaded.m_open = reinterpret_cast<NcryptOpenStorageProviderFn>(GetProcAddress(module, "NCryptOpenStorageProvider"));
            loaded.m_get = reinterpret_cast<NcryptGetPropertyFn>(GetProcAddress(module, "NCryptGetProperty"));
            loaded.m_free = reinterpret_cast<NcryptFreeObjectFn>(GetProcAddress(module, "NCryptFreeObject"));

            if (!loaded.m_open || !loaded.m_get || !loaded.m_free) {
                FreeLibrary(module);
                return NcryptApi{};
            }

            return loaded;
        }();

        return api;
    }

    bool TpmIdentity(std::string& identity) {
        NcryptApi const& api = Ncrypt();

        if (!api.m_open) {
            return false;
        }

        uintptr_t provider = 0;

        if (api.m_open(&provider, L"Microsoft Platform Crypto Provider", 0) != 0 || !provider) {
            return false;
        }

        bool ok = false;
        uint32_t size = 0;

        if (api.m_get(provider, L"PCP_EKPUB", nullptr, 0, &size, 0) == 0 && size > 32 && size <= 4096) {
            std::vector<uint8_t> blob(size, 0);
            uint32_t written = 0;

            if (api.m_get(provider, L"PCP_EKPUB", blob.data(), size, &written, 0) == 0 && written >= 32) {
                uint8_t digest[Hwid::HashSize];
                Hwid::Sha256(blob.data(), written, digest);
                identity = HexUpper(digest, Hwid::HashSize);
                ok = true;
            }
        }

        api.m_free(provider);
        return ok;
    }

    void AddIdentity(std::vector<Hwid::Component>& components, uint8_t kind, std::string const& identity) {
        if (identity.empty()) {
            return;
        }

        Hwid::Component component;
        component.kind = kind;
        HmacIdentity(kind, identity, component.hash.data());
        components.push_back(component);
    }
}

std::vector<Hwid::Component> Hwid::CollectComponents() {
    std::vector<Component> components;
    std::string identity;

    if (SystemUuidIdentity(identity)) {
        AddIdentity(components, KindSystemUuid, identity);
    }

    identity.clear();

    if (BaseboardIdentity(identity)) {
        AddIdentity(components, KindBaseboard, identity);
    }

    identity.clear();

    if (SystemDiskIdentity(identity)) {
        AddIdentity(components, KindSystemDisk, identity);
    }

    identity.clear();

    if (TpmIdentity(identity)) {
        AddIdentity(components, KindTpm, identity);
    }

    identity.clear();

    if (PrimaryMacIdentity(identity)) {
        AddIdentity(components, KindPrimaryMac, identity);
    }

    // KindHostDisk/KindHostMac describe the Wine or VM host, which a native Windows client cannot read.
    return components;
}

std::vector<uint8_t> Hwid::EncodeTrailer(std::vector<Component> const& components, uint8_t platform) {
    std::vector<Component> kept;

    for (Component const& component : components) {
        bool const known = component.kind >= KindSystemUuid && component.kind <= KindHostMac;
        bool const zero = std::all_of(component.hash.begin(), component.hash.end(),
            [](uint8_t byte) { return byte == 0; });
        bool const repeated = std::any_of(kept.begin(), kept.end(),
            [&component](Component const& other) { return other.kind == component.kind; });

        // The server rejects the whole trailer for any of these, so drop the component instead.
        if (!known || zero || repeated) {
            continue;
        }

        if (kept.size() == MaxComponents) {
            break;
        }

        kept.push_back(component);
    }

    if (kept.empty()) {
        return {};  // nothing to send: keep the challenge exactly as it was before HWID
    }

    uint16_t const payloadLength = uint16_t(TrailerHeaderSize + kept.size() * ComponentSize);
    std::vector<uint8_t> bytes;
    bytes.reserve(size_t(payloadLength) + TrailerFooterSize);
    bytes.push_back(TrailerVersion);
    bytes.push_back(platform);
    bytes.push_back(uint8_t(kept.size()));

    for (Component const& component : kept) {
        bytes.push_back(component.kind);
        bytes.insert(bytes.end(), component.hash.begin(), component.hash.end());
    }

    bytes.push_back(uint8_t(payloadLength & 0xFF));
    bytes.push_back(uint8_t(payloadLength >> 8));
    bytes.push_back('C');
    bytes.push_back('H');
    bytes.push_back('W');
    bytes.push_back('1');
    return bytes;
}

std::vector<uint8_t> const& Hwid::Trailer() {
    static std::vector<uint8_t> const trailer = EncodeTrailer(CollectComponents());
    return trailer;
}
