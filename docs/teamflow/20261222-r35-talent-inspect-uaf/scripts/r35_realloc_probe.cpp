// r35 probe: drives the container copy-then-destroy fallback with a tab that
// transfers m_tiers ownership, so "3 tabs -> 4 tabs" proves no double delete,
// identical payloads and a zeroed source. ProbeTab mirrors TalentInfo.cpp:766-779
// (check-r35-contract.mjs pins the real functions textually). With --legacy the
// same run uses a memberwise copy and must reproduce the double free: exit 0
// there means the probe is sensitive to the pre-r35 defect.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "Engine/Source/Storm/H/stpl.h"

enum { MODE_INPLACE = 0, MODE_FALLBACK = 1 };

struct BlockHdr { size_t cap; };

// Live-block set: an address may legitimately come back after a free, so only
// a free of a still-live block is a double free.
static void* g_blocks[4096];
static int g_blockCount = 0;
static int g_blockAllocs = 0;
static int g_blockDoubleFree = 0;

static void* g_tierFreed[4096];
static int g_tierFreeCount = 0;
static int g_tierDoubleFree = 0;
static int g_live = 0;

static int g_fail = 0;
static int g_mode = MODE_INPLACE;

struct Tier { int m_tierId; int m_value; };

// Tier allocations still go through the real CRT heap; counting deletes here is
// what makes a second delete of the same tier visible instead of a crash.
void* operator new(size_t bytes) {
    void* ptr = std::malloc(bytes ? bytes : 1);
    if (!ptr) std::abort();
    ++g_live;
    return ptr;
}

void operator delete(void* ptr) noexcept {
    if (!ptr) return;
    for (int i = 0; i < g_tierFreeCount; i++) {
        if (g_tierFreed[i] == ptr) {
            ++g_tierDoubleFree;
            return;
        }
    }
    if (g_tierFreeCount < 4096) g_tierFreed[g_tierFreeCount++] = ptr;
    --g_live;
    std::free(ptr);
}

void operator delete(void* ptr, size_t) noexcept { operator delete(ptr); }
void* operator new[](size_t bytes) { return operator new(bytes); }
void operator delete[](void* ptr) noexcept { operator delete(ptr); }
void operator delete[](void* ptr, size_t) noexcept { operator delete(ptr); }

// Container blocks: a fixed-capacity header lets the stub SMemReAlloc emulate
// _expand (return the same block when it fits) or force the fallback (nullptr).
void* STORMAPI SMemAlloc(size_t bytes, const char*, int32_t, uint32_t) {
    size_t size = (bytes + 7) & ~static_cast<size_t>(7);
    if (!size) size = 8;
    size_t cap = size + 4096;
    BlockHdr* hdr = static_cast<BlockHdr*>(std::malloc(sizeof(BlockHdr) + cap));
    if (!hdr) std::abort();
    hdr->cap = cap;
    ++g_blockAllocs;
    if (g_blockCount < 4096) g_blocks[g_blockCount++] = hdr + 1;
    return hdr + 1;
}

void* STORMAPI SMemReAlloc(void* ptr, size_t bytes, const char* file, int32_t line, uint32_t flags) {
    if (flags == SMEM_REALLOC_NULL) return nullptr;
    if (!ptr) return SMemAlloc(bytes, file, line, flags);
    if (g_mode != MODE_INPLACE) return nullptr;
    size_t size = (bytes + 7) & ~static_cast<size_t>(7);
    BlockHdr* hdr = static_cast<BlockHdr*>(ptr) - 1;
    return size <= hdr->cap ? ptr : nullptr;
}

int32_t STORMAPI SMemFree(void* ptr, const char*, int32_t, uint32_t) {
    if (!ptr) return 1;
    for (int i = 0; i < g_blockCount; i++) {
        if (g_blocks[i] == ptr) {
            g_blocks[i] = g_blocks[--g_blockCount];
            BlockHdr* hdr = static_cast<BlockHdr*>(ptr) - 1;
            std::free(hdr);
            return 1;
        }
    }
    ++g_blockDoubleFree;
    BlockHdr* hdr = static_cast<BlockHdr*>(ptr) - 1;
    std::free(hdr);
    return 1;
}

