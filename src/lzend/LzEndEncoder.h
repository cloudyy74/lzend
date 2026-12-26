#pragma once

#include "Constants.h"
#include "Error.h"
#include "MatchFinder.h"

#include <cstdint>
#include <memory>
#include <span>

class LzEndEncoder {
public:
    explicit LzEndEncoder(uint8_t level = 0);

    static uint32_t compressBound();

    Result<uint32_t> encode(std::span<const uint8_t> buffer, uint8_t* out);

private:
    void greedyParse(std::span<const uint8_t> buffer);

    template <uint32_t lookahead>
    void lazyParse(std::span<const uint8_t> block);

    void appendMatch(uint32_t length, uint32_t phrase_distance) {
        phrase_distances[num_seq] = phrase_distance;
        match_lengths[num_seq] = length;
        ++num_seq;
        literal_lengths[num_seq] = 0;
    }

    void appendLiteral(uint8_t literal) {
        literals[num_lit++] = literal;
        ++literal_lengths[num_seq];
    }

    uint32_t writeLiterals(std::span<const uint8_t> block, uint8_t* out);

    template <bool is_phrase_distance>
    Result<uint32_t> writeValues(uint8_t* out, std::span<const uint32_t> values);

    struct SearchWindow {
        lzend::Window buffer;
        lzend::MatchFinder finder{buffer.bytes};
        lzend::PhraseInfo phrases[lzend::windowSize];
        uint32_t phrase_count = 0;
    };

    uint8_t level;
    uint8_t previous = 0;
    uint8_t second_previous = 0;
    std::unique_ptr<SearchWindow> window;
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
