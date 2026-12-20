#pragma once

#include "Constants.h"
#include "MatchLength.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <span>

namespace lzend {

class MatchFinder {
public:
    struct Match {
        uint32_t length;
        uint32_t end; // Exclusive end of the source.
    };

    static constexpr uint32_t maxSources = 1u << searchLog;

    explicit MatchFinder(std::span<const uint8_t> buffer);

    uint32_t insertAndFindFirstSource(uint32_t p);

    uint32_t nextSource(uint32_t source) const { return chainTable[source]; }

    uint32_t matchEnd(uint32_t p, uint32_t source, const uint32_t* last_phrase_end) const {
        const uint32_t limit = std::min(p - source, size - p - 1);
        const uint32_t length = matchLength(input + p, input + source, limit);
        return last_phrase_end[source + length];
    }

    Match findMatch(uint32_t p, const uint32_t* last_phrase_end) {
        Match best{};
        uint32_t next = insertAndFindFirstSource(p);
        for (uint32_t i = 0; next != invalid && i < maxSources; ++i) {
            const uint32_t source = next;
            next = nextSource(source);

            const uint32_t needed = std::max(best.length + 1, minMatchLength);
            const uint32_t limit = std::min(p - source, size - p - 1);
            if (limit < needed || !canImprove(p, source, needed)) {
                continue;
            }

            const uint32_t length = matchLength(input + p, input + source, limit);
            const uint32_t end = last_phrase_end[source + length];
            if (end >= source + needed) {
                best = {end - source, end};
            }
        }
        return best;
    }

private:
    void insert(uint32_t p);

    bool canImprove(uint32_t p, uint32_t source, uint32_t needed) const {
        constexpr uint32_t width = std::min(minMatchLength, 4u);
        const uint32_t offset = needed - width;
        return std::memcmp(input + p + offset, input + source + offset, width) == 0;
    }

    const uint8_t* const input;
    const uint32_t size;
    uint32_t nextToUpdate = 0;
    uint32_t hashTable[1u << hashLog];
    uint32_t chainTable[maxChunkSize];
};

} // namespace lzend
