/**
 * @file module.h
 * @brief Ein Port des Producers mit seiner XML: die Kamera selbst oder ein Modul auf der PC-Seite.
 */
#pragma once

#include "gentl_abi.h"
#include "nodemap.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace gtwlib {

/// @brief Ein Port mit Registerzugriff und Features aus seiner XML.
class Module {
public:
    /**
     * @brief Merkt sich den Port, die XML wird erst bei Bedarf geladen.
     * @param api      Funktionen des Producers
     * @param port     Handle des Ports
     * @param readOnly Schreiben verbieten, bei nur lesend geöffneter Kamera
     * @param writes   Zählt die Schreibzugriffe aller Module einer Kamera, siehe RegisterCache
     * @param cacheAge Höchstalter für den RegisterCache, 0 ohne Cache
     */
    Module(const gentl::Api& api, gentl::Handle port, bool readOnly, std::atomic<uint64_t>& writes, uint32_t cacheAge)
        : api(api), port(port), readOnly(readOnly), writes(writes), cacheAge(cacheAge) {}
    Module(const Module&) = delete;
    Module& operator=(const Module&) = delete;

    /**
     * @brief Liest genau size Byte.
     * @param address Adresse
     * @param data    Speicher
     * @param size    Zahl der Byte
     * @throws Failure bei Fehlern oder weniger Byte
     */
    void read(uint64_t address, void* data, size_t size) const;
    /**
     * @brief Liest für die Features: Liefert der Producer weniger Byte, wird der Rest mit Nullen gefüllt.
     *
     * Der SVS-Producer gibt bei Texten der Module nur so viele Byte zurück, wie der Text lang ist.
     * @param address Adresse
     * @param data    Speicher
     * @param size    Zahl der Byte
     * @throws Failure bei Fehlern oder gar keinem Byte
     */
    void readPadded(uint64_t address, void* data, size_t size) const;
    /**
     * @brief Schreibt genau size Byte und zählt den Schreibzugriff.
     * @param address Adresse
     * @param data    Die Daten
     * @param size    Zahl der Byte
     * @throws Failure bei Fehlern oder weniger Byte
     */
    void write(uint64_t address, const void* data, size_t size) const;
    /// @brief Die XML, beim ersten Aufruf geladen. @return Die XML
    std::string xml();

    /// @brief Zugriff auf die Features. Gesperrt, solange das Objekt lebt.
    struct Features {
        std::unique_lock<std::mutex> lock;  ///< Sperre des Moduls
        NodeMap& map;                       ///< Die Features
        /// @brief Zugriff auf die NodeMap. @return Die NodeMap
        NodeMap* operator->() const { return &map; }
    };
    /// @brief Features, beim ersten Aufruf aus der XML erzeugt. @return Gesperrter Zugriff
    Features features();
    /**
     * @brief Höchstalter des RegisterCache, auch für eine erst später erzeugte NodeMap.
     * @param maxAgeMs Höchstalter, 0 schaltet ab
     */
    void setCache(uint32_t maxAgeMs);

private:
    /// @brief URLs der XML laut Producer. @return Die URLs
    std::vector<std::string> xmlUrls() const;
    /// @brief Lädt die XML einmal, nur mit gesperrtem mutex. @return Die XML
    const std::string& loadedXml();

    const gentl::Api& api;             ///< Funktionen des Producers
    const gentl::Handle port;          ///< Handle des Ports
    const bool readOnly;               ///< Schreiben verboten
    std::atomic<uint64_t>& writes;     ///< Gemeinsamer Zähler der Schreibzugriffe
    std::mutex mutex;                  ///< Schützt XML und Features
    std::string xmlText;               ///< Geladene XML
    std::unique_ptr<NodeMap> nodeMap;  ///< Features, erst bei Bedarf erzeugt
    uint32_t cacheAge;                 ///< Höchstalter für den RegisterCache
};

}
