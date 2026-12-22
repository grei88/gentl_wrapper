/**
 * @file gentl_wrapper.h
 * @brief C-API von gentl_wrapper: Kameras über einen GenTL-Producer (.cti) verwenden.
 *
 * Grundregeln für alle Funktionen:
 * - Jede Funktion mit #gtw_status liefert #GTW_OK oder einen negativen Fehlercode. Den Text dazu liefert gtw_last_error().
 * - Alle Texte sind UTF-8 und enden mit 0.
 * - Structs: vor dem Aufruf `struct_size = sizeof(struct)` setzen.
 * - Verschiedene Handles dürfen gleichzeitig aus mehreren Threads verwendet werden, dasselbe Handle auch,
 *   aber nicht während oder nach seinem Schließen.
 * - Innerhalb von 1.x bleiben Funktionen, Werte und der Aufbau der Structs erhalten. Neue Felder kommen nur am Ende dazu,
 *   neue Fehlercodes sind möglich. Deshalb jeden Wert ungleich #GTW_OK als Fehler behandeln.
 *
 * Für C++ gibt es darüber die Headerdatei gtw.hpp.
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef GENTL_WRAPPER_H
#define GENTL_WRAPPER_H

#include <stddef.h>
#include <stdint.h>

/** @defgroup basics Grundlagen
 *  @brief Version, Fehlercodes und Fehlertexte.
 *  @{ */

/** @brief Hauptversion. Innerhalb einer Hauptversion bleibt die Schnittstelle kompatibel. */
#define GTW_VERSION_MAJOR 1
/** @brief Nebenversion, steigt mit neuen Funktionen. */
#define GTW_VERSION_MINOR 8
/** @brief Fehlerbehebungen ohne neue Funktionen. */
#define GTW_VERSION_PATCH 2

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Ergebnis jeder Funktion: #GTW_OK oder ein negativer Fehlercode `GTW_ERR_*`. */
typedef int32_t gtw_status;
/** @brief Werte für #gtw_status. */
enum {
    GTW_OK = 0,                    /**< Erfolgreich */
    GTW_ERR_INVALID_ARGUMENT = -1, /**< NULL, falsche Größe, unbekannter Wert */
    GTW_ERR_NOT_FOUND = -2,        /**< Datei oder Kamera nicht vorhanden */
    GTW_ERR_LOAD = -3,             /**< .cti lässt sich nicht laden oder ist kein GenTL-Producer */
    GTW_ERR_BUSY = -4,             /**< Producer oder Kamera wird schon verwendet */
    GTW_ERR_ACCESS_DENIED = -5,    /**< Zugriff nicht erlaubt, zum Beispiel Schreiben bei nur lesend geöffneter Kamera */
    GTW_ERR_TIMEOUT = -6,          /**< Zeit abgelaufen */
    GTW_ERR_ABORTED = -7,          /**< Warten wurde abgebrochen */
    GTW_ERR_IO = -8,               /**< Verbindung zur Kamera gestört */
    GTW_ERR_INVALID_VALUE = -9,    /**< Kamera oder Producer lehnt Adresse oder Wert ab */
    GTW_ERR_BUFFER_TOO_SMALL = -10, /**< Der übergebene Speicher reicht nicht */
    GTW_ERR_UNSUPPORTED = -11,     /**< Von Kamera, Producer oder dieser Bibliothek nicht unterstützt */
    GTW_ERR_INVALID_DATA = -12,    /**< Daten der Kamera sind beschädigt oder unverständlich */
    GTW_ERR_OUT_OF_MEMORY = -13,   /**< Zu wenig Speicher */
    GTW_ERR_PRODUCER = -14,        /**< Sonstiger Fehler des Producers */
    GTW_ERR_INTERNAL = -15,        /**< Fehler in dieser Bibliothek */
    GTW_ERR_WRONG_TYPE = -16,      /**< Feature hat einen anderen Typ */
    GTW_ERR_NOT_AVAILABLE = -17,   /**< Feature gibt es an dieser Kamera nicht oder zurzeit nicht */
    GTW_ERR_NOT_RUNNING = -18,     /**< Keine Aufnahme oder kein gtw_start_events() */
    GTW_ERR_FILE = -19             /**< Seit 1.3: Die Kamera hat eine Dateioperation abgelehnt */
};

/** @} */

/** @defgroup cameras Producer und Kameras
 *  @brief Producer laden, Kameras suchen, öffnen und direkt auf Register zugreifen.
 *  @{ */

/** @brief Ein geladener Producer (.cti). Öffnen mit gtw_system_open(), schließen mit gtw_system_close(). */
typedef struct gtw_system gtw_system;
/** @brief Eine offene Kamera. Öffnen mit gtw_camera_open(), schließen mit gtw_camera_close(). */
typedef struct gtw_camera gtw_camera;
/** @brief Ein aufgenommenes Bild aus gtw_wait_frame(), zurückgeben mit gtw_frame_release(). */
typedef struct gtw_frame gtw_frame;
/** @brief Eine offene Datei in der Kamera, siehe gtw_file_open(). */
typedef struct gtw_file gtw_file;

/** @brief Kein Zeitlimit, für gtw_wait_frame() und gtw_wait_event(). Bei gtw_set_cache() keine Altersgrenze. */
#define GTW_INFINITE 0xFFFFFFFFu

/** @brief Zugriffsart beim Öffnen einer Kamera, Werte `GTW_ACCESS_*`. */
typedef int32_t gtw_access;
/** @brief Werte für #gtw_access. */
enum {
    GTW_ACCESS_READ_ONLY = 0, /**< Nur lesen, auch wenn ein anderes Programm die Kamera steuert */
    GTW_ACCESS_CONTROL = 1,   /**< Lesen und schreiben, andere dürfen mitlesen */
    GTW_ACCESS_EXCLUSIVE = 2  /**< Lesen und schreiben, sonst niemand */
};

/** @brief Zustand einer Kamera laut Producer, Werte `GTW_STATUS_*` wie im GenTL-Standard. */
typedef int32_t gtw_access_status;
/** @brief Werte für #gtw_access_status. */
enum {
    GTW_STATUS_UNKNOWN = 0,         /**< Unbekannt */
    GTW_STATUS_READ_WRITE = 1,      /**< Frei */
    GTW_STATUS_READ_ONLY = 2,       /**< Nur lesend verfügbar */
    GTW_STATUS_NO_ACCESS = 3,       /**< Nicht erreichbar, zum Beispiel falsches Subnetz */
    GTW_STATUS_BUSY = 4,            /**< Von einem anderen Programm belegt */
    GTW_STATUS_OPEN_READ_WRITE = 5, /**< In diesem Programm schon offen */
    GTW_STATUS_OPEN_READ_ONLY = 6   /**< In diesem Programm schon nur lesend offen */
};

