/**
 * @file library.h
 * @brief Lädt eine .cti zur Laufzeit. Das ist die einzige dynamische Bibliothek des Projekts.
 */
#pragma once

#include "gentl_abi.h"

#include <filesystem>

namespace gtwlib {

/// @brief Eine geladene .cti mit ihren Funktionen.
struct Library {
    void* handle = nullptr;  ///< Handle des Betriebssystems, gleich für jedes weitere Laden derselben Datei
    gentl::Api api;          ///< Funktionen des Producers
};

/**
 * @brief Lädt einen Producer.
 *
 * Bei Erfolg bleibt die .cti bis zum Prozessende geladen, weil manche Producer das Entladen nicht vertragen.
 *
 * @param file Pfad der .cti
 * @return Handle und Funktionen
 * @throws Failure mit #GTW_ERR_NOT_FOUND oder #GTW_ERR_LOAD, auch wenn Pflichtfunktionen fehlen
 */
Library loadProducer(const std::filesystem::path& file);

}
