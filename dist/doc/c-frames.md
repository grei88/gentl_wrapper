# Bilder aufnehmen

[gtw_start()](#gtw_start), dann wiederholt [gtw_wait_frame()](#gtw_wait_frame) und [gtw_frame_release()](#gtw_frame_release), am Ende [gtw_stop()](#gtw_stop).

Die Bilder werden nicht kopiert. Solange ein Bild ausgeliehen ist, steht sein Buffer der Aufnahme nicht zur Verfügung. Sind alle Buffer ausgeliehen oder voll, gehen neue Bilder verloren, siehe [gtw_frame_info::lost_frames](#gtw_frame_info-lost_frames).

## Typen

<a id="gtw_frame_info"></a>

### gtw_frame_info

```cpp
typedef struct gtw_frame_info gtw_frame_info;
```

Angaben zu einem Bild.

| Feld | Typ | Beschreibung |
| --- | --- | --- |
| <a id="gtw_frame_info-struct_size"></a>`struct_size` | `size_t` | Vor dem Aufruf auf `sizeof(gtw_frame_info)` setzen. |
| <a id="gtw_frame_info-data"></a>`data` | `const void *` | Erstes Pixel, gültig bis [gtw_frame_release()](#gtw_frame_release). |
| <a id="gtw_frame_info-size"></a>`size` | `size_t` | Bytes ab data.<br>Bei eingeschalteten Chunk-Daten stehen diese hinter dem Bild. |
| <a id="gtw_frame_info-width"></a>`width` | `uint32_t` | Breite in Pixeln. |
| <a id="gtw_frame_info-height"></a>`height` | `uint32_t` | Höhe in Pixeln. |
| <a id="gtw_frame_info-offset_x"></a>`offset_x` | `uint32_t` | Lage des Ausschnitts auf dem Sensor, waagrecht. |
| <a id="gtw_frame_info-offset_y"></a>`offset_y` | `uint32_t` | Lage des Ausschnitts auf dem Sensor, senkrecht. |
| <a id="gtw_frame_info-pixel_format"></a>`pixel_format` | `uint32_t` | Wert nach PFNC, zum Beispiel 0x01080001 für Mono8. |
| <a id="gtw_frame_info-padding_x"></a>`padding_x` | `uint32_t` | Füllbytes am Zeilenende. |
| <a id="gtw_frame_info-stride"></a>`stride` | `size_t` | Bytes von Zeile zu Zeile, 0 wenn Zeilen nicht an Bytegrenzen beginnen. |
| <a id="gtw_frame_info-frame_id"></a>`frame_id` | `uint64_t` | Bildnummer der Kamera. |
| <a id="gtw_frame_info-timestamp"></a>`timestamp` | `uint64_t` | Zeitstempel der Kamera in ihren Takten. |
| <a id="gtw_frame_info-lost_frames"></a>`lost_frames` | `uint64_t` | Bilder, die laut Bildnummer seit dem zuletzt gelieferten fehlen. |
| <a id="gtw_frame_info-has_frame_id"></a>`has_frame_id` | `int32_t` | 0: Der Producer liefert keine Bildnummer, Verluste sind nicht erkennbar |
| <a id="gtw_frame_info-is_incomplete"></a>`is_incomplete` | `int32_t` | 1: Teile des Bilds fehlen |

## Funktionen

<a id="gtw_start"></a>

### gtw_start()

```cpp
gtw_status gtw_start(gtw_camera *camera, uint32_t buffer_count);
```

Startet die Aufnahme.

Während der Aufnahme sind Einstellungen wie Width und PixelFormat gesperrt. Kennt der Producer den Befehl "Stream:GVSPAdjustPacketSize" (Vimba X, GigE), wird er beim ersten Start ausgeführt. Das unterbleibt, wenn vorher "GevSCPSPacketSize" oder "Stream:GVSPPacketSize" gesetzt wurde.

**Parameter**

- `camera` (in): Die Kamera
- `buffer_count` (in): Zahl der Buffer, 0 nimmt eine Voreinstellung. Verlangt der Producer mehr, werden es mehr.

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_BUSY](c-basics.md#gtw_err_busy) wenn die Aufnahme schon läuft, oder ein anderer Fehler

<a id="gtw_wait_frame"></a>

### gtw_wait_frame()

```cpp
gtw_status gtw_wait_frame(gtw_camera *camera, uint32_t timeout_ms, gtw_frame **out);
```

Wartet auf das nächste Bild.

Jedes Bild muss mit [gtw_frame_release()](#gtw_frame_release) zurückgegeben werden. Ein Verbindungsverlust erscheint je nach Producer auch nur als [GTW_ERR_TIMEOUT](c-basics.md#gtw_err_timeout). Kommen unerwartet keine Bilder, zeigt ein Zugriff wie `gtw_get_int(camera, "Width", ...)` mit [GTW_ERR_IO](c-basics.md#gtw_err_io), dass die Kamera nicht erreichbar ist. Dann Kamera und System schließen und neu öffnen, die Aufnahme läuft nicht von selbst weiter.

**Parameter**

- `camera` (in): Die Kamera
- `timeout_ms` (in): Höchste Wartezeit, [GTW_INFINITE](c-cameras.md#gtw_infinite) wartet unbegrenzt
- `out` (out): Das Bild, bei einem Fehler NULL

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_TIMEOUT](c-basics.md#gtw_err_timeout), [GTW_ERR_ABORTED](c-basics.md#gtw_err_aborted), [GTW_ERR_NOT_RUNNING](c-basics.md#gtw_err_not_running) oder ein anderer Fehler

<a id="gtw_cancel_wait"></a>

### gtw_cancel_wait()

```cpp
gtw_status gtw_cancel_wait(gtw_camera *camera);
```

Beendet ein laufendes [gtw_wait_frame()](#gtw_wait_frame) aus einem anderen Thread mit [GTW_ERR_ABORTED](c-basics.md#gtw_err_aborted).

Wartet gerade niemand, betrifft es den nächsten Aufruf. Die Aufnahme läuft weiter.

**Parameter**

- `camera` (in): Die Kamera

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder [GTW_ERR_INVALID_ARGUMENT](c-basics.md#gtw_err_invalid_argument)

<a id="gtw_frame_get_info"></a>

### gtw_frame_get_info()

```cpp
gtw_status gtw_frame_get_info(const gtw_frame *frame, gtw_frame_info *info);
```

Angaben zu einem Bild.

**Parameter**

- `frame` (in): Das Bild
- `info` (in, out): Ergebnis, `struct_size` muss gesetzt sein

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder [GTW_ERR_INVALID_ARGUMENT](c-basics.md#gtw_err_invalid_argument)

<a id="gtw_frame_release"></a>

### gtw_frame_release()

```cpp
void gtw_frame_release(gtw_frame *frame);
```

Gibt ein Bild an die Aufnahme zurück.

Danach sind das Bild und `info.data` ungültig.

**Parameter**

- `frame` (in): Das Bild, NULL ist erlaubt

<a id="gtw_stop"></a>

### gtw_stop()

```cpp
gtw_status gtw_stop(gtw_camera *camera);
```

Stoppt die Aufnahme.

Bei jedem Fehler außer [GTW_ERR_BUSY](c-basics.md#gtw_err_busy) ist die Aufnahme trotzdem beendet. Ohne laufende Aufnahme passiert nichts. Nach einem Verbindungsverlust kann der Aufruf einige Sekunden dauern.

**Parameter**

- `camera` (in): Die Kamera

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_BUSY](c-basics.md#gtw_err_busy) wenn noch Bilder ausgeliehen sind (die Aufnahme läuft dann weiter), oder ein anderer Fehler

---

[Zur Übersicht](README.md)
