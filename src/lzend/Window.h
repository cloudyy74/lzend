#pragma once

#include "Constants.h"

#include <cstdint>
#include <cstring>

namespace lzend {

struct Window {
    uint8_t bytes[2 * windowSize + maxChunkSize];
    uint32_t size = 0;

    bool slide() {
        if (size < 2 * windowSize) {
            return false;
        }
        size -= windowSize;
        std::memmove(bytes, bytes + windowSize, size);
        return true;
    }

    static uint32_t firstSource(uint32_t p) { return p > windowSize ? p - windowSize : 0; }
};

} // namespace lzend
