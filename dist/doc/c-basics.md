# Grundlagen

Version, Fehlercodes und Fehlertexte.

## Makros

<a id="gtw_version_major"></a>

### GTW_VERSION_MAJOR

```cpp
#define GTW_VERSION_MAJOR 1
```

Hauptversion.

Innerhalb einer Hauptversion bleibt die Schnittstelle kompatibel.

<a id="gtw_version_minor"></a>

### GTW_VERSION_MINOR

```cpp
#define GTW_VERSION_MINOR 8
```

Nebenversion, steigt mit neuen Funktionen.

<a id="gtw_version_patch"></a>

### GTW_VERSION_PATCH

```cpp
#define GTW_VERSION_PATCH 2
```

Fehlerbehebungen ohne neue Funktionen.

## Typen

<a id="gtw_status"></a>

### gtw_status

```cpp
typedef int32_t gtw_status;
```

Ergebnis jeder Funktion: [GTW_OK](#gtw_ok) oder ein negativer Fehlercode `GTW_ERR_*`.

| Name | Wert | Beschreibung |
| --- | --- | --- |
| <a id="gtw_ok"></a>`GTW_OK` | 0 | Erfolgreich. |
| <a id="gtw_err_invalid_argument"></a>`GTW_ERR_INVALID_ARGUMENT` | -1 | NULL, falsche Größe, unbekannter Wert. |
| <a id="gtw_err_not_found"></a>`GTW_ERR_NOT_FOUND` | -2 | Datei oder Kamera nicht vorhanden. |
| <a id="gtw_err_load"></a>`GTW_ERR_LOAD` | -3 | .cti lässt sich nicht laden oder ist kein GenTL-Producer |
| <a id="gtw_err_busy"></a>`GTW_ERR_BUSY` | -4 | Producer oder Kamera wird schon verwendet. |
| <a id="gtw_err_access_denied"></a>`GTW_ERR_ACCESS_DENIED` | -5 | Zugriff nicht erlaubt, zum Beispiel Schreiben bei nur lesend geöffneter Kamera. |
| <a id="gtw_err_timeout"></a>`GTW_ERR_TIMEOUT` | -6 | Zeit abgelaufen. |
| <a id="gtw_err_aborted"></a>`GTW_ERR_ABORTED` | -7 | Warten wurde abgebrochen. |
| <a id="gtw_err_io"></a>`GTW_ERR_IO` | -8 | Verbindung zur Kamera gestört. |
| <a id="gtw_err_invalid_value"></a>`GTW_ERR_INVALID_VALUE` | -9 | Kamera oder Producer lehnt Adresse oder Wert ab. |
| <a id="gtw_err_buffer_too_small"></a>`GTW_ERR_BUFFER_TOO_SMALL` | -10 | Der übergebene Speicher reicht nicht. |
| <a id="gtw_err_unsupported"></a>`GTW_ERR_UNSUPPORTED` | -11 | Von Kamera, Producer oder dieser Bibliothek nicht unterstützt. |
| <a id="gtw_err_invalid_data"></a>`GTW_ERR_INVALID_DATA` | -12 | Daten der Kamera sind beschädigt oder unverständlich. |
| <a id="gtw_err_out_of_memory"></a>`GTW_ERR_OUT_OF_MEMORY` | -13 | Zu wenig Speicher. |
| <a id="gtw_err_producer"></a>`GTW_ERR_PRODUCER` | -14 | Sonstiger Fehler des Producers. |
| <a id="gtw_err_internal"></a>`GTW_ERR_INTERNAL` | -15 | Fehler in dieser Bibliothek. |
| <a id="gtw_err_wrong_type"></a>`GTW_ERR_WRONG_TYPE` | -16 | Feature hat einen anderen Typ. |
| <a id="gtw_err_not_available"></a>`GTW_ERR_NOT_AVAILABLE` | -17 | Feature gibt es an dieser Kamera nicht oder zurzeit nicht. |
| <a id="gtw_err_not_running"></a>`GTW_ERR_NOT_RUNNING` | -18 | Keine Aufnahme oder kein [gtw_start_events()](c-events.md#gtw_start_events). |
| <a id="gtw_err_file"></a>`GTW_ERR_FILE` | -19 | Seit 1.3: Die Kamera hat eine Dateioperation abgelehnt. |

## Funktionen

<a id="gtw_version"></a>

### gtw_version()

```cpp
uint32_t gtw_version(void);
```

Version der Bibliothek.

**Rückgabe:** `GTW_VERSION_MAJOR << 16 | GTW_VERSION_MINOR << 8 | GTW_VERSION_PATCH`

<a id="gtw_last_error"></a>

### gtw_last_error()

```cpp
const char * gtw_last_error(void);
```

Text zum letzten Fehler in diesem Thread, seit 1.8.1 auf Englisch.

**Rückgabe:** Text in UTF-8, nie NULL. Gültig bis zum nächsten Fehler im selben Thread.

---

[Zur Übersicht](README.md)