/** @brief Beschreibung einer gefundenen Kamera.
 *
 * Unbekannte Angaben sind leer, zu lange werden gekürzt. Die IDs werden nie gekürzt. */
typedef struct gtw_camera_info {
    size_t struct_size;               /**< Vor dem Aufruf auf `sizeof(gtw_camera_info)` setzen */
    char id[512];                     /**< ID der Kamera beim Producer, für gtw_camera_open() */
    char interface_id[512];           /**< ID des Interfaces, über das sie erreichbar ist */
    char vendor[128];                 /**< Hersteller */
    char model[128];                  /**< Modell */
    char serial[128];                 /**< Seriennummer */
    char version[128];                /**< Firmware-Version */
    char user_name[128];              /**< Vom Benutzer vergebener Name */
    char display_name[256];           /**< Anzeigename laut Producer */
    char tl_type[32];                 /**< Technik, zum Beispiel "GEV", "U3V", "CXP" */
    gtw_access_status access_status;  /**< Ob die Kamera frei ist */
} gtw_camera_info;

/** @} */

/** @addtogroup basics
 *  @{ */

/**
 * @brief Version der Bibliothek.
 * @return `GTW_VERSION_MAJOR << 16 | GTW_VERSION_MINOR << 8 | GTW_VERSION_PATCH`
 */
uint32_t gtw_version(void);

/**
 * @brief Text zum letzten Fehler in diesem Thread, seit 1.8.1 auf Englisch.
 * @return Text in UTF-8, nie NULL. Gültig bis zum nächsten Fehler im selben Thread.
 */
const char* gtw_last_error(void);

/** @} */

/** @addtogroup cameras
 *  @{ */

/**
 * @brief Lädt einen Producer.
 *
 * Mehrfaches Öffnen derselben Datei ist erlaubt, die Systeme teilen sich dann eine Instanz.
 * Die .cti bleibt nach gtw_system_close() bis zum Programmende geladen, ist dann aber nicht mehr initialisiert.
 *
 * @param[in]  cti_path Pfad der .cti in UTF-8
 * @param[out] out      Das System, bei einem Fehler NULL
 * @return #GTW_OK, #GTW_ERR_NOT_FOUND, #GTW_ERR_LOAD, #GTW_ERR_BUSY oder ein anderer Fehler
 */
gtw_status gtw_system_open(const char* cti_path, gtw_system** out);

/**
 * @brief Schließt ein System. Offene Kameras bleiben verwendbar.
 * @param[in] system Das System, NULL ist erlaubt
 */
void gtw_system_close(gtw_system* system);

/**
 * @brief Sucht Kameras.
 *
 * Interfaces mit Fehlern werden übersprungen. Einen Fehler gibt es erst, wenn kein Interface nutzbar ist.
 *
 * @param[in]  system     Das System
 * @param[in]  timeout_ms Wartezeit je Interface, der Aufruf kann also länger dauern
 * @param[out] count      Zahl der gefundenen Kameras, darf NULL sein
 * @return #GTW_OK oder ein Fehler
 */
gtw_status gtw_system_refresh(gtw_system* system, uint32_t timeout_ms, size_t* count);

/**
 * @brief Beschreibung einer Kamera aus dem letzten gtw_system_refresh().
 * @param[in]     system Das System
 * @param[in]     index  Nummer der Kamera ab 0
 * @param[in,out] info   Ergebnis, `struct_size` muss gesetzt sein
 * @return #GTW_OK, #GTW_ERR_NOT_FOUND bei zu großem Index oder ein anderer Fehler
 */
gtw_status gtw_system_camera_info(gtw_system* system, size_t index, gtw_camera_info* info);

/** @brief Angaben eines Producers laut GenTL, siehe gtw_system_get_info(). Seit 1.5. */
typedef struct gtw_system_info {
    size_t struct_size;      /**< Vor dem Aufruf auf `sizeof(gtw_system_info)` setzen */
    char id[256];            /**< ID, zum Beispiel "SVGenTLGev" */
    char vendor[128];        /**< Hersteller */
    char model[128];         /**< Modell */
    char version[128];       /**< Version */
    char tl_type[32];        /**< Technik, zum Beispiel "GEV", bei mehreren "Mixed" */
    char name[256];          /**< Dateiname der .cti */
    char display_name[256];  /**< Anzeigename */
    char path[1024];         /**< Vollständiger Pfad der .cti */
} gtw_system_info;

/**
 * @brief Angaben des Producers. Seit 1.5.
 *
 * Was der Producer nicht liefert, bleibt leer. Zu lange Angaben werden gekürzt.
 *
 * @param[in]     system Das System
 * @param[in,out] info   Ergebnis, `struct_size` muss gesetzt sein
 * @return #GTW_OK oder #GTW_ERR_INVALID_ARGUMENT
 */
gtw_status gtw_system_get_info(gtw_system* system, gtw_system_info* info);

/**
 * @brief Öffnet eine Kamera aus dem letzten gtw_system_refresh().
 * @param[in]  system       Das System
 * @param[in]  interface_id Interface aus #gtw_camera_info oder NULL für den ersten Treffer. Nötig nur, wenn eine Kamera
 *                          über mehrere Interfaces erreichbar ist.
 * @param[in]  camera_id    ID aus #gtw_camera_info
 * @param[in]  access       Zugriffsart, siehe #gtw_access
 * @param[out] out          Die Kamera, bei einem Fehler NULL
 * @return #GTW_OK, #GTW_ERR_NOT_FOUND, #GTW_ERR_ACCESS_DENIED oder ein anderer Fehler
 */
gtw_status gtw_camera_open(gtw_system* system, const char* interface_id, const char* camera_id, gtw_access access, gtw_camera** out);

/**
 * @brief Schließt eine Kamera. Stoppt eine laufende Aufnahme, alle Bilder der Kamera werden damit ungültig.
 * @param[in] camera Die Kamera, NULL ist erlaubt
 */
void gtw_camera_close(gtw_camera* camera);

