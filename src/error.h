/**
 * @file error.h
 * @brief Fehler laufen intern als Ausnahme und werden in api.cpp in #gtw_status und Text übersetzt.
 */
#pragma once

#include "gentl_abi.h"
#include "gentl_wrapper.h"

#include <stdexcept>
#include <string>

namespace gtwlib {

/// @brief Ausnahme mit dem Fehlercode für die C-API.
struct Failure : std::runtime_error {
    /**
     * @brief Erzeugt den Fehler.
     * @param s    Fehlercode
     * @param text Beschreibung für gtw_last_error()
     */
    Failure(gtw_status s, const std::string& text) : std::runtime_error(text), status(s) {}
    gtw_status status;  ///< Fehlercode
};

/**
 * @brief Name eines GenTL-Fehlercodes.
 * @param code Fehlercode des Producers
 * @return Zum Beispiel "GC_ERR_TIMEOUT"
 */
const char* errorName(gentl::Error code);

/**
 * @brief Übersetzt einen GenTL-Fehlercode.
 * @param code Fehlercode des Producers
 * @return Passender Wert für die C-API
 */
gtw_status statusFromGenTL(gentl::Error code);

/**
 * @brief Wirft Failure, wenn ein Aufruf des Producers nicht geklappt hat. Hängt den Text aus GCGetLastError an.
 *
 * Muss im selben Thread direkt nach dem Aufruf kommen, weil der Producer den Fehlertext je Thread speichert.
 *
 * @param api  Funktionen des Producers
 * @param rc   Ergebnis des Aufrufs
 * @param what Name des Aufrufs für den Fehlertext
 */
void check(const gentl::Api& api, gentl::Error rc, const char* what);

}
