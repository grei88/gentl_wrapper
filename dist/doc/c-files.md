# Dateien in der Kamera

Für Kameras mit den Features der Gruppe FileAccessControl.

Seit 1.3.

Die Namen sind die Einträge von "FileSelector".

**Achtung:** Darunter kann die Firmware sein. Falsche Daten oder ein Abbruch können die Kamera unbrauchbar machen.

Dateien vor der Kamera schließen und eine Datei nur aus einem Thread verwenden. Während einer Operation warten Zugriffe anderer Threads auf Features dieser Kamera.

## Typen

<a id="gtw_file_mode"></a>

### gtw_file_mode

```cpp
typedef int32_t gtw_file_mode;
```

Art des Öffnens einer Datei, Werte `GTW_FILE_*`.

| Name | Wert | Beschreibung |
| --- | --- | --- |
| <a id="gtw_file_read"></a>`GTW_FILE_READ` | 0 | Lesen. |
| <a id="gtw_file_write"></a>`GTW_FILE_WRITE` | 1 | Schreiben, bisheriger Inhalt geht verloren. |
| <a id="gtw_file_read_write"></a>`GTW_FILE_READ_WRITE` | 2 | Lesen und schreiben. |

## Funktionen

<a id="gtw_file_open"></a>

### gtw_file_open()

```cpp
gtw_status gtw_file_open(gtw_camera *camera, const char *name, gtw_file_mode mode, uint32_t timeout_ms, gtw_file **out);
```

Öffnet eine Datei in der Kamera.

**Parameter**

- `camera` (in): Die Kamera
- `name` (in): Eintrag von FileSelector
- `mode` (in): Art des Öffnens
- `timeout_ms` (in): Gilt für jede einzelne Operation mit dieser Datei. Löschen und Schreiben in Flash kann lange dauern.
- `out` (out): Die Datei, bei einem Fehler NULL

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_FILE](c-basics.md#gtw_err_file), [GTW_ERR_NOT_FOUND](c-basics.md#gtw_err_not_found) ohne Dateizugriff oder ein anderer Fehler

<a id="gtw_file_size"></a>

### gtw_file_size()

```cpp
gtw_status gtw_file_size(gtw_file *file, uint64_t *size);
```

Größe der Datei laut Kamera.

**Parameter**

- `file` (in): Die Datei
- `size` (out): Größe in Byte

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder [GTW_ERR_NOT_AVAILABLE](c-basics.md#gtw_err_not_available) bzw. [GTW_ERR_NOT_FOUND](c-basics.md#gtw_err_not_found), wenn die Kamera sie nicht angibt

<a id="gtw_file_read-2"></a>

### gtw_file_read()

```cpp
gtw_status gtw_file_read(gtw_file *file, uint64_t offset, void *data, size_t size, size_t *done);
```

Liest aus der Datei, beliebige Längen, intern in Blöcken.

**Parameter**

- `file` (in): Die Datei
- `offset` (in): Position in der Datei
- `data` (out): Speicher für size Byte
- `size` (in): Gewünschte Zahl der Byte
- `done` (out): Gelesene Byte, auch bei einem Fehler gesetzt. Weniger als size bei [GTW_OK](c-basics.md#gtw_ok): Dateiende.

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_FILE](c-basics.md#gtw_err_file) oder ein anderer Fehler

<a id="gtw_file_write-2"></a>

### gtw_file_write()

```cpp
gtw_status gtw_file_write(gtw_file *file, uint64_t offset, const void *data, size_t size, size_t *done);
```

Schreibt in die Datei, beliebige Längen, intern in Blöcken.

**Parameter**

- `file` (in): Die Datei
- `offset` (in): Position in der Datei
- `data` (in): Die Daten
- `size` (in): Zahl der Byte
- `done` (out): Geschriebene Byte, auch bei einem Fehler gesetzt

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder [GTW_ERR_FILE](c-basics.md#gtw_err_file), wenn die Kamera weniger angenommen hat, oder ein anderer Fehler

<a id="gtw_file_close"></a>

### gtw_file_close()

```cpp
gtw_status gtw_file_close(gtw_file *file);
```

Schließt die Datei.

Das Handle ist danach auch bei einem Fehler ungültig.

**Parameter**

- `file` (in): Die Datei, NULL ist erlaubt

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder ein Fehler. Beim Schreiben unbedingt prüfen, manche Kameras prüfen und speichern erst jetzt.

<a id="gtw_file_delete"></a>

### gtw_file_delete()

```cpp
gtw_status gtw_file_delete(gtw_camera *camera, const char *name, uint32_t timeout_ms);
```

Löscht eine Datei in der Kamera.

**Parameter**

- `camera` (in): Die Kamera
- `name` (in): Eintrag von FileSelector
- `timeout_ms` (in): Höchste Wartezeit

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_FILE](c-basics.md#gtw_err_file) oder ein anderer Fehler

---

[Zur Übersicht](README.md)
