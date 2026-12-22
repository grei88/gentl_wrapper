/**
 * @file stream.h
 * @brief Bildaufnahme über den ersten Datenstrom einer Kamera.
 */
#pragma once

#include "error.h"
#include "gentl_abi.h"
#include "gentl_wrapper.h"
#include "nodemap.h"

#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace gtwlib {
class Stream;
}

/// @brief Ein angemeldeter Buffer, zugleich das Handle der C-API für das Bild darin.
struct gtw_frame {
    gtwlib::Stream* stream = nullptr;        ///< Datenstrom des Buffers
    gtwlib::gentl::Handle handle = nullptr;  ///< BUFFER_HANDLE
    std::vector<unsigned char> memory;       ///< Eigener Speicher, leer wenn der Producer ihn stellt
    bool borrowed = false;                   ///< Gerade beim Benutzer
    gtw_frame_info info{};                   ///< Angaben zum letzten Bild
    const unsigned char* base = nullptr;     ///< Anfang des Buffers
    size_t filled = 0;                       ///< Gefüllte Länge
};

namespace gtwlib {

/**
 * @brief Zahl der Bilder, die zwischen zwei Bildnummern fehlen.
 * @param previous Nummer des vorigen Bilds
 * @param current  Nummer dieses Bilds
 * @return Fehlende Bilder. 16-Bit-Zähler (GigE Vision) springen von 65535 auf 1, ein Neubeginn zählt 0.
 */
uint64_t missingFrames(uint64_t previous, uint64_t current);

/**
 * @brief Datenstrom mit Buffern, Start und Stop.
 *
 * Gewartet wird in Abschnitten von 50 ms statt mit EventKill, weil EventKill laut Standard auf den nächsten Aufruf
 * nachwirkt, wenn gerade niemand wartet. Es empfängt immer nur ein Thread, damit sich Bilder nicht überholen.
 */
class Stream {
public:
    /// @brief Führt eine Aktion mit gesperrter NodeMap der Kamera aus.
    using WithFeatures = std::function<void(const std::function<void(NodeMap&)>&)>;

    /**
     * @brief Öffnet den ersten Datenstrom und meldet das Event für neue Bilder an.
     * @param api          Funktionen des Producers
     * @param device       Device-Modul
     * @param withFeatures Zugriff auf die Features der Kamera
     * @param prepare      Läuft vor jedem Start, bevor Einstellungen gesperrt werden
     */
    Stream(const gentl::Api& api, gentl::Handle device, WithFeatures withFeatures, std::function<void()> prepare);
    /// @brief Bricht eine laufende Aufnahme ab, auch wenn noch Bilder ausgeliehen sind, und schließt den Datenstrom.
    ~Stream();
    Stream(const Stream&) = delete;
    Stream& operator=(const Stream&) = delete;

    /// @brief Startet die Aufnahme. @param bufferCount Zahl der Buffer, 0 Voreinstellung @throws Failure, nach Aufräumen
    void start(uint32_t bufferCount);
    /// @brief Stoppt die Aufnahme. @throws Failure mit #GTW_ERR_BUSY bei ausgeliehenen Bildern oder dem ersten Fehler beim Aufräumen
    void stop();
    /**
     * @brief Wartet auf das nächste Bild.
     * @param timeoutMs Höchste Wartezeit, #GTW_INFINITE unbegrenzt
     * @return Das Bild, ausgeliehen bis release()
     */
    gtw_frame* wait(uint32_t timeoutMs);
    /// @brief Beendet ein laufendes oder das nächste wait() mit #GTW_ERR_ABORTED.
    void cancelWait();
    /// @brief Gibt ein Bild zurück. Fehler meldet das nächste wait(). @param frame Das Bild
    void release(gtw_frame* frame);
    /**
     * @brief Chunks eines Bilds, vom Producer oder selbst zerlegt.
     * @param frame Das Bild
     * @return Die Chunks
     */
    std::vector<Chunk> chunks(const gtw_frame& frame) const;
    /**
     * @brief Führt action so aus, dass sich Chunk-Features auf dieses Bild beziehen.
     * @param frame  Das Bild
     * @param action Aufruf mit der gesperrten NodeMap
     */
    void withChunks(const gtw_frame& frame, const std::function<void(NodeMap&)>& action) const;
    /// @brief Handle des Datenstroms, zugleich sein Port. @return Das Handle
    gentl::Handle handle() const { return stream; }

private:
    /// @brief Werte für Producer, die sie nicht je Bild liefern. Während der Aufnahme gesperrt, also konstant.
    struct Format {
        uint64_t width = 0;        ///< Width
        uint64_t height = 0;       ///< Height
        uint64_t pixelFormat = 0;  ///< PixelFormat
    };

