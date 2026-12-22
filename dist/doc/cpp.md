# C++-Schnittstelle gtw.hpp

C++-Schnittstelle zu gentl_wrapper: nur diese Datei einbinden und gegen gentl_wrapper linken, oder mit GTW_DYNAMIC die gtw.dll zur Laufzeit laden.

```cpp
gtw::Camera cam = gtw::open("GEV||");  // Producer|Interface|Kamera, leere Teile passen auf alles
cam.set("ExposureTime", 5000.0);
gtw::Image img = cam.grab();           // startet die Aufnahme beim ersten Mal selbst
img.savePgm("bild.pgm");
```

- Fehler kommen als [gtw::Error](cpp-error.md#error) (abgeleitet von std::runtime_error) mit dem Text aus [gtw_last_error()](c-basics.md#gtw_last_error).
- [gtw::Camera](cpp-camera.md#camera), [gtw::Image](cpp-image.md#image) und [gtw::File](cpp-file.md#file) geben ihre Ressourcen selbst frei. Sie lassen sich verschieben, nicht kopieren.
- Ein [gtw::Image](cpp-image.md#image) aus [gtw::Camera::grab()](cpp-camera.md#camera-grab) gehört zur Kamera: vor dieser freigeben, oder mit [gtw::Image::copy()](cpp-image.md#image-copy) eine eigenständige Kopie machen.
- Threads wie bei der C-API: verschiedene Objekte gleichzeitig, dasselbe Objekt nur mit eigener Absicherung.
- Verlangt C++17.

Mit dem Define `GTW_DYNAMIC` wird nichts gelinkt, das geht auch mit MinGW. Die gtw.dll (Linux: libgtw.so) lädt sich beim ersten Aufruf von selbst, sie gehört neben das Programm. Einen anderen Ort nennt [gtw::loadLibrary()](#loadlibrary). Das Define muss im ganzen Projekt gleich sein, also in den Projekteinstellungen stehen. Die Funktionen der C-API heißen dann `gtw::gtw_read()` statt [`gtw_read()`](c-cameras.md#gtw_read).

SPDX-License-Identifier: MIT

## Klassen

| Klasse | Beschreibung |
| --- | --- |
| [gtw::Error](cpp-error.md) | Fehler der Bibliothek mit Code und Text. |
| [gtw::Image](cpp-image.md) | Ein aufgenommenes Bild. |
| [gtw::Feature](cpp-feature.md) | Ein Feature über `cam["Name"]`: lesen durch Umwandlung, schreiben durch Zuweisung. |
| [gtw::Camera](cpp-camera.md) | Eine offene Kamera. |
| [gtw::File](cpp-file.md) | Eine offene Datei in der Kamera, siehe [gtw::Camera::open()](cpp-camera.md#camera-open). |

## Funktionen

<a id="loadlibrary"></a>

### loadLibrary()

```cpp
void loadLibrary(std::filesystem::path file="gtw.dll");
```

Lädt die gtw.dll, nur mit `GTW_DYNAMIC`.

Der Aufruf ist nur nötig, wenn sie nicht neben dem Programm liegt oder ein Fehler früh auffallen soll. Ohne Verzeichnis im Namen gilt die Suchreihenfolge des Betriebssystems. Ist schon eine geladen, ändert der Aufruf nichts.

**Parameter**

- `file`: Pfad der Bibliothek

**Ausnahmen**

- `Error`: mit [GTW_ERR_LOAD](c-basics.md#gtw_err_load), wenn sie fehlt oder nicht zu dieser Headerdatei passt. Ein neuer Versuch ist möglich

<a id="list"></a>

### list()

```cpp
std::vector< CameraInfo > list(const std::string &selector="", uint32_t timeoutMs=1000);
```

Alle Kameras aller Producer, die zur Auswahl passen.

Producer, die sich nicht laden lassen, werden übersprungen.

**Parameter**

- `selector`: Auswahl wie bei [gtw::matches()](#matches)
- `timeoutMs`: Wartezeit je Interface

**Rückgabe:** Die passenden Kameras

**Ausnahmen**

- `Error`: mit [GTW_ERR_LOAD](c-basics.md#gtw_err_load), wenn mit `GTW_DYNAMIC` die gtw.dll fehlt

<a id="open"></a>

### open()

```cpp
Camera open(const std::string &selector="", gtw_access access=GTW_ACCESS_CONTROL, uint32_t timeoutMs=1000);
```

Öffnet die erste passende Kamera aus allen Producern in GENICAM_GENTL64_PATH.

Beispiele: "" erste Kamera, "GEV||" erste GigE-Kamera, "||9896" Seriennummer, "sv_gev_tl||" über diesen Producer.

**Parameter**

- `selector`: Auswahl wie bei [gtw::matches()](#matches)
- `access`: Zugriffsart
- `timeoutMs`: Wartezeit je Interface beim Suchen

**Rückgabe:** Die Kamera

**Ausnahmen**

- `Error`: mit [GTW_ERR_NOT_FOUND](c-basics.md#gtw_err_not_found) und den Gründen je Producer und Kamera, wenn keine passt oder sich öffnen lässt

## Kameras finden

<a id="producers"></a>

### producers()

```cpp
std::vector< std::string > producers();
```

Alle .cti in den Verzeichnissen aus der Umgebungsvariablen GENICAM_GENTL64_PATH, in dieser Reihenfolge.

**Rückgabe:** Pfade der .cti, jeder nur einmal

<a id="matches"></a>

### matches()

```cpp
bool matches(const CameraInfo &c, const std::string &selector);
```

Prüft, ob eine Kamera zu einer Auswahl "Producer|Interface|Kamera" passt.

Jeder Teil darf fehlen, leer oder "\*" sein, Groß- und Kleinschreibung zählt nicht.

- Producer: Teil des Dateinamens der .cti, die Technik wie "GEV", "U3V", "CXP" (auch "GEVTL"), oder genau ID, Modell oder Dateiname laut Producer.
- Interface: Teil der Interface-ID.
- Kamera: Teil der ID oder des Modells, Seriennummer oder Benutzername.

**Parameter**

- `c`: Die Kamera
- `selector`: Die Auswahl

**Rückgabe:** true, wenn alle drei Teile passen

## Structs

<a id="camerainfo"></a>

### gtw::CameraInfo

Beschreibung einer gefundenen Kamera, siehe [gtw::list()](#list).

| Feld | Typ | Beschreibung |
| --- | --- | --- |
| <a id="camerainfo-producer"></a>`producer` | `std::string` | Pfad der .cti. |
| <a id="camerainfo-id"></a>`id` | `std::string` | ID der Kamera beim Producer. |
| <a id="camerainfo-interfaceid"></a>`interfaceId` | `std::string` | ID des Interfaces. |
| <a id="camerainfo-vendor"></a>`vendor` | `std::string` | Hersteller. |
| <a id="camerainfo-model"></a>`model` | `std::string` | Modell. |
| <a id="camerainfo-serial"></a>`serial` | `std::string` | Seriennummer. |
| <a id="camerainfo-version"></a>`version` | `std::string` | Firmware-Version. |
| <a id="camerainfo-username"></a>`userName` | `std::string` | Vom Benutzer vergebener Name. |
| <a id="camerainfo-tltype"></a>`tlType` | `std::string` | Technik, zum Beispiel "GEV". |
| <a id="camerainfo-status"></a>`status` | `gtw_access_status = GTW_STATUS_UNKNOWN` | Ob die Kamera frei ist. |
| <a id="camerainfo-tlid"></a>`tlId` | `std::string` | ID des Producers, zum Beispiel "SVGenTLGev". |
| <a id="camerainfo-tlmodel"></a>`tlModel` | `std::string` | Modell des Producers. |
| <a id="camerainfo-tlname"></a>`tlName` | `std::string` | Dateiname der .cti laut Producer. |

<a id="chunk"></a>

### gtw::Chunk

Ein Chunk als Rohdaten, gültig solange das Bild lebt.

| Feld | Typ | Beschreibung |
| --- | --- | --- |
| <a id="chunk-id"></a>`id` | `uint64_t` | ChunkID laut Kamera. |
| <a id="chunk-data"></a>`data` | `const void *` | Die Daten. |
| <a id="chunk-size"></a>`size` | `size_t` | Länge in Byte. |

<a id="featureinfo"></a>

### gtw::FeatureInfo

Beschreibung eines Features, siehe [gtw::Camera::info()](cpp-camera.md#camera-info).

| Feld | Typ | Beschreibung |
| --- | --- | --- |
| <a id="featureinfo-name"></a>`name` | `std::string` | Name, mit Vorsatz bei Modulen des Producers. |
| <a id="featureinfo-displayname"></a>`displayName` | `std::string` | Anzeigename. |
| <a id="featureinfo-category"></a>`category` | `std::string` | Kategorie, leer bei internen Knoten. |
| <a id="featureinfo-unit"></a>`unit` | `std::string` | Einheit. |
| <a id="featureinfo-description"></a>`description` | `std::string` | Beschreibung aus der XML. |
| <a id="featureinfo-type"></a>`type` | `gtw_feature_type = GTW_TYPE_UNKNOWN` | Typ. |
| <a id="featureinfo-access"></a>`access` | `gtw_feature_access = GTW_FEATURE_NOT_IMPLEMENTED` | Zugriffsrecht zum Zeitpunkt der Abfrage. |
| <a id="featureinfo-visibility"></a>`visibility` | `gtw_visibility = GTW_VISIBILITY_BEGINNER` | Für wen gedacht. |
| <a id="featureinfo-representation"></a>`representation` | `gtw_representation = GTW_REPRESENTATION_PURE_NUMBER` | Vorschlag für die Anzeige. |
| <a id="featureinfo-isselector"></a>`isSelector` | `bool = false` | Wählt aus, worauf sich andere Features beziehen. |
| <a id="featureinfo-hasrange"></a>`hasRange` | `bool = false` | Die Grenzen gelten. |
| <a id="featureinfo-intmin"></a>`intMin` | `int64_t = 0` | Kleinster Wert bei INT. |
| <a id="featureinfo-intmax"></a>`intMax` | `int64_t = 0` | Größter Wert bei INT. |
| <a id="featureinfo-intinc"></a>`intInc` | `int64_t = 1` | Schrittweite bei INT. |
| <a id="featureinfo-floatmin"></a>`floatMin` | `double = 0` | Kleinster Wert bei FLOAT. |
| <a id="featureinfo-floatmax"></a>`floatMax` | `double = 0` | Größter Wert bei FLOAT. |
| <a id="featureinfo-entrycount"></a>`entryCount` | `size_t = 0` | Zahl der Einträge bei ENUM. |

#### Methoden

<a id="featureinfo-readable"></a>

##### readable()

```cpp
bool readable() const;
```

Ob es sich lesen lässt.

**Rückgabe:** true bei RO und RW

<a id="featureinfo-writable"></a>

##### writable()

```cpp
bool writable() const;
```

Ob es sich schreiben oder ausführen lässt.

**Rückgabe:** true bei WO und RW

<a id="featureinfo-available"></a>

##### available()

```cpp
bool available() const;
```

Ob es zurzeit verwendbar ist.

**Rückgabe:** false bei NI und NA

<a id="enumentry"></a>

### gtw::EnumEntry

Ein Eintrag eines Auswahl-Features.

| Feld | Typ | Beschreibung |
| --- | --- | --- |
| <a id="enumentry-name"></a>`name` | `std::string` | Name für [gtw::Camera::set()](cpp-camera.md#camera-set). |
| <a id="enumentry-displayname"></a>`displayName` | `std::string` | Anzeigename. |
| <a id="enumentry-value"></a>`value` | `int64_t` | Zahlenwert. |
| <a id="enumentry-available"></a>`available` | `bool` | Zurzeit wählbar. |

<a id="categoryinfo"></a>

### gtw::CategoryInfo

Eine Kategorie des Feature-Baums, siehe [gtw::Camera::categories()](cpp-camera.md#camera-categories).

| Feld | Typ | Beschreibung |
| --- | --- | --- |
| <a id="categoryinfo-name"></a>`name` | `std::string` | Name wie in [FeatureInfo::category](#featureinfo-category). |
| <a id="categoryinfo-displayname"></a>`displayName` | `std::string` | Anzeigename. |
| <a id="categoryinfo-parent"></a>`parent` | `std::string` | Übergeordnete Kategorie, auf der obersten Ebene leer. |
| <a id="categoryinfo-description"></a>`description` | `std::string` | Beschreibung aus der XML. |
| <a id="categoryinfo-visibility"></a>`visibility` | `gtw_visibility = GTW_VISIBILITY_BEGINNER` | Für wen gedacht. |

<a id="event"></a>

### gtw::Event

Ein empfangenes Event der Kamera.

| Feld | Typ | Beschreibung |
| --- | --- | --- |
| <a id="event-id"></a>`id` | `uint64_t` | Nummer laut Kamera. |
| <a id="event-name"></a>`name` | `std::string` | Eintrag von EventSelector, sonst leer. |
| <a id="event-data"></a>`data` | `std::vector< unsigned char >` | Rohdaten, höchstens 1024 Byte. |

---

[Zur Übersicht](README.md)
