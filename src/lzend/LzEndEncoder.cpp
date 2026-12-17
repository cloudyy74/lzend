#include "LzEndEncoder.h"

#include "ByteIO.h"
#include "Constants.h"
#include "ParseUtils.h"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <expected>
#include <huf.h>
#include <vector>

LzEndEncoder::LzEndEncoder(uint8_t level) : level(level) {}

Result<uint32_t> LzEndEncoder::encode(std::span<const uint8_t> buf, uint8_t* out) {
    if (buf.size() > lzend::maxChunkSize) {
        return std::unexpected(std::string{"Input block exceeds maxChunkSize"});
    }

    uint8_t* out_start = out;

    if (level == 0) {
        greedyParse(buf);
    } else {
        optimalParse(buf);
    }

    // Write literal section
    {
        writeUint<3>(out, num_lit);
        out += 3;

        uint8_t* marker = out;
        out += 3;

        size_t bytes_written = 0;

        if (num_lit > 0) {
            bytes_written = HUF_compress(out, HUF_compressBound(num_lit), literals, num_lit);

            if (HUF_isError(bytes_written)) {
                return std::unexpected(std::string{"HUF compression failed: "} +
                                       HUF_getErrorName(bytes_written));
            }

            if (bytes_written == 0) {
                memcpy(out, literals, num_lit);
                bytes_written = num_lit;
            }
        }

        writeUint<3>(marker, bytes_written);
        out += bytes_written;
    }

    writeUint<3>(out, num_seq);
    out += 3;

    // a. Literal lengths
    auto written = writeValues<false>(out, std::span(literal_lengths, num_seq));
    if (!written) {
        return std::unexpected(std::string{"Can't encode literal lengths: "} + written.error());
    }
    out += *written;

    // b. Distances back from the most recent phrase end
    written = writeValues<true>(out, std::span(phrase_distances, num_seq));
    if (!written) {
        return std::unexpected(std::string{"Can't encode phrase distances: "} + written.error());
    }
    out += *written;

    // c. Match lengths
    written = writeValues<false>(out, std::span(match_lengths, num_seq));
    if (!written) {
        return std::unexpected(std::string{"Can't encode match lengths: "} + written.error());
    }
    out += *written;

    return out - out_start;
}

void LzEndEncoder::greedyParse(std::span<const uint8_t> buffer) {
    num_seq = 0;
    num_lit = 0;

    uint32_t p = 0;
    const uint32_t p_end = buffer.size();

    uint32_t num_phrases = 0;

    uint32_t num_literals = 0;

    while (p < p_end) {
        const uint32_t pattern_size = std::min(p, p_end - p - 1);
        pi[0] = 0;

        // Prefix function for buffer[p .. p_end - 1)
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
            for (uint32_t source_phrase = 0; source_phrase < num_phrases; ++source_phrase) {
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
                    best_phrase_distance = num_phrases - 1 - source_phrase;

                    if (best_length == pattern_size) {
                        break;
                    }
                }
            }
        }

        if (best_length > 0) {
            literal_lengths[num_seq] = num_literals;
            phrase_distances[num_seq] = best_phrase_distance;
            match_lengths[num_seq] = best_length;

            num_literals = 0;
            num_seq++;
        }

        literals[num_lit++] = buffer[p + best_length];
        ++num_literals;

        p += best_length + 1;
        phrase_ends[num_phrases++] = p;
    }

    if (num_literals > 0) {
        literal_lengths[num_seq] = num_literals;
        phrase_distances[num_seq] = 0;
        match_lengths[num_seq] = 0;
        num_seq++;
    }
}

void LzEndEncoder::optimalParse(std::span<const uint8_t> buffer) {
    num_seq = 0;
    num_lit = 0;

    const uint32_t size = buffer.size();
    const auto sources = lzend::indexMatchSources(buffer);
    // states[p] keeps the cheapest parse found for buffer[0..p).
    std::vector<lzend::ParseState> states(size + 1);
    states[0].cost = 0;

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
                next = {cost, p, phrase_distance};
            }
        };
        relax(0, 0, lzend::literalPrice(buffer[p]));

        const auto trySource = [&](uint32_t source) {
            const uint32_t byte_distance = p - source;
            const uint32_t limit = std::min(byte_distance, size - p - 1);
            if (limit < lzend::minMatchLength) {
                return;
            }

            const uint8_t* const input = buffer.data();
            uint32_t length = limit;
            if (std::memcmp(input + source, input + p, limit) != 0) {
                const uint8_t* const start = input + p + lzend::minMatchLength;
                const auto mismatch =
                    std::mismatch(start, input + p + limit, input + source + lzend::minMatchLength);
                length = mismatch.first - (input + p);
            }

            uint32_t end = last_phrase_end[source + length];
            // Try legal matches from longest to shortest.
            for (uint32_t candidate = 0; candidate < lzend::maxMatchLengthsPerSource; ++candidate) {
                if (end < source + lzend::minMatchLength) {
                    break;
                }
                const uint32_t match_length = end - source;
                const uint32_t phrase_distance = state.depth - states[end].depth;
                const uint32_t price =
                    lzend::matchPrice(match_length, phrase_distance, buffer[p + match_length]);
                relax(match_length, phrase_distance, price);
                end = states[end].parent;
            }
        };

        const auto& starts = sources[p];
        uint32_t source = starts.previous;
        while (source != lzend::invalid && p - source < lzend::minMatchLength) {
            source = sources[source].previous;
        }
        uint32_t checked = 0;
        while (source != lzend::invalid && checked < lzend::maxRecentMatchSources) {
            trySource(source);
            source = sources[source].previous;
            ++checked;
        }
        // A distant source can still give a much longer match on repetitive input.
        if (source != lzend::invalid) {
            trySource(starts.first);
        }
    }

    // Reuse the prefix-function buffer to store the path in reverse.
    uint32_t num_steps = 0;
    for (uint32_t p = size; p != 0; p = states[p].parent) {
        pi[num_steps++] = p;
    }

    uint32_t num_literals = 0;
    while (num_steps > 0) {
        const uint32_t p = pi[--num_steps];
        const auto& state = states[p];
        const uint32_t match_length = p - state.parent - 1;
        if (match_length > 0) {
            literal_lengths[num_seq] = num_literals;
            phrase_distances[num_seq] = state.phrase_distance;
            match_lengths[num_seq] = match_length;
            num_literals = 0;
            ++num_seq;
        }

        literals[num_lit++] = buffer[p - 1];
        ++num_literals;
    }

    if (num_literals > 0) {
        literal_lengths[num_seq] = num_literals;
        phrase_distances[num_seq] = 0;
        match_lengths[num_seq] = 0;
        ++num_seq;
    }
}