/**
 * @brief Liest Register der Kamera, ohne Umrechnung der Bytereihenfolge.
 * @param[in]  camera  Die Kamera
 * @param[in]  address Adresse in der Kamera
 * @param[out] data    Speicher für size Byte
 * @param[in]  size    Zahl der Byte. Es werden immer genau so viele übertragen, sonst gibt es einen Fehler.
 * @return #GTW_OK, #GTW_ERR_IO, #GTW_ERR_INVALID_VALUE oder ein anderer Fehler
 */
gtw_status gtw_read(gtw_camera* camera, uint64_t address, void* data, size_t size);

/**
 * @brief Schreibt Register der Kamera, ohne Umrechnung der Bytereihenfolge.
 * @param[in] camera  Die Kamera
 * @param[in] address Adresse in der Kamera
 * @param[in] data    Die Daten
 * @param[in] size    Zahl der Byte. Es werden immer genau so viele übertragen, sonst gibt es einen Fehler.
 * @return #GTW_OK, #GTW_ERR_IO, #GTW_ERR_ACCESS_DENIED oder ein anderer Fehler
 */
gtw_status gtw_write(gtw_camera* camera, uint64_t address, const void* data, size_t size);

/**
 * @brief GenICam-XML der Kamera, entpackt. Der erste Aufruf lädt sie und kann dauern.
 * @param[in]     camera Die Kamera
 * @param[out]    buffer Speicher für die XML oder NULL, um nur die Größe zu erfahren
 * @param[in,out] size   Beim Aufruf die Größe von buffer, danach die Größe der XML, jeweils mit der 0 am Ende
 * @return #GTW_OK, #GTW_ERR_BUFFER_TOO_SMALL oder ein anderer Fehler
 */
gtw_status gtw_camera_xml(gtw_camera* camera, char* buffer, size_t* size);

/** @} */

/** @defgroup features Features
 *  @brief Einstellungen über ihren Namen, zum Beispiel "ExposureTime".
 *
 * Grundlage ist die XML der Kamera. Der erste Aufruf lädt sie und kann dauern.
 * Jeder Aufruf liest die nötigen Register neu, Werte sind also nie veraltet (Ausnahme: gtw_set_cache()). Beim Schreiben
 * werden Zugriffsrecht, Grenzen und Schrittweite vorher geprüft.
 *
 * Auch der Producer auf der PC-Seite hat Features, zum Beispiel zur Paketgröße oder Statistik. Seit 1.1 erreicht man sie
 * in allen Funktionen mit einem Vorsatz am Namen: "System:", "Interface:", "Device:" und "Stream:".
 * Beispiel: `gtw_get_int(camera, "Stream:StreamAnnouncedBufferCount", &value)`.
 *  @{ */

/** @brief Typ eines Features, Werte `GTW_TYPE_*`. */
typedef int32_t gtw_feature_type;
/** @brief Werte für #gtw_feature_type. */
enum {
    GTW_TYPE_UNKNOWN = 0, /**< Von dieser Bibliothek nicht unterstützt */
    GTW_TYPE_INT = 1,     /**< Ganze Zahl */
    GTW_TYPE_FLOAT = 2,   /**< Gleitkommazahl */
    GTW_TYPE_BOOL = 3,    /**< Ja oder nein */
    GTW_TYPE_ENUM = 4,    /**< Auswahl aus benannten Einträgen */
    GTW_TYPE_STRING = 5,  /**< Text */
    GTW_TYPE_COMMAND = 6, /**< Befehl, siehe gtw_execute() */
    GTW_TYPE_REGISTER = 7 /**< Rohdaten, siehe gtw_get_data() */
};

/** @brief Zugriffsrecht eines Features, Werte `GTW_FEATURE_*`. */
typedef int32_t gtw_feature_access;
/** @brief Werte für #gtw_feature_access. */
enum {
    GTW_FEATURE_NOT_IMPLEMENTED = 0, /**< Gibt es an dieser Kamera nicht */
    GTW_FEATURE_NOT_AVAILABLE = 1,   /**< Zurzeit nicht, hängt von anderen Einstellungen ab */
    GTW_FEATURE_WRITE_ONLY = 2,      /**< Nur schreiben, auch ausführbare Befehle */
    GTW_FEATURE_READ_ONLY = 3,       /**< Nur lesen */
    GTW_FEATURE_READ_WRITE = 4       /**< Lesen und schreiben */
};

/** @brief Für wen ein Feature gedacht ist, Werte `GTW_VISIBILITY_*`. */
typedef int32_t gtw_visibility;
/** @brief Werte für #gtw_visibility. */
enum {
    GTW_VISIBILITY_BEGINNER = 0, /**< Für alle */
    GTW_VISIBILITY_EXPERT = 1,   /**< Für Fachleute */
    GTW_VISIBILITY_GURU = 2,     /**< Nur mit genauer Kenntnis der Kamera */
    GTW_VISIBILITY_INVISIBLE = 3 /**< Nicht zum Anzeigen gedacht */
};

/** @brief Vorschlag für die Anzeige von Zahlen, Werte `GTW_REPRESENTATION_*`. */
typedef int32_t gtw_representation;
/** @brief Werte für #gtw_representation. */
enum {
    GTW_REPRESENTATION_PURE_NUMBER = 0, /**< Dezimalzahl */
    GTW_REPRESENTATION_LINEAR = 1,      /**< Schieberegler, linear */
    GTW_REPRESENTATION_LOGARITHMIC = 2, /**< Schieberegler, logarithmisch */
    GTW_REPRESENTATION_BOOLEAN = 3,     /**< Kontrollkästchen */
    GTW_REPRESENTATION_HEX = 4,         /**< Hexadezimalzahl */
    GTW_REPRESENTATION_IPV4 = 5,        /**< IP-Adresse */
    GTW_REPRESENTATION_MAC = 6          /**< MAC-Adresse */
};

