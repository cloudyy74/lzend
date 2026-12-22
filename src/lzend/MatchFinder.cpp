#include "MatchFinder.h"

#include <bit>
#include <cstring>

namespace lzend {

MatchFinder::MatchFinder(const uint8_t* input) : input(input) {
    std::ranges::fill(hashTable, invalid);
    std::ranges::fill(chainTable, invalid);
}

void MatchFinder::beginBlock(uint32_t end, bool slid) {
    size = end;
    if (slid) {
        // Shifting by a multiple of chainSize preserves all ring slots.
        const auto rebase = [](uint32_t& pos) {
            pos = pos != invalid && pos >= windowSize ? pos - windowSize : invalid;
        };
        std::ranges::for_each(hashTable, rebase);
        std::ranges::for_each(chainTable, rebase);
        nextToUpdate = nextToUpdate > windowSize ? nextToUpdate - windowSize : 0;
    }
}

static uint32_t hash(const uint8_t* data) {
    static_assert(minMatchLength > 0 && minMatchLength <= sizeof(uint64_t));
    constexpr uint64_t multiplier = 0x9E3779B97F4A7C15ULL; // Fibonacci hashing
    uint64_t prefix = 0;
    if constexpr (minMatchLength == 5 && std::endian::native == std::endian::little) {
        // Avoid a stack round trip for a five-byte load on GCC.
        uint32_t low;
        std::memcpy(&low, data, sizeof(low));
        prefix = uint64_t{low} | (uint64_t{data[4]} << 32);
    } else {
        std::memcpy(&prefix, data, minMatchLength);
    }
    return static_cast<uint32_t>((prefix * multiplier) >> (64 - hashLog));
}

void MatchFinder::insert(uint32_t p) {
    const uint32_t slot = hash(input + p);
    chainTable[p & chainMask] = hashTable[slot];
    hashTable[slot] = p;
}

uint32_t MatchFinder::insertAndFindFirstSource(uint32_t p) {
    if (p + minMatchLength >= size) {
        return invalid;
    }

    while (nextToUpdate <= p) {
        insert(nextToUpdate++);
    }

    uint32_t source = nextSource(p);
    while (source != invalid && p - source < minMatchLength) {
        source = nextSource(source);
    }
    return source;
}

} // namespace lzend
