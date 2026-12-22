#pragma once

#include "BitReader.h"
#include "ByteIO.h"
#include "Constants.h"
#include "Error.h"
#include "Window.h"
#include <cstdint>
#include <cstring>
#include <fse.h>
#include <memory>
#include <span>

class LzEndDecoder {
public:
    // Decode blocks in order. The output buffer may change between calls.
    Result<void> decode(std::span<const uint8_t> buf, uint8_t* out);

private:
    template <bool is_phrase_distance>
    Result<uint32_t> decodeValues(std::span<const uint8_t> buf, std::span<uint32_t> values) {
        constexpr uint32_t extra_threshold =
            is_phrase_distance ? lzend::phraseDistanceExtraThreshold : lzend::lengthExtraThreshold;
        constexpr uint32_t code_base =
            is_phrase_distance ? lzend::phraseDistanceCodeBase : lzend::lengthCodeBase;
        if (buf.size() < 6) {
            return std::unexpected(std::string{"Unexpected end of input"});
        }

        const uint32_t code_size = readUint<3>(buf.data());
        const uint32_t extra_size = readUint<3>(buf.data() + 3);
        buf = buf.subspan(6);
        if (code_size + extra_size > buf.size()) {
            return std::unexpected(std::string{"Truncated value stream"});
        }

        if (code_size == values.size()) {
            memcpy(codes, buf.data(), values.size());
        } else if (code_size == 1) {
            memset(codes, buf[0], values.size());
        } else {
            const size_t decoded_size = FSE_decompress(codes, values.size(), buf.data(), code_size);

            if (FSE_isError(decoded_size)) {
                return std::unexpected(std::string{"FSE decompression failed: "} +
                                       FSE_getErrorName(decoded_size));
            }
            if (decoded_size != values.size()) {
                return std::unexpected(std::string{"Invalid value count"});
            }
        }

        const uint8_t* extra = buf.data() + code_size;
        BitReader reader(extra, extra + extra_size);
        uint32_t remaining_bits = extra_size * 8;

        for (uint32_t i = 0; i < values.size(); ++i) {
            const uint32_t code = codes[i];

            if (code < extra_threshold) {
                values[i] = code;
                continue;
            }

            const uint32_t bits = code - code_base;
            if (bits > lzend::windowLog || bits > remaining_bits) {
                return std::unexpected(std::string{"Invalid extra bit count"});
            }
            remaining_bits -= bits;
            const uint32_t base = 1u << bits;

            reader.refill();
            values[i] = base | reader.readBits(bits);
        }

        return 6 + code_size + extra_size;
    }

    struct History {
        lzend::Window buffer;
        uint32_t phrase_ends[lzend::windowSize];
        uint64_t phrase_count = 0;
    };

    std::unique_ptr<History> history = std::make_unique_for_overwrite<History>();
    uint8_t codes[lzend::maxChunkSize];
    uint8_t literals[lzend::maxChunkSize];
    uint32_t literal_lengths[lzend::maxChunkSize];
    uint32_t phrase_distances[lzend::maxChunkSize];
    uint32_t match_lengths[lzend::maxChunkSize];
};
