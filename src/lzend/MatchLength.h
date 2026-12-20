#pragma once

#include <bit>
#include <cstdint>
#include <cstring>

namespace lzend {

// Count equal bytes from the start of two words in memory order.
constexpr uint32_t countCommonBytes(uint64_t diff) {
    if constexpr (std::endian::native == std::endian::little) {
        return std::countr_zero(diff) / 8;
    } else {
        return std::countl_zero(diff) / 8;
    }
}

// Length of the common prefix of a and b, capped at limit bytes.
inline uint32_t matchLength(const uint8_t* a, const uint8_t* b, uint32_t limit) {
    uint32_t length = 0;
    while (limit - length >= sizeof(uint64_t)) {
        uint64_t x, y;
        std::memcpy(&x, a + length, sizeof(x));
        std::memcpy(&y, b + length, sizeof(y));
        const uint64_t diff = x ^ y;
        if (diff != 0) {
            return length + countCommonBytes(diff);
        }
        length += sizeof(uint64_t);
    }

    while (length < limit && a[length] == b[length]) {
        ++length;
    }
    return length;
}

} // namespace lzend
