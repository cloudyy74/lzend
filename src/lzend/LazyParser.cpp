#include "LzEndEncoder.h"

#include "MatchFinder.h"
#include "Prices.h"

#include <algorithm>
#include <cstdint>
#include <span>

template <uint32_t lookahead>
void LzEndEncoder::lazyParse(std::span<const uint8_t> block) {
    auto& history = window->buffer;
    auto& finder = window->finder;
    auto* const phrases = window->phrases;
    const bool slid = history.slide();
    uint32_t p = history.size;
    auto* const buffer = history.bytes;
    std::ranges::copy(block, buffer + p);
    history.size += block.size();
    const uint32_t size = history.size;
    finder.beginBlock(size, slid);

    uint32_t anchor = p;
    while (p < size) {
        uint32_t best_skip = 0;
        uint32_t best_length = 0;
        uint32_t best_distance = 0;
        uint32_t best_source = 0;
        uint32_t best_price = lzend::literalPrice(buffer[p]);
        uint32_t skipped_price = 0;

        for (uint32_t skip = 0; skip <= best_skip + lookahead && p + skip < size; ++skip) {
            const uint32_t q = p + skip;
            // Each skipped literal would add a phrase boundary.
            phrases[q & lzend::windowMask] = {0, window->phrase_count + num_lit + skip};

            const auto [length, distance, source] = finder.findMatch(q, phrases);
            if constexpr (lookahead == 0) {
                best_length = length;
                best_distance = distance;
                best_source = source;
                break;
            }

            if (length != 0) {
                const uint32_t price =
                    skipped_price + lzend::matchPrice(length, distance, buffer[q + length]);

                // Minimize bits per byte, including skipped and trailing literals.
                const uint32_t bytes = skip + length + 1;
                const uint32_t best_bytes = best_skip + best_length + 1;
                if (uint64_t{price} * best_bytes < uint64_t{best_price} * bytes) {
                    best_skip = skip;
                    best_length = length;
                    best_distance = distance;
                    best_source = source;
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
        if (best_length != 0) {
            // Backward extension preserves the LZ-End property.
            const uint32_t source_end = best_source + best_length;
            while (p > anchor && p > source_end && best_source > 0 &&
                   buffer[p - 1] == buffer[best_source - 1]) {
                --p;
                --best_source;
                ++best_length;
                // Each absorbed literal removes one phrase between source and match.
                --best_distance;
                --num_lit;
                --literal_lengths[num_seq];
            }
            anchor = next;
        }

        // Inside the chosen phrase the last legal boundary remains p.
        for (uint32_t i = p + 1; i < next; ++i) {
            phrases[i & lzend::windowMask] = {i - p, window->phrase_count + num_lit};
        }
        appendPhrase(best_length, best_distance, buffer[next - 1]);
        p = next;
    }
    // Only differences within the window matter, so unsigned wrap is harmless.
    window->phrase_count += num_lit;
}

template void LzEndEncoder::lazyParse<0>(std::span<const uint8_t>);
template void LzEndEncoder::lazyParse<2>(std::span<const uint8_t>);
