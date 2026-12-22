/**
 * @file gtw.hpp
 * @brief C++-Schnittstelle zu gentl_wrapper: nur diese Datei einbinden und gegen gentl_wrapper linken, oder mit
 *        GTW_DYNAMIC die gtw.dll zur Laufzeit laden.
 *
 * @code
 * gtw::Camera cam = gtw::open("GEV||");  // Producer|Interface|Kamera, leere Teile passen auf alles
 * cam.set("ExposureTime", 5000.0);
 * gtw::Image img = cam.grab();           // startet die Aufnahme beim ersten Mal selbst
 * img.savePgm("bild.pgm");
 * @endcode
 *
 * - Fehler kommen als gtw::Error (abgeleitet von std::runtime_error) mit dem Text aus gtw_last_error().
 * - gtw::Camera, gtw::Image und gtw::File geben ihre Ressourcen selbst frei. Sie lassen sich verschieben, nicht kopieren.
 * - Ein gtw::Image aus gtw::Camera::grab() gehört zur Kamera: vor dieser freigeben, oder mit gtw::Image::copy() eine
 *   eigenständige Kopie machen.
 * - Threads wie bei der C-API: verschiedene Objekte gleichzeitig, dasselbe Objekt nur mit eigener Absicherung.
 * - Verlangt C++17.
 *
 * Mit dem Define `GTW_DYNAMIC` wird nichts gelinkt, das geht auch mit MinGW. Die gtw.dll (Linux: libgtw.so) lädt sich beim
 * ersten Aufruf von selbst, sie gehört neben das Programm. Einen anderen Ort nennt gtw::loadLibrary(). Das Define muss
 * im ganzen Projekt gleich sein, also in den Projekteinstellungen stehen. Die Funktionen der C-API heißen dann
 * `gtw::gtw_read()` statt `gtw_read()`.
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef GTW_HPP
#define GTW_HPP

#include "gentl_wrapper.h"

#include <algorithm>
#ifdef GTW_DYNAMIC
#include <atomic>
#endif
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#ifdef GTW_DYNAMIC
/// @cond
#ifdef _WIN32
// Selbst deklariert wie in windows.h, damit deren Makros und Namen nicht in jedes Programm kommen.
struct HINSTANCE__;
namespace gtw::detail {
extern "C" {
__declspec(dllimport) HINSTANCE__* __stdcall LoadLibraryW(const wchar_t* file);
__declspec(dllimport) long long(__stdcall* __stdcall GetProcAddress(HINSTANCE__* module, const char* name))();
__declspec(dllimport) unsigned long __stdcall GetLastError();
}
}
#else
#include <dlfcn.h>
#endif
/// @endcond
#endif

/// @brief C++-Schnittstelle über der C-API aus gentl_wrapper.h.
namespace gtw {

/// @brief Fehler der Bibliothek mit Code und Text.
class Error : public std::runtime_error {
public:
    /**
     * @brief Erzeugt den Fehler.
     * @param status Fehlercode, siehe #gtw_status
     * @param text   Beschreibung
     */
    Error(gtw_status status, const std::string& text) : std::runtime_error(text), code(status) {}
    /// @brief Fehlercode, zum Beispiel #GTW_ERR_TIMEOUT. @return Der Code
    gtw_status status() const { return code; }

private:
    gtw_status code;  ///< Fehlercode
};

#ifdef GTW_DYNAMIC

/// @brief Laden der gtw.dll, nicht zur direkten Verwendung.
namespace detail {

static_assert(sizeof(void*) == 8, "gtw.dll is 64-bit only");

/// @brief Die geladene Bibliothek, nullptr vor dem Laden. Sie bleibt bis zum Programmende geladen.
inline std::atomic<void*> library{nullptr};

/**
 * @brief Sucht eine Funktion.
 * @param module Die Bibliothek
 * @param name   Name der Funktion
 * @return Ihre Adresse, nullptr wenn es sie nicht gibt
 */
inline void* findSymbol(void* module, const char* name) {
#ifdef _WIN32
    return reinterpret_cast<void*>(GetProcAddress(static_cast<HINSTANCE__*>(module), name));
#else
    return dlsym(module, name);
#endif
}

}

/**
 * @brief Lädt die gtw.dll, nur mit `GTW_DYNAMIC`.
 *
 * Der Aufruf ist nur nötig, wenn sie nicht neben dem Programm liegt oder ein Fehler früh auffallen soll. Ohne
 * Verzeichnis im Namen gilt die Suchreihenfolge des Betriebssystems. Ist schon eine geladen, ändert der Aufruf nichts.
 *
 * @param file Pfad der Bibliothek
 * @throws Error mit #GTW_ERR_LOAD, wenn sie fehlt oder nicht zu dieser Headerdatei passt. Ein neuer Versuch ist möglich
 */
#ifdef _WIN32
inline void loadLibrary(std::filesystem::path file = "gtw.dll") {
#else
inline void loadLibrary(std::filesystem::path file = "libgtw.so") {
#endif
    if (detail::library.load()) return;
    file.make_preferred();
    const auto utf8 = file.u8string();
    const std::string name(utf8.begin(), utf8.end());
#ifdef _WIN32
    void* module = detail::LoadLibraryW(file.c_str());
    if (!module) {
        const unsigned long code = detail::GetLastError();
        const char* hint = code == 126 ? ", the file or a DLL it requires is missing" : code == 193 ? ", not a 64-bit DLL" : "";
        throw Error(GTW_ERR_LOAD, name + " cannot be loaded (Windows error " + std::to_string(code) + hint + ")");
    }
#else
    void* module = dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!module) {
        const char* reason = dlerror();
        throw Error(GTW_ERR_LOAD, name + " cannot be loaded: " + (reason ? reason : "unknown reason"));
    }
#endif
    const auto version = reinterpret_cast<decltype(&::gtw_version)>(detail::findSymbol(module, "gtw_version"));
    if (!version) throw Error(GTW_ERR_LOAD, name + " is not the gentl_wrapper library");
    if (version() >> 16 != GTW_VERSION_MAJOR) throw Error(GTW_ERR_LOAD, name + " has a different major version than gtw.hpp");
    detail::library = module;  // gleichzeitige Aufrufe erhalten vom Betriebssystem dieselbe Bibliothek
}

namespace detail {

template <class F>
class Function;

/// @brief Eine Funktion der C-API, wird beim ersten Aufruf in der gtw.dll gesucht.
template <class R, class... A>
class Function<R(A...)> {
public:
    /**
     * @brief Merkt sich nur den Namen.
     * @param name Name der Funktion
     */
    constexpr explicit Function(const char* name) : name(name) {}
    /**
     * @brief Ruft die Funktion auf und lädt vorher bei Bedarf die Bibliothek.
     * @param args Argumente der Funktion
     * @return Ihr Ergebnis
     * @throws Error mit #GTW_ERR_LOAD, wenn die Bibliothek oder die Funktion fehlt
     */
    R operator()(A... args) {
        auto f = address.load();
        if (!f) {
            loadLibrary();
            f = reinterpret_cast<R (*)(A...)>(findSymbol(library, name));
            if (!f) throw Error(GTW_ERR_LOAD, std::string(name) + " is missing in the loaded gtw.dll, which is older than gtw.hpp");
            address = f;
        }
        return f(args...);
    }

private:
    const char* name;                          ///< Name der Funktion
    std::atomic<R (*)(A...)> address{nullptr}; ///< Adresse nach dem ersten Aufruf
};

}

