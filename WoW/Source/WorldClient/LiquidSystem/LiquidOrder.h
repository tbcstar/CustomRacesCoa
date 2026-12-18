#pragma once
#include <cstdint>
#include <vector>

class CChunkLiquid;

namespace TerrainVisibility {
// One contiguous range per submitted chunk, including empty ranges.
// A view or order change discards the unused suffix before recording again.
struct LiquidOrder {
    struct Entry { CChunkLiquid* liquid; int bucket; };
    std::vector<Entry> entries;
    uint32_t cursor = 0;

    void Restart() { cursor = 0; }
    void Trim() { entries.resize(cursor); }
    template<class Link>
    void Replay(uint32_t end, Link link) {
        while (cursor < end) {
            auto& item = entries[cursor++];
            link(item.liquid, item.bucket);
        }
    }
};
}
