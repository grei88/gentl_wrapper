/**
 * @file producer.h
 * @brief System, Interfaces und Kameras eines geladenen Producers.
 */
#pragma once

#include "library.h"
#include "events.h"
#include "module.h"
#include "stream.h"

#include <array>
#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace gtwlib {

/// @brief Eine gefundene Kamera.
struct CameraEntry {
    std::string interfaceId;  ///< ID des Interfaces, unverändert vom Producer
    std::string id;           ///< ID der Kamera, unverändert vom Producer
    std::string vendor;       ///< Hersteller in UTF-8, leer wenn unbekannt
    std::string model;        ///< Modell
    std::string serial;       ///< Seriennummer
    std::string version;      ///< Firmware-Version
    std::string userName;     ///< Vom Benutzer vergebener Name
    std::string displayName;  ///< Anzeigename
    std::string tlType;       ///< Technik
    int32_t accessStatus = gentl::statusUnknown;  ///< DEVICE_ACCESS_STATUS
};

/**
 * @brief Ein initialisierter Producer mit offenem System.
 *
 * Pro .cti gibt es genau eine Instanz im Prozess, weil der Standard GCInitLib und TLOpen nur einmal erlaubt.
 * Sie lebt, solange ein System oder eine Kamera sie braucht.
 */
class Producer {
public:
    /**
     * @brief Lädt und initialisiert einen Producer oder liefert die schon vorhandene Instanz.
     * @param utf8Path Pfad der .cti in UTF-8
     * @return Die Instanz
     * @throws Failure wenn Laden, GCInitLib oder TLOpen scheitern
     */
    static std::shared_ptr<Producer> open(const std::string& utf8Path);
    /// @brief Schließt Interfaces und System, ruft GCCloseLib auf.
    ~Producer();
    Producer(const Producer&) = delete;
    Producer& operator=(const Producer&) = delete;

    /**
     * @brief Sucht Kameras an allen Interfaces. Interfaces mit Fehlern werden übersprungen.
     * @param timeoutMs Wartezeit je Interface
     * @return Die Kameras
     * @throws Failure wenn kein Interface nutzbar ist
     */
    std::vector<CameraEntry> enumerate(uint64_t timeoutMs);
    /// @brief Handles einer geöffneten Kamera.
    struct OpenDevice {
        gentl::Handle iface;   ///< Interface
        gentl::Handle device;  ///< Device-Modul
    };
    /**
     * @brief Öffnet eine Kamera.
     * @param camera Die Kamera
     * @param access DEVICE_ACCESS_FLAGS
     * @return Die Handles
     */
    OpenDevice openDevice(const CameraEntry& camera, int32_t access);
    /// @brief Handle des Systems. @return Das Handle
    gentl::Handle systemHandle() const { return system; }
    /**
     * @brief Eine Angabe des Systems als Text.
     * @param cmd TL_INFO_CMD
     * @return Der Text in UTF-8, leer wenn der Producer ihn nicht liefert
     */
    std::string info(gentl::Cmd cmd) const;
    /// @brief Funktionen des Producers. @return Die Funktionen
    const gentl::Api& api() const { return lib.api; }

private:
    /// @brief Initialisiert den Producer. @param library Die geladene .cti
    explicit Producer(const Library& library);
    /// @brief Öffnet ein Interface einmal und hält es offen. @param id ID @return Das Handle
    gentl::Handle openInterface(const std::string& id);

    Library lib;                     ///< Die geladene .cti
    gentl::Handle system = nullptr;  ///< System-Modul
    std::mutex mutex;                ///< Schützt Listen und offene Interfaces
    std::map<std::string, gentl::Handle> interfaces;  ///< Offene Interfaces über ihre ID
};

/// @brief Module einer Kamera, Werte wie #gtw_module.
enum class ModuleId {
    camera = 0,  ///< Die Kamera selbst
    system = 1,  ///< System-Modul
    iface = 2,   ///< Interface-Modul
    device = 3,  ///< Device-Modul
    stream = 4   ///< Datenstrom
};

/// @brief Offene Kamera mit den Modulen des Producers, über die sie erreichbar ist. Schließt sich selbst.
class Camera {
public:
    /**
     * @brief Öffnet die Kamera.
     * @param producer Der Producer
     * @param entry    Die Kamera
     * @param access   DEVICE_ACCESS_FLAGS
     */
    Camera(std::shared_ptr<Producer> producer, const CameraEntry& entry, int32_t access);
    /// @brief Schließt Events, Datenstrom und Kamera.
    ~Camera();
    Camera(const Camera&) = delete;
    Camera& operator=(const Camera&) = delete;

    /// @brief Höchstalter des Cache für alle Module, auch den später geöffneten Datenstrom. @param maxAgeMs 0 schaltet ab
    void setCache(uint32_t maxAgeMs);
    /// @brief Ein Modul. Beim Datenstrom wird dieser bei Bedarf geöffnet. @param id Das Modul @return Das Modul
    Module& module(ModuleId id);

    /// @brief Der Benutzer hat die Paketgröße selbst eingestellt, beim Start nicht mehr anpassen.
    void keepPacketSize() { packetSizeChosen = true; }

    /// @brief Empfang der Events. @return Die Events
    Events& events() { return *cameraEvents; }

    /// @brief Der Datenstrom, beim ersten Aufruf geöffnet. @return Der Datenstrom
    Stream& stream();
    /// @brief Der Datenstrom, falls schon geöffnet. @return Der Datenstrom oder nullptr
    Stream* openStream();

private:
    /// @brief Führt Stream:GVSPAdjustPacketSize einmal aus, falls vorhanden und vom Benutzer nicht anders gewünscht.
    void adjustPacketSize();

    std::shared_ptr<Producer> producer;  ///< Der Producer
    const gentl::Api& api;               ///< Seine Funktionen
    gentl::Handle device = nullptr;      ///< Device-Modul
    std::array<std::unique_ptr<Module>, 5> modules;  ///< Module nach ModuleId
    std::atomic<bool> packetSizeChosen{false};       ///< Paketgröße nicht mehr anpassen
    std::atomic<uint64_t> writes{0};     ///< Schreibzugriffe aller Module
    std::mutex streamMutex;              ///< Schützt Datenstrom, sein Modul und cacheAge
    uint32_t cacheAge = 0;               ///< Höchstalter für den Cache
    std::unique_ptr<Stream> dataStream;  ///< Datenstrom, erst bei Bedarf
    std::unique_ptr<Events> cameraEvents;  ///< Empfang der Events
};

}