/// @cond
// Verdecken im Namensraum gtw die gleichnamigen Funktionen aus gentl_wrapper.h. Der übrige Code ist dadurch in beiden
// Varianten gleich. Es müssen Objekte sein: Bei Funktionen fände der Compiler über die Argumente auch die globalen.
#define GTW_FUNCTION(name) inline detail::Function<decltype(::name)> name{#name};
GTW_FUNCTION(gtw_version)
GTW_FUNCTION(gtw_last_error)
GTW_FUNCTION(gtw_system_open)
GTW_FUNCTION(gtw_system_close)
GTW_FUNCTION(gtw_system_refresh)
GTW_FUNCTION(gtw_system_camera_info)
GTW_FUNCTION(gtw_system_get_info)
GTW_FUNCTION(gtw_camera_open)
GTW_FUNCTION(gtw_camera_close)
GTW_FUNCTION(gtw_read)
GTW_FUNCTION(gtw_write)
GTW_FUNCTION(gtw_camera_xml)
GTW_FUNCTION(gtw_feature_count)
GTW_FUNCTION(gtw_feature_by_index)
GTW_FUNCTION(gtw_feature_by_name)
GTW_FUNCTION(gtw_enum_entry_at)
GTW_FUNCTION(gtw_module_feature_count)
GTW_FUNCTION(gtw_module_feature_by_index)
GTW_FUNCTION(gtw_category_count)
GTW_FUNCTION(gtw_category_by_index)
GTW_FUNCTION(gtw_selected_count)
GTW_FUNCTION(gtw_selected_by_index)
GTW_FUNCTION(gtw_get_int)
GTW_FUNCTION(gtw_set_int)
GTW_FUNCTION(gtw_get_float)
GTW_FUNCTION(gtw_set_float)
GTW_FUNCTION(gtw_get_bool)
GTW_FUNCTION(gtw_set_bool)
GTW_FUNCTION(gtw_get_string)
GTW_FUNCTION(gtw_set_string)
GTW_FUNCTION(gtw_get_data)
GTW_FUNCTION(gtw_set_data)
GTW_FUNCTION(gtw_execute)
GTW_FUNCTION(gtw_set_cache)
GTW_FUNCTION(gtw_start)
GTW_FUNCTION(gtw_wait_frame)
GTW_FUNCTION(gtw_cancel_wait)
GTW_FUNCTION(gtw_frame_get_info)
GTW_FUNCTION(gtw_frame_release)
GTW_FUNCTION(gtw_stop)
GTW_FUNCTION(gtw_frame_chunk_count)
GTW_FUNCTION(gtw_frame_chunk_at)
GTW_FUNCTION(gtw_frame_get_int)
GTW_FUNCTION(gtw_frame_get_float)
GTW_FUNCTION(gtw_frame_get_bool)
GTW_FUNCTION(gtw_frame_get_string)
GTW_FUNCTION(gtw_start_events)
GTW_FUNCTION(gtw_wait_event)
GTW_FUNCTION(gtw_stop_events)
GTW_FUNCTION(gtw_file_open)
GTW_FUNCTION(gtw_file_size)
GTW_FUNCTION(gtw_file_read)
GTW_FUNCTION(gtw_file_write)
GTW_FUNCTION(gtw_file_close)
GTW_FUNCTION(gtw_file_delete)
#undef GTW_FUNCTION
/// @endcond

#endif

/// @brief Hilfsfunktionen für die Umsetzung, nicht zur direkten Verwendung.
namespace detail {

/**
 * @brief Wirft gtw::Error, wenn status nicht #GTW_OK ist.
 * @param status Ergebnis einer Funktion der C-API
 */
inline void check(gtw_status status) {
    if (status != GTW_OK) throw Error(status, gtw_last_error());
}

/**
 * @brief Holt einen Text, der über Puffer und Größe geliefert wird.
 *
 * Die Größe wird erst erfragt. Weil sich die Länge bis zum zweiten Aufruf ändern kann, gibt es etwas Reserve.
 *
 * @param get Aufruf der C-API mit (char* Puffer, size_t* Größe)
 * @return Der Text
 */
template <class F>
std::string text(F&& get) {
    size_t size = 0;
    check(get(nullptr, &size));
    std::string s(size + 64, '\0');
    size = s.size();
    check(get(&s[0], &size));
    s.resize(std::strlen(s.c_str()));
    return s;
}

/**
 * @brief Leeres Struct der C-API mit gesetztem `struct_size`.
 * @return Das Struct
 */
template <class T>
T init() {
    T value{};
    value.struct_size = sizeof value;
    return value;
}

/**
 * @brief Text in Kleinbuchstaben, nur ASCII.
 * @param s Der Text
 * @return Der umgewandelte Text
 */
inline std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

/**
 * @brief Prüft ohne Rücksicht auf Groß- und Kleinschreibung, ob part in text vorkommt.
 * @param text Der durchsuchte Text
 * @param part Der gesuchte Teil
 * @return true, wenn er vorkommt
 */
inline bool contains(const std::string& text, const std::string& part) { return lower(text).find(lower(part)) != std::string::npos; }

}

/// @name Kameras finden
/// @{

/// @brief Beschreibung einer gefundenen Kamera, siehe gtw::list().
struct CameraInfo {
    std::string producer;     ///< Pfad der .cti
    std::string id;           ///< ID der Kamera beim Producer
    std::string interfaceId;  ///< ID des Interfaces
    std::string vendor;       ///< Hersteller
    std::string model;        ///< Modell
    std::string serial;       ///< Seriennummer
    std::string version;      ///< Firmware-Version
    std::string userName;     ///< Vom Benutzer vergebener Name
    std::string tlType;       ///< Technik, zum Beispiel "GEV"
    gtw_access_status status = GTW_STATUS_UNKNOWN;  ///< Ob die Kamera frei ist
    std::string tlId;         ///< ID des Producers, zum Beispiel "SVGenTLGev"
    std::string tlModel;      ///< Modell des Producers
    std::string tlName;       ///< Dateiname der .cti laut Producer
};

/**
 * @brief Alle .cti in den Verzeichnissen aus der Umgebungsvariablen GENICAM_GENTL64_PATH, in dieser Reihenfolge.
 * @return Pfade der .cti, jeder nur einmal
 */
inline std::vector<std::string> producers() {
    std::vector<std::string> result;
    const char* env = std::getenv("GENICAM_GENTL64_PATH");
    std::string list = env ? env : "";
#ifdef _WIN32
    const char separator = ';';
#else
    const char separator = ':';
#endif
    for (size_t start = 0; start <= list.size();) {
        const size_t end = std::min(list.find(separator, start), list.size());
        const std::string dir = list.substr(start, end - start);
        start = end + 1;
        std::error_code ec;
        if (dir.empty() || !std::filesystem::is_directory(dir, ec)) continue;
        std::vector<std::string> found;
        for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
            const auto ext = detail::lower(entry.path().extension().string());
            if (ext == ".cti" && entry.is_regular_file(ec)) found.push_back(entry.path().string());
        }
        std::sort(found.begin(), found.end());
        for (const auto& f : found)
            if (std::find(result.begin(), result.end(), f) == result.end()) result.push_back(f);
    }
    return result;
}

/**
 * @brief Prüft, ob eine Kamera zu einer Auswahl "Producer|Interface|Kamera" passt.
 *
 * Jeder Teil darf fehlen, leer oder "*" sein, Groß- und Kleinschreibung zählt nicht.
 * - Producer: Teil des Dateinamens der .cti, die Technik wie "GEV", "U3V", "CXP" (auch "GEVTL"), oder genau
 *   ID, Modell oder Dateiname laut Producer.
 * - Interface: Teil der Interface-ID.
 * - Kamera: Teil der ID oder des Modells, Seriennummer oder Benutzername.
 *
 * @param c        Die Kamera
 * @param selector Die Auswahl
 * @return true, wenn alle drei Teile passen
 */