/** @brief Beschreibung eines Features. */
typedef struct gtw_feature {
    size_t struct_size;                 /**< Vor dem Aufruf auf `sizeof(gtw_feature)` setzen */
    char name[256];                     /**< Name für die Feature-Funktionen, mit Vorsatz bei Modulen des Producers */
    char display_name[256];             /**< Anzeigename */
    char category[256];                 /**< Name der Kategorie, leer bei internen Knoten */
    char unit[64];                      /**< Einheit, zum Beispiel "us" */
    char description[1024];             /**< Beschreibung aus der XML */
    gtw_feature_type type;              /**< Typ */
    gtw_feature_access access;          /**< Zugriffsrecht zum Zeitpunkt der Abfrage */
    gtw_visibility visibility;          /**< Für wen gedacht */
    gtw_representation representation;  /**< Vorschlag für die Anzeige */
    int32_t is_selector;                /**< 1: wählt aus, worauf sich andere Features beziehen */
    int32_t has_range;                  /**< 1: die folgenden Grenzen gelten, bei INT die ganzzahligen, bei FLOAT die anderen */
    int64_t int_min;                    /**< Kleinster Wert bei INT */
    int64_t int_max;                    /**< Größter Wert bei INT */
    int64_t int_inc;                    /**< Schrittweite bei INT */
    double float_min;                   /**< Kleinster Wert bei FLOAT, ohne Grenze -unendlich */
    double float_max;                   /**< Größter Wert bei FLOAT, ohne Grenze +unendlich */
    size_t entry_count;                 /**< Zahl der Einträge bei ENUM, siehe gtw_enum_entry_at() */
} gtw_feature;

/** @brief Ein Eintrag eines Auswahl-Features. */
typedef struct gtw_enum_entry {
    size_t struct_size;     /**< Vor dem Aufruf auf `sizeof(gtw_enum_entry)` setzen */
    char name[256];         /**< Name für gtw_set_string() */
    char display_name[256]; /**< Anzeigename */
    int64_t value;          /**< Zahlenwert für gtw_set_int() */
    int32_t is_available;   /**< 1: zurzeit wählbar */
} gtw_enum_entry;

/**
 * @brief Zahl der Features im Kategorienbaum der Kamera.
 * @param[in]  camera Die Kamera
 * @param[out] count  Anzahl
 * @return #GTW_OK oder ein Fehler
 */
gtw_status gtw_feature_count(gtw_camera* camera, size_t* count);

/**
 * @brief Beschreibung eines Features über seine Nummer. Die Reihenfolge folgt dem Kategorienbaum der Kamera.
 * @param[in]     camera  Die Kamera
 * @param[in]     index   Nummer ab 0, kleiner als gtw_feature_count()
 * @param[in,out] feature Ergebnis, `struct_size` muss gesetzt sein
 * @return #GTW_OK, #GTW_ERR_NOT_FOUND bei zu großem Index oder ein anderer Fehler
 */
gtw_status gtw_feature_by_index(gtw_camera* camera, size_t index, gtw_feature* feature);

/**
 * @brief Beschreibung eines Features über seinen Namen.
 * @param[in]     camera  Die Kamera
 * @param[in]     name    Name des Features
 * @param[in,out] feature Ergebnis, `struct_size` muss gesetzt sein
 * @return #GTW_OK, #GTW_ERR_NOT_FOUND oder ein anderer Fehler
 */
gtw_status gtw_feature_by_name(gtw_camera* camera, const char* name, gtw_feature* feature);

/**
 * @brief Ein Eintrag eines Auswahl-Features.
 * @param[in]     camera Die Kamera
 * @param[in]     name   Name des Features vom Typ #GTW_TYPE_ENUM
 * @param[in]     index  Nummer ab 0, kleiner als #gtw_feature::entry_count
 * @param[in,out] entry  Ergebnis, `struct_size` muss gesetzt sein
 * @return #GTW_OK, #GTW_ERR_NOT_FOUND, #GTW_ERR_WRONG_TYPE oder ein anderer Fehler
 */
gtw_status gtw_enum_entry_at(gtw_camera* camera, const char* name, size_t index, gtw_enum_entry* entry);

/** @brief Herkunft von Features, Werte `GTW_MODULE_*`. */
typedef int32_t gtw_module;
/** @brief Werte für #gtw_module. */
enum {
    GTW_MODULE_CAMERA = 0,    /**< Die Kamera selbst */
    GTW_MODULE_SYSTEM = 1,    /**< Der Producer selbst, Vorsatz "System:" */
    GTW_MODULE_INTERFACE = 2, /**< Zum Beispiel die Netzwerkkarte, Vorsatz "Interface:" */
    GTW_MODULE_DEVICE = 3,    /**< Die Kamera aus Sicht des Producers, Vorsatz "Device:" */
    GTW_MODULE_STREAM = 4     /**< Der Datenstrom, wird dafür bei Bedarf geöffnet, Vorsatz "Stream:" */
};

/**
 * @brief Wie gtw_feature_count() für ein Modul. Seit 1.1.
 * @param[in]  camera Die Kamera
 * @param[in]  module Das Modul
 * @param[out] count  Anzahl
 * @return #GTW_OK oder ein Fehler, auch wenn der Producer für dieses Modul keine Features anbietet
 */
gtw_status gtw_module_feature_count(gtw_camera* camera, gtw_module module, size_t* count);

/**
 * @brief Wie gtw_feature_by_index() für ein Modul. Der gelieferte Name enthält den Vorsatz. Seit 1.1.
 * @param[in]     camera  Die Kamera
 * @param[in]     module  Das Modul
 * @param[in]     index   Nummer ab 0
 * @param[in,out] feature Ergebnis, `struct_size` muss gesetzt sein
 * @return #GTW_OK oder ein Fehler
 */
gtw_status gtw_module_feature_by_index(gtw_camera* camera, gtw_module module, size_t index, gtw_feature* feature);

/** @brief Eine Kategorie des Feature-Baums. Seit 1.8. */
typedef struct gtw_category {
    size_t struct_size;        /**< Vor dem Aufruf auf `sizeof(gtw_category)` setzen */
    char name[256];            /**< Name, wie in #gtw_feature::category, ohne Vorsatz */
    char display_name[256];    /**< Anzeigename */
    char parent[256];          /**< Name der übergeordneten Kategorie, auf der obersten Ebene leer */
    char description[1024];    /**< Beschreibung aus der XML */
    gtw_visibility visibility; /**< Für wen gedacht */
} gtw_category;
/**
 * @brief Zahl der Kategorien eines Moduls. Seit 1.8.
 * @param[in]  camera Die Kamera
 * @param[in]  module Das Modul
 * @param[out] count  Anzahl
 * @return #GTW_OK oder ein Fehler wie bei gtw_module_feature_count()
 */
