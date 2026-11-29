#pragma once

#include <bit>
#include <cstdint>
#include <limits>

namespace lzend {

inline constexpr uint32_t maxChunkSize = 1 << 17; // 128k

inline constexpr uint32_t phraseDistanceExtraThreshold = 2;
inline constexpr uint32_t lengthExtraThreshold = 32;

inline constexpr uint32_t phraseDistanceCodeBase =
    phraseDistanceExtraThreshold - (std::bit_width(phraseDistanceExtraThreshold) - 1);
inline constexpr uint32_t lengthCodeBase =
    lengthExtraThreshold - (std::bit_width(lengthExtraThreshold) - 1);

inline constexpr uint32_t minMatchLength = 5;

inline constexpr uint32_t beamWidth = 8;
inline constexpr uint32_t maxRecentMatchSources = 32;
inline constexpr uint32_t maxMatchLengthsPerSource = 4;
inline constexpr uint32_t invalid = std::numeric_limits<uint32_t>::max();

} // namespace lzend
