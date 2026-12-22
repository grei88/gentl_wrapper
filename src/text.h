/**
 * @file text.h
 * @brief Texte in UTF-8 umwandeln und sicher kopieren.
 */
#pragma once

#include <string>

namespace gtwlib {

/**
 * @brief Wandelt einen Text des Producers in UTF-8 um.
 *
 * Producer liefern je nach Hersteller ASCII, UTF-8 oder Latin-1. Gültiges UTF-8 bleibt, alles andere gilt als Latin-1.
 *
 * @param s Der Text
 * @return Der Text in UTF-8
 */
std::string toUtf8(const std::string& s);

/**
 * @brief Kopiert einen Text und kürzt ihn, ohne ein UTF-8-Zeichen zu zerteilen. Das Ergebnis endet immer mit 0.
 * @param s    Der Text
 * @param out  Ziel
 * @param size Größe des Ziels, größer als 0
 */
void copyText(const std::string& s, char* out, size_t size);

}