gtw_status gtw_category_count(gtw_camera* camera, gtw_module module, size_t* count);
/**
 * @brief Beschreibung einer Kategorie. Seit 1.8.
 *
 * Die Reihenfolge folgt dem Baum, eine Kategorie kommt immer nach ihrer übergeordneten. Die Wurzel "Root" ist nicht dabei.
 * Features, die direkt daran hängen, haben "Root" als #gtw_feature::category.
 *
 * @param[in]     camera   Die Kamera
 * @param[in]     module   Das Modul
 * @param[in]     index    Nummer ab 0, kleiner als gtw_category_count()
 * @param[in,out] category Ergebnis, `struct_size` muss gesetzt sein
 * @return #GTW_OK, #GTW_ERR_NOT_FOUND bei zu großem Index oder ein anderer Fehler
 */
gtw_status gtw_category_by_index(gtw_camera* camera, gtw_module module, size_t index, gtw_category* category);
/**
 * @brief Zahl der Features, die sich auf ein Auswahl-Feature beziehen (#gtw_feature::is_selector). Seit 1.8.
 * @param[in]  camera Die Kamera
 * @param[in]  name   Name des auswählenden Features, zum Beispiel "GainSelector"
 * @param[out] count  Anzahl, 0 wenn es nichts auswählt
 * @return #GTW_OK, #GTW_ERR_NOT_FOUND oder ein anderer Fehler
 */
gtw_status gtw_selected_count(gtw_camera* camera, const char* name, size_t* count);
/**
 * @brief Name eines Features, das sich auf ein Auswahl-Feature bezieht. Seit 1.8.
 * @param[in]     camera Die Kamera
 * @param[in]     name   Name des auswählenden Features
 * @param[in]     index  Nummer ab 0, kleiner als gtw_selected_count()
 * @param[out]    buffer Speicher für den Namen (mit Vorsatz bei Modulen des Producers) oder NULL, um nur die Größe zu erfahren
 * @param[in,out] size   Wie bei gtw_camera_xml()
 * @return #GTW_OK, #GTW_ERR_NOT_FOUND bei zu großem Index, #GTW_ERR_BUFFER_TOO_SMALL oder ein anderer Fehler
 */
gtw_status gtw_selected_by_index(gtw_camera* camera, const char* name, size_t index, char* buffer, size_t* size);
/**
 * @brief Liest ein Feature vom Typ INT oder ENUM (Zahlenwert des Eintrags).
 * @param[in]  camera Die Kamera
 * @param[in]  name   Name des Features
 * @param[out] value  Der Wert
 * @return #GTW_OK, #GTW_ERR_NOT_FOUND, #GTW_ERR_WRONG_TYPE, #GTW_ERR_NOT_AVAILABLE oder ein anderer Fehler
 */
gtw_status gtw_get_int(gtw_camera* camera, const char* name, int64_t* value);

/**
 * @brief Schreibt ein Feature vom Typ INT oder ENUM (Zahlenwert des Eintrags).
 * @param[in] camera Die Kamera
 * @param[in] name   Name des Features
 * @param[in] value  Der Wert, er muss zu Grenzen und Schrittweite passen
 * @return #GTW_OK, #GTW_ERR_INVALID_VALUE, #GTW_ERR_ACCESS_DENIED oder ein anderer Fehler
 */
gtw_status gtw_set_int(gtw_camera* camera, const char* name, int64_t value);

/**
 * @brief Liest ein Feature vom Typ FLOAT, auch INT und ENUM.
 * @param[in]  camera Die Kamera
 * @param[in]  name   Name des Features
 * @param[out] value  Der Wert
 * @return #GTW_OK oder ein Fehler wie bei gtw_get_int()
 */
gtw_status gtw_get_float(gtw_camera* camera, const char* name, double* value);

/**
 * @brief Schreibt ein Feature vom Typ FLOAT.
 * @param[in] camera Die Kamera
 * @param[in] name   Name des Features
 * @param[in] value  Der Wert, er muss innerhalb der Grenzen liegen
 * @return #GTW_OK oder ein Fehler wie bei gtw_set_int()
 */
gtw_status gtw_set_float(gtw_camera* camera, const char* name, double value);

/**
 * @brief Liest ein Feature vom Typ BOOL.
 * @param[in]  camera Die Kamera
 * @param[in]  name   Name des Features
 * @param[out] value  0 oder 1
 * @return #GTW_OK oder ein Fehler wie bei gtw_get_int()
 */
gtw_status gtw_get_bool(gtw_camera* camera, const char* name, int32_t* value);

/**
 * @brief Schreibt ein Feature vom Typ BOOL.
 * @param[in] camera Die Kamera
 * @param[in] name   Name des Features
 * @param[in] value  0 für false, sonst true
 * @return #GTW_OK oder ein Fehler wie bei gtw_set_int()
 */
gtw_status gtw_set_bool(gtw_camera* camera, const char* name, int32_t value);

/**
 * @brief Liest ein Feature als Text.
 *
 * Geht für STRING, ENUM (Name des Eintrags), INT, FLOAT (immer mit Dezimalpunkt) und BOOL ("true", "false").
 *
 * @param[in]     camera Die Kamera
 * @param[in]     name   Name des Features
 * @param[out]    buffer Speicher für den Text oder NULL, um nur die Größe zu erfahren
 * @param[in,out] size   Wie bei gtw_camera_xml()
 * @return #GTW_OK, #GTW_ERR_BUFFER_TOO_SMALL oder ein Fehler wie bei gtw_get_int()
 */
gtw_status gtw_get_string(gtw_camera* camera, const char* name, char* buffer, size_t* size);

/**
 * @brief Schreibt ein Feature als Text, für dieselben Typen wie gtw_get_string().
 * @param[in] camera Die Kamera
 * @param[in] name   Name des Features
 * @param[in] value  Der Wert, bei ENUM der Name des Eintrags, Zahlen auch hexadezimal mit 0x
 * @return #GTW_OK oder ein Fehler wie bei gtw_set_int()
 */
gtw_status gtw_set_string(gtw_camera* camera, const char* name, const char* value);

/**
 * @brief Liest die Rohdaten eines Registers, immer das ganze Register.
 * @param[in]     camera Die Kamera
 * @param[in]     name   Name des Features vom Typ #GTW_TYPE_REGISTER oder eines anderen Registers
 * @param[out]    data   Speicher oder NULL, um nur die Größe zu erfahren
 * @param[in,out] size   Beim Aufruf die Größe von data, danach die Länge des Registers
 * @return #GTW_OK, #GTW_ERR_BUFFER_TOO_SMALL oder ein anderer Fehler
 */
gtw_status gtw_get_data(gtw_camera* camera, const char* name, void* data, size_t* size);

