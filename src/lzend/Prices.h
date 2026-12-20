#pragma once

#include "Constants.h"

#include <bit>
#include <cstdint>

namespace lzend {

constexpr uint32_t extraBits(uint32_t value, uint32_t threshold) {
    return value >= threshold ? std::bit_width(value) - 1 : 0;
}

constexpr uint32_t literalPrice([[maybe_unused]] uint8_t c) { return 6; }

inline uint32_t matchPrice(uint32_t length, uint32_t phrase_distance, uint8_t c) {
    const uint32_t length_price = 3 + extraBits(length, lengthExtraThreshold);
    const uint32_t distance_price = 4 + extraBits(phrase_distance, phraseDistanceExtraThreshold);
    return literalPrice(c) + length_price + distance_price;
}

} // namespace lzend
