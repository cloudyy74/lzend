#include "LzEndEncoder.h"

#include "BitWriter.h"
#include "ByteIO.h"
#include "LiteralContext.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <numeric>

#define HUF_STATIC_LINKING_ONLY
#include <huf.h>

namespace {

using namespace lzend;

constexpr double mergeThreshold = 260; // Estimated bits saved by omitting one tree.

// For a histogram of size N, N * H = N log2 N - sum(count * log2 count).
const auto entropyTerm = [] {
    std::array<double, maxChunkSize + 1> table{};
    for (uint32_t i = 1; i <= maxChunkSize; ++i) {
        table[i] = i * std::log2(i);
    }
    return table;
}();

struct Histogram {
    uint32_t count[256]{};
    uint32_t size = 0;
    double cost = 0;

    double dataCost() const {
        double bits = entropyTerm[size];
        for (uint32_t frequency : count) {
            bits -= entropyTerm[frequency];
        }
        return bits;
    }

    double mergedCost(const Histogram& other) const {
        double bits = entropyTerm[size + other.size];
        for (uint32_t i = 0; i < 256; ++i) {
            bits -= entropyTerm[count[i] + other.count[i]];
        }
        return bits;
    }

    void merge(const Histogram& other) {
        size += other.size;
        for (uint32_t i = 0; i < 256; ++i) {
            count[i] += other.count[i];
        }
        cost = dataCost();
    }
};

uint32_t cluster(const Histogram* histograms, uint8_t* map, Histogram* groups) {
    uint32_t order[numContexts];
    std::iota(order, order + numContexts, 0);
    std::sort(order, order + numContexts,
              [&](uint32_t a, uint32_t b) { return histograms[a].size > histograms[b].size; });

    uint32_t num_groups = 0;
    for (uint32_t id : order) {
        const auto& h = histograms[id];
        if (h.size == 0) {
            break;
        }

        // Start a new group unless merging costs less than another tree.
        uint32_t best = num_groups;
        double best_cost = mergeThreshold + h.dataCost();
        for (uint32_t i = 0; i < num_groups; ++i) {
            const double cost = groups[i].mergedCost(h) - groups[i].cost;
            if (cost < best_cost) {
                best_cost = cost;
                best = i;
            }
        }
        if (best == num_groups) {
            ++num_groups;
        }
        groups[best].merge(h);
        map[id] = best;
    }
    return num_groups;
}

// Both the plain section and each group use [count:3][size:3][HUF or raw bytes].
uint32_t writeStream(uint8_t* out, const uint8_t* data, uint32_t count) {
    size_t size = HUF_compress(out + 6, HUF_compressBound(count), data, count);
    if (size == 0 || HUF_isError(size)) {
        std::memcpy(out + 6, data, count);
        size = count;
    }
    writeUint<3>(out, count);
    writeUint<3>(out + 3, size);
    return 6 + size;
}

} // namespace

uint32_t LzEndEncoder::writeLiterals(std::span<const uint8_t> block, uint8_t* out) {
    const uint32_t plain_size = writeStream(out, literals, num_lit);

    Histogram histograms[numContexts];
    uint32_t p = 0;
    uint32_t literal = 0;
    for (uint32_t i = 0; i < num_seq; ++i) {
        for (uint32_t j = 0; j < literal_lengths[i]; ++j, ++p) {
            const uint8_t last = p ? block[p - 1] : previous;
            const uint8_t second = p >= 2 ? block[p - 2] : (p ? previous : second_previous);
            const uint8_t id = literalContext(last, second);
            codes[literal++] = id;
            ++histograms[id].count[block[p]];
            ++histograms[id].size;
        }
        p += match_lengths[i];
    }

    Histogram groups[numContexts];
    uint8_t map[numContexts]{};
    const uint32_t num_groups = cluster(histograms, map, groups);
    if (num_groups <= 1) {
        return plain_size;
    }

    uint32_t pos[numContexts]{};
    for (uint32_t i = 1; i < num_groups; ++i) {
        pos[i] = pos[i - 1] + groups[i - 1].size;
    }
    uint8_t sorted[maxChunkSize];
    for (uint32_t i = 0; i < num_lit; ++i) {
        sorted[pos[map[codes[i]]]++] = literals[i];
    }

    // Keep the plain stream until the full cost of the grouped alternative is known.
    constexpr uint32_t maxHeader = 6 + 1 + numContexts + 6 * numContexts;
    uint8_t candidate[maxHeader + HUF_COMPRESSBOUND(maxChunkSize)];
    candidate[6] = num_groups;
    BitWriter writer(candidate + 7);
    const uint32_t bits = std::bit_width(num_groups - 1);
    for (uint8_t group : map) {
        writer.writeBits(group, bits);
    }
    uint32_t size = 7 + writer.finish();
    for (uint32_t i = 0; i < num_groups; ++i) {
        const uint32_t count = groups[i].size;
        size += writeStream(candidate + size, sorted + pos[i] - count, count);
        if (size >= plain_size) {
            return plain_size;
        }
    }
    writeUint<3>(candidate, num_lit | groupedLiterals);
    writeUint<3>(candidate + 3, size - 6);
    std::memcpy(out, candidate, size);
    return size;
}
