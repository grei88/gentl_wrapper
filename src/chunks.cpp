/**
 * @file chunks.cpp
 * @brief Zerlegung von Chunk-Daten ohne Hilfe des Producers.
 */
#include "chunks.h"

#include <algorithm>

namespace gtwlib {

std::vector<Chunk> splitChunks(const unsigned char* data, size_t size, bool bigEndian) {
    constexpr size_t trailer = 8;
    const auto read = [&](size_t at) {
        uint32_t v = 0;
        for (size_t i = 0; i < 4; ++i) v = v << 8 | data[at + (bigEndian ? i : 3 - i)];
        return v;
    };
    std::vector<Chunk> chunks;
    size_t end = size;
    while (end > 0) {
        if (end < trailer) return {};
        end -= trailer;
        const size_t length = read(end + 4);
        // Nummer und Länge 0 sind Füllbytes, keine Chunks.
        if (length > end || (length == 0 && read(end) == 0)) return {};
        end -= length;
        chunks.push_back({read(end + length), data + end, length});
    }
    std::reverse(chunks.begin(), chunks.end());
    return chunks;
}

}
