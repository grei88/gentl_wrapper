# Producer und Kameras

Producer laden, Kameras suchen, öffnen und direkt auf Register zugreifen.

## Typen

<a id="gtw_system"></a>

### gtw_system

```cpp
typedef struct gtw_system gtw_system;
```

Ein geladener Producer (.cti).

Öffnen mit [gtw_system_open()](#gtw_system_open), schließen mit [gtw_system_close()](#gtw_system_close).

<a id="gtw_camera"></a>

### gtw_camera

```cpp
typedef struct gtw_camera gtw_camera;
```

Eine offene Kamera.

Öffnen mit [gtw_camera_open()](#gtw_camera_open), schließen mit [gtw_camera_close()](#gtw_camera_close).

<a id="gtw_frame"></a>

### gtw_frame

```cpp
typedef struct gtw_frame gtw_frame;
```

Ein aufgenommenes Bild aus [gtw_wait_frame()](c-frames.md#gtw_wait_frame), zurückgeben mit [gtw_frame_release()](c-frames.md#gtw_frame_release).

<a id="gtw_file"></a>

### gtw_file

```cpp
typedef struct gtw_file gtw_file;
```

Eine offene Datei in der Kamera, siehe [gtw_file_open()](c-files.md#gtw_file_open).

<a id="gtw_access"></a>

### gtw_access

```cpp
typedef int32_t gtw_access;
```

Zugriffsart beim Öffnen einer Kamera, Werte `GTW_ACCESS_*`.

| Name | Wert | Beschreibung |
| --- | --- | --- |
| <a id="gtw_access_read_only"></a>`GTW_ACCESS_READ_ONLY` | 0 | Nur lesen, auch wenn ein anderes Programm die Kamera steuert. |
| <a id="gtw_access_control"></a>`GTW_ACCESS_CONTROL` | 1 | Lesen und schreiben, andere dürfen mitlesen. |
| <a id="gtw_access_exclusive"></a>`GTW_ACCESS_EXCLUSIVE` | 2 | Lesen und schreiben, sonst niemand. |

<a id="gtw_access_status"></a>

### gtw_access_status

```cpp
typedef int32_t gtw_access_status;
```

Zustand einer Kamera laut Producer, Werte `GTW_STATUS_*` wie im GenTL-Standard.

| Name | Wert | Beschreibung |
| --- | --- | --- |
| <a id="gtw_status_unknown"></a>`GTW_STATUS_UNKNOWN` | 0 | Unbekannt. |
| <a id="gtw_status_read_write"></a>`GTW_STATUS_READ_WRITE` | 1 | Frei. |
| <a id="gtw_status_read_only"></a>`GTW_STATUS_READ_ONLY` | 2 | Nur lesend verfügbar. |
| <a id="gtw_status_no_access"></a>`GTW_STATUS_NO_ACCESS` | 3 | Nicht erreichbar, zum Beispiel falsches Subnetz. |
| <a id="gtw_status_busy"></a>`GTW_STATUS_BUSY` | 4 | Von einem anderen Programm belegt. |
| <a id="gtw_status_open_read_write"></a>`GTW_STATUS_OPEN_READ_WRITE` | 5 | In diesem Programm schon offen. |
| <a id="gtw_status_open_read_only"></a>`GTW_STATUS_OPEN_READ_ONLY` | 6 | In diesem Programm schon nur lesend offen. |

<a id="gtw_camera_info"></a>

### gtw_camera_info

```cpp
typedef struct gtw_camera_info gtw_camera_info;
```

Beschreibung einer gefundenen Kamera.

Unbekannte Angaben sind leer, zu lange werden gekürzt. Die IDs werden nie gekürzt.

| Feld | Typ | Beschreibung |
| --- | --- | --- |
| <a id="gtw_camera_info-struct_size"></a>`struct_size` | `size_t` | Vor dem Aufruf auf `sizeof(gtw_camera_info)` setzen. |
| <a id="gtw_camera_info-id"></a>`id` | `char[512]` | ID der Kamera beim Producer, für [gtw_camera_open()](#gtw_camera_open). |
| <a id="gtw_camera_info-interface_id"></a>`interface_id` | `char[512]` | ID des Interfaces, über das sie erreichbar ist. |
| <a id="gtw_camera_info-vendor"></a>`vendor` | `char[128]` | Hersteller. |
| <a id="gtw_camera_info-model"></a>`model` | `char[128]` | Modell. |
| <a id="gtw_camera_info-serial"></a>`serial` | `char[128]` | Seriennummer. |
| <a id="gtw_camera_info-version"></a>`version` | `char[128]` | Firmware-Version. |
| <a id="gtw_camera_info-user_name"></a>`user_name` | `char[128]` | Vom Benutzer vergebener Name. |
| <a id="gtw_camera_info-display_name"></a>`display_name` | `char[256]` | Anzeigename laut Producer. |
| <a id="gtw_camera_info-tl_type"></a>`tl_type` | `char[32]` | Technik, zum Beispiel "GEV", "U3V", "CXP". |
| <a id="gtw_camera_info-access_status"></a>`access_status` | `gtw_access_status` | Ob die Kamera frei ist. |

<a id="gtw_system_info"></a>

### gtw_system_info

```cpp
typedef struct gtw_system_info gtw_system_info;
```

Angaben eines Producers laut GenTL, siehe [gtw_system_get_info()](#gtw_system_get_info).

Seit 1.5.

| Feld | Typ | Beschreibung |
| --- | --- | --- |
| <a id="gtw_system_info-struct_size"></a>`struct_size` | `size_t` | Vor dem Aufruf auf `sizeof(gtw_system_info)` setzen. |
| <a id="gtw_system_info-id"></a>`id` | `char[256]` | ID, zum Beispiel "SVGenTLGev". |
| <a id="gtw_system_info-vendor"></a>`vendor` | `char[128]` | Hersteller. |
| <a id="gtw_system_info-model"></a>`model` | `char[128]` | Modell. |
| <a id="gtw_system_info-version"></a>`version` | `char[128]` | Version. |
| <a id="gtw_system_info-tl_type"></a>`tl_type` | `char[32]` | Technik, zum Beispiel "GEV", bei mehreren "Mixed". |
| <a id="gtw_system_info-name"></a>`name` | `char[256]` | Dateiname der .cti. |
| <a id="gtw_system_info-display_name"></a>`display_name` | `char[256]` | Anzeigename. |
| <a id="gtw_system_info-path"></a>`path` | `char[1024]` | Vollständiger Pfad der .cti. |

## Makros

<a id="gtw_infinite"></a>

### GTW_INFINITE

```cpp
#define GTW_INFINITE 0xFFFFFFFFu
```

Kein Zeitlimit, für [gtw_wait_frame()](c-frames.md#gtw_wait_frame) und [gtw_wait_event()](c-events.md#gtw_wait_event).

Bei [gtw_set_cache()](c-features.md#gtw_set_cache) keine Altersgrenze.

## Funktionen

<a id="gtw_system_open"></a>

### gtw_system_open()

```cpp
gtw_status gtw_system_open(const char *cti_path, gtw_system **out);
```

Lädt einen Producer.

Mehrfaches Öffnen derselben Datei ist erlaubt, die Systeme teilen sich dann eine Instanz. Die .cti bleibt nach [gtw_system_close()](#gtw_system_close) bis zum Programmende geladen, ist dann aber nicht mehr initialisiert.

**Parameter**

- `cti_path` (in): Pfad der .cti in UTF-8
- `out` (out): Das System, bei einem Fehler NULL

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_NOT_FOUND](c-basics.md#gtw_err_not_found), [GTW_ERR_LOAD](c-basics.md#gtw_err_load), [GTW_ERR_BUSY](c-basics.md#gtw_err_busy) oder ein anderer Fehler

<a id="gtw_system_close"></a>

### gtw_system_close()

```cpp
void gtw_system_close(gtw_system *system);
```

Schließt ein System.

Offene Kameras bleiben verwendbar.

**Parameter**

- `system` (in): Das System, NULL ist erlaubt

<a id="gtw_system_refresh"></a>

### gtw_system_refresh()

```cpp
gtw_status gtw_system_refresh(gtw_system *system, uint32_t timeout_ms, size_t *count);
```

Sucht Kameras.

Interfaces mit Fehlern werden übersprungen. Einen Fehler gibt es erst, wenn kein Interface nutzbar ist.

**Parameter**

- `system` (in): Das System
- `timeout_ms` (in): Wartezeit je Interface, der Aufruf kann also länger dauern
- `count` (out): Zahl der gefundenen Kameras, darf NULL sein

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder ein Fehler

<a id="gtw_system_camera_info"></a>

### gtw_system_camera_info()

```cpp
gtw_status gtw_system_camera_info(gtw_system *system, size_t index, gtw_camera_info *info);
```

Beschreibung einer Kamera aus dem letzten [gtw_system_refresh()](#gtw_system_refresh).

**Parameter**

- `system` (in): Das System
- `index` (in): Nummer der Kamera ab 0
- `info` (in, out): Ergebnis, `struct_size` muss gesetzt sein

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_NOT_FOUND](c-basics.md#gtw_err_not_found) bei zu großem Index oder ein anderer Fehler

<a id="gtw_system_get_info"></a>

### gtw_system_get_info()

```cpp
gtw_status gtw_system_get_info(gtw_system *system, gtw_system_info *info);
```

Angaben des Producers.

Seit 1.5.

Was der Producer nicht liefert, bleibt leer. Zu lange Angaben werden gekürzt.

**Parameter**

- `system` (in): Das System
- `info` (in, out): Ergebnis, `struct_size` muss gesetzt sein

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder [GTW_ERR_INVALID_ARGUMENT](c-basics.md#gtw_err_invalid_argument)

<a id="gtw_camera_open"></a>

### gtw_camera_open()

```cpp
gtw_status gtw_camera_open(gtw_system *system, const char *interface_id, const char *camera_id, gtw_access access, gtw_camera **out);
```

Öffnet eine Kamera aus dem letzten [gtw_system_refresh()](#gtw_system_refresh).

**Parameter**

- `system` (in): Das System
- `interface_id` (in): Interface aus [gtw_camera_info](#gtw_camera_info) oder NULL für den ersten Treffer. Nötig nur, wenn eine Kamera über mehrere Interfaces erreichbar ist.
- `camera_id` (in): ID aus [gtw_camera_info](#gtw_camera_info)
- `access` (in): Zugriffsart, siehe [gtw_access](#gtw_access)
- `out` (out): Die Kamera, bei einem Fehler NULL

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_NOT_FOUND](c-basics.md#gtw_err_not_found), [GTW_ERR_ACCESS_DENIED](c-basics.md#gtw_err_access_denied) oder ein anderer Fehler

<a id="gtw_camera_close"></a>

### gtw_camera_close()

```cpp
void gtw_camera_close(gtw_camera *camera);
```

Schließt eine Kamera.

Stoppt eine laufende Aufnahme, alle Bilder der Kamera werden damit ungültig.

**Parameter**

- `camera` (in): Die Kamera, NULL ist erlaubt

<a id="gtw_read"></a>

### gtw_read()

```cpp
gtw_status gtw_read(gtw_camera *camera, uint64_t address, void *data, size_t size);
```

Liest Register der Kamera, ohne Umrechnung der Bytereihenfolge.

**Parameter**

- `camera` (in): Die Kamera
- `address` (in): Adresse in der Kamera
- `data` (out): Speicher für size Byte
- `size` (in): Zahl der Byte. Es werden immer genau so viele übertragen, sonst gibt es einen Fehler.

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_IO](c-basics.md#gtw_err_io), [GTW_ERR_INVALID_VALUE](c-basics.md#gtw_err_invalid_value) oder ein anderer Fehler

<a id="gtw_write"></a>

### gtw_write()

```cpp
gtw_status gtw_write(gtw_camera *camera, uint64_t address, const void *data, size_t size);
```

Schreibt Register der Kamera, ohne Umrechnung der Bytereihenfolge.

**Parameter**

- `camera` (in): Die Kamera
- `address` (in): Adresse in der Kamera
- `data` (in): Die Daten
- `size` (in): Zahl der Byte. Es werden immer genau so viele übertragen, sonst gibt es einen Fehler.

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_IO](c-basics.md#gtw_err_io), [GTW_ERR_ACCESS_DENIED](c-basics.md#gtw_err_access_denied) oder ein anderer Fehler

<a id="gtw_camera_xml"></a>

### gtw_camera_xml()

```cpp
gtw_status gtw_camera_xml(gtw_camera *camera, char *buffer, size_t *size);
```

GenICam-XML der Kamera, entpackt.

Der erste Aufruf lädt sie und kann dauern.

**Parameter**

- `camera` (in): Die Kamera
- `buffer` (out): Speicher für die XML oder NULL, um nur die Größe zu erfahren
- `size` (in, out): Beim Aufruf die Größe von buffer, danach die Größe der XML, jeweils mit der 0 am Ende

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_BUFFER_TOO_SMALL](c-basics.md#gtw_err_buffer_too_small) oder ein anderer Fehler

---

[Zur Übersicht](README.md)