inline bool matches(const CameraInfo& c, const std::string& selector) {
    std::string part[3];
    size_t start = 0;
    for (int i = 0; i < 3; ++i) {
        const size_t end = i < 2 ? std::min(selector.find('|', start), selector.size()) : selector.size();
        if (start < selector.size()) part[i] = selector.substr(start, end - start);
        start = end + 1;
    }
    const auto any = [](const std::string& p) { return p.empty() || p == "*"; };
    const std::string file = std::filesystem::path(c.producer).filename().string();
    const bool producer = any(part[0]) || detail::contains(file, part[0]) || detail::lower(part[0]) == detail::lower(c.tlType) ||
                          detail::lower(part[0]) == detail::lower(c.tlType + "TL") || detail::lower(part[0]) == detail::lower(c.tlId) ||
                          detail::lower(part[0]) == detail::lower(c.tlModel) || detail::lower(part[0]) == detail::lower(c.tlName);
    const bool iface = any(part[1]) || detail::contains(c.interfaceId, part[1]);
    const bool camera = any(part[2]) || detail::contains(c.id, part[2]) || detail::contains(c.model, part[2]) || c.serial == part[2] || c.userName == part[2];
    return producer && iface && camera;
}

/// @}

namespace detail {

/// @brief Ein geladener Producer, schließt sich selbst.
class System {
public:
    /**
     * @brief Lädt den Producer.
     * @param cti Pfad der .cti
     * @throws Error wenn er sich nicht laden lässt
     */
    explicit System(const std::string& cti) { check(gtw_system_open(cti.c_str(), &handle)); }
    /// @brief Schließt das System, offene Kameras bleiben verwendbar.
    ~System() { gtw_system_close(handle); }
    System(const System&) = delete;
    System& operator=(const System&) = delete;

    /**
     * @brief Sucht Kameras.
     * @param cti       Pfad der .cti, wird in CameraInfo::producer eingetragen
     * @param timeoutMs Wartezeit je Interface
     * @return Die gefundenen Kameras
     */
    std::vector<CameraInfo> cameras(const std::string& cti, uint32_t timeoutMs) {
        size_t count = 0;
        check(gtw_system_refresh(handle, timeoutMs, &count));
        auto tl = init<gtw_system_info>();
        check(gtw_system_get_info(handle, &tl));
        std::vector<CameraInfo> result;
        for (size_t i = 0; i < count; ++i) {
            auto info = init<gtw_camera_info>();
            check(gtw_system_camera_info(handle, i, &info));
            result.push_back({cti, info.id, info.interface_id, info.vendor, info.model, info.serial, info.version, info.user_name, info.tl_type,
                              info.access_status, tl.id, tl.model, tl.name});
        }
        return result;
    }
    /// @brief Handle für die C-API. @return Das Handle
    gtw_system* get() const { return handle; }

private:
    gtw_system* handle = nullptr;  ///< Handle der C-API
};

}

/**
 * @brief Alle Kameras aller Producer, die zur Auswahl passen.
 *
 * Producer, die sich nicht laden lassen, werden übersprungen.
 *
 * @param selector  Auswahl wie bei gtw::matches()
 * @param timeoutMs Wartezeit je Interface
 * @return Die passenden Kameras
 * @throws Error mit #GTW_ERR_LOAD, wenn mit `GTW_DYNAMIC` die gtw.dll fehlt
 */
inline std::vector<CameraInfo> list(const std::string& selector = "", uint32_t timeoutMs = 1000) {
    std::vector<CameraInfo> result;
    gtw_version();  // mit GTW_DYNAMIC: eine fehlende gtw.dll hier melden, unten würde der Fehler übergangen
    for (const auto& cti : producers()) {
        try {
            detail::System system(cti);
            for (auto& c : system.cameras(cti, timeoutMs))
                if (matches(c, selector)) result.push_back(std::move(c));
        } catch (const Error&) {
        }
    }
    return result;
}

/// @name Bilder
/// @{

/// @brief Ein Chunk als Rohdaten, gültig solange das Bild lebt.
struct Chunk {
    uint64_t id;       ///< ChunkID laut Kamera
    const void* data;  ///< Die Daten
    size_t size;       ///< Länge in Byte
};

/// @}

/**
 * @brief Ein aufgenommenes Bild.
 *
 * Aus gtw::Camera::grab() zeigt es direkt in den Buffer der Aufnahme und gibt ihn im Destruktor zurück. Eine Kopie aus
 * copy() oder gtw::Camera::grabCopy() besitzt ihre Daten selbst und gilt auch nach dem Schließen der Kamera.
 */
class Image {
public:
    /// @brief Leeres Bild, operator bool() liefert false.
    Image() = default;
    /// @brief Gibt den Buffer an die Aufnahme zurück.
    ~Image() {
        if (frame) gtw_frame_release(frame);  // leere Objekte sollen die gtw.dll nicht laden, der Destruktor darf nicht werfen
    }
    /**
     * @brief Übernimmt das Bild, other ist danach leer.
     * @param other Das bisherige Bild
     */
    Image(Image&& other) noexcept { *this = std::move(other); }
    /**
     * @brief Gibt das eigene Bild frei und übernimmt other, das danach leer ist.
     * @param other Das bisherige Bild
     * @return Dieses Bild
     */
    Image& operator=(Image&& other) noexcept {
        if (this != &other) {
            if (frame) gtw_frame_release(frame);
            frame = std::exchange(other.frame, nullptr);
            info = std::exchange(other.info, gtw_frame_info{});
            own = std::move(other.own);
            if (!own.empty()) info.data = own.data();
        }
        return *this;
    }
    Image(const Image&) = delete;
    Image& operator=(const Image&) = delete;

    /// @brief Ob das Bild Daten hat. @return false bei leeren oder verschobenen Bildern
    explicit operator bool() const { return info.data != nullptr; }

    /// @brief Breite. @return Pixel
    uint32_t width() const { return info.width; }
    /// @brief Höhe. @return Pixel
    uint32_t height() const { return info.height; }
    /// @brief Pixelformat nach PFNC. @return Zum Beispiel 0x01080001 für Mono8
    uint32_t pixelFormat() const { return info.pixel_format; }
    /// @brief Belegte Bits je Pixel laut Pixelformat. @return Zum Beispiel 12 bei Mono12Packed, 16 bei Mono12
    uint32_t bitsPerPixel() const { return info.pixel_format >> 16 & 0xFF; }
    /// @brief Abstand der Zeilen. @return Bytes, 0 wenn Zeilen nicht an Bytegrenzen beginnen
    size_t stride() const { return info.stride; }
    /// @brief Erstes Pixel. @return Zeiger auf die Daten
    const unsigned char* data() const { return static_cast<const unsigned char*>(info.data); }
    /// @brief Länge der Daten. @return Bytes ab data(), bei Chunk-Daten mit diesen
    size_t size() const { return info.size; }
    /// @brief Bildnummer der Kamera. @return Die Nummer
    uint64_t frameId() const { return info.frame_id; }
    /// @brief Zeitstempel der Kamera. @return Takte der Kamera
    uint64_t timestamp() const { return info.timestamp; }
    /// @brief Verlorene Bilder seit dem vorigen. @return Anzahl laut Bildnummer
    uint64_t lostFrames() const { return info.lost_frames; }
    /// @brief Ob Teile fehlen. @return true bei unvollständigen Bildern
    bool incomplete() const { return info.is_incomplete != 0; }
    /// @brief Alle Angaben der C-API. @return Die Angaben
    const gtw_frame_info& raw() const { return info; }

