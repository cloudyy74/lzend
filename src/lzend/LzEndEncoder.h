#pragma once

#include "Constants.h"
#include "Error.h"

#include <cstdint>
#include <span>

class LzEndEncoder {
public:
    explicit LzEndEncoder(uint8_t level = 0);

    Result<uint32_t> encode(std::span<const uint8_t> buffer, uint8_t* out);

private:
    void greedyParse(std::span<const uint8_t> buffer);

    void lazyParse(std::span<const uint8_t> buffer);

    void optimalParse(std::span<const uint8_t> buffer);

    void appendPhrase(uint32_t length, uint32_t phrase_distance, uint8_t literal) {
        if (length > 0) {
            phrase_distances[num_seq] = phrase_distance;
            match_lengths[num_seq] = length;
            ++num_seq;
            literal_lengths[num_seq] = 0;
        }

        literals[num_lit++] = literal;
        ++literal_lengths[num_seq];
    }

    template <bool is_phrase_distance>
    Result<uint32_t> writeValues(uint8_t* out, std::span<const uint32_t> values);

    uint8_t level;
    uint32_t num_seq = 0;
    uint32_t num_lit = 0;
    uint8_t literals[lzend::maxChunkSize];
    uint32_t phrase_distances[lzend::maxChunkSize];
    uint32_t match_lengths[lzend::maxChunkSize];
    uint32_t literal_lengths[lzend::maxChunkSize];
    uint8_t codes[lzend::maxChunkSize];
    uint32_t phrase_ends[lzend::maxChunkSize];
    uint32_t pi[lzend::maxChunkSize];
};
