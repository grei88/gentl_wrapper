/**
 * @file registercache.h
 * @brief Zuletzt gelesene Registerinhalte, siehe gtw_set_cache(). Ohne setMaxAge() ausgeschaltet.
 *
 * Jeder Schreibzugriff auf irgendein Modul der Kamera verwirft alles. Das ist gröber als die Angaben zu pInvalidator in
 * der XML, aber auch dann richtig, wenn die XML eine Abhängigkeit verschweigt.
 */
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <utility>
#include <vector>

namespace gtwlib {

/// @brief Zwischenspeicher für Registerinhalte eines Moduls.
class RegisterCache {
public:
    /// @brief Höchstalter ohne Grenze, entspricht #GTW_INFINITE.
    static constexpr uint32_t unlimited = 0xFFFFFFFFu;

    using Bytes = std::vector<unsigned char>;   ///< Registerinhalt
    using Key = std::pair<uint64_t, size_t>;    ///< Adresse und Länge

    /**
     * @brief Ausgeschalteter Cache.
     * @param writes Zählt die Schreibzugriffe aller Module. Ändert er sich, ist alles Gespeicherte ungültig.
     * @param now    Liefert die Zeit in Millisekunden
     */
    RegisterCache(const std::atomic<uint64_t>& writes, std::function<int64_t()> now) : writes(writes), now(std::move(now)) {}

    /**
     * @brief Setzt das Höchstalter und verwirft alles.
     * @param ms Höchstalter, 0 schaltet ab, #unlimited ohne Grenze
     */
    void setMaxAge(uint32_t ms) {
        maxAge = ms;
        entries.clear();
    }
    /// @brief Ob der Cache eingeschaltet ist. @return true bei Höchstalter größer 0
    bool enabled() const { return maxAge != 0; }

    /**
     * @brief Sucht einen gespeicherten Inhalt.
     * @param key         Adresse und Länge
     * @param pollingTime Angabe PollingTime der XML in ms, 0 ohne Angabe
     * @return Der Inhalt oder nullptr, wenn keiner da ist oder er zu alt ist. Gilt bis zum nächsten Aufruf.
     */
    const Bytes* find(const Key& key, int64_t pollingTime) {
        if (!enabled()) return nullptr;
        if (writes != generation) entries.clear();
        const auto it = entries.find(key);
        if (it == entries.end()) return nullptr;
        const int64_t age = now() - it->second.time;
        if ((maxAge != unlimited && age >= maxAge) || (pollingTime > 0 && age >= pollingTime)) return nullptr;
        return &it->second.bytes;
    }

    /// @brief Stand von Zähler und Zeit vor einem Lesezugriff.
    struct Ticket {
        uint64_t generation;  ///< Stand des Zählers der Schreibzugriffe
        int64_t time;         ///< Zeit in ms
    };
    /**
     * @brief Vor dem Lesen von der Kamera aufrufen und an store() übergeben.
     *
     * So zählt ein Wert nicht als neuer, als er ist, und ein Schreibzugriff während des Lesens verwirft ihn.
     *
     * @return Stand von Zähler und Zeit
     */
    Ticket begin() const { return {writes, enabled() ? now() : 0}; }

    /**
     * @brief Speichert einen gelesenen Inhalt. Zu große Inhalte werden nicht gespeichert.
     * @param key    Adresse und Länge
     * @param bytes  Der Inhalt
     * @param ticket Ergebnis von begin() vor dem Lesen
     */
    void store(const Key& key, const Bytes& bytes, const Ticket& ticket) {
        if (!enabled() || bytes.size() > maxBytes) return;
        if (ticket.generation != generation || entries.size() >= maxEntries) {
            entries.clear();
            generation = ticket.generation;
        }
        entries[key] = {bytes, ticket.time};
    }

private:
    static constexpr size_t maxBytes = 4096;     ///< Größere Register werden nicht gespeichert
    static constexpr size_t maxEntries = 10000;  ///< Darüber wird alles verworfen

    /// @brief Ein gespeicherter Inhalt.
    struct Entry {
        Bytes bytes;   ///< Der Inhalt
        int64_t time;  ///< Zeit vor dem Lesen
    };
    const std::atomic<uint64_t>& writes;  ///< Zähler der Schreibzugriffe aller Module
    std::function<int64_t()> now;         ///< Zeit in ms
    uint32_t maxAge = 0;                  ///< Höchstalter, 0 aus
    uint64_t generation = 0;              ///< Stand von writes, zu dem alle Einträge gehören
    std::map<Key, Entry> entries;         ///< Die gespeicherten Inhalte
};

}