    /**
     * @brief Eigenständige Kopie. Sie gilt auch nach Stop und Schließen der Kamera, hat aber keine Chunk-Daten.
     * @return Die Kopie
     */
    Image copy() const {
        Image c;
        c.info = info;
        c.own.assign(data(), data() + size());
        c.info.data = c.own.data();
        return c;
    }

    /**
     * @brief Pixel als Zahlen, eine je Pixel, Zeile für Zeile.
     *
     * Für Graustufen und Bayer mit 8 bis 16 Bit, auch gepackt (Mono10Packed und Mono12Packed nach GigE Vision,
     * Mono10p und Mono12p nach PFNC).
     *
     * @return Die Werte, höchstens maxValue()
     * @throws Error mit #GTW_ERR_UNSUPPORTED bei anderen Formaten, mit #GTW_ERR_INVALID_DATA bei zu wenig Daten
     */
    std::vector<uint16_t> pixels() const;
    /**
     * @brief Mittelwert aller Pixel.
     * @return Der Mittelwert
     * @throws Error wie pixels()
     */
    double mean() const;
    /// @brief Größter möglicher Pixelwert. @return Zum Beispiel 4095 bei 12 gültigen Bits
    uint16_t maxValue() const { return static_cast<uint16_t>((1u << significantBits()) - 1); }

    /**
     * @brief Speichert als PGM: 8 Bit direkt, sonst mit 16 Bit je Pixel. Lässt sich mit den meisten Bildprogrammen öffnen.
     * @param path Dateiname
     * @throws Error wie pixels() oder mit #GTW_ERR_IO, wenn die Datei nicht geschrieben werden kann
     */
    void savePgm(const std::string& path) const;
    /**
     * @brief Speichert die Daten unverändert.
     * @param path Dateiname
     * @throws Error mit #GTW_ERR_IO, wenn die Datei nicht geschrieben werden kann
     */
    void saveRaw(const std::string& path) const;

    /**
     * @brief Chunk-Daten dieses Bilds als Rohdaten.
     * @return Die Chunks, leer ohne Chunk-Daten
     * @throws Error mit #GTW_ERR_UNSUPPORTED bei Kopien
     */
    std::vector<Chunk> chunks() const {
        size_t count = 0;
        detail::check(gtw_frame_chunk_count(needFrame(), &count));
        std::vector<Chunk> result;
        for (size_t i = 0; i < count; ++i) {
            auto c = detail::init<gtw_chunk>();
            detail::check(gtw_frame_chunk_at(frame, i, &c));
            result.push_back({c.id, c.data, c.size});
        }
        return result;
    }
    /**
     * @brief Liest ein Feature mit den Werten dieses Bilds, zum Beispiel `get<double>("ChunkExposureTime")`.
     * @tparam T   Ganzzahl, double, bool oder std::string
     * @param  name Name des Features
     * @return Der Wert
     * @throws Error mit #GTW_ERR_UNSUPPORTED bei Kopien oder einem Fehler der C-API
     */
    template <class T>
    T get(const char* name) const;

protected:
    /**
     * @brief Setzt die Angaben direkt, nur für Tests.
     * @param i Die Angaben
     */
    void set(const gtw_frame_info& i) { info = i; }

private:
    friend class Camera;
    /// @brief Handle des Bilds für die C-API. @return Das Handle @throws Error bei Kopien
    gtw_frame* needFrame() const {
        if (!frame) throw Error(GTW_ERR_UNSUPPORTED, "Copies have no chunk data");
        return frame;
    }
    /// @brief Gültige Bits je Pixel. @return Bei Mono12 zum Beispiel 12, obwohl 16 belegt sind
    unsigned significantBits() const {
        const uint32_t pf = info.pixel_format;
        if (pf == 0x010C0004 || (pf >= 0x010C0026 && pf <= 0x010C0029)) return 10;  // Mono10Packed, Bayer..10Packed
        const unsigned bits = bitsPerPixel();
        // Mono10, Mono12 und Mono14 belegen 16 Bit, haben aber weniger gültige.
        if (bits == 16 && (pf == 0x01100003 || (pf >= 0x0110000C && pf <= 0x0110000F))) return 10;
        if (bits == 16 && (pf == 0x01100005 || (pf >= 0x01100010 && pf <= 0x01100013))) return 12;
        if (bits == 16 && pf == 0x01100025) return 14;
        return bits;
    }

    gtw_frame* frame = nullptr;     ///< Bild der C-API, nullptr bei Kopien
    gtw_frame_info info{};          ///< Angaben zum Bild
    std::vector<unsigned char> own; ///< Daten einer Kopie
};

inline std::vector<uint16_t> Image::pixels() const {
    const uint32_t pf = info.pixel_format;
    const bool color = (pf >> 24) != 0x01;  // PFNC: 0x01 einfarbig, also Mono und Bayer
    const unsigned bits = bitsPerPixel();
    if (color || bits < 8 || bits > 16) throw Error(GTW_ERR_UNSUPPORTED, "Pixel format cannot be unpacked");
    const size_t w = info.width, h = info.height;
    // Packed nach GigE Vision: zwei Pixel in drei Byte, je die oberen Bits in einem eigenen Byte.
    const bool gevPacked = pf == 0x010C0004 || pf == 0x010C0006 || (pf >= 0x010C0026 && pf <= 0x010C002D);
    const size_t lineBits = w * bits;
    const size_t lineBytes = info.stride ? info.stride : (lineBits + 7) / 8 + info.padding_x;
    const bool continuous = info.stride == 0;  // Zeilen nicht byteweise: ein durchgehender Bitstrom
    if (continuous ? (w * h * bits + 7) / 8 > size() : lineBytes * h > size()) throw Error(GTW_ERR_INVALID_DATA, "Frame is smaller than stated");
    std::vector<uint16_t> out(w * h);
    const unsigned char* d = data();
    const size_t end = size();
    const auto at = [&](const unsigned char* p) -> uint32_t { return static_cast<size_t>(p - d) < end ? *p : 0; };  // nie hinter das Bild lesen
    for (size_t y = 0; y < h; ++y) {
        const unsigned char* line = d + (continuous ? 0 : y * lineBytes);
        for (size_t x = 0; x < w; ++x) {
            const size_t index = continuous ? y * w + x : x;
            uint32_t v;
            if (bits == 8) {
                v = line[index];
            } else if (bits == 16) {
                v = at(line + 2 * index) | at(line + 2 * index + 1) << 8;
            } else if (gevPacked) {
                const unsigned char* p = line + index / 2 * 3;
                const unsigned extra = significantBits() - 8;
                v = index % 2 ? at(p + 2) << extra | (at(p + 1) >> 4 & ((1u << extra) - 1)) : at(p) << extra | (at(p + 1) & ((1u << extra) - 1));
            } else {  // Mono10p, Mono12p: Bitstrom, niedrigste Bits zuerst
                const size_t bit = index * bits;
                const unsigned char* p = line + bit / 8;
                const uint32_t word = at(p) | at(p + 1) << 8 | at(p + 2) << 16;
                v = word >> (bit % 8) & ((1u << bits) - 1);
            }
            out[y * w + x] = static_cast<uint16_t>(v);
        }
    }
    return out;
}