int32_t STORMAPI SMemIsValidPointer(void*, size_t, uint32_t) { return 1; }

// The tab contract under test: the copy takes m_tiers ownership and zeroes the
// source, so the container may destroy the source right after copying.
struct ProbeTab {
    int32_t m_tabId;
    uint32_t m_pointsSpent;
    int32_t m_previewPointsSpent;
    TSGrowableArray<Tier*> m_tiers;

    ProbeTab() : m_tabId(0), m_pointsSpent(0), m_previewPointsSpent(0) {}

    ~ProbeTab() {
        for (uint32_t i = 0; i < m_tiers.m_count; i++) delete m_tiers.m_data[i];
        m_tiers.Clear();
    }

    ProbeTab(const ProbeTab& source)
        : m_tabId(source.m_tabId), m_pointsSpent(source.m_pointsSpent), m_previewPointsSpent(source.m_previewPointsSpent) {
        ProbeTab& src = const_cast<ProbeTab&>(source);
        m_tiers.m_alloc = src.m_tiers.m_alloc;
        m_tiers.m_count = src.m_tiers.m_count;
        m_tiers.m_data = src.m_tiers.m_data;
        m_tiers.m_chunk = src.m_tiers.m_chunk;
        src.m_tiers.m_alloc = 0;
        src.m_tiers.m_count = 0;
        src.m_tiers.m_data = nullptr;
        src.m_tiers.m_chunk = 0;
    }

    ProbeTab& operator=(const ProbeTab&) = delete;
};

// Pre-r35 shape: the implicit copy shares the tier pointers with the source.
struct LegacyTab {
    int32_t m_tabId;
    uint32_t m_pointsSpent;
    int32_t m_previewPointsSpent;
    TSGrowableArray<Tier*> m_tiers;

    LegacyTab() : m_tabId(0), m_pointsSpent(0), m_previewPointsSpent(0) {}

    ~LegacyTab() {
        for (uint32_t i = 0; i < m_tiers.m_count; i++) delete m_tiers.m_data[i];
        m_tiers.Clear();
    }
};

static void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_fail;
}

static void resetCounters() {
    g_blockCount = 0;
    g_blockAllocs = 0;
    g_blockDoubleFree = 0;
    g_tierFreeCount = 0;
    g_tierDoubleFree = 0;
    g_live = 0;
}

static bool tierFreedOnce(const Tier* tier) {
    for (int i = 0; i < g_tierFreeCount; i++) {
        if (g_tierFreed[i] == tier) return true;
    }
    return false;
}

template <class Tab>
static void buildTabs(TSFixedArray<Tab>& tabs, int count) {
    tabs.SetCount(static_cast<uint32_t>(count));
    for (int i = 0; i < count; i++) {
        tabs.m_data[i].m_tabId = 100 + i;
        tabs.m_data[i].m_pointsSpent = static_cast<uint32_t>(10 * i);
        for (int j = 0; j <= i; j++) {
            Tier* tier = new Tier();
            tier->m_tierId = i * 10 + j;
            tier->m_value = (i * 10 + j) * 10;
            tabs.m_data[i].m_tiers.Add(1, &tier);
        }
    }
}

template <class Tab>
static void captureTiers(TSFixedArray<Tab>& tabs, Tier* out[3][3]) {
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) out[i][j] = j < static_cast<int>(tabs.m_data[i].m_tiers.m_count) ? tabs.m_data[i].m_tiers.m_data[j] : nullptr;
    }
}

