#pragma once

#include <array>
#include <cstdint>

namespace lzend {

// The high bit of the 24-bit literal count selects grouped literal streams.
inline constexpr uint32_t groupedLiterals = 1u << 23;
inline constexpr uint32_t numContexts = 64;

// Brotli UTF8 context model (RFC 7932, section 7.1). For ASCII, the last byte
// selects one of 16 classes. The preceding byte supplies the low two bits.
inline constexpr auto lastByteClass = [] {
    std::array<uint8_t, 256> lut{};
    for (unsigned c = 33; c <= 126; ++c) {
        lut[c] = 12;
    }
    for (unsigned c = '0'; c <= '9'; ++c) {
        lut[c] = 44;
    }
    for (unsigned c = 'A'; c <= 'Z'; ++c) {
        lut[c] = 52;
    }
    for (unsigned c = 'a'; c <= 'z'; ++c) {
        lut[c] = 60;
    }
    for (unsigned c = 128; c < 256; ++c) {
        lut[c] = (c >= 192 ? 2 : 0) + (c & 1);
    }
    lut['\t'] = lut['\n'] = lut['\r'] = 4;
    lut[' '] = 8;
    lut['"'] = lut['\''] = 16;
    lut['%'] = 20;
    lut['('] = lut['<'] = lut['['] = lut['{'] = 24;
    lut[')'] = lut['>'] = lut[']'] = lut['}'] = 28;
    lut[','] = lut[':'] = lut[';'] = 32;
    lut['.'] = 36;
    lut['='] = 40;
    lut['A'] = lut['E'] = lut['I'] = lut['O'] = lut['U'] = 48;
    lut['a'] = lut['e'] = lut['i'] = lut['o'] = lut['u'] = 56;
    return lut;
}();

inline constexpr auto secondLastByteClass = [] {
    std::array<uint8_t, 256> lut{};
    for (unsigned c = 33; c <= 126; ++c) {
        if (c >= 'a' && c <= 'z') {
            lut[c] = 3;
        } else if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
            lut[c] = 2;
        } else {
            lut[c] = 1;
        }
    }
    for (unsigned c = 224; c < 256; ++c) {
        lut[c] = 2;
    }
    return lut;
}();

inline uint8_t literalContext(uint8_t last, uint8_t second_last) {
    return lastByteClass[last] | secondLastByteClass[second_last];
}

} // namespace lzend