namespace detail {
/**
 * @brief Entpackt Pixel ohne Kamera, nur für Tests.
 * @param info Angaben wie aus gtw_frame_get_info()
 * @return Die Pixel wie Image::pixels()
 */
inline std::vector<uint16_t> unpackForTest(const gtw_frame_info& info) {
    struct Probe : Image {  // Zugang zu Image::set()
        explicit Probe(const gtw_frame_info& i) { set(i); }
    };
    return Probe(info).pixels();
}
}

inline double Image::mean() const {
    const auto p = pixels();
    double sum = 0;
    for (const uint16_t v : p) sum += v;
    return p.empty() ? 0 : sum / static_cast<double>(p.size());
}

inline void Image::savePgm(const std::string& path) const {
    const auto p = pixels();
    std::ofstream out(path, std::ios::binary);
    const bool eight = bitsPerPixel() == 8;
    out << "P5\n" << width() << " " << height() << "\n" << maxValue() << "\n";
    for (const uint16_t v : p) {
        if (!eight) out.put(static_cast<char>(v >> 8));  // PGM verlangt BigEndian
        out.put(static_cast<char>(v & 0xFF));
    }
    if (!out) throw Error(GTW_ERR_IO, "File cannot be written: " + path);
}

inline void Image::saveRaw(const std::string& path) const {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(data()), static_cast<std::streamsize>(size()));
    if (!out) throw Error(GTW_ERR_IO, "File cannot be written: " + path);
}

template <class T>
T Image::get(const char* name) const {
    if constexpr (std::is_same<T, bool>::value) {
        int32_t v = 0;
        detail::check(gtw_frame_get_bool(needFrame(), name, &v));
        return v != 0;
    } else if constexpr (std::is_integral<T>::value) {
        int64_t v = 0;
        detail::check(gtw_frame_get_int(needFrame(), name, &v));
        return static_cast<T>(v);
    } else if constexpr (std::is_floating_point<T>::value) {
        double v = 0;
        detail::check(gtw_frame_get_float(needFrame(), name, &v));
        return static_cast<T>(v);
    } else {
        static_assert(std::is_same<T, std::string>::value, "Image::get: integer, double, bool or std::string");
        return detail::text([&](char* b, size_t* n) { return gtw_frame_get_string(needFrame(), name, b, n); });
    }
}

/// @name Features
/// @{

/// @brief Beschreibung eines Features, siehe gtw::Camera::info().
struct FeatureInfo {
    std::string name;         ///< Name, mit Vorsatz bei Modulen des Producers
    std::string displayName;  ///< Anzeigename
    std::string category;     ///< Kategorie, leer bei internen Knoten
    std::string unit;         ///< Einheit
    std::string description;  ///< Beschreibung aus der XML
    gtw_feature_type type = GTW_TYPE_UNKNOWN;                  ///< Typ
    gtw_feature_access access = GTW_FEATURE_NOT_IMPLEMENTED;   ///< Zugriffsrecht zum Zeitpunkt der Abfrage
    gtw_visibility visibility = GTW_VISIBILITY_BEGINNER;       ///< Für wen gedacht
    gtw_representation representation = GTW_REPRESENTATION_PURE_NUMBER;  ///< Vorschlag für die Anzeige
    bool isSelector = false;  ///< Wählt aus, worauf sich andere Features beziehen
    bool hasRange = false;    ///< Die Grenzen gelten
    int64_t intMin = 0;       ///< Kleinster Wert bei INT
    int64_t intMax = 0;       ///< Größter Wert bei INT
    int64_t intInc = 1;       ///< Schrittweite bei INT
    double floatMin = 0;      ///< Kleinster Wert bei FLOAT
    double floatMax = 0;      ///< Größter Wert bei FLOAT
    size_t entryCount = 0;    ///< Zahl der Einträge bei ENUM

    /// @brief Ob es sich lesen lässt. @return true bei RO und RW
    bool readable() const { return access == GTW_FEATURE_READ_ONLY || access == GTW_FEATURE_READ_WRITE; }
    /// @brief Ob es sich schreiben oder ausführen lässt. @return true bei WO und RW
    bool writable() const { return access == GTW_FEATURE_WRITE_ONLY || access == GTW_FEATURE_READ_WRITE; }
    /// @brief Ob es zurzeit verwendbar ist. @return false bei NI und NA
    bool available() const { return access > GTW_FEATURE_NOT_AVAILABLE; }
};

/// @brief Ein Eintrag eines Auswahl-Features.
struct EnumEntry {
    std::string name;         ///< Name für gtw::Camera::set()
    std::string displayName;  ///< Anzeigename
    int64_t value;            ///< Zahlenwert
    bool available;           ///< Zurzeit wählbar
};

/// @brief Eine Kategorie des Feature-Baums, siehe gtw::Camera::categories().
struct CategoryInfo {
    std::string name;         ///< Name wie in FeatureInfo::category
    std::string displayName;  ///< Anzeigename
    std::string parent;       ///< Übergeordnete Kategorie, auf der obersten Ebene leer
    std::string description;  ///< Beschreibung aus der XML
    gtw_visibility visibility = GTW_VISIBILITY_BEGINNER;  ///< Für wen gedacht
};

/// @brief Ein empfangenes Event der Kamera.
struct Event {
    uint64_t id;                      ///< Nummer laut Kamera
    std::string name;                 ///< Eintrag von EventSelector, sonst leer
    std::vector<unsigned char> data;  ///< Rohdaten, höchstens 1024 Byte
};

/// @}

namespace detail {
/**
 * @brief Wandelt die Beschreibung der C-API um.
 * @param f Beschreibung aus gtw_feature_by_name() oder gtw_module_feature_by_index()
 * @return Die Beschreibung
 */
inline FeatureInfo convert(const gtw_feature& f) {
    FeatureInfo i;
    i.name = f.name;
    i.displayName = f.display_name;
    i.category = f.category;
    i.unit = f.unit;
    i.description = f.description;
    i.type = f.type;
    i.access = f.access;
    i.visibility = f.visibility;
    i.representation = f.representation;
    i.isSelector = f.is_selector != 0;
    i.hasRange = f.has_range != 0;
    i.intMin = f.int_min;
    i.intMax = f.int_max;
    i.intInc = f.int_inc;
    i.floatMin = f.float_min;
    i.floatMax = f.float_max;
    i.entryCount = f.entry_count;
    return i;
}
}

class Camera;

/**
 * @brief Ein Feature über `cam["Name"]`: lesen durch Umwandlung, schreiben durch Zuweisung.
 *
 * @code
 * double e = cam["ExposureTime"];
 * cam["Width"] = 640;
 * cam["PixelFormat"] = "Mono8";
 * @endcode
 *
 * Das Objekt merkt sich nur Kamera und Namen. Es gilt so lange wie die Kamera.
 */
class Feature {
public:
    /**
     * @brief Verweis auf ein Feature.
     * @param camera Die Kamera
     * @param name   Name des Features
     */
    Feature(Camera& camera, std::string name) : camera(camera), name(std::move(name)) {}

    /**
     * @brief Liest den Wert.
     * @tparam T Ganzzahl, double, bool oder std::string
     * @return Der Wert
     */
    template <class T>
    T get() const;
    /**
     * @brief Schreibt den Wert wie gtw::Camera::set().
     * @param value Der Wert, auch ein String-Literal
     * @return Dieses Feature
     */
    template <class T>
    Feature& operator=(const T& value);

    /// @brief Liest als ganze Zahl. @return Der Wert
    operator int64_t() const { return get<int64_t>(); }
    /// @brief Liest als Gleitkommazahl. @return Der Wert
    operator double() const { return get<double>(); }
    /// @brief Liest als bool. @return Der Wert
    operator bool() const { return get<bool>(); }
    /// @brief Liest als Text. @return Der Wert
    operator std::string() const { return get<std::string>(); }

