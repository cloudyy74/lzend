#include "LzEndDecoder.h"
#include "ByteIO.h"
#include <algorithm>
#include <cstring>
#include <expected>
#include <huf.h>
#include <span>

Result<void> LzEndDecoder::decode(std::span<const uint8_t> buf, uint8_t* out) {
    if (buf.size() < 6) {
        return std::unexpected(std::string{"Unexpected end of input"});
    }
    const uint32_t num_literals = readUint<3>(buf.data());
    const uint32_t compressed_size = readUint<3>(buf.data() + 3);
    buf = buf.subspan(6);

    if (num_literals > lzend::maxChunkSize || compressed_size > buf.size() ||
        (num_literals == 0) != (compressed_size == 0)) {
        return std::unexpected(std::string{"Invalid literal section size"});
    }
    if (num_literals > 0) {
        const size_t decoded_size =
            HUF_decompress(literals, num_literals, buf.data(), compressed_size);
        if (HUF_isError(decoded_size)) {
            return std::unexpected(std::string{"HUF decompression failed: "} +
                                   HUF_getErrorName(decoded_size));
        }
    }
    buf = buf.subspan(compressed_size);

    if (buf.size() < 3) {
        return std::unexpected(std::string{"Unexpected end of input"});
    }
    const uint32_t num_seq = readUint<3>(buf.data());
    buf = buf.subspan(3);
    if (num_seq > lzend::maxChunkSize) {
        return std::unexpected(std::string{"Invalid sequence count"});
    }

    auto size = decodeValues<false>(buf, std::span{literal_lengths, num_seq});
    if (!size) {
        return std::unexpected(std::string{"Failed to decode literal lengths"} + size.error());
    }
    buf = buf.subspan(*size);

    size = decodeValues<true>(buf, std::span{phrase_distances, num_seq});
    if (!size) {
        return std::unexpected(std::string{"Failed to decode phrase distances: "} + size.error());
    }
    buf = buf.subspan(*size);

    size = decodeValues<false>(buf, std::span{match_lengths, num_seq});
    if (!size) {
        return std::unexpected(std::string{"Failed to decode match lengths"} + size.error());
    }
    buf = buf.subspan(*size);

    auto& window = history->buffer;
    auto* const ends = history->phrase_ends;
    auto& phrase_count = history->phrase_count;
    if (window.slide()) {
        const auto count = std::min<uint64_t>(phrase_count, lzend::windowSize);
        for (uint32_t i = 0; i < count; ++i) {
            ends[i] = ends[i] > lzend::windowSize ? ends[i] - lzend::windowSize : 0;
        }
    }

    const uint32_t start = window.size;
    const uint32_t limit = start + lzend::maxChunkSize;
    uint32_t position = start;
    uint32_t literal = 0;
    for (uint32_t i = 0; i < num_seq; ++i) {
        const uint32_t literal_count = literal_lengths[i];
        if (literal_count > num_literals - literal || literal_count > limit - position) {
            return std::unexpected(std::string{"Invalid literal run length"});
        }
        for (uint32_t j = 0; j < literal_count; ++j) {
            window.bytes[position++] = literals[literal++];
            ends[phrase_count++ & lzend::windowMask] = position;
        }

        const uint32_t length = match_lengths[i];
        if (length == 0) {
            continue;
        }
        const uint32_t distance = phrase_distances[i];
        if (distance >= phrase_count || distance >= lzend::windowSize) {
            return std::unexpected(std::string{"Invalid phrase distance"});
        }
        const uint32_t source_end = ends[(phrase_count - 1 - distance) & lzend::windowMask];
        if (source_end > position || length > source_end || length > limit - position) {
            return std::unexpected(std::string{"Invalid match length"});
        }
        const uint32_t source = source_end - length;
        if (source < lzend::Window::firstSource(position)) {
            return std::unexpected(std::string{"Match source outside window"});
        }
        std::memcpy(window.bytes + position, window.bytes + source, length);
        position += length;
        ends[phrase_count++ & lzend::windowMask] = position;
    }
    if (literal != num_literals) {
        return std::unexpected(std::string{"Invalid literal count"});
    }
    if (position != start) {
        std::memcpy(out, window.bytes + start, position - start);
    }
    window.size = position;
    return {};
}
