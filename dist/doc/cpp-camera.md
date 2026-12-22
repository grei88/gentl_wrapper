<a id="camera"></a>

# gtw::Camera

Eine offene Kamera.

Öffnen meist mit [gtw::open()](cpp.md#open). Der Destruktor stoppt eine laufende Aufnahme und schließt die Kamera. Feature-Namen mit Vorsatz wie "Stream:" gehen an die Module des Producers, siehe [gentl_wrapper.h](README.md).

## Methoden

<a id="camera-camera"></a>

### Camera()

```cpp
Camera()=default;
```

Keine Kamera, operator bool() liefert false.

<a id="camera-camera-2"></a>

### Camera()

```cpp
explicit Camera(const CameraInfo &info, gtw_access access=GTW_ACCESS_CONTROL);
```

Öffnet genau diese Kamera.

Meist ist [gtw::open()](cpp.md#open) bequemer.

**Parameter**

- `info`: Kamera aus [gtw::list()](cpp.md#list)
- `access`: Zugriffsart

**Ausnahmen**

- `Error`: wenn sie sich nicht öffnen lässt

<a id="camera-destruct-camera"></a>

### ~Camera()

```cpp
~Camera();
```

Stoppt eine laufende Aufnahme und schließt die Kamera.

<a id="camera-camera-3"></a>

### Camera()

```cpp
Camera(Camera &&other) noexcept;
```

Übernimmt die Kamera, other ist danach leer.

**Parameter**

- `other`: Die bisherige Kamera

<a id="camera-operator"></a>

### operator=()

```cpp
Camera & operator=(Camera &&other) noexcept;
```

Schließt die eigene Kamera und übernimmt other, das danach leer ist.

**Parameter**

- `other`: Die bisherige Kamera

**Rückgabe:** Diese Kamera

<a id="camera-operator-bool"></a>

### operator bool()

```cpp
explicit operator bool() const;
```

Ob eine Kamera offen ist.

**Rückgabe:** false bei leeren oder verschobenen Objekten

<a id="camera-info"></a>

### info()

```cpp
const CameraInfo & info() const;
```

Beschreibung beim Öffnen.

**Rückgabe:** Die Beschreibung

<a id="camera-get"></a>

### get()

```cpp
gtw_camera * get() const;
```

Handle für Funktionen der C-API.

**Rückgabe:** Das Handle

## Features

<a id="camera-operator-2"></a>

### operator\[\]()

```cpp
Feature operator[](const std::string &name);
```

Verweis auf ein Feature, siehe [gtw::Feature](cpp-feature.md#feature).

**Parameter**

- `name`: Name des Features

**Rückgabe:** Der Verweis

<a id="camera-get-2"></a>

### get()

```cpp
template <class T>
T get(const std::string &name);
```

Liest ein Feature.

**Template-Parameter**

- `T`: Ganzzahl, double, bool oder std::string (bei Auswahlen der Name des Eintrags)

**Parameter**

- `name`: Name des Features

**Rückgabe:** Der Wert

**Ausnahmen**

- `Error`: bei jedem Fehler der C-API

<a id="camera-set"></a>

### set()

```cpp
void set(const std::string &name, const char *value);
```

Schreibt ein Feature als Text, zum Beispiel einen Eintrag einer Auswahl.

**Parameter**

- `name`: Name des Features
- `value`: Der Wert

<a id="camera-set-2"></a>

### set()

```cpp
void set(const std::string &name, const std::string &value);
```

Schreibt ein Feature als Text.

**Parameter**

- `name`: Name des Features
- `value`: Der Wert

<a id="camera-set-3"></a>

### set()

```cpp
void set(const std::string &name, bool value);
```

Schreibt ein Feature vom Typ BOOL.

**Parameter**

- `name`: Name des Features
- `value`: Der Wert

<a id="camera-set-4"></a>

### set()

```cpp
void set(const std::string &name, double value);
```

Schreibt ein Feature vom Typ FLOAT.

**Parameter**

- `name`: Name des Features
- `value`: Der Wert

<a id="camera-set-5"></a>

### set()

```cpp
void set(const std::string &name, float value);
```

Schreibt ein Feature vom Typ FLOAT.

**Parameter**

- `name`: Name des Features
- `value`: Der Wert

<a id="camera-set-6"></a>

### set()

```cpp
template <class T, typename std::enable_if< std::is_integral< T >::value &&!std::is_same< T, bool >::value, int >::type>
void set(const std::string &name, T value);
```

Schreibt eine ganze Zahl, auch an ein Feature vom Typ FLOAT, zum Beispiel `set("ExposureTime", 5000)`.

**Parameter**

- `name`: Name des Features
- `value`: Der Wert

<a id="camera-execute"></a>

### execute()

```cpp
void execute(const std::string &name, uint32_t timeoutMs=1000);
```

Führt einen Befehl aus.

**Parameter**

- `name`: Name des Befehls
- `timeoutMs`: Wie bei [gtw_execute()](c-features.md#gtw_execute)

<a id="camera-has"></a>

### has()

```cpp
bool has(const std::string &name);
```

Ob es das Feature gibt und es zurzeit verwendbar ist.

**Parameter**

- `name`: Name des Features

**Rückgabe:** false auch bei Fehlern

<a id="camera-info-2"></a>

### info()

```cpp
FeatureInfo info(const std::string &name);
```

Beschreibung eines Features.

**Parameter**

- `name`: Name des Features

**Rückgabe:** Die Beschreibung

<a id="camera-features"></a>

### features()

```cpp
std::vector< FeatureInfo > features(gtw_module module=GTW_MODULE_CAMERA);
```

Alle Features eines Moduls in der Reihenfolge des Kategorienbaums.

**Parameter**

- `module`: Das Modul, siehe [gtw_module](c-features.md#gtw_module)

**Rückgabe:** Die Beschreibungen

<a id="camera-categories"></a>

### categories()

```cpp
std::vector< CategoryInfo > categories(gtw_module module=GTW_MODULE_CAMERA);
```

Alle Kategorien eines Moduls, jede nach ihrer übergeordneten.

Die Wurzel "Root" ist nicht dabei.

**Parameter**

- `module`: Das Modul, siehe [gtw_module](c-features.md#gtw_module)

**Rückgabe:** Die Kategorien

<a id="camera-selected"></a>

### selected()

```cpp
std::vector< std::string > selected(const std::string &name);
```

Features, die sich auf ein Auswahl-Feature beziehen, zum Beispiel "Gain" bei "GainSelector".

**Parameter**

- `name`: Name des auswählenden Features

**Rückgabe:** Die Namen, leer wenn es nichts auswählt

<a id="camera-entries"></a>

### entries()

```cpp
std::vector< EnumEntry > entries(const std::string &name);
```

Alle Einträge eines Auswahl-Features.

**Parameter**

- `name`: Name des Features

**Rückgabe:** Die Einträge

<a id="camera-setroi"></a>

### setRoi()

```cpp
void setRoi(int64_t offsetX, int64_t offsetY, int64_t width, int64_t height);
```

Setzt den Bildausschnitt.

Die Reihenfolge ist so gewählt, dass keine Zwischengröße außerhalb des Sensors liegt.

**Parameter**

- `offsetX`: Linker Rand
- `offsetY`: Oberer Rand
- `width`: Breite
- `height`: Höhe

<a id="camera-setfullroi"></a>

### setFullRoi()

```cpp
void setFullRoi();
```

Setzt den größtmöglichen Bildausschnitt.

<a id="camera-read"></a>

### read()

```cpp
void read(uint64_t address, void *data, size_t size);
```

Liest Register, siehe [gtw_read()](c-cameras.md#gtw_read).

**Parameter**

- `address`: Adresse
- `data`: Speicher für size Byte
- `size`: Zahl der Byte

<a id="camera-write"></a>

### write()

```cpp
void write(uint64_t address, const void *data, size_t size);
```

Schreibt Register, siehe [gtw_write()](c-cameras.md#gtw_write).

**Parameter**

- `address`: Adresse
- `data`: Die Daten
- `size`: Zahl der Byte

<a id="camera-xml"></a>

### xml()

```cpp
std::string xml();
```

GenICam-XML der Kamera.

**Rückgabe:** Die XML

<a id="camera-cache"></a>

### cache()

```cpp
void cache(uint32_t maxAgeMs);
```

Zwischenspeicher für Registerinhalte, siehe [gtw_set_cache()](c-features.md#gtw_set_cache).

**Parameter**

- `maxAgeMs`: Höchstalter, 0 schaltet ab

## Bilder

<a id="camera-start"></a>

### start()

```cpp
void start(uint32_t buffers=0);
```

Startet die Aufnahme.

Meist unnötig, weil [grab()](#camera-grab) das selbst tut.

**Parameter**

- `buffers`: Zahl der Buffer, 0 nimmt eine Voreinstellung

<a id="camera-stop"></a>

### stop()

```cpp
void stop();
```

Stoppt die Aufnahme.

**Ausnahmen**

- `Error`: mit [GTW_ERR_BUSY](c-basics.md#gtw_err_busy), solange noch Bilder aus [grab()](#camera-grab) leben

<a id="camera-isrunning"></a>

### isRunning()

```cpp
bool isRunning() const;
```

Ob die Aufnahme läuft.

**Rückgabe:** true nach [start()](#camera-start) oder [grab()](#camera-grab), bis [stop()](#camera-stop)

<a id="camera-grab"></a>

### grab()

```cpp
Image grab(uint32_t timeoutMs=5000);
```

Nächstes Bild, ohne Kopie.

Startet die Aufnahme, falls nötig.

**Parameter**

- `timeoutMs`: Höchste Wartezeit

**Rückgabe:** Das Bild

**Ausnahmen**

- `Error`: mit [GTW_ERR_TIMEOUT](c-basics.md#gtw_err_timeout), wenn kein Bild kam

<a id="camera-grabcopy"></a>

### grabCopy()

```cpp
Image grabCopy(uint32_t timeoutMs=5000);
```

Wie [grab()](#camera-grab), aber als Kopie.

Der Buffer geht sofort an die Aufnahme zurück.

**Parameter**

- `timeoutMs`: Höchste Wartezeit

**Rückgabe:** Die Kopie

<a id="camera-cancelgrab"></a>

### cancelGrab()

```cpp
void cancelGrab();
```

Beendet ein laufendes [grab()](#camera-grab) aus einem anderen Thread, siehe [gtw_cancel_wait()](c-frames.md#gtw_cancel_wait).

## Events

<a id="camera-startevents"></a>

### startEvents()

```cpp
void startEvents();
```

Meldet Events beim Producer an, siehe [gtw_start_events()](c-events.md#gtw_start_events).

<a id="camera-stopevents"></a>

### stopEvents()

```cpp
void stopEvents();
```

Meldet Events ab und beendet ein laufendes [waitEvent()](#camera-waitevent).

<a id="camera-waitevent"></a>

### waitEvent()

```cpp
Event waitEvent(uint32_t timeoutMs=0xFFFFFFFFu);
```

Wartet auf das nächste Event, siehe [gtw_wait_event()](c-events.md#gtw_wait_event).

**Parameter**

- `timeoutMs`: Höchste Wartezeit

**Rückgabe:** Das Event

## Dateien in der Kamera

<a id="camera-open"></a>

### open()

```cpp
File open(const std::string &file, gtw_file_mode mode, uint32_t timeoutMs=10000);
```

Öffnet eine Datei in der Kamera.

**Parameter**

- `file`: Eintrag von FileSelector
- `mode`: Art des Öffnens
- `timeoutMs`: Gilt für jede Operation mit dieser Datei

**Rückgabe:** Die Datei

<a id="camera-readfile"></a>

### readFile()

```cpp
std::vector< unsigned char > readFile(const std::string &file, uint32_t timeoutMs=10000);
```

Liest eine ganze Datei.

**Parameter**

- `file`: Eintrag von FileSelector
- `timeoutMs`: Gilt für jede Operation

**Rückgabe:** Der Inhalt

<a id="camera-writefile"></a>

### writeFile()

```cpp
void writeFile(const std::string &file, const std::vector< unsigned char > &data, uint32_t timeoutMs=10000);
```

Ersetzt den Inhalt einer Datei.

**Parameter**

- `file`: Eintrag von FileSelector
- `data`: Der neue Inhalt
- `timeoutMs`: Gilt für jede Operation

<a id="camera-deletefile"></a>

### deleteFile()

```cpp
void deleteFile(const std::string &file, uint32_t timeoutMs=10000);
```

Löscht eine Datei.

**Parameter**

- `file`: Eintrag von FileSelector
- `timeoutMs`: Höchste Wartezeit

---

[Zur Übersicht](README.md)
