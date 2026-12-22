# Chunk-Daten

Zusatzangaben, die die Kamera mit jedem Bild überträgt, zum Beispiel die tatsächliche Belichtungszeit.

Seit 1.3.

Vor [gtw_start()](c-frames.md#gtw_start) einschalten: je Angabe ChunkSelector wählen und ChunkEnable auf true setzen, außerdem ChunkModeActive auf true. Je nach Kamera muss ChunkModeActive davor oder danach kommen, in der falschen Reihenfolge lässt sich ChunkEnable nicht schreiben. Hat das Bild keine Chunk-Daten, ist die Anzahl 0 und die Features sind nicht verfügbar ([GTW_ERR_NOT_AVAILABLE](c-basics.md#gtw_err_not_available)).

## Typen

<a id="gtw_chunk"></a>

### gtw_chunk

```cpp
typedef struct gtw_chunk gtw_chunk;
```

Ein Chunk als Rohdaten.

| Feld | Typ | Beschreibung |
| --- | --- | --- |
| <a id="gtw_chunk-struct_size"></a>`struct_size` | `size_t` | Vor dem Aufruf auf `sizeof(gtw_chunk)` setzen. |
| <a id="gtw_chunk-id"></a>`id` | `uint64_t` | ChunkID laut Kamera. |
| <a id="gtw_chunk-data"></a>`data` | `const void *` | Daten, gültig bis [gtw_frame_release()](c-frames.md#gtw_frame_release). |
| <a id="gtw_chunk-size"></a>`size` | `size_t` | Länge in Byte. |

## Funktionen

<a id="gtw_frame_chunk_count"></a>

### gtw_frame_chunk_count()

```cpp
gtw_status gtw_frame_chunk_count(const gtw_frame *frame, size_t *count);
```

Zahl der Chunks in einem Bild.

Je nach Kamera ist das Bild selbst auch ein Chunk.

**Parameter**

- `frame` (in): Das Bild
- `count` (out): Anzahl, 0 ohne Chunk-Daten

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_INVALID_DATA](c-basics.md#gtw_err_invalid_data) bei unglaubwürdigen Angaben des Producers oder ein anderer Fehler

<a id="gtw_frame_chunk_at"></a>

### gtw_frame_chunk_at()

```cpp
gtw_status gtw_frame_chunk_at(const gtw_frame *frame, size_t index, gtw_chunk *chunk);
```

Ein Chunk eines Bilds.

**Parameter**

- `frame` (in): Das Bild
- `index` (in): Nummer ab 0, kleiner als [gtw_frame_chunk_count()](#gtw_frame_chunk_count)
- `chunk` (in, out): Ergebnis, `struct_size` muss gesetzt sein

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_NOT_FOUND](c-basics.md#gtw_err_not_found) bei zu großem Index oder ein anderer Fehler

<a id="gtw_frame_get_int"></a>

### gtw_frame_get_int()

```cpp
gtw_status gtw_frame_get_int(const gtw_frame *frame, const char *name, int64_t *value);
```

Liest ein Feature mit den Werten dieses Bilds, zum Beispiel "ChunkFrameID".

**Parameter**

- `frame` (in): Das Bild
- `name` (in): Name des Features
- `value` (out): Der Wert

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder ein Fehler wie bei [gtw_get_int()](c-features.md#gtw_get_int)

<a id="gtw_frame_get_float"></a>

### gtw_frame_get_float()

```cpp
gtw_status gtw_frame_get_float(const gtw_frame *frame, const char *name, double *value);
```

Wie [gtw_frame_get_int()](#gtw_frame_get_int) für FLOAT, zum Beispiel "ChunkExposureTime".

**Parameter**

- `frame` (in): Das Bild
- `name` (in): Name des Features
- `value` (out): Der Wert

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder ein Fehler wie bei [gtw_get_float()](c-features.md#gtw_get_float)

<a id="gtw_frame_get_bool"></a>

### gtw_frame_get_bool()

```cpp
gtw_status gtw_frame_get_bool(const gtw_frame *frame, const char *name, int32_t *value);
```

Wie [gtw_frame_get_int()](#gtw_frame_get_int) für BOOL.

**Parameter**

- `frame` (in): Das Bild
- `name` (in): Name des Features
- `value` (out): 0 oder 1

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder ein Fehler wie bei [gtw_get_bool()](c-features.md#gtw_get_bool)

<a id="gtw_frame_get_string"></a>

### gtw_frame_get_string()

```cpp
gtw_status gtw_frame_get_string(const gtw_frame *frame, const char *name, char *buffer, size_t *size);
```

Wie [gtw_frame_get_int()](#gtw_frame_get_int) als Text.

**Parameter**

- `frame` (in): Das Bild
- `name` (in): Name des Features
- `buffer` (out): Speicher für den Text oder NULL, um nur die Größe zu erfahren
- `size` (in, out): Wie bei [gtw_camera_xml()](c-cameras.md#gtw_camera_xml)

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder ein Fehler wie bei [gtw_get_string()](c-features.md#gtw_get_string)

---

[Zur Übersicht](README.md)