    /// @brief Beschreibung. @return Wie gtw::Camera::info()
    FeatureInfo info() const;
    /// @brief Einträge einer Auswahl. @return Wie gtw::Camera::entries()
    std::vector<EnumEntry> entries() const;
    /**
     * @brief Führt den Befehl aus.
     * @param timeoutMs Wie bei gtw::Camera::execute()
     */
    void execute(uint32_t timeoutMs = 1000) const;

private:
    Camera& camera;    ///< Die Kamera
    std::string name;  ///< Name des Features
};

class File;
class Camera;
inline Camera open(const std::string& selector, gtw_access access, uint32_t timeoutMs);

/**
 * @brief Eine offene Kamera.
 *
 * Öffnen meist mit gtw::open(). Der Destruktor stoppt eine laufende Aufnahme und schließt die Kamera.
 * Feature-Namen mit Vorsatz wie "Stream:" gehen an die Module des Producers, siehe gentl_wrapper.h.
 */
class Camera {
public:
    /// @brief Keine Kamera, operator bool() liefert false.
    Camera() = default;
    /**
     * @brief Öffnet genau diese Kamera. Meist ist gtw::open() bequemer.
     * @param info   Kamera aus gtw::list()
     * @param access Zugriffsart
     * @throws Error wenn sie sich nicht öffnen lässt
     */
    explicit Camera(const CameraInfo& info, gtw_access access = GTW_ACCESS_CONTROL) : cameraInfo(info) {
        detail::System system(info.producer);
        system.cameras(info.producer, 1000);
        detail::check(gtw_camera_open(system.get(), info.interfaceId.c_str(), info.id.c_str(), access, &handle));
    }
    /// @brief Stoppt eine laufende Aufnahme und schließt die Kamera.
    ~Camera() {
        if (handle) gtw_camera_close(handle);
    }
    /**
     * @brief Übernimmt die Kamera, other ist danach leer.
     * @param other Die bisherige Kamera
     */
    Camera(Camera&& other) noexcept { *this = std::move(other); }
    /**
     * @brief Schließt die eigene Kamera und übernimmt other, das danach leer ist.
     * @param other Die bisherige Kamera
     * @return Diese Kamera
     */
    Camera& operator=(Camera&& other) noexcept {
        if (this != &other) {
            if (handle) gtw_camera_close(handle);
            handle = std::exchange(other.handle, nullptr);
            cameraInfo = std::move(other.cameraInfo);
            running = std::exchange(other.running, false);
        }
        return *this;
    }
    Camera(const Camera&) = delete;
    Camera& operator=(const Camera&) = delete;

    /// @brief Ob eine Kamera offen ist. @return false bei leeren oder verschobenen Objekten
    explicit operator bool() const { return handle != nullptr; }
    /// @brief Beschreibung beim Öffnen. @return Die Beschreibung
    const CameraInfo& info() const { return cameraInfo; }
    /// @brief Handle für Funktionen der C-API. @return Das Handle
    gtw_camera* get() const { return handle; }

    /// @name Features
    /// @{

    /**
     * @brief Verweis auf ein Feature, siehe gtw::Feature.
     * @param name Name des Features
     * @return Der Verweis
     */
    Feature operator[](const std::string& name) { return Feature(*this, name); }

    /**
     * @brief Liest ein Feature.
     * @tparam T   Ganzzahl, double, bool oder std::string (bei Auswahlen der Name des Eintrags)
     * @param  name Name des Features
     * @return Der Wert
     * @throws Error bei jedem Fehler der C-API
     */
    template <class T>
    T get(const std::string& name);

    /**
     * @brief Schreibt ein Feature als Text, zum Beispiel einen Eintrag einer Auswahl.
     * @param name  Name des Features
     * @param value Der Wert
     */
    void set(const std::string& name, const char* value) { detail::check(gtw_set_string(need(), name.c_str(), value)); }
    /**
     * @brief Schreibt ein Feature als Text.
     * @param name  Name des Features
     * @param value Der Wert
     */
    void set(const std::string& name, const std::string& value) { set(name, value.c_str()); }
    /**
     * @brief Schreibt ein Feature vom Typ BOOL.
     * @param name  Name des Features
     * @param value Der Wert
     */
    void set(const std::string& name, bool value) { detail::check(gtw_set_bool(need(), name.c_str(), value ? 1 : 0)); }
    /**
     * @brief Schreibt ein Feature vom Typ FLOAT.
     * @param name  Name des Features
     * @param value Der Wert
     */
    void set(const std::string& name, double value) { detail::check(gtw_set_float(need(), name.c_str(), value)); }
    /**
     * @brief Schreibt ein Feature vom Typ FLOAT.
     * @param name  Name des Features
     * @param value Der Wert
     */
    void set(const std::string& name, float value) { set(name, static_cast<double>(value)); }
    /**
     * @brief Schreibt eine ganze Zahl, auch an ein Feature vom Typ FLOAT, zum Beispiel `set("ExposureTime", 5000)`.
     * @param name  Name des Features
     * @param value Der Wert
     */
    template <class T, typename std::enable_if<std::is_integral<T>::value && !std::is_same<T, bool>::value, int>::type = 0>
    void set(const std::string& name, T value) {
        const auto f = info(name);
        if (f.type == GTW_TYPE_FLOAT) set(name, static_cast<double>(value));
        else detail::check(gtw_set_int(need(), name.c_str(), static_cast<int64_t>(value)));
    }

    /**
     * @brief Führt einen Befehl aus.
     * @param name      Name des Befehls
     * @param timeoutMs Wie bei gtw_execute()
     */
    void execute(const std::string& name, uint32_t timeoutMs = 1000) { detail::check(gtw_execute(need(), name.c_str(), timeoutMs)); }
    /**
     * @brief Ob es das Feature gibt und es zurzeit verwendbar ist.
     * @param name Name des Features
     * @return false auch bei Fehlern
     */
    bool has(const std::string& name) {
        auto f = detail::init<gtw_feature>();
        return gtw_feature_by_name(need(), name.c_str(), &f) == GTW_OK && f.access > GTW_FEATURE_NOT_AVAILABLE;
    }

