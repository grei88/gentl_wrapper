/**
 * @file unzip.h
 * @brief Entpacken von ZIP-Dateien im Speicher. Kapselt miniz, damit dessen Symbole nicht nach außen sichtbar sind.
 */
#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Sucht im ZIP die erste Datei, die einen Text enthält, und entpackt sie.
 * @param zip       Die ZIP-Datei im Speicher
 * @param zip_size  Ihre Länge
 * @param needle    Gesuchter Text, zum Beispiel "<RegisterDescription"
 * @param max_size  Größere Dateien werden übersprungen
 * @param size      Länge des Ergebnisses
 * @param broken    1, wenn kein gültiges ZIP vorliegt, sonst 0
 * @return Der Inhalt, freigeben mit gtw_unzip_free(), oder NULL
 */
char* gtw_unzip_find(const void* zip, size_t zip_size, const char* needle, size_t max_size, size_t* size, int* broken);

/**
 * @brief Gibt ein Ergebnis von gtw_unzip_find() frei.
 * @param data Das Ergebnis, NULL ist erlaubt
 */
void gtw_unzip_free(char* data);

#ifdef __cplusplus
}
#endif
