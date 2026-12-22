/**
 * @file camerafile.h
 * @brief Dateien in der Kamera über die Features der Gruppe FileAccessControl (Standard Features Naming Convention).
 */
#pragma once

#include "module.h"

#include <string>

/// @brief Interne Umsetzung der Bibliothek. Nach außen gibt es nur die C-API und gtw.hpp.
namespace gtwlib {

/**
 * @brief Eine offene Datei in der Kamera.
 *
 * Jede Operation wählt die Datei über FileSelector neu aus, weil ein anderer Thread die Auswahl inzwischen geändert haben
 * kann. Während einer Operation bleiben die Features der Kamera gesperrt.
 */
class CameraFile {
public:
    /// @brief Art des Öffnens, Werte wie #gtw_file_mode.
    enum class Mode {
        read,      ///< Lesen
        write,     ///< Schreiben
        readWrite  ///< Lesen und schreiben
    };

    /**
     * @brief Öffnet die Datei. Geschlossen wird sie nur mit close(), damit ein Fehler dabei nicht verloren geht.
     * @param camera    Das Modul der Kamera
     * @param name      Eintrag von FileSelector
     * @param mode      Art des Öffnens
     * @param timeoutMs Höchste Wartezeit je Operation
     * @throws Failure wenn die Kamera das Öffnen ablehnt
     */
    CameraFile(Module& camera, const std::string& name, Mode mode, uint32_t timeoutMs);
    /// @brief Schließt die Datei. @throws Failure wenn die Kamera das Schließen ablehnt
    void close();

    /// @brief Größe laut Feature FileSize. @return Bytes
    uint64_t size();
    /**
     * @brief Liest in Blöcken von der Größe des FileAccessBuffer.
     * @param offset Position in der Datei
     * @param data   Speicher für size Byte
     * @param size   Gewünschte Zahl der Byte
     * @param done   Zählt die gelesenen Byte, auch wenn eine Ausnahme fliegt. Am Dateiende weniger als size.
     */
    void read(uint64_t offset, unsigned char* data, size_t size, size_t& done);
    /**
     * @brief Schreibt in Blöcken von der Größe des FileAccessBuffer.
     * @param offset Position in der Datei
     * @param data   Die Daten
     * @param size   Zahl der Byte
     * @param done   Zählt die geschriebenen Byte, auch wenn eine Ausnahme fliegt
     * @throws Failure mit #GTW_ERR_FILE, wenn die Kamera weniger annimmt
     */
    void write(uint64_t offset, const unsigned char* data, size_t size, size_t& done);

    /**
     * @brief Löscht eine Datei.
     * @param camera    Das Modul der Kamera
     * @param name      Eintrag von FileSelector
     * @param timeoutMs Höchste Wartezeit
     */
    static void remove(Module& camera, const std::string& name, uint32_t timeoutMs);

private:
    Module& camera;            ///< Das Modul der Kamera
    const std::string name;    ///< Eintrag von FileSelector
    const uint32_t timeoutMs;  ///< Höchste Wartezeit je Operation
};

}
