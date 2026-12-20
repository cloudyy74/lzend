#include "LzEndEncoder.h"

#include "Constants.h"
#include "MatchFinder.h"
#include "Prices.h"

#include <algorithm>
#include <cstdint>
#include <span>

void LzEndEncoder::optimalParse(std::span<const uint8_t> buffer) {
    struct ParseState {
        uint32_t cost;
        uint32_t parent;
        uint32_t phrase_distance;
        uint32_t depth;
    };

    const uint32_t size = buffer.size();
    lzend::MatchFinder finder(buffer);
    // states[p] keeps the cheapest parse found for buffer[0..p).
    // Reuse the 2 MiB DP table across blocks without putting it on the caller's stack.
    static thread_local ParseState states[lzend::maxChunkSize + 1];
    states[0] = {};
    for (uint32_t p = 1; p <= size; ++p) {
        states[p].cost = lzend::invalid;
    }

    // Reuse the greedy parser's buffer. For the current parse, last_phrase_end[i]
    // is the last phrase boundary at or before i.
    auto* const last_phrase_end = phrase_ends;
    last_phrase_end[0] = 0;

    for (uint32_t p = 0; p < size; ++p) {
        auto& state = states[p];
        if (p != 0) {
            state.depth = states[state.parent].depth + 1;

            // Walk backwards to a boundary shared with the parse at p - 1.
            uint32_t end = p;
            do {
                const uint32_t start = states[end].parent;
                last_phrase_end[end] = end;
                std::fill(last_phrase_end + start + 1, last_phrase_end + end, start);
                end = start;
            } while (last_phrase_end[end] != end);
        }

        const auto relax = [&](uint32_t length, uint32_t phrase_distance, uint32_t price) {
            auto& next = states[p + length + 1];
            const uint32_t cost = state.cost + price;
            if (cost < next.cost) {
                next = {cost, p, phrase_distance, 0};
            }
        };
        relax(0, 0, lzend::literalPrice(buffer[p]));

        uint32_t next = finder.insertAndFindFirstSource(p);
        for (uint32_t i = 0; next != lzend::invalid && i < finder.maxSources; ++i) {
            const uint32_t source = next;
            next = finder.nextSource(source);

            uint32_t end = finder.matchEnd(p, source, last_phrase_end);
            // Try the longest legal match, then successively earlier phrase ends.
            for (uint32_t j = 0; j < lzend::maxMatchLengthsPerSource; ++j) {
                if (end < source + lzend::minMatchLength) {
                    break;
                }
                const uint32_t length = end - source;
                const uint32_t distance = state.depth - states[end].depth;
                relax(length, distance, lzend::matchPrice(length, distance, buffer[p + length]));
                end = last_phrase_end[end - 1];
            }
        }
    }

    // Reuse the prefix-function buffer to store the path in reverse.
    uint32_t num_steps = 0;
    for (uint32_t p = size; p != 0; p = states[p].parent) {
        pi[num_steps++] = p;
    }

    while (num_steps > 0) {
        const uint32_t p = pi[--num_steps];
        const auto& state = states[p];
        const uint32_t match_length = p - state.parent - 1;
        appendPhrase(match_length, state.phrase_distance, buffer[p - 1]);
    }
}