/**
 * @brief Schreibt die Rohdaten eines Registers. Darf kürzer sein und beginnt am Anfang des Registers.
 * @param[in] camera Die Kamera
 * @param[in] name   Name des Registers
 * @param[in] data   Die Daten
 * @param[in] size   Zahl der Byte, höchstens die Länge des Registers
 * @return #GTW_OK oder ein Fehler
 */
gtw_status gtw_set_data(gtw_camera* camera, const char* name, const void* data, size_t size);

/**
 * @brief Führt einen Befehl aus und wartet, bis die Kamera ihn als erledigt meldet.
 * @param[in] camera     Die Kamera
 * @param[in] name       Name des Befehls
 * @param[in] timeout_ms Höchste Wartezeit. 0 wartet nicht, das ist richtig für Befehle, die die Kamera neu starten,
 *                       zum Beispiel DeviceReset.
 * @return #GTW_OK oder #GTW_ERR_TIMEOUT, wenn der Befehl gesendet, aber nicht bestätigt wurde, oder ein anderer Fehler
 */
gtw_status gtw_execute(gtw_camera* camera, const char* name, uint32_t timeout_ms);

/**
 * @brief Registerinhalte zwischenspeichern und höchstens max_age_ms lang wiederverwenden. Seit 1.2.
 *
 * Gedacht für Programme, die viele Features wiederholt lesen, zum Beispiel für eine Anzeige. Schreiben und Befehle über
 * dieses gtw_camera verwerfen den ganzen Speicher, danach wird neu gelesen. Nicht bemerkt werden Änderungen
 *  - durch die Kamera selbst, zum Beispiel ExposureTime bei eingeschalteter Automatik, wenn die XML sie nicht als flüchtig
 *    kennzeichnet,
 *  - durch andere Programme oder ein anderes gtw_camera,
 *  - durch Befehle, die mit `timeout_ms = 0` gestartet wurden und noch laufen.
 *
 * Ein gespeicherter Wert kommt auch dann noch, wenn die Kamera nicht mehr erreichbar ist. Zur Prüfung der Verbindung vorher
 * gtw_set_cache() aufrufen oder mit gtw_read() lesen, das geht immer an die Kamera.
 *
 * @param[in] camera     Die Kamera
 * @param[in] max_age_ms Höchstalter. 0 schaltet ab (Voreinstellung), #GTW_INFINITE hebt die Grenze auf. Jeder Aufruf
 *                       verwirft außerdem alles bisher Gespeicherte.
 * @return #GTW_OK oder #GTW_ERR_INVALID_ARGUMENT
 */
gtw_status gtw_set_cache(gtw_camera* camera, uint32_t max_age_ms);

/** @} */

/** @defgroup frames Bilder aufnehmen
 *  @brief gtw_start(), dann wiederholt gtw_wait_frame() und gtw_frame_release(), am Ende gtw_stop().
 *
 * Die Bilder werden nicht kopiert. Solange ein Bild ausgeliehen ist, steht sein Buffer der Aufnahme nicht zur Verfügung.
 * Sind alle Buffer ausgeliehen oder voll, gehen neue Bilder verloren, siehe #gtw_frame_info::lost_frames.
 *  @{ */

/** @brief Angaben zu einem Bild. */
typedef struct gtw_frame_info {
    size_t struct_size;     /**< Vor dem Aufruf auf `sizeof(gtw_frame_info)` setzen */
    const void* data;       /**< Erstes Pixel, gültig bis gtw_frame_release() */
    size_t size;            /**< Bytes ab data. Bei eingeschalteten Chunk-Daten stehen diese hinter dem Bild. */
    uint32_t width;         /**< Breite in Pixeln */
    uint32_t height;        /**< Höhe in Pixeln */
    uint32_t offset_x;      /**< Lage des Ausschnitts auf dem Sensor, waagrecht */
    uint32_t offset_y;      /**< Lage des Ausschnitts auf dem Sensor, senkrecht */
    uint32_t pixel_format;  /**< Wert nach PFNC, zum Beispiel 0x01080001 für Mono8 */
    uint32_t padding_x;     /**< Füllbytes am Zeilenende */
    size_t stride;          /**< Bytes von Zeile zu Zeile, 0 wenn Zeilen nicht an Bytegrenzen beginnen */
    uint64_t frame_id;      /**< Bildnummer der Kamera */
    uint64_t timestamp;     /**< Zeitstempel der Kamera in ihren Takten */
    uint64_t lost_frames;   /**< Bilder, die laut Bildnummer seit dem zuletzt gelieferten fehlen */
    int32_t has_frame_id;   /**< 0: Der Producer liefert keine Bildnummer, Verluste sind nicht erkennbar */
    int32_t is_incomplete;  /**< 1: Teile des Bilds fehlen */
} gtw_frame_info;

/**
 * @brief Startet die Aufnahme.
 *
 * Während der Aufnahme sind Einstellungen wie Width und PixelFormat gesperrt.
 * Kennt der Producer den Befehl "Stream:GVSPAdjustPacketSize" (Vimba X, GigE), wird er beim ersten Start ausgeführt.
 * Das unterbleibt, wenn vorher "GevSCPSPacketSize" oder "Stream:GVSPPacketSize" gesetzt wurde.
 *
 * @param[in] camera       Die Kamera
 * @param[in] buffer_count Zahl der Buffer, 0 nimmt eine Voreinstellung. Verlangt der Producer mehr, werden es mehr.
 * @return #GTW_OK, #GTW_ERR_BUSY wenn die Aufnahme schon läuft, oder ein anderer Fehler
 */
gtw_status gtw_start(gtw_camera* camera, uint32_t buffer_count);

/**
 * @brief Wartet auf das nächste Bild.
 *
 * Jedes Bild muss mit gtw_frame_release() zurückgegeben werden.
 * Ein Verbindungsverlust erscheint je nach Producer auch nur als #GTW_ERR_TIMEOUT. Kommen unerwartet keine Bilder,
 * zeigt ein Zugriff wie `gtw_get_int(camera, "Width", ...)` mit #GTW_ERR_IO, dass die Kamera nicht erreichbar ist. Dann
 * Kamera und System schließen und neu öffnen, die Aufnahme läuft nicht von selbst weiter.
 *
 * @param[in]  camera     Die Kamera
 * @param[in]  timeout_ms Höchste Wartezeit, #GTW_INFINITE wartet unbegrenzt
 * @param[out] out        Das Bild, bei einem Fehler NULL
 * @return #GTW_OK, #GTW_ERR_TIMEOUT, #GTW_ERR_ABORTED, #GTW_ERR_NOT_RUNNING oder ein anderer Fehler
 */