template <class Tab>
static bool payloadIntact(TSFixedArray<Tab>& tabs, Tier* expected[3][3], int count) {
    for (int i = 0; i < count; i++) {
        if (tabs.m_data[i].m_tabId != 100 + i) {
            std::printf("   mismatch: tab %d m_tabId=%d\n", i, tabs.m_data[i].m_tabId);
            return false;
        }
        if (tabs.m_data[i].m_pointsSpent != static_cast<uint32_t>(10 * i)) {
            std::printf("   mismatch: tab %d m_pointsSpent=%u\n", i, tabs.m_data[i].m_pointsSpent);
            return false;
        }
        if (tabs.m_data[i].m_tiers.m_count != static_cast<uint32_t>(i + 1)) {
            std::printf("   mismatch: tab %d tier count=%u\n", i, tabs.m_data[i].m_tiers.m_count);
            return false;
        }
        for (int j = 0; j <= i; j++) {
            Tier* tier = tabs.m_data[i].m_tiers.m_data[j];
            if (tier != expected[i][j]) {
                std::printf("   mismatch: tab %d tier %d pointer %p != %p\n", i, j, static_cast<void*>(tier), static_cast<void*>(expected[i][j]));
                return false;
            }
            if (tier->m_tierId != i * 10 + j || tier->m_value != (i * 10 + j) * 10) {
                std::printf("   mismatch: tab %d tier %d payload id=%d value=%d\n", i, j, tier->m_tierId, tier->m_value);
                return false;
            }
        }
    }
    return true;
}

// The r35 path: 3 tabs -> 4 tabs, SMemReAlloc cannot grow in place, so the
// container allocates a new block, copies element by element, destroys the
// source elements and frees the old block.
template <class Tab>
static void growFallback(bool verifyPayload) {
    resetCounters();
    g_mode = MODE_FALLBACK;
    TSFixedArray<Tab> tabs;
    buildTabs(tabs, 3);
    Tier* expected[3][3];
    captureTiers(tabs, expected);
    Tab* oldBlock = tabs.m_data;
    check(tabs.m_count == 3 && g_live == 6, "fixture: 3 tabs / 6 tiers allocated");

    tabs.SetCount(4);

    check(tabs.m_count == 4, "SetCount(3 -> 4) updates m_count");
    check(tabs.m_data != nullptr && tabs.m_data != oldBlock, "fallback allocated a fresh block");
    check(g_blockDoubleFree == 0, "old block freed exactly once");
    if (verifyPayload) {
        check(payloadIntact(tabs, expected, 3), "payload survived the copy (tabs, points, tier pointers, tier values)");
        check(tabs.m_data[3].m_tabId == 0 && tabs.m_data[3].m_tiers.m_count == 0, "new 4th tab is default-constructed");
        check(g_tierFreeCount == 0, "no tier was destroyed while copying");
    }

    tabs.Clear();

    if (verifyPayload) {
        check(g_tierDoubleFree == 0, "no tier is deleted twice");
        check(g_tierFreeCount == 6, "all 6 tiers were released");
        bool onceEach = true;
        for (int i = 0; i < 3; i++) {
            for (int j = 0; j <= i; j++) onceEach = onceEach && tierFreedOnce(expected[i][j]);
        }
        check(onceEach, "every tier released exactly once");
        check(g_live == 0, "no leaked tier allocations");
        check(g_blockDoubleFree == 0, "no container block double free (old + new + tier slots)");
    }
}

// Same growth, but the heap can expand in place: nothing may be copied or
// destroyed, which is what SMem.cpp's _expand branch exists for.
static void growInplace() {
    resetCounters();
    g_mode = MODE_INPLACE;
    TSFixedArray<ProbeTab> tabs;
    buildTabs(tabs, 3);
    Tier* expected[3][3];
    captureTiers(tabs, expected);
    ProbeTab* block = tabs.m_data;
    int allocsAfterBuild = g_blockAllocs;

    tabs.SetCount(4);

    check(tabs.m_count == 4 && tabs.m_data == block, "in-place growth keeps the block");
    check(g_blockAllocs == allocsAfterBuild, "in-place growth allocates no second block");
    check(g_tierFreeCount == 0, "in-place growth destroys no tier");
    check(payloadIntact(tabs, expected, 3), "in-place growth keeps every payload byte");
    check(tabs.m_data[3].m_tabId == 0 && tabs.m_data[3].m_tiers.m_count == 0, "growing default-constructs only the new tail");

    tabs.Clear();
    check(g_tierDoubleFree == 0 && g_tierFreeCount == 6 && g_live == 0, "in-place run releases each tier once");
    check(g_blockDoubleFree == 0, "in-place run frees each block once");
}

