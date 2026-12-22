/**
 * @file events.h
 * @brief Events der Kamera, zum Beispiel "Belichtung beendet".
 */
#pragma once

#include "gentl_abi.h"

#include <condition_variable>
#include <mutex>
#include <vector>

namespace gtwlib {

/// @brief Ein empfangenes Event.
struct CameraEvent {
    uint64_t id = 0;                  ///< Nummer laut Kamera
    std::vector<unsigned char> data;  ///< Entspricht dem Event-Port in der XML ab Adresse 0
};

/**
 * @brief Empfang der Events über EVENT_REMOTE_DEVICE am Device-Modul.
 *
 * Gewartet wird in kurzen Abschnitten statt mit EventKill, siehe Stream. Es empfängt immer nur ein Thread.
 */
class Events {
public:
    /**
     * @brief Bereitet den Empfang vor, angemeldet wird erst mit start().
     * @param api    Funktionen des Producers
     * @param device Handle des Device-Moduls
     */
    Events(const gentl::Api& api, gentl::Handle device) : api(api), device(device) {}
    /// @brief Beendet wartende Threads und meldet ab.
    ~Events();
    Events(const Events&) = delete;
    Events& operator=(const Events&) = delete;

    /// @brief Meldet beim Producer an. Ein zweiter Aufruf ändert nichts. @throws Failure ohne Unterstützung des Producers
    void start();
    /// @brief Meldet ab und bricht wartende Threads mit #GTW_ERR_ABORTED ab.
    void stop();
    /**
     * @brief Wartet auf das nächste Event.
     * @param timeoutMs Höchste Wartezeit, #GTW_INFINITE unbegrenzt
     * @return Das Event
     * @throws Failure mit #GTW_ERR_TIMEOUT, #GTW_ERR_ABORTED oder #GTW_ERR_NOT_RUNNING
     */
    CameraEvent wait(uint32_t timeoutMs);

private:
    /// @brief Meldet ab, nur mit gesperrtem control.
    void end();
    /**
     * @brief Liest Nummer und Daten aus den Rohdaten des Producers.
     * @param raw  Puffer von EventGetData
     * @param size Gefüllte Länge
     * @return Das Event
     */
    CameraEvent parse(const std::vector<unsigned char>& raw, size_t size) const;

    const gentl::Api& api;          ///< Funktionen des Producers
    const gentl::Handle device;     ///< Device-Modul
    gentl::Handle event = nullptr;  ///< Angemeldetes Event, nullptr ohne start()
    size_t maxSize = 0;             ///< Größe des Puffers für EventGetData

    std::mutex control;  ///< Start und Stop nacheinander
    std::mutex receive;  ///< Ein Thread holt ab
    std::mutex mutex;    ///< Schützt alles Folgende
    std::condition_variable idle;  ///< Meldet, dass waiting gesunken ist
    bool running = false;          ///< Zwischen start() und stop()
    int waiting = 0;               ///< Threads in wait()
};

}
