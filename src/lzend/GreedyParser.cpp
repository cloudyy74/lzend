#include "LzEndEncoder.h"

#include <algorithm>
#include <cstdint>
#include <span>

void LzEndEncoder::greedyParse(std::span<const uint8_t> buffer) {
    uint32_t p = 0;
    uint32_t phrase_count = 0;
    const uint32_t p_end = buffer.size();

    while (p < p_end) {
        const uint32_t pattern_size = std::min(p, p_end - p);
        pi[0] = 0;

        // Prefix function for buffer[p .. p + pattern_size)
        for (uint32_t i = 1; i < pattern_size; ++i) {
            uint32_t j = pi[i - 1];

            while (j > 0 && buffer[p + i] != buffer[p + j]) {
                j = pi[j - 1];
            }

            if (buffer[p + i] == buffer[p + j]) {
                ++j;
            }

            pi[i] = j;
        }

        uint32_t best_length = 0;
        uint32_t best_phrase_distance = 0;

        uint32_t matched = 0;
        uint32_t scan = 0;

        if (pattern_size > 0) {
            for (uint32_t source_phrase = 0; source_phrase < phrase_count; ++source_phrase) {
                for (; scan < phrase_ends[source_phrase]; ++scan) {
                    while (matched > 0 &&
                           (matched == pattern_size || buffer[p + matched] != buffer[scan])) {
                        matched = pi[matched - 1];
                    }

                    if (matched < pattern_size && buffer[p + matched] == buffer[scan]) {
                        ++matched;
                    }
                }

                if (matched >= best_length) {
                    best_length = matched;
                    best_phrase_distance = phrase_count - 1 - source_phrase;

                    if (best_length == pattern_size) {
                        break;
                    }
                }
            }
        }

        if (best_length > 1) {
            appendMatch(best_length, best_phrase_distance);
            p += best_length;
        } else {
            appendLiteral(buffer[p++]);
        }
        phrase_ends[phrase_count++] = p;
    }
}
