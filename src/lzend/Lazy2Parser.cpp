#include "LzEndEncoder.h"

#include "MatchFinder.h"
#include "Prices.h"

#include <algorithm>
#include <cstdint>
#include <span>

void LzEndEncoder::lazyParse(std::span<const uint8_t> buffer) {
    constexpr uint32_t lookahead = 2;
    const uint32_t size = buffer.size();
    lzend::MatchFinder finder(buffer);
    // Reuse the greedy parser's arrays. At a boundary, depth counts completed phrases.
    auto* const last_phrase_end = phrase_ends;
    auto* const depth = pi;

    uint32_t p = 0;
    while (p < size) {
        uint32_t best_skip = 0;
        uint32_t best_length = 0;
        uint32_t best_distance = 0;
        uint32_t best_price = lzend::literalPrice(buffer[p]);
        uint32_t skipped_price = 0;

        for (uint32_t skip = 0; skip <= best_skip + lookahead && p + skip < size; ++skip) {
            const uint32_t q = p + skip;
            last_phrase_end[q] = q;
            depth[q] = num_lit + skip;

            const auto [length, end] = finder.findMatch(q, last_phrase_end);
            if (length != 0) {
                const uint32_t distance = depth[q] - depth[end];
                const uint32_t price =
                    skipped_price + lzend::matchPrice(length, distance, buffer[q + length]);

                // Minimize bits per byte, including skipped and trailing literals.
                const uint32_t bytes = skip + length + 1;
                const uint32_t best_bytes = best_skip + best_length + 1;
                if (uint64_t{price} * best_bytes < uint64_t{best_price} * bytes) {
                    best_skip = skip;
                    best_length = length;
                    best_distance = distance;
                    best_price = price;
                }
            }
            if (best_length == 0) {
                break;
            }
            skipped_price += lzend::literalPrice(buffer[q]);
        }

        for (uint32_t i = 0; i < best_skip; ++i) {
            appendPhrase(0, 0, buffer[p++]);
        }
        const uint32_t next = p + best_length + 1;
        std::fill(last_phrase_end + p + 1, last_phrase_end + next, p);
        appendPhrase(best_length, best_distance, buffer[next - 1]);
        p = next;
    }
}
