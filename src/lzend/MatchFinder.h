#pragma once

#include "Constants.h"
#include "MatchLength.h"
#include "Window.h"

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace lzend {

// At a byte position, back is the distance to the preceding phrase boundary
// (zero on a boundary), and count is the number of phrases completed there.
struct PhraseInfo {
    uint32_t back;
    uint32_t count;
};

class MatchFinder {
    static constexpr uint32_t maxSources = 1u << searchLog;
    static constexpr uint32_t chainSize = std::min(1u << chainLog, windowSize);
    static constexpr uint32_t chainMask = chainSize - 1;
    static_assert(chainSize >= minMatchLength);

public:
    struct Match {
        uint32_t length;
        uint32_t distance;
        uint32_t source;
    };

    explicit MatchFinder(const uint8_t* input);

    void beginBlock(uint32_t end, bool slid);

    Match findMatch(uint32_t p, const PhraseInfo* phrases) {
        Match best{};
        uint32_t next = insertAndFindFirstSource(p);
        const uint32_t first = Window::firstSource(p);
        for (uint32_t i = 0; next != invalid && next >= first && i < maxSources; ++i) {
            const uint32_t source = next;
            // An older hash head can still match, but its chain slot was overwritten.
            next = p - source < chainSize ? nextSource(source) : invalid;

            const uint32_t needed = std::max(best.length + 1, minMatchLength);
            const uint32_t limit = std::min(p - source, size - p - 1);
            if (limit < needed || !canImprove(p, source, needed)) {
                continue;
            }

            const uint32_t length = matchLength(input + p, input + source, limit);
            const auto& end = phrases[(source + length) & windowMask];
            if (length >= needed + end.back) {
                best = {length - end.back, phrases[p & windowMask].count - end.count, source};
            }
        }
        return best;
    }

private:
    void insert(uint32_t p);
    uint32_t insertAndFindFirstSource(uint32_t p);
    uint32_t nextSource(uint32_t source) const { return chainTable[source & chainMask]; }

    bool canImprove(uint32_t p, uint32_t source, uint32_t needed) const {
        constexpr uint32_t width = std::min(minMatchLength, 4u);
        const uint32_t offset = needed - width;
        return std::memcmp(input + p + offset, input + source + offset, width) == 0;
    }

    const uint8_t* const input;
    uint32_t size = 0;
    uint32_t nextToUpdate = 0;
    uint32_t hashTable[1u << hashLog];
    uint32_t chainTable[chainSize];
};

} // namespace lzend
