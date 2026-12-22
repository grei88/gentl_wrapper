<a id="image"></a>

# gtw::Image

Ein aufgenommenes Bild.

Aus [gtw::Camera::grab()](cpp-camera.md#camera-grab) zeigt es direkt in den Buffer der Aufnahme und gibt ihn im Destruktor zurück. Eine Kopie aus [copy()](#image-copy) oder [gtw::Camera::grabCopy()](cpp-camera.md#camera-grabcopy) besitzt ihre Daten selbst und gilt auch nach dem Schließen der Kamera.

## Methoden

<a id="image-image"></a>

### Image()

```cpp
Image()=default;
```

Leeres Bild, operator bool() liefert false.

<a id="image-destruct-image"></a>

### ~Image()

```cpp
~Image();
```

Gibt den Buffer an die Aufnahme zurück.

<a id="image-image-2"></a>

### Image()

```cpp
Image(Image &&other) noexcept;
```

Übernimmt das Bild, other ist danach leer.

**Parameter**

- `other`: Das bisherige Bild

<a id="image-operator"></a>

### operator=()

```cpp
Image & operator=(Image &&other) noexcept;
```

Gibt das eigene Bild frei und übernimmt other, das danach leer ist.

**Parameter**

- `other`: Das bisherige Bild

**Rückgabe:** Dieses Bild

<a id="image-operator-bool"></a>

### operator bool()

```cpp
explicit operator bool() const;
```

Ob das Bild Daten hat.

**Rückgabe:** false bei leeren oder verschobenen Bildern

<a id="image-width"></a>

### width()

```cpp
uint32_t width() const;
```

Breite.

**Rückgabe:** Pixel

<a id="image-height"></a>

### height()

```cpp
uint32_t height() const;
```

Höhe.

**Rückgabe:** Pixel

<a id="image-pixelformat"></a>

### pixelFormat()

```cpp
uint32_t pixelFormat() const;
```

Pixelformat nach PFNC.

**Rückgabe:** Zum Beispiel 0x01080001 für Mono8

<a id="image-bitsperpixel"></a>

### bitsPerPixel()

```cpp
uint32_t bitsPerPixel() const;
```

Belegte Bits je Pixel laut Pixelformat.

**Rückgabe:** Zum Beispiel 12 bei Mono12Packed, 16 bei Mono12

<a id="image-stride"></a>

### stride()

```cpp
size_t stride() const;
```

Abstand der Zeilen.

**Rückgabe:** Bytes, 0 wenn Zeilen nicht an Bytegrenzen beginnen

<a id="image-data"></a>

### data()

```cpp
const unsigned char * data() const;
```

Erstes Pixel.

**Rückgabe:** Zeiger auf die Daten

<a id="image-size"></a>

### size()

```cpp
size_t size() const;
```

Länge der Daten.

**Rückgabe:** Bytes ab [data()](#image-data), bei Chunk-Daten mit diesen

<a id="image-frameid"></a>

### frameId()

```cpp
uint64_t frameId() const;
```

Bildnummer der Kamera.

**Rückgabe:** Die Nummer

<a id="image-timestamp"></a>

### timestamp()

```cpp
uint64_t timestamp() const;
```

Zeitstempel der Kamera.

**Rückgabe:** Takte der Kamera

<a id="image-lostframes"></a>

### lostFrames()

```cpp
uint64_t lostFrames() const;
```

Verlorene Bilder seit dem vorigen.

**Rückgabe:** Anzahl laut Bildnummer

<a id="image-incomplete"></a>

### incomplete()

```cpp
bool incomplete() const;
```

Ob Teile fehlen.

**Rückgabe:** true bei unvollständigen Bildern

<a id="image-raw"></a>

### raw()

```cpp
const gtw_frame_info & raw() const;
```

Alle Angaben der C-API.

**Rückgabe:** Die Angaben

<a id="image-copy"></a>

### copy()

```cpp
Image copy() const;
```

Eigenständige Kopie.

Sie gilt auch nach Stop und Schließen der Kamera, hat aber keine Chunk-Daten.

**Rückgabe:** Die Kopie

<a id="image-pixels"></a>

### pixels()

```cpp
std::vector< uint16_t > pixels() const;
```

Pixel als Zahlen, eine je Pixel, Zeile für Zeile.

Für Graustufen und Bayer mit 8 bis 16 Bit, auch gepackt (Mono10Packed und Mono12Packed nach GigE Vision, Mono10p und Mono12p nach PFNC).

**Rückgabe:** Die Werte, höchstens [maxValue()](#image-maxvalue)

**Ausnahmen**

- `Error`: mit [GTW_ERR_UNSUPPORTED](c-basics.md#gtw_err_unsupported) bei anderen Formaten, mit [GTW_ERR_INVALID_DATA](c-basics.md#gtw_err_invalid_data) bei zu wenig Daten

<a id="image-mean"></a>

### mean()

```cpp
double mean() const;
```

Mittelwert aller Pixel.

**Rückgabe:** Der Mittelwert

**Ausnahmen**

- `Error`: wie [pixels()](#image-pixels)

<a id="image-maxvalue"></a>

### maxValue()

```cpp
uint16_t maxValue() const;
```

Größter möglicher Pixelwert.

**Rückgabe:** Zum Beispiel 4095 bei 12 gültigen Bits

<a id="image-savepgm"></a>

### savePgm()

```cpp
void savePgm(const std::string &path) const;
```

Speichert als PGM: 8 Bit direkt, sonst mit 16 Bit je Pixel.

Lässt sich mit den meisten Bildprogrammen öffnen.

**Parameter**

- `path`: Dateiname

**Ausnahmen**

- `Error`: wie [pixels()](#image-pixels) oder mit [GTW_ERR_IO](c-basics.md#gtw_err_io), wenn die Datei nicht geschrieben werden kann

<a id="image-saveraw"></a>

### saveRaw()

```cpp
void saveRaw(const std::string &path) const;
```

Speichert die Daten unverändert.

**Parameter**

- `path`: Dateiname

**Ausnahmen**

- `Error`: mit [GTW_ERR_IO](c-basics.md#gtw_err_io), wenn die Datei nicht geschrieben werden kann

<a id="image-chunks"></a>

### chunks()

```cpp
std::vector< Chunk > chunks() const;
```

Chunk-Daten dieses Bilds als Rohdaten.

**Rückgabe:** Die Chunks, leer ohne Chunk-Daten

**Ausnahmen**

- `Error`: mit [GTW_ERR_UNSUPPORTED](c-basics.md#gtw_err_unsupported) bei Kopien

<a id="image-get"></a>

### get()

```cpp
template <class T>
T get(const char *name) const;
```

Liest ein Feature mit den Werten dieses Bilds, zum Beispiel `get<double>("ChunkExposureTime")`.

**Template-Parameter**

- `T`: Ganzzahl, double, bool oder std::string

**Parameter**

- `name`: Name des Features

**Rückgabe:** Der Wert

**Ausnahmen**

- `Error`: mit [GTW_ERR_UNSUPPORTED](c-basics.md#gtw_err_unsupported) bei Kopien oder einem Fehler der C-API

---

[Zur Übersicht](README.md)
