#include "CoA/Tests/TestMain.h"
#include "WoW/Source/Ui/ChatChannelAutoJoin.h"

#include <cstring>
#include <string>

COA_TEST(ChatAutoJoin_ValidNotify) {
    CHECK(!ChatAutoJoin::IsValidNotify(0, nullptr));
    CHECK(!ChatAutoJoin::IsValidNotify(0, ""));
    CHECK(ChatAutoJoin::IsValidNotify(0, "World"));
    CHECK(ChatAutoJoin::IsValidNotify(32, "World"));
    CHECK(!ChatAutoJoin::IsValidNotify(33, "World"));

    std::string name127(127, 'a');
    std::string name128(128, 'a');
    CHECK(ChatAutoJoin::IsValidNotify(1, name127.c_str()));
    CHECK(!ChatAutoJoin::IsValidNotify(1, name128.c_str()));
}

COA_TEST(ChatAutoJoin_ZoneBit) {
    CHECK(ChatAutoJoin::ZoneBit(0) == 0u);
    CHECK(ChatAutoJoin::ZoneBit(1) == 1u);
    CHECK(ChatAutoJoin::ZoneBit(32) == 0x80000000u);
    CHECK(ChatAutoJoin::ZoneBit(33) == 0u);
}

COA_TEST(ChatAutoJoin_FirstFreeSlot) {
    const bool allFree[10] = {};
    CHECK(ChatAutoJoin::FirstFreeSlot(allFree, 10) == 0);

    const bool twoTaken[4] = { true, true, false, true };
    CHECK(ChatAutoJoin::FirstFreeSlot(twoTaken, 3) == 2);

    const bool allTaken[10] = { true, true, true, true, true, true, true, true, true, true };
    CHECK(ChatAutoJoin::FirstFreeSlot(allTaken, 10) == -1);
    CHECK(ChatAutoJoin::FirstFreeSlot(allTaken, 0) == -1);

    const bool eleven[12] = { true, true, true, true, true, true, true, true, true, true, false, false };
    CHECK(ChatAutoJoin::FirstFreeSlot(eleven, 12) == -1);
}

COA_TEST(ChatAutoJoin_WindowEntry) {
    CHECK(ChatAutoJoin::FindWindowEntry(nullptr, nullptr, 0, "1", 1) == -1);

    const char* namesOne[] = { "World" };
    const int32_t idsOne[] = { 1 };
    CHECK(ChatAutoJoin::FindWindowEntry(namesOne, idsOne, 1, "world", 1) == 0);
    CHECK(ChatAutoJoin::FindWindowEntry(namesOne, idsOne, 1, "WORLD", 1) == 0);
    CHECK(ChatAutoJoin::FindWindowEntry(namesOne, idsOne, 1, "Newcomers", 1) == 0);
    CHECK(ChatAutoJoin::FindWindowEntry(namesOne, idsOne, 1, "Newcomers", 2) == -1);

    const char* namesTwo[] = { "World", "1" };
    const int32_t idsTwo[] = { 1, 2 };
    const int32_t first = ChatAutoJoin::FindWindowEntry(namesTwo, idsTwo, 2, "1", 1);
    CHECK(first >= 0);
    CHECK(ChatAutoJoin::FindWindowEntry(namesTwo, idsTwo, 2, "1", 1) == first);
    CHECK(ChatAutoJoin::FindWindowEntry(namesTwo, idsTwo, 2, "Newcomers", 2) == 1);

    const char* namesWithHole[] = { nullptr, "1" };
    const int32_t idsWithHole[] = { 0, 1 };
    CHECK(ChatAutoJoin::FindWindowEntry(namesWithHole, idsWithHole, 2, "1", 1) == 1);
}

COA_TEST(ChatAutoJoin_WindowEntryName) {
    CHECK(std::strcmp(ChatAutoJoin::WindowEntryName("1", "World"), "1") == 0);
    CHECK(std::strcmp(ChatAutoJoin::WindowEntryName(nullptr, "World"), "World") == 0);
    CHECK(std::strcmp(ChatAutoJoin::WindowEntryName("", "World"), "World") == 0);
}

COA_TEST(ChatAutoJoin_WindowZoneBits) {
    const int32_t ids[] = { 1, 2 };
    const uint32_t joined = ChatAutoJoin::ZoneBit(1) | ChatAutoJoin::ZoneBit(2) | ChatAutoJoin::ZoneBit(5);
    CHECK(ChatAutoJoin::WindowZoneBits(ids, 2, joined) == (ChatAutoJoin::ZoneBit(1) | ChatAutoJoin::ZoneBit(2)));

    const int32_t invalid[] = { 0, 33 };
    CHECK(ChatAutoJoin::WindowZoneBits(invalid, 2, 0xFFFFFFFFu) == 0u);
    CHECK(ChatAutoJoin::WindowZoneBits(ids, 2, ChatAutoJoin::ZoneBit(5)) == 0u);
}

COA_TEST(ChatAutoJoin_CacheSample) {
    const char* names[] = { "3", "1", "2", nullptr, nullptr };
    int32_t ids[] = { 3, 1, 2, 0, 0 };
    int32_t count = 1;
    const uint32_t joinedBits = 50331663u | 33554447u;

    CHECK(ChatAutoJoin::FindWindowEntry(names, ids, count, "1", 1) == -1);
    names[count] = "1";
    ids[count] = 1;
    count++;
    CHECK(ChatAutoJoin::FindWindowEntry(names, ids, count, "2", 2) == -1);
    names[count] = "2";
    ids[count] = 2;
    count++;

    const uint32_t windowBits = ChatAutoJoin::WindowZoneBits(ids, count, joinedBits);
    CHECK((windowBits & ChatAutoJoin::ZoneBit(1)) != 0u);
    CHECK((windowBits & ChatAutoJoin::ZoneBit(2)) != 0u);

    CHECK(ChatAutoJoin::FindWindowEntry(names, ids, count, "1", 1) >= 0);
    CHECK(ChatAutoJoin::FindWindowEntry(names, ids, count, "2", 2) >= 0);
    CHECK(count == 3);
}

COA_TEST(ChatAutoJoin_NoNotifyNoJoin) {
    const char* names[] = { "3" };
    int32_t ids[] = { 3 };
    uint32_t joinedBits = 0;

    CHECK(ChatAutoJoin::FindWindowEntry(names, ids, 1, "1", 1) == -1);
    CHECK(ChatAutoJoin::WindowZoneBits(ids, 1, joinedBits) == 0u);
    CHECK(ChatAutoJoin::ZoneBit(1) == 1u);
    CHECK(joinedBits == 0u);
    CHECK(ids[0] == 3);
    CHECK(std::strcmp(names[0], "3") == 0);
}
