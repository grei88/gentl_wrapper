/**
 * @file xmlsource.h
 * @brief Holt die Kamera-XML über die URLs des Ports. Kennt den Producer nur über eine Lesefunktion.
 */
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace gtwlib {

/// @brief Zerlegte URL einer XML nach GenTL-Standard, Abschnitt 4.1.2.
struct XmlUrl {
    /// @brief Ort der XML.
    enum class Kind {
        local,       ///< Im Speicher des Ports, "local:Name;Adresse;Länge"
        file,        ///< Als Datei auf diesem PC, "file:///Pfad"
        unsupported  ///< Anderes, zum Beispiel http
    } kind = Kind::unsupported;  ///< Ort der XML
    std::string path;            ///< Bei file: Pfad in UTF-8
    uint64_t address = 0;        ///< Bei local: Adresse
    uint64_t length = 0;         ///< Bei local: Länge
};

/**
 * @brief Zerlegt eine URL.
 * @param url Die URL, Groß- und Kleinschreibung des Schemas zählt nicht
 * @return Die Teile, Kind::unsupported bei unbekannten oder fehlerhaften URLs
 */
XmlUrl parseXmlUrl(const std::string& url);

/// @brief Liest size Byte ab address aus dem Port, wirft Failure bei Fehlern.
using ReadMemory = std::function<void(uint64_t address, void* data, size_t size)>;

/**
 * @brief Lädt die XML über die erste URL, hinter der eine GenICam-XML steckt, gezippt oder nicht.
 * @param urls Alle URLs des Ports
 * @param read Lesefunktion des Ports
 * @return Die entpackte XML
 * @throws Failure mit allen Gründen, wenn keine URL taugt
 */
std::string loadXml(const std::vector<std::string>& urls, const ReadMemory& read);

/**
 * @brief Entpackt bei Bedarf und prüft, dass es eine GenICam-XML ist.
 * @param data XML oder ZIP
 * @return Die XML ohne Nullen am Ende
 * @throws Failure mit #GTW_ERR_INVALID_DATA
 */
std::string unpackXml(std::string data);

}
