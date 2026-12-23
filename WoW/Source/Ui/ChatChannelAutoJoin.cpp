#include "WoW/Source/Ui/ChatChannelAutoJoin.h"

#include <cstring>

namespace {
    char FoldAscii(char value) {
        return (value >= 'A' && value <= 'Z') ? static_cast<char>(value + ('a' - 'A')) : value;
    }

    bool AsciiEqualsIgnoreCase(const char* left, const char* right) {
        while (*left && *right) {
            if (FoldAscii(*left) != FoldAscii(*right)) {
                return false;
            }
            left++;
            right++;
        }
        return *left == *right;
    }
}

namespace ChatAutoJoin {
bool IsValidNotify(uint32_t zoneChannelID, const char* channelName) {
    if (!channelName || zoneChannelID > kMaxZoneChannelID) {
        return false;
    }
    size_t length = std::strlen(channelName);
    return length >= 1 && length <= static_cast<size_t>(kMaxChannelNameBytes);
}

uint32_t ZoneBit(uint32_t zoneChannelID) {
    if (zoneChannelID == 0 || zoneChannelID > kMaxZoneChannelID) {
        return 0;
    }
    return 1u << (zoneChannelID - 1);
}

int32_t FirstFreeSlot(const bool* occupied, int32_t count) {
    if (!occupied || count <= 0) {
        return -1;
    }
    if (count > kMaxChannels) {
        count = kMaxChannels;
    }
    for (int32_t i = 0; i < count; i++) {
        if (!occupied[i]) {
            return i;
        }
    }
    return -1;
}

int32_t FindWindowEntry(const char* const* names, const int32_t* ids, int32_t count, const char* entryName, int32_t entryId) {
    if (!names || count <= 0) {
        return -1;
    }
    for (int32_t i = 0; i < count; i++) {
        const char* name = names[i];
        if (!name) {
            continue;
        }
        if (entryName && AsciiEqualsIgnoreCase(name, entryName)) {
            return i;
        }
        if (entryId != 0 && ids && ids[i] == entryId) {
            return i;
        }
    }
    return -1;
}

const char* WindowEntryName(const char* shortcut, const char* notifiedName) {
    return (shortcut && *shortcut) ? shortcut : notifiedName;
}

uint32_t WindowZoneBits(const int32_t* ids, int32_t count, uint32_t joinedBits) {
    uint32_t bits = 0;
    if (!ids || count <= 0) {
        return 0;
    }
    for (int32_t i = 0; i < count; i++) {
        uint32_t id = static_cast<uint32_t>(ids[i]);
        bits |= ZoneBit(id);
    }
    return bits & joinedBits;
}
}
