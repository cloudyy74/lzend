#include "LzEndDecoder.h"
#include "ByteIO.h"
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

    uint32_t position = 0;
    uint32_t num_phrases = 0;
    for (uint32_t i = 0; i < num_seq; ++i) {
        const uint32_t literal_count = literal_lengths[i];
        if (literal_count > num_literals - num_phrases ||
            literal_count > lzend::maxChunkSize - position) {
            return std::unexpected(std::string{"Invalid literal run length"});
        }
        for (uint32_t j = 0; j < literal_count; ++j) {
            out[position++] = literals[num_phrases];
            phrase_ends[num_phrases++] = position;
        }

        const uint32_t length = match_lengths[i];
        if (length == 0) {
            continue;
        }
        const uint32_t distance = phrase_distances[i];
        if (distance >= num_phrases) {
            return std::unexpected(std::string{"Invalid phrase distance"});
        }
        const uint32_t source_end = phrase_ends[num_phrases - 1 - distance];
        if (length > source_end || length > lzend::maxChunkSize - position) {
            return std::unexpected(std::string{"Invalid match length"});
        }
        std::memcpy(out + position, out + (source_end - length), length);
        position += length;
    }
    if (num_phrases != num_literals) {
        return std::unexpected(std::string{"Invalid literal count"});
    }
    return {};
}