gtw_status gtw_wait_frame(gtw_camera* camera, uint32_t timeout_ms, gtw_frame** out);

/**
 * @brief Beendet ein laufendes gtw_wait_frame() aus einem anderen Thread mit #GTW_ERR_ABORTED.
 *
 * Wartet gerade niemand, betrifft es den nächsten Aufruf. Die Aufnahme läuft weiter.
 *
 * @param[in] camera Die Kamera
 * @return #GTW_OK oder #GTW_ERR_INVALID_ARGUMENT
 */
gtw_status gtw_cancel_wait(gtw_camera* camera);

/**
 * @brief Angaben zu einem Bild.
 * @param[in]     frame Das Bild
 * @param[in,out] info  Ergebnis, `struct_size` muss gesetzt sein
 * @return #GTW_OK oder #GTW_ERR_INVALID_ARGUMENT
 */
gtw_status gtw_frame_get_info(const gtw_frame* frame, gtw_frame_info* info);

/**
 * @brief Gibt ein Bild an die Aufnahme zurück. Danach sind das Bild und `info.data` ungültig.
 * @param[in] frame Das Bild, NULL ist erlaubt
 */
void gtw_frame_release(gtw_frame* frame);

/**
 * @brief Stoppt die Aufnahme.
 *
 * Bei jedem Fehler außer #GTW_ERR_BUSY ist die Aufnahme trotzdem beendet. Ohne laufende Aufnahme passiert nichts.
 * Nach einem Verbindungsverlust kann der Aufruf einige Sekunden dauern.
 *
 * @param[in] camera Die Kamera
 * @return #GTW_OK, #GTW_ERR_BUSY wenn noch Bilder ausgeliehen sind (die Aufnahme läuft dann weiter), oder ein anderer Fehler
 */
gtw_status gtw_stop(gtw_camera* camera);

/** @} */

/** @defgroup chunks Chunk-Daten
 *  @brief Zusatzangaben, die die Kamera mit jedem Bild überträgt, zum Beispiel die tatsächliche Belichtungszeit. Seit 1.3.
 *
 * Vor gtw_start() einschalten: je Angabe ChunkSelector wählen und ChunkEnable auf true setzen, außerdem ChunkModeActive
 * auf true. Je nach Kamera muss ChunkModeActive davor oder danach kommen, in der falschen Reihenfolge lässt sich
 * ChunkEnable nicht schreiben. Hat das Bild keine Chunk-Daten, ist die Anzahl 0 und die Features sind nicht verfügbar
 * (#GTW_ERR_NOT_AVAILABLE).
 *  @{ */

/** @brief Ein Chunk als Rohdaten. */
typedef struct gtw_chunk {
    size_t struct_size; /**< Vor dem Aufruf auf `sizeof(gtw_chunk)` setzen */
    uint64_t id;        /**< ChunkID laut Kamera */
    const void* data;   /**< Daten, gültig bis gtw_frame_release() */
    size_t size;        /**< Länge in Byte */
} gtw_chunk;

/**
 * @brief Zahl der Chunks in einem Bild. Je nach Kamera ist das Bild selbst auch ein Chunk.
 * @param[in]  frame Das Bild
 * @param[out] count Anzahl, 0 ohne Chunk-Daten
 * @return #GTW_OK, #GTW_ERR_INVALID_DATA bei unglaubwürdigen Angaben des Producers oder ein anderer Fehler
 */
gtw_status gtw_frame_chunk_count(const gtw_frame* frame, size_t* count);

/**
 * @brief Ein Chunk eines Bilds.
 * @param[in]     frame Das Bild
 * @param[in]     index Nummer ab 0, kleiner als gtw_frame_chunk_count()
 * @param[in,out] chunk Ergebnis, `struct_size` muss gesetzt sein
 * @return #GTW_OK, #GTW_ERR_NOT_FOUND bei zu großem Index oder ein anderer Fehler
 */
gtw_status gtw_frame_chunk_at(const gtw_frame* frame, size_t index, gtw_chunk* chunk);

/**
 * @brief Liest ein Feature mit den Werten dieses Bilds, zum Beispiel "ChunkFrameID".
 * @param[in]  frame Das Bild
 * @param[in]  name  Name des Features
 * @param[out] value Der Wert
 * @return #GTW_OK oder ein Fehler wie bei gtw_get_int()
 */
gtw_status gtw_frame_get_int(const gtw_frame* frame, const char* name, int64_t* value);

/**
 * @brief Wie gtw_frame_get_int() für FLOAT, zum Beispiel "ChunkExposureTime".
 * @param[in]  frame Das Bild
 * @param[in]  name  Name des Features
 * @param[out] value Der Wert
 * @return #GTW_OK oder ein Fehler wie bei gtw_get_float()
 */
gtw_status gtw_frame_get_float(const gtw_frame* frame, const char* name, double* value);

/**
 * @brief Wie gtw_frame_get_int() für BOOL.
 * @param[in]  frame Das Bild
 * @param[in]  name  Name des Features
 * @param[out] value 0 oder 1
 * @return #GTW_OK oder ein Fehler wie bei gtw_get_bool()
 */
gtw_status gtw_frame_get_bool(const gtw_frame* frame, const char* name, int32_t* value);

/**
 * @brief Wie gtw_frame_get_int() als Text.
 * @param[in]     frame  Das Bild
 * @param[in]     name   Name des Features
 * @param[out]    buffer Speicher für den Text oder NULL, um nur die Größe zu erfahren
 * @param[in,out] size   Wie bei gtw_camera_xml()
 * @return #GTW_OK oder ein Fehler wie bei gtw_get_string()
 */
gtw_status gtw_frame_get_string(const gtw_frame* frame, const char* name, char* buffer, size_t* size);

/** @} */

/** @defgroup events Events der Kamera
 *  @brief Meldungen, die die Kamera von sich aus schickt, zum Beispiel "Belichtung beendet". Seit 1.3.
 *
 * Zuerst gtw_start_events(), dann die Events einschalten: je Event EventSelector wählen und EventNotification auf "On".
 * Danach wiederholt gtw_wait_event() aufrufen. Das geht unabhängig von einer Aufnahme und aus einem eigenen Thread.
 *  @{ */