    /**
     * @brief Beschreibung eines Features.
     * @param name Name des Features
     * @return Die Beschreibung
     */
    FeatureInfo info(const std::string& name) {
        auto f = detail::init<gtw_feature>();
        detail::check(gtw_feature_by_name(need(), name.c_str(), &f));
        return detail::convert(f);
    }
    /**
     * @brief Alle Features eines Moduls in der Reihenfolge des Kategorienbaums.
     * @param module Das Modul, siehe #gtw_module
     * @return Die Beschreibungen
     */
    std::vector<FeatureInfo> features(gtw_module module = GTW_MODULE_CAMERA) {
        size_t count = 0;
        detail::check(gtw_module_feature_count(need(), module, &count));
        std::vector<FeatureInfo> result;
        for (size_t i = 0; i < count; ++i) {
            auto f = detail::init<gtw_feature>();
            detail::check(gtw_module_feature_by_index(handle, module, i, &f));
            result.push_back(detail::convert(f));
        }
        return result;
    }
    /**
     * @brief Alle Kategorien eines Moduls, jede nach ihrer übergeordneten. Die Wurzel "Root" ist nicht dabei.
     * @param module Das Modul, siehe #gtw_module
     * @return Die Kategorien
     */
    std::vector<CategoryInfo> categories(gtw_module module = GTW_MODULE_CAMERA) {
        size_t count = 0;
        detail::check(gtw_category_count(need(), module, &count));
        std::vector<CategoryInfo> result;
        for (size_t i = 0; i < count; ++i) {
            auto c = detail::init<gtw_category>();
            detail::check(gtw_category_by_index(handle, module, i, &c));
            result.push_back({c.name, c.display_name, c.parent, c.description, c.visibility});
        }
        return result;
    }
    /**
     * @brief Features, die sich auf ein Auswahl-Feature beziehen, zum Beispiel "Gain" bei "GainSelector".
     * @param name Name des auswählenden Features
     * @return Die Namen, leer wenn es nichts auswählt
     */
    std::vector<std::string> selected(const std::string& name) {
        size_t count = 0;
        detail::check(gtw_selected_count(need(), name.c_str(), &count));
        std::vector<std::string> result;
        for (size_t i = 0; i < count; ++i) {
            char text[256];
            size_t size = sizeof text;
            detail::check(gtw_selected_by_index(handle, name.c_str(), i, text, &size));
            result.emplace_back(text);
        }
        return result;
    }
    /**
     * @brief Alle Einträge eines Auswahl-Features.
     * @param name Name des Features
     * @return Die Einträge
     */
    std::vector<EnumEntry> entries(const std::string& name) {
        std::vector<EnumEntry> result;
        for (size_t i = 0, n = info(name).entryCount; i < n; ++i) {
            auto e = detail::init<gtw_enum_entry>();
            detail::check(gtw_enum_entry_at(handle, name.c_str(), i, &e));
            result.push_back({e.name, e.display_name, e.value, e.is_available != 0});
        }
        return result;
    }

    /**
     * @brief Setzt den Bildausschnitt.
     *
     * Die Reihenfolge ist so gewählt, dass keine Zwischengröße außerhalb des Sensors liegt.
     *
     * @param offsetX Linker Rand
     * @param offsetY Oberer Rand
     * @param width   Breite
     * @param height  Höhe
     */
    void setRoi(int64_t offsetX, int64_t offsetY, int64_t width, int64_t height) {
        set("OffsetX", int64_t{0});
        set("OffsetY", int64_t{0});
        set("Width", width);
        set("Height", height);
        set("OffsetX", offsetX);
        set("OffsetY", offsetY);
    }
    /// @brief Setzt den größtmöglichen Bildausschnitt.
    void setFullRoi() {
        set("OffsetX", int64_t{0});
        set("OffsetY", int64_t{0});
        set("Width", info("Width").intMax);
        set("Height", info("Height").intMax);
    }

    /**
     * @brief Liest Register, siehe gtw_read().
     * @param address Adresse
     * @param data    Speicher für size Byte
     * @param size    Zahl der Byte
     */
    void read(uint64_t address, void* data, size_t size) { detail::check(gtw_read(need(), address, data, size)); }
    /**
     * @brief Schreibt Register, siehe gtw_write().
     * @param address Adresse
     * @param data    Die Daten
     * @param size    Zahl der Byte
     */
    void write(uint64_t address, const void* data, size_t size) { detail::check(gtw_write(need(), address, data, size)); }
    /// @brief GenICam-XML der Kamera. @return Die XML
    std::string xml() {
        return detail::text([&](char* b, size_t* n) { return gtw_camera_xml(need(), b, n); });
    }
    /**
     * @brief Zwischenspeicher für Registerinhalte, siehe gtw_set_cache().
     * @param maxAgeMs Höchstalter, 0 schaltet ab
     */
    void cache(uint32_t maxAgeMs) { detail::check(gtw_set_cache(need(), maxAgeMs)); }

    /// @}
    /// @name Bilder
    /// @{

    /**
     * @brief Startet die Aufnahme. Meist unnötig, weil grab() das selbst tut.
     * @param buffers Zahl der Buffer, 0 nimmt eine Voreinstellung
     */
    void start(uint32_t buffers = 0) {
        detail::check(gtw_start(need(), buffers));
        running = true;
    }
    /**
     * @brief Stoppt die Aufnahme.
     * @throws Error mit #GTW_ERR_BUSY, solange noch Bilder aus grab() leben
     */
    void stop() {
        detail::check(gtw_stop(need()));
        running = false;
    }
    /// @brief Ob die Aufnahme läuft. @return true nach start() oder grab(), bis stop()
    bool isRunning() const { return running; }

    /**
     * @brief Nächstes Bild, ohne Kopie. Startet die Aufnahme, falls nötig.
     * @param timeoutMs Höchste Wartezeit
     * @return Das Bild
     * @throws Error mit #GTW_ERR_TIMEOUT, wenn kein Bild kam
     */
    Image grab(uint32_t timeoutMs = 5000) {
        if (!running) start();
        Image img;
        detail::check(gtw_wait_frame(need(), timeoutMs, &img.frame));
        img.info = detail::init<gtw_frame_info>();
        detail::check(gtw_frame_get_info(img.frame, &img.info));
        return img;
    }
    /**
     * @brief Wie grab(), aber als Kopie. Der Buffer geht sofort an die Aufnahme zurück.
     * @param timeoutMs Höchste Wartezeit
     * @return Die Kopie
     */
    Image grabCopy(uint32_t timeoutMs = 5000) { return grab(timeoutMs).copy(); }
    /// @brief Beendet ein laufendes grab() aus einem anderen Thread, siehe gtw_cancel_wait().
    void cancelGrab() { detail::check(gtw_cancel_wait(need())); }

    /// @}
    /// @name Events
    /// @{

    /// @brief Meldet Events beim Producer an, siehe gtw_start_events().
    void startEvents() { detail::check(gtw_start_events(need())); }
    /// @brief Meldet Events ab und beendet ein laufendes waitEvent().
    void stopEvents() { detail::check(gtw_stop_events(need())); }
    /**
     * @brief Wartet auf das nächste Event, siehe gtw_wait_event().
     * @param timeoutMs Höchste Wartezeit
     * @return Das Event
     */
    Event waitEvent(uint32_t timeoutMs = GTW_INFINITE) {
        auto e = detail::init<gtw_event>();
        detail::check(gtw_wait_event(need(), timeoutMs, &e));
        return {e.id, e.name, std::vector<unsigned char>(e.data, e.data + std::min(e.size, sizeof e.data))};
    }

    /// @}
    /// @name Dateien in der Kamera
    /// Vorsicht: Darunter kann die Firmware sein.
    /// @{

    /**
     * @brief Öffnet eine Datei in der Kamera.
     * @param file      Eintrag von FileSelector
     * @param mode      Art des Öffnens
     * @param timeoutMs Gilt für jede Operation mit dieser Datei
     * @return Die Datei
     */
    File open(const std::string& file, gtw_file_mode mode, uint32_t timeoutMs = 10000);
    /**
     * @brief Liest eine ganze Datei.
     * @param file      Eintrag von FileSelector
     * @param timeoutMs Gilt für jede Operation
     * @return Der Inhalt
     */
    std::vector<unsigned char> readFile(const std::string& file, uint32_t timeoutMs = 10000);
    /**
     * @brief Ersetzt den Inhalt einer Datei.
     * @param file      Eintrag von FileSelector
     * @param data      Der neue Inhalt
     * @param timeoutMs Gilt für jede Operation
     */
    void writeFile(const std::string& file, const std::vector<unsigned char>& data, uint32_t timeoutMs = 10000);
    /**
     * @brief Löscht eine Datei.
     * @param file      Eintrag von FileSelector
     * @param timeoutMs Höchste Wartezeit
     */
    void deleteFile(const std::string& file, uint32_t timeoutMs = 10000) { detail::check(gtw_file_delete(need(), file.c_str(), timeoutMs)); }

