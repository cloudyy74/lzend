#pragma once

#include <bit>
#include <cstdint>
#include <limits>

namespace lzend {

inline constexpr uint32_t maxChunkSize = 1 << 17; // 128k

inline constexpr uint32_t phraseDistanceExtraThreshold = 2;
inline constexpr uint32_t lengthExtraThreshold = 16;

inline constexpr uint32_t phraseDistanceCodeBase =
    phraseDistanceExtraThreshold - (std::bit_width(phraseDistanceExtraThreshold) - 1);
inline constexpr uint32_t lengthCodeBase =
    lengthExtraThreshold - (std::bit_width(lengthExtraThreshold) - 1);

inline constexpr uint32_t minMatchLength = 5;

inline constexpr uint32_t hashLog = 17; // 2^hashLog hash chain heads.
static_assert(hashLog > 0 && hashLog < std::numeric_limits<uint32_t>::digits);
inline constexpr uint32_t searchLog = 5; // Search up to 2^searchLog recent sources.
static_assert(searchLog < std::numeric_limits<uint32_t>::digits);
inline constexpr uint32_t maxMatchLengthsPerSource = 4; // Optimal parser only.
inline constexpr uint32_t invalid = std::numeric_limits<uint32_t>::max();

} // namespace lzend