/** @brief Ein empfangenes Event. */
typedef struct gtw_event {
    size_t struct_size;       /**< Vor dem Aufruf auf `sizeof(gtw_event)` setzen */
    uint64_t id;              /**< Nummer des Events laut Kamera */
    char name[256];           /**< Eintrag von EventSelector mit dieser Nummer, sonst leer */
    size_t size;              /**< Länge der Daten, kann größer sein als data */
    unsigned char data[1024]; /**< Rohdaten, gekürzt auf die Größe des Felds */
} gtw_event;

/**
 * @brief Meldet beim Producer an, dass Events abgeholt werden. Mehrfacher Aufruf ist erlaubt.
 * @param[in] camera Die Kamera
 * @return #GTW_OK, #GTW_ERR_UNSUPPORTED oder ein anderer Fehler
 */
gtw_status gtw_start_events(gtw_camera* camera);

/**
 * @brief Wartet auf das nächste Event.
 *
 * Danach liefern die zugehörigen Features seine Werte, zum Beispiel `gtw_get_int(camera, "EventExposureEndTimestamp", ...)`,
 * bis das nächste Event mit derselben Nummer abgeholt wird.
 *
 * @param[in]     camera     Die Kamera
 * @param[in]     timeout_ms Höchste Wartezeit, #GTW_INFINITE wartet unbegrenzt
 * @param[in,out] event      Ergebnis, `struct_size` muss gesetzt sein
 * @return #GTW_OK, #GTW_ERR_TIMEOUT, #GTW_ERR_ABORTED, #GTW_ERR_NOT_RUNNING oder ein anderer Fehler
 */
gtw_status gtw_wait_event(gtw_camera* camera, uint32_t timeout_ms, gtw_event* event);

/**
 * @brief Meldet die Events wieder ab und beendet ein laufendes gtw_wait_event() mit #GTW_ERR_ABORTED.
 *
 * EventNotification bleibt, wie es ist.
 *
 * @param[in] camera Die Kamera
 * @return #GTW_OK oder #GTW_ERR_INVALID_ARGUMENT
 */
gtw_status gtw_stop_events(gtw_camera* camera);

/** @} */

/** @defgroup files Dateien in der Kamera
 *  @brief Für Kameras mit den Features der Gruppe FileAccessControl. Seit 1.3.
 *
 * Die Namen sind die Einträge von "FileSelector".
 * @warning Darunter kann die Firmware sein. Falsche Daten oder ein Abbruch können die Kamera unbrauchbar machen.
 *
 * Dateien vor der Kamera schließen und eine Datei nur aus einem Thread verwenden. Während einer Operation warten Zugriffe
 * anderer Threads auf Features dieser Kamera.
 *  @{ */

/** @brief Art des Öffnens einer Datei, Werte `GTW_FILE_*`. */
typedef int32_t gtw_file_mode;
/** @brief Werte für #gtw_file_mode. */
enum {
    GTW_FILE_READ = 0,      /**< Lesen */
    GTW_FILE_WRITE = 1,     /**< Schreiben, bisheriger Inhalt geht verloren */
    GTW_FILE_READ_WRITE = 2 /**< Lesen und schreiben */
};

/**
 * @brief Öffnet eine Datei in der Kamera.
 * @param[in]  camera     Die Kamera
 * @param[in]  name       Eintrag von FileSelector
 * @param[in]  mode       Art des Öffnens
 * @param[in]  timeout_ms Gilt für jede einzelne Operation mit dieser Datei. Löschen und Schreiben in Flash kann lange dauern.
 * @param[out] out        Die Datei, bei einem Fehler NULL
 * @return #GTW_OK, #GTW_ERR_FILE, #GTW_ERR_NOT_FOUND ohne Dateizugriff oder ein anderer Fehler
 */
gtw_status gtw_file_open(gtw_camera* camera, const char* name, gtw_file_mode mode, uint32_t timeout_ms, gtw_file** out);

/**
 * @brief Größe der Datei laut Kamera.
 * @param[in]  file Die Datei
 * @param[out] size Größe in Byte
 * @return #GTW_OK oder #GTW_ERR_NOT_AVAILABLE bzw. #GTW_ERR_NOT_FOUND, wenn die Kamera sie nicht angibt
 */
gtw_status gtw_file_size(gtw_file* file, uint64_t* size);

/**
 * @brief Liest aus der Datei, beliebige Längen, intern in Blöcken.
 * @param[in]  file   Die Datei
 * @param[in]  offset Position in der Datei
 * @param[out] data   Speicher für size Byte
 * @param[in]  size   Gewünschte Zahl der Byte
 * @param[out] done   Gelesene Byte, auch bei einem Fehler gesetzt. Weniger als size bei #GTW_OK: Dateiende.
 * @return #GTW_OK, #GTW_ERR_FILE oder ein anderer Fehler
 */
gtw_status gtw_file_read(gtw_file* file, uint64_t offset, void* data, size_t size, size_t* done);

/**
 * @brief Schreibt in die Datei, beliebige Längen, intern in Blöcken.
 * @param[in]  file   Die Datei
 * @param[in]  offset Position in der Datei
 * @param[in]  data   Die Daten
 * @param[in]  size   Zahl der Byte
 * @param[out] done   Geschriebene Byte, auch bei einem Fehler gesetzt
 * @return #GTW_OK oder #GTW_ERR_FILE, wenn die Kamera weniger angenommen hat, oder ein anderer Fehler
 */
gtw_status gtw_file_write(gtw_file* file, uint64_t offset, const void* data, size_t size, size_t* done);

/**
 * @brief Schließt die Datei. Das Handle ist danach auch bei einem Fehler ungültig.
 * @param[in] file Die Datei, NULL ist erlaubt
 * @return #GTW_OK oder ein Fehler. Beim Schreiben unbedingt prüfen, manche Kameras prüfen und speichern erst jetzt.
 */
gtw_status gtw_file_close(gtw_file* file);

/**
 * @brief Löscht eine Datei in der Kamera.
 * @param[in] camera     Die Kamera
 * @param[in] name       Eintrag von FileSelector
 * @param[in] timeout_ms Höchste Wartezeit
 * @return #GTW_OK, #GTW_ERR_FILE oder ein anderer Fehler
 */
gtw_status gtw_file_delete(gtw_camera* camera, const char* name, uint32_t timeout_ms);

/** @} */

#ifdef __cplusplus
}
#endif

#endif
