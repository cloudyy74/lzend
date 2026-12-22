#pragma once

#include <bit>
#include <cstdint>
#include <limits>

namespace lzend {

inline constexpr uint32_t maxChunkSize = 1 << 17; // 128 KiB

inline constexpr uint32_t windowLog = 21;
inline constexpr uint32_t windowSize = 1u << windowLog;
inline constexpr uint32_t windowMask = windowSize - 1;
inline constexpr uint32_t hashLog = 20;
inline constexpr uint32_t chainLog = 19;
inline constexpr uint32_t searchLog = 4;
static_assert(windowSize >= maxChunkSize && windowLog <= 25);
static_assert(hashLog > 0 && hashLog < 32 && chainLog < 32 && searchLog < 32);

inline constexpr uint32_t phraseDistanceExtraThreshold = 2;
inline constexpr uint32_t lengthExtraThreshold = 16;

inline constexpr uint32_t phraseDistanceCodeBase =
    phraseDistanceExtraThreshold - (std::bit_width(phraseDistanceExtraThreshold) - 1);
inline constexpr uint32_t lengthCodeBase =
    lengthExtraThreshold - (std::bit_width(lengthExtraThreshold) - 1);

inline constexpr uint32_t minMatchLength = 5;

inline constexpr uint32_t invalid = std::numeric_limits<uint32_t>::max();

} // namespace lzend
