#pragma once

#include "Constants.h"
#include <bit>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

namespace lzend {

constexpr uint32_t extraBits(uint32_t value, uint32_t threshold) {
    return value >= threshold ? std::bit_width(value) - 1 : 0;
}

constexpr uint32_t literalPrice([[maybe_unused]] uint8_t c) { return 6; }

inline uint32_t matchPrice(uint32_t length, uint32_t phrase_distance, uint8_t c) {
    const uint32_t length_price = 3 + extraBits(length, lengthExtraThreshold);
    const uint32_t distance_price = 4 + extraBits(phrase_distance, phraseDistanceExtraThreshold);
    return literalPrice(c) + length_price + distance_price;
}

struct ParseState {
    uint32_t cost = invalid;
    uint32_t parent = 0;
    uint32_t length = 0;
    uint32_t phrase_distance = 0;
    uint32_t depth = 0;
    uint32_t jump = 0;
};

struct MatchSources {
    uint32_t previous = invalid;
    uint32_t first = invalid;
};

constexpr uint32_t positionOf(uint32_t state) { return state / beamWidth; }

inline uint32_t findLastPhraseEnd(const std::vector<ParseState>& states, uint32_t state,
                                  uint32_t max_position) {
    while (positionOf(state) > max_position) {
        const auto& entry = states[state];
        state = positionOf(entry.jump) >= max_position ? entry.jump : entry.parent;
    }
    return state;
}

inline std::vector<MatchSources> indexMatchSources(std::span<const uint8_t> buffer) {
    static_assert(lzend::minMatchLength > 0 && lzend::minMatchLength <= sizeof(uint64_t));

    std::vector<MatchSources> sources(buffer.size());
    std::unordered_map<uint64_t, MatchSources> occurrences;
    occurrences.reserve(buffer.size());
    for (uint32_t p = 0; p + lzend::minMatchLength < buffer.size(); ++p) {
        uint64_t prefix = 0;
        for (uint32_t i = 0; i < lzend::minMatchLength; ++i) {
            prefix = (prefix << 8) | buffer[p + i];
        }

        auto& occurrence = occurrences[prefix];
        if (occurrence.first == invalid) {
            occurrence.first = p;
        }
        sources[p] = occurrence;
        occurrence.previous = p;
    }
    return sources;
}
} // namespace lzend