    /// @brief Größe eines Bilds laut Producer oder Feature PayloadSize. @return Bytes
    size_t payloadSize();
    /// @brief Meldet Buffer an und reiht sie ein. @param count Anzahl @param size Größe
    void announce(uint32_t count, size_t size);
    /// @brief Räumt alles auf, jeder Schritt auch nach Fehlern. @return Der erste Fehler oder nullptr
    std::unique_ptr<Failure> shutDown();
    /// @brief Setzt TLParamsLocked, falls vorhanden. @param locked Der Wert
    void lockParameters(bool locked);
    /// @brief Führt einen Befehl der Kamera aus, ohne zu warten. @param name Name
    void command(const char* name);
    /// @brief Liest die Angaben eines gefüllten Buffers. @param frame Der Buffer
    void readInfo(gtw_frame& frame) const;
    /**
     * @brief Eine Angabe des Datenstroms.
     * @param cmd   STREAM_INFO_CMD
     * @param value Der Wert, unverändert bei Fehlern
     * @return false, wenn der Producer sie nicht liefert
     */
    template <class T>
    bool streamInfo(gentl::Cmd cmd, T& value) const;
    /**
     * @brief Eine Angabe eines Buffers.
     * @param buffer Der Buffer
     * @param cmd    BUFFER_INFO_CMD
     * @param value  Der Wert, unverändert bei Fehlern
     * @return false, wenn der Producer sie nicht liefert
     */
    template <class T>
    bool bufferInfo(gentl::Handle buffer, gentl::Cmd cmd, T& value) const;

    const gentl::Api& api;           ///< Funktionen des Producers
    WithFeatures withFeatures;       ///< Zugriff auf die Features der Kamera
    std::function<void()> prepare;   ///< Läuft vor jedem Start
    gentl::Handle stream = nullptr;  ///< Datenstrom
    gentl::Handle event = nullptr;   ///< Event für neue Bilder

    std::mutex control;              ///< Start und Stop nacheinander
    bool hostStarted = false;        ///< DSStartAcquisition aufgerufen
    bool cameraStarted = false;      ///< AcquisitionStart ausgeführt
    bool parametersLocked = false;   ///< TLParamsLocked gesetzt
    Format format;                   ///< Format aus den Features

    std::mutex mutex;                ///< Schützt alles Folgende
    std::condition_variable idle;    ///< waiting oder receiving hat sich geändert
    std::vector<std::unique_ptr<gtw_frame>> frames;  ///< Angemeldete Buffer
    bool running = false;            ///< Aufnahme läuft
    bool cancelled = false;          ///< cancelWait() wartet auf ein wait()
    bool receiving = false;          ///< Ein Thread wartet gerade auf den Producer
    int waiting = 0;                 ///< Threads in wait()
    size_t borrowed = 0;             ///< Ausgeliehene Bilder
    bool hasPrevious = false;        ///< previousId gilt
    uint64_t previousId = 0;         ///< Bildnummer des vorigen Bilds
    std::string releaseProblem;      ///< Fehler beim Zurückgeben, meldet das nächste wait()
};

}
