#ifndef WOW_SOURCE_UI_CHATAUTOJOIN_H
#define WOW_SOURCE_UI_CHATAUTOJOIN_H

#include <cstdint>

namespace ChatAutoJoin {
constexpr int32_t kMaxChannels = 10;
constexpr uint32_t kMaxZoneChannelID = 32;
constexpr int32_t kMaxChannelNameBytes = 127;

bool IsValidNotify(uint32_t zoneChannelID, const char* channelName);
uint32_t ZoneBit(uint32_t zoneChannelID);
int32_t FirstFreeSlot(const bool* occupied, int32_t count);
int32_t FindWindowEntry(const char* const* names, const int32_t* ids, int32_t count, const char* entryName, int32_t entryId);
const char* WindowEntryName(const char* shortcut, const char* notifiedName);
uint32_t WindowZoneBits(const int32_t* ids, int32_t count, uint32_t joinedBits);
}

#endif