// The transfer itself: copy-construct a tab and the source must be empty.
static void copyZeroesSource() {
    resetCounters();
    ProbeTab origin;
    origin.m_tabId = 7;
    origin.m_pointsSpent = 3;
    Tier* tier = new Tier();
    tier->m_tierId = 7;
    tier->m_value = 70;
    origin.m_tiers.Add(1, &tier);

    ProbeTab copy(origin);

    check(origin.m_tiers.m_alloc == 0 && origin.m_tiers.m_count == 0, "source count/alloc zeroed");
    check(origin.m_tiers.m_data == nullptr && origin.m_tiers.m_chunk == 0, "source data/chunk zeroed");
    check(copy.m_tiers.m_count == 1 && copy.m_tiers.m_data[0] == tier, "copy took the tier array");
    check(copy.m_tabId == 7 && copy.m_pointsSpent == 3, "copy kept the scalar fields");

    origin.m_tiers.Clear();
    copy.m_tiers.Clear();
    delete tier;
    check(g_tierDoubleFree == 0 && g_tierFreeCount == 1 && g_live == 0, "a zeroed source frees nothing, so the tier dies once");
}

// Shrink 4 -> 2: the tail elements must be destroyed before the block changes.
static void shrinkInplace() {
    resetCounters();
    g_mode = MODE_INPLACE;
    TSFixedArray<ProbeTab> tabs;
    buildTabs(tabs, 4);
    Tier* expected[3][3];
    captureTiers(tabs, expected);
    Tier* dropped[16];
    int droppedCount = 0;
    for (int i = 2; i < 4; i++) {
        for (uint32_t j = 0; j < tabs.m_data[i].m_tiers.m_count; j++) dropped[droppedCount++] = tabs.m_data[i].m_tiers.m_data[j];
    }

    tabs.SetCount(2);

    check(tabs.m_count == 2, "SetCount(4 -> 2) updates m_count");
    check(g_tierFreeCount == droppedCount, "shrinking destroys exactly the dropped tiers");
    check(payloadIntact(tabs, expected, 2), "kept tabs are untouched by the shrink");
    check(g_tierDoubleFree == 0, "shrink leaves no duplicate release");

    tabs.Clear();
    check(g_tierFreeCount == 10 && g_tierDoubleFree == 0 && g_live == 0, "every tier of the shrunk array dies once");
}

int main(int argc, char** argv) {
    bool legacy = false;
    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "--legacy") == 0) {
            legacy = true;
        } else if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0) {
            std::printf("usage: r35_realloc_probe [--legacy]\n");
            return 0;
        } else {
            std::printf("unknown argument: %s\n", argv[i]);
            return 2;
        }
    }

    if (legacy) {
        std::printf("mode: memberwise copy (pre-r35), expecting a double free\n");
        growFallback<LegacyTab>(false);
        std::printf("legacy double deletes: %d\n", g_tierDoubleFree);
        if (g_tierDoubleFree > 0) {
            std::printf("PASS probe is sensitive: the pre-r35 copy makes the source free tiers it no longer owns\n");
            return 0;
        }
        std::printf("FAIL legacy copy did not double delete; the probe cannot see the r35 defect\n");
        return 1;
    }

    std::printf("mode: transfer copy (r35 contract)\n");
    growFallback<ProbeTab>(true);
    growInplace();
    copyZeroesSource();
    shrinkInplace();

    if (g_fail == 0) {
        std::printf("PASS all probe checks\n");
        return 0;
    }
    std::printf("FAIL %d probe check(s)\n", g_fail);
    return 1;
}
