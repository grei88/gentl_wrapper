/**
 * @file chunks.h
 * @brief Chunk-Daten: Zusatzangaben, die die Kamera mit dem Bild überträgt.
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace gtwlib {

/// @brief Ein Chunk innerhalb eines Buffers.
struct Chunk {
    uint64_t id = 0;                      ///< ChunkID laut Kamera
    const unsigned char* data = nullptr;  ///< Anfang der Daten im Buffer
    size_t size = 0;                      ///< Länge in Byte
};

/**
 * @brief Zerlegt einen Buffer ohne Hilfe des Producers.
 *
 * Hinter jedem Chunk stehen Nummer und Länge mit je 4 Byte, gelesen wird deshalb von hinten.
 *
 * @param data      Anfang des Buffers
 * @param size      Gefüllte Länge
 * @param bigEndian true bei GigE Vision, false bei USB3 Vision
 * @return Die Chunks von vorn nach hinten. Leer, wenn die Zerlegung nicht genau aufgeht, der Buffer also keine
 *         Chunk-Daten enthält.
 */
std::vector<Chunk> splitChunks(const unsigned char* data, size_t size, bool bigEndian);

}