    /// @}

private:
    friend Camera open(const std::string&, gtw_access, uint32_t);
    /**
     * @brief Übernimmt eine schon geöffnete Kamera, für gtw::open().
     * @param h Handle der C-API
     * @param i Beschreibung
     */
    Camera(gtw_camera* h, CameraInfo i) : handle(h), cameraInfo(std::move(i)) {}
    /// @brief Handle für die C-API. @return Das Handle @throws Error ohne offene Kamera
    gtw_camera* need() const {
        if (!handle) throw Error(GTW_ERR_INVALID_ARGUMENT, "Camera is not open");
        return handle;
    }

    gtw_camera* handle = nullptr;  ///< Handle der C-API
    CameraInfo cameraInfo;         ///< Beschreibung beim Öffnen
    bool running = false;          ///< Ob die Aufnahme läuft
};

template <class T>
T Camera::get(const std::string& name) {
    if constexpr (std::is_same<T, bool>::value) {
        int32_t v = 0;
        detail::check(gtw_get_bool(need(), name.c_str(), &v));
        return v != 0;
    } else if constexpr (std::is_integral<T>::value) {
        int64_t v = 0;
        detail::check(gtw_get_int(need(), name.c_str(), &v));
        return static_cast<T>(v);
    } else if constexpr (std::is_floating_point<T>::value) {
        double v = 0;
        detail::check(gtw_get_float(need(), name.c_str(), &v));
        return static_cast<T>(v);
    } else {
        static_assert(std::is_same<T, std::string>::value, "Camera::get: integer, double, bool or std::string");
        return detail::text([&](char* b, size_t* n) { return gtw_get_string(need(), name.c_str(), b, n); });
    }
}

template <class T>
T Feature::get() const {
    return camera.get<T>(name);
}

template <class T>
Feature& Feature::operator=(const T& value) {
    if constexpr (std::is_array<T>::value) camera.set(name, static_cast<const char*>(value));  // String-Literal
    else camera.set(name, value);
    return *this;
}

inline FeatureInfo Feature::info() const { return camera.info(name); }
inline std::vector<EnumEntry> Feature::entries() const { return camera.entries(name); }
inline void Feature::execute(uint32_t timeoutMs) const { camera.execute(name, timeoutMs); }

/**
 * @brief Eine offene Datei in der Kamera, siehe gtw::Camera::open().
 *
 * Der Destruktor schließt sie, verliert dabei aber einen Fehler. Nach dem Schreiben deshalb close() aufrufen.
 */
class File {
public:
    /// @brief Keine Datei.
    File() = default;
    /// @brief Schließt die Datei, ein Fehler dabei geht verloren.
    ~File() {
        if (handle) gtw_file_close(handle);
    }
    /**
     * @brief Übernimmt die Datei, other ist danach leer.
     * @param other Die bisherige Datei
     */
    File(File&& other) noexcept : handle(std::exchange(other.handle, nullptr)) {}
    /**
     * @brief Schließt die eigene Datei und übernimmt other.
     * @param other Die bisherige Datei
     * @return Diese Datei
     */
    File& operator=(File&& other) noexcept {
        if (this != &other) {
            if (handle) gtw_file_close(handle);
            handle = std::exchange(other.handle, nullptr);
        }
        return *this;
    }
    File(const File&) = delete;
    File& operator=(const File&) = delete;

    /// @brief Größe laut Kamera. @return Bytes
    uint64_t size() const {
        uint64_t n = 0;
        detail::check(gtw_file_size(need(), &n));
        return n;
    }
    /**
     * @brief Liest aus der Datei.
     * @param offset Position in der Datei
     * @param data   Speicher für size Byte
     * @param size   Gewünschte Zahl der Byte
     * @return Gelesene Byte, am Dateiende weniger als verlangt
     */
    size_t read(uint64_t offset, void* data, size_t size) {
        size_t done = 0;
        detail::check(gtw_file_read(need(), offset, data, size, &done));
        return done;
    }
    /**
     * @brief Schreibt in die Datei.
     * @param offset Position in der Datei
     * @param data   Die Daten
     * @param size   Zahl der Byte
     * @throws Error mit #GTW_ERR_FILE, wenn die Kamera weniger angenommen hat
     */
    void write(uint64_t offset, const void* data, size_t size) {
        size_t done = 0;
        detail::check(gtw_file_write(need(), offset, data, size, &done));
    }
    /// @brief Schließt die Datei und meldet Fehler. Danach ist das Objekt leer.
    void close() { detail::check(gtw_file_close(std::exchange(handle, nullptr))); }

private:
    friend class Camera;
    /// @brief Handle für die C-API. @return Das Handle @throws Error ohne offene Datei
    gtw_file* need() const {
        if (!handle) throw Error(GTW_ERR_INVALID_ARGUMENT, "File is not open");
        return handle;
    }
    gtw_file* handle = nullptr;  ///< Handle der C-API
};

inline File Camera::open(const std::string& file, gtw_file_mode mode, uint32_t timeoutMs) {
    File f;
    detail::check(gtw_file_open(need(), file.c_str(), mode, timeoutMs, &f.handle));
    return f;
}

inline std::vector<unsigned char> Camera::readFile(const std::string& file, uint32_t timeoutMs) {
    File f = open(file, GTW_FILE_READ, timeoutMs);
    std::vector<unsigned char> data;
    std::vector<unsigned char> block(65536);
    for (;;) {
        const size_t n = f.read(data.size(), block.data(), block.size());
        data.insert(data.end(), block.begin(), block.begin() + static_cast<std::ptrdiff_t>(n));
        if (n < block.size()) break;
    }
    f.close();
    return data;
}

inline void Camera::writeFile(const std::string& file, const std::vector<unsigned char>& data, uint32_t timeoutMs) {
    File f = open(file, GTW_FILE_WRITE, timeoutMs);
    f.write(0, data.data(), data.size());
    f.close();
}

/**
 * @brief Öffnet die erste passende Kamera aus allen Producern in GENICAM_GENTL64_PATH.
 *
 * Beispiele: "" erste Kamera, "GEV||" erste GigE-Kamera, "||9896" Seriennummer, "sv_gev_tl||" über diesen Producer.
 *
 * @param selector  Auswahl wie bei gtw::matches()
 * @param access    Zugriffsart
 * @param timeoutMs Wartezeit je Interface beim Suchen
 * @return Die Kamera
 * @throws Error mit #GTW_ERR_NOT_FOUND und den Gründen je Producer und Kamera, wenn keine passt oder sich öffnen lässt
 */
inline Camera open(const std::string& selector = "", gtw_access access = GTW_ACCESS_CONTROL, uint32_t timeoutMs = 1000);
inline Camera open(const std::string& selector, gtw_access access, uint32_t timeoutMs) {
    std::string problems;
    gtw_version();  // wie in list()
    for (const auto& cti : producers()) {
        try {
            detail::System system(cti);
            for (const auto& c : system.cameras(cti, timeoutMs)) {
                if (!matches(c, selector)) continue;
                gtw_camera* handle = nullptr;
                if (gtw_camera_open(system.get(), c.interfaceId.c_str(), c.id.c_str(), access, &handle) == GTW_OK) return Camera(handle, c);
                problems += "\n  " + c.model + " " + c.serial + ": " + gtw_last_error();
            }
        } catch (const Error& e) {
            problems += "\n  " + cti + ": " + e.what();
        }
    }
    throw Error(GTW_ERR_NOT_FOUND, "No matching camera for \"" + selector + "\"" + problems);
}

}

#endif
