#include "MatchFinder.h"

#include <cassert>
#include <cstring>

namespace lzend {

MatchFinder::MatchFinder(std::span<const uint8_t> buffer)
    : input(buffer.data()), size(static_cast<uint32_t>(buffer.size())) {
    assert(buffer.size() <= maxChunkSize);
    std::ranges::fill(hashTable, invalid);
}

static uint32_t hash(const uint8_t* data) {
    static_assert(minMatchLength > 0 && minMatchLength <= sizeof(uint64_t));
    constexpr uint64_t multiplier = 0x9E3779B97F4A7C15ULL; // Fibonacci hashing
    uint64_t prefix = 0;
    std::memcpy(&prefix, data, minMatchLength);
    return static_cast<uint32_t>((prefix * multiplier) >> (64 - hashLog));
}

void MatchFinder::insert(uint32_t p) {
    const uint32_t slot = hash(input + p);
    chainTable[p] = hashTable[slot];
    hashTable[slot] = p;
}

uint32_t MatchFinder::insertAndFindFirstSource(uint32_t p) {
    if (p + minMatchLength >= size) {
        return invalid;
    }

    while (nextToUpdate <= p) {
        insert(nextToUpdate++);
    }

    uint32_t source = chainTable[p];
    while (source != invalid && p - source < minMatchLength) {
        source = chainTable[source];
    }
    return source;
}

} // namespace lzend
