#pragma once

#include "Constants.h"

#include <bit>
#include <cstdint>

namespace lzend {

constexpr uint8_t lengthCode(uint32_t length) noexcept {
    if (length < lengthExtraThreshold) {
        return static_cast<uint8_t>(length);
    }

    const uint32_t log = static_cast<uint32_t>(std::bit_width(length) - 1);
    return static_cast<uint8_t>(lengthCodeBase + log);
}

constexpr uint32_t lengthExtra(uint32_t length) noexcept {
    if (length < lengthExtraThreshold) {
        return 0;
    }

    const uint32_t log = static_cast<uint32_t>(std::bit_width(length) - 1);
    return length - (1 << log);
}

constexpr uint8_t phraseDistanceCode(uint32_t phrase_distance) noexcept {
    if (phrase_distance < phraseDistanceExtraThreshold) {
        return static_cast<uint8_t>(phrase_distance);
    }

    const uint32_t log = static_cast<uint32_t>(std::bit_width(phrase_distance) - 1);
    return static_cast<uint8_t>(phraseDistanceCodeBase + log);
}

constexpr uint32_t phraseDistanceExtra(uint32_t phrase_distance) noexcept {
    if (phrase_distance < phraseDistanceExtraThreshold) {
        return 0;
    }

    const uint32_t log = static_cast<uint32_t>(std::bit_width(phrase_distance) - 1);
    return phrase_distance - (1 << log);
}

} // namespace lzend
