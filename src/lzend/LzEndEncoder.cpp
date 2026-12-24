#include "LzEndEncoder.h"

#include "BitWriter.h"
#include "ByteIO.h"
#include "Constants.h"
#include "ValueCoding.h"

#include <bit>
#include <cstdint>
#include <cstring>
#include <expected>
#include <fse.h>
#include <huf.h>
#include <span>
#include <string>

LzEndEncoder::LzEndEncoder(uint8_t level) : level(level) {
    if (level == 1 || level == 2) {
        window = std::make_unique_for_overwrite<SearchWindow>();
    }
}

uint32_t LzEndEncoder::compressBound() {
    constexpr uint32_t count = lzend::maxChunkSize;
    const auto valuesSize = [](uint32_t bits) {
        return 6 + FSE_compressBound(count) + (bits * count + 7) / 8;
    };
    const auto literals_size = 6 + HUF_compressBound(count);
    const auto lengths_size = valuesSize(std::bit_width(count) - 1);
    return literals_size + 3 + 2 * lengths_size + valuesSize(lzend::windowLog);
}

Result<uint32_t> LzEndEncoder::encode(std::span<const uint8_t> buf, uint8_t* out) {
    if (buf.size() > lzend::maxChunkSize) {
        return std::unexpected(std::string{"Input block exceeds maxChunkSize"});
    }

    uint8_t* out_start = out;

    num_seq = 0;
    num_lit = 0;
    literal_lengths[0] = 0;
    switch (level) {
    case 0:
        greedyParse(buf);
        break;
    case 1:
        lazyParse<0>(buf);
        break;
    case 2:
        lazyParse<2>(buf);
        break;
    default:
        return std::unexpected(std::string{"Invalid compression level"});
    }

    // The final literal run has no following match.
    if (literal_lengths[num_seq] > 0) {
        phrase_distances[num_seq] = 0;
        match_lengths[num_seq] = 0;
        ++num_seq;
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

template <bool is_phrase_distance>
Result<uint32_t> LzEndEncoder::writeValues(uint8_t* out, std::span<const uint32_t> values) {
    constexpr uint32_t extra_threshold =
        is_phrase_distance ? lzend::phraseDistanceExtraThreshold : lzend::lengthExtraThreshold;

    const size_t code_count = values.size();
    uint32_t extra_bit_count = 0;

    for (uint32_t i = 0; i < values.size(); ++i) {
        const uint32_t v = values[i];
        codes[i] = is_phrase_distance ? lzend::phraseDistanceCode(v) : lzend::lengthCode(v);

        if (v >= extra_threshold) {
            extra_bit_count += std::bit_width(v) - 1;
        }
    }

    const uint32_t extra_size = (extra_bit_count + 7) / 8;

    uint8_t* const out_start = out;
    out += 6;

    size_t code_size = 0;
    if (code_count > 0) {
        code_size = FSE_compress(out, FSE_compressBound(code_count), codes, code_count);
        if (FSE_isError(code_size)) {
            return std::unexpected{std::string{"FSE compression failed: "} +
                                   FSE_getErrorName(code_size)};
        }

        if (code_size == 0) {
            std::memcpy(out, codes, code_count);
            code_size = code_count;
        } else if (code_size == 1) {
            out[0] = codes[0];
        }
    }

    writeUint<3>(out_start, code_size);
    writeUint<3>(out_start + 3, extra_size);
    out += code_size;

    BitWriter writer(out);
    for (uint32_t i = 0; i < values.size(); ++i) {
        const uint32_t v = values[i];
        if (v < extra_threshold) {
            continue;
        }

        const uint32_t bits = std::bit_width(v) - 1;
        const uint32_t extra =
            is_phrase_distance ? lzend::phraseDistanceExtra(v) : lzend::lengthExtra(v);

        writer.writeBits(extra, bits);
    }

    out += writer.finish();
    return out - out_start;
}
