# Features

Einstellungen über ihren Namen, zum Beispiel "ExposureTime".

Grundlage ist die XML der Kamera. Der erste Aufruf lädt sie und kann dauern. Jeder Aufruf liest die nötigen Register neu, Werte sind also nie veraltet (Ausnahme: [gtw_set_cache()](#gtw_set_cache)). Beim Schreiben werden Zugriffsrecht, Grenzen und Schrittweite vorher geprüft.

Auch der Producer auf der PC-Seite hat Features, zum Beispiel zur Paketgröße oder Statistik. Seit 1.1 erreicht man sie in allen Funktionen mit einem Vorsatz am Namen: "System:", "Interface:", "Device:" und "Stream:". Beispiel: `gtw_get_int(camera, "Stream:StreamAnnouncedBufferCount", &value)`.

## Typen

<a id="gtw_feature_type"></a>

### gtw_feature_type

```cpp
typedef int32_t gtw_feature_type;
```

Typ eines Features, Werte `GTW_TYPE_*`.

| Name | Wert | Beschreibung |
| --- | --- | --- |
| <a id="gtw_type_unknown"></a>`GTW_TYPE_UNKNOWN` | 0 | Von dieser Bibliothek nicht unterstützt. |
| <a id="gtw_type_int"></a>`GTW_TYPE_INT` | 1 | Ganze Zahl. |
| <a id="gtw_type_float"></a>`GTW_TYPE_FLOAT` | 2 | Gleitkommazahl. |
| <a id="gtw_type_bool"></a>`GTW_TYPE_BOOL` | 3 | Ja oder nein. |
| <a id="gtw_type_enum"></a>`GTW_TYPE_ENUM` | 4 | Auswahl aus benannten Einträgen. |
| <a id="gtw_type_string"></a>`GTW_TYPE_STRING` | 5 | Text. |
| <a id="gtw_type_command"></a>`GTW_TYPE_COMMAND` | 6 | Befehl, siehe [gtw_execute()](#gtw_execute). |
| <a id="gtw_type_register"></a>`GTW_TYPE_REGISTER` | 7 | Rohdaten, siehe [gtw_get_data()](#gtw_get_data). |

<a id="gtw_feature_access"></a>

### gtw_feature_access

```cpp
typedef int32_t gtw_feature_access;
```

Zugriffsrecht eines Features, Werte `GTW_FEATURE_*`.

| Name | Wert | Beschreibung |
| --- | --- | --- |
| <a id="gtw_feature_not_implemented"></a>`GTW_FEATURE_NOT_IMPLEMENTED` | 0 | Gibt es an dieser Kamera nicht. |
| <a id="gtw_feature_not_available"></a>`GTW_FEATURE_NOT_AVAILABLE` | 1 | Zurzeit nicht, hängt von anderen Einstellungen ab. |
| <a id="gtw_feature_write_only"></a>`GTW_FEATURE_WRITE_ONLY` | 2 | Nur schreiben, auch ausführbare Befehle. |
| <a id="gtw_feature_read_only"></a>`GTW_FEATURE_READ_ONLY` | 3 | Nur lesen. |
| <a id="gtw_feature_read_write"></a>`GTW_FEATURE_READ_WRITE` | 4 | Lesen und schreiben. |

<a id="gtw_visibility"></a>

### gtw_visibility

```cpp
typedef int32_t gtw_visibility;
```

Für wen ein Feature gedacht ist, Werte `GTW_VISIBILITY_*`.

| Name | Wert | Beschreibung |
| --- | --- | --- |
| <a id="gtw_visibility_beginner"></a>`GTW_VISIBILITY_BEGINNER` | 0 | Für alle. |
| <a id="gtw_visibility_expert"></a>`GTW_VISIBILITY_EXPERT` | 1 | Für Fachleute. |
| <a id="gtw_visibility_guru"></a>`GTW_VISIBILITY_GURU` | 2 | Nur mit genauer Kenntnis der Kamera. |
| <a id="gtw_visibility_invisible"></a>`GTW_VISIBILITY_INVISIBLE` | 3 | Nicht zum Anzeigen gedacht. |

<a id="gtw_representation"></a>

### gtw_representation

```cpp
typedef int32_t gtw_representation;
```

Vorschlag für die Anzeige von Zahlen, Werte `GTW_REPRESENTATION_*`.

| Name | Wert | Beschreibung |
| --- | --- | --- |
| <a id="gtw_representation_pure_number"></a>`GTW_REPRESENTATION_PURE_NUMBER` | 0 | Dezimalzahl. |
| <a id="gtw_representation_linear"></a>`GTW_REPRESENTATION_LINEAR` | 1 | Schieberegler, linear. |
| <a id="gtw_representation_logarithmic"></a>`GTW_REPRESENTATION_LOGARITHMIC` | 2 | Schieberegler, logarithmisch. |
| <a id="gtw_representation_boolean"></a>`GTW_REPRESENTATION_BOOLEAN` | 3 | Kontrollkästchen. |
| <a id="gtw_representation_hex"></a>`GTW_REPRESENTATION_HEX` | 4 | Hexadezimalzahl. |
| <a id="gtw_representation_ipv4"></a>`GTW_REPRESENTATION_IPV4` | 5 | IP-Adresse. |
| <a id="gtw_representation_mac"></a>`GTW_REPRESENTATION_MAC` | 6 | MAC-Adresse. |

<a id="gtw_feature"></a>

### gtw_feature

```cpp
typedef struct gtw_feature gtw_feature;
```

Beschreibung eines Features.

| Feld | Typ | Beschreibung |
| --- | --- | --- |
| <a id="gtw_feature-struct_size"></a>`struct_size` | `size_t` | Vor dem Aufruf auf `sizeof(gtw_feature)` setzen. |
| <a id="gtw_feature-name"></a>`name` | `char[256]` | Name für die Feature-Funktionen, mit Vorsatz bei Modulen des Producers. |
| <a id="gtw_feature-display_name"></a>`display_name` | `char[256]` | Anzeigename. |
| <a id="gtw_feature-category"></a>`category` | `char[256]` | Name der Kategorie, leer bei internen Knoten. |
| <a id="gtw_feature-unit"></a>`unit` | `char[64]` | Einheit, zum Beispiel "us". |
| <a id="gtw_feature-description"></a>`description` | `char[1024]` | Beschreibung aus der XML. |
| <a id="gtw_feature-type"></a>`type` | `gtw_feature_type` | Typ. |
| <a id="gtw_feature-access"></a>`access` | `gtw_feature_access` | Zugriffsrecht zum Zeitpunkt der Abfrage. |
| <a id="gtw_feature-visibility"></a>`visibility` | `gtw_visibility` | Für wen gedacht. |
| <a id="gtw_feature-representation"></a>`representation` | `gtw_representation` | Vorschlag für die Anzeige. |
| <a id="gtw_feature-is_selector"></a>`is_selector` | `int32_t` | 1: wählt aus, worauf sich andere Features beziehen |
| <a id="gtw_feature-has_range"></a>`has_range` | `int32_t` | 1: die folgenden Grenzen gelten, bei INT die ganzzahligen, bei FLOAT die anderen |
| <a id="gtw_feature-int_min"></a>`int_min` | `int64_t` | Kleinster Wert bei INT. |
| <a id="gtw_feature-int_max"></a>`int_max` | `int64_t` | Größter Wert bei INT. |
| <a id="gtw_feature-int_inc"></a>`int_inc` | `int64_t` | Schrittweite bei INT. |
| <a id="gtw_feature-float_min"></a>`float_min` | `double` | Kleinster Wert bei FLOAT, ohne Grenze -unendlich. |
| <a id="gtw_feature-float_max"></a>`float_max` | `double` | Größter Wert bei FLOAT, ohne Grenze +unendlich. |
| <a id="gtw_feature-entry_count"></a>`entry_count` | `size_t` | Zahl der Einträge bei ENUM, siehe [gtw_enum_entry_at()](#gtw_enum_entry_at). |

<a id="gtw_enum_entry"></a>

### gtw_enum_entry

```cpp
typedef struct gtw_enum_entry gtw_enum_entry;
```

Ein Eintrag eines Auswahl-Features.

| Feld | Typ | Beschreibung |
| --- | --- | --- |
| <a id="gtw_enum_entry-struct_size"></a>`struct_size` | `size_t` | Vor dem Aufruf auf `sizeof(gtw_enum_entry)` setzen. |
| <a id="gtw_enum_entry-name"></a>`name` | `char[256]` | Name für [gtw_set_string()](#gtw_set_string). |
| <a id="gtw_enum_entry-display_name"></a>`display_name` | `char[256]` | Anzeigename. |
| <a id="gtw_enum_entry-value"></a>`value` | `int64_t` | Zahlenwert für [gtw_set_int()](#gtw_set_int). |
| <a id="gtw_enum_entry-is_available"></a>`is_available` | `int32_t` | 1: zurzeit wählbar |

<a id="gtw_module"></a>

### gtw_module

```cpp
typedef int32_t gtw_module;
```

Herkunft von Features, Werte `GTW_MODULE_*`.

| Name | Wert | Beschreibung |
| --- | --- | --- |
| <a id="gtw_module_camera"></a>`GTW_MODULE_CAMERA` | 0 | Die Kamera selbst. |
| <a id="gtw_module_system"></a>`GTW_MODULE_SYSTEM` | 1 | Der Producer selbst, Vorsatz "System:". |
| <a id="gtw_module_interface"></a>`GTW_MODULE_INTERFACE` | 2 | Zum Beispiel die Netzwerkkarte, Vorsatz "Interface:". |
| <a id="gtw_module_device"></a>`GTW_MODULE_DEVICE` | 3 | Die Kamera aus Sicht des Producers, Vorsatz "Device:". |
| <a id="gtw_module_stream"></a>`GTW_MODULE_STREAM` | 4 | Der Datenstrom, wird dafür bei Bedarf geöffnet, Vorsatz "Stream:". |

<a id="gtw_category"></a>

### gtw_category

```cpp
typedef struct gtw_category gtw_category;
```

Eine Kategorie des Feature-Baums.

Seit 1.8.

| Feld | Typ | Beschreibung |
| --- | --- | --- |
| <a id="gtw_category-struct_size"></a>`struct_size` | `size_t` | Vor dem Aufruf auf `sizeof(gtw_category)` setzen. |
| <a id="gtw_category-name"></a>`name` | `char[256]` | Name, wie in [gtw_feature::category](#gtw_feature-category), ohne Vorsatz. |
| <a id="gtw_category-display_name"></a>`display_name` | `char[256]` | Anzeigename. |
| <a id="gtw_category-parent"></a>`parent` | `char[256]` | Name der übergeordneten Kategorie, auf der obersten Ebene leer. |
| <a id="gtw_category-description"></a>`description` | `char[1024]` | Beschreibung aus der XML. |
| <a id="gtw_category-visibility"></a>`visibility` | `gtw_visibility` | Für wen gedacht. |

## Funktionen

<a id="gtw_feature_count"></a>

### gtw_feature_count()

```cpp
gtw_status gtw_feature_count(gtw_camera *camera, size_t *count);
```

Zahl der Features im Kategorienbaum der Kamera.

**Parameter**

- `camera` (in): Die Kamera
- `count` (out): Anzahl

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder ein Fehler

<a id="gtw_feature_by_index"></a>

### gtw_feature_by_index()

```cpp
gtw_status gtw_feature_by_index(gtw_camera *camera, size_t index, gtw_feature *feature);
```

Beschreibung eines Features über seine Nummer.

Die Reihenfolge folgt dem Kategorienbaum der Kamera.

**Parameter**

- `camera` (in): Die Kamera
- `index` (in): Nummer ab 0, kleiner als [gtw_feature_count()](#gtw_feature_count)
- `feature` (in, out): Ergebnis, `struct_size` muss gesetzt sein

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_NOT_FOUND](c-basics.md#gtw_err_not_found) bei zu großem Index oder ein anderer Fehler

<a id="gtw_feature_by_name"></a>

### gtw_feature_by_name()

```cpp
gtw_status gtw_feature_by_name(gtw_camera *camera, const char *name, gtw_feature *feature);
```

Beschreibung eines Features über seinen Namen.

**Parameter**

- `camera` (in): Die Kamera
- `name` (in): Name des Features
- `feature` (in, out): Ergebnis, `struct_size` muss gesetzt sein

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_NOT_FOUND](c-basics.md#gtw_err_not_found) oder ein anderer Fehler

<a id="gtw_enum_entry_at"></a>

### gtw_enum_entry_at()

```cpp
gtw_status gtw_enum_entry_at(gtw_camera *camera, const char *name, size_t index, gtw_enum_entry *entry);
```

Ein Eintrag eines Auswahl-Features.

**Parameter**

- `camera` (in): Die Kamera
- `name` (in): Name des Features vom Typ [GTW_TYPE_ENUM](#gtw_type_enum)
- `index` (in): Nummer ab 0, kleiner als [gtw_feature::entry_count](#gtw_feature-entry_count)
- `entry` (in, out): Ergebnis, `struct_size` muss gesetzt sein

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_NOT_FOUND](c-basics.md#gtw_err_not_found), [GTW_ERR_WRONG_TYPE](c-basics.md#gtw_err_wrong_type) oder ein anderer Fehler

<a id="gtw_module_feature_count"></a>

### gtw_module_feature_count()

```cpp
gtw_status gtw_module_feature_count(gtw_camera *camera, gtw_module module, size_t *count);
```

Wie [gtw_feature_count()](#gtw_feature_count) für ein Modul.

Seit 1.1.

**Parameter**

- `camera` (in): Die Kamera
- `module` (in): Das Modul
- `count` (out): Anzahl

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder ein Fehler, auch wenn der Producer für dieses Modul keine Features anbietet

<a id="gtw_module_feature_by_index"></a>

### gtw_module_feature_by_index()

```cpp
gtw_status gtw_module_feature_by_index(gtw_camera *camera, gtw_module module, size_t index, gtw_feature *feature);
```

Wie [gtw_feature_by_index()](#gtw_feature_by_index) für ein Modul.

Der gelieferte Name enthält den Vorsatz. Seit 1.1.

**Parameter**

- `camera` (in): Die Kamera
- `module` (in): Das Modul
- `index` (in): Nummer ab 0
- `feature` (in, out): Ergebnis, `struct_size` muss gesetzt sein

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder ein Fehler

<a id="gtw_category_count"></a>

### gtw_category_count()

```cpp
gtw_status gtw_category_count(gtw_camera *camera, gtw_module module, size_t *count);
```

Zahl der Kategorien eines Moduls.

Seit 1.8.

**Parameter**

- `camera` (in): Die Kamera
- `module` (in): Das Modul
- `count` (out): Anzahl

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder ein Fehler wie bei [gtw_module_feature_count()](#gtw_module_feature_count)

<a id="gtw_category_by_index"></a>

### gtw_category_by_index()

```cpp
gtw_status gtw_category_by_index(gtw_camera *camera, gtw_module module, size_t index, gtw_category *category);
```

Beschreibung einer Kategorie.

Seit 1.8.

Die Reihenfolge folgt dem Baum, eine Kategorie kommt immer nach ihrer übergeordneten. Die Wurzel "Root" ist nicht dabei. Features, die direkt daran hängen, haben "Root" als [gtw_feature::category](#gtw_feature-category).

**Parameter**

- `camera` (in): Die Kamera
- `module` (in): Das Modul
- `index` (in): Nummer ab 0, kleiner als [gtw_category_count()](#gtw_category_count)
- `category` (in, out): Ergebnis, `struct_size` muss gesetzt sein

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_NOT_FOUND](c-basics.md#gtw_err_not_found) bei zu großem Index oder ein anderer Fehler

<a id="gtw_selected_count"></a>

### gtw_selected_count()

```cpp
gtw_status gtw_selected_count(gtw_camera *camera, const char *name, size_t *count);
```

Zahl der Features, die sich auf ein Auswahl-Feature beziehen ([gtw_feature::is_selector](#gtw_feature-is_selector)).

Seit 1.8.

**Parameter**

- `camera` (in): Die Kamera
- `name` (in): Name des auswählenden Features, zum Beispiel "GainSelector"
- `count` (out): Anzahl, 0 wenn es nichts auswählt

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_NOT_FOUND](c-basics.md#gtw_err_not_found) oder ein anderer Fehler

<a id="gtw_selected_by_index"></a>

### gtw_selected_by_index()

```cpp
gtw_status gtw_selected_by_index(gtw_camera *camera, const char *name, size_t index, char *buffer, size_t *size);
```

Name eines Features, das sich auf ein Auswahl-Feature bezieht.

Seit 1.8.

**Parameter**

- `camera` (in): Die Kamera
- `name` (in): Name des auswählenden Features
- `index` (in): Nummer ab 0, kleiner als [gtw_selected_count()](#gtw_selected_count)
- `buffer` (out): Speicher für den Namen (mit Vorsatz bei Modulen des Producers) oder NULL, um nur die Größe zu erfahren
- `size` (in, out): Wie bei [gtw_camera_xml()](c-cameras.md#gtw_camera_xml)

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_NOT_FOUND](c-basics.md#gtw_err_not_found) bei zu großem Index, [GTW_ERR_BUFFER_TOO_SMALL](c-basics.md#gtw_err_buffer_too_small) oder ein anderer Fehler

<a id="gtw_get_int"></a>

### gtw_get_int()

```cpp
gtw_status gtw_get_int(gtw_camera *camera, const char *name, int64_t *value);
```

Liest ein Feature vom Typ INT oder ENUM (Zahlenwert des Eintrags).

**Parameter**

- `camera` (in): Die Kamera
- `name` (in): Name des Features
- `value` (out): Der Wert

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_NOT_FOUND](c-basics.md#gtw_err_not_found), [GTW_ERR_WRONG_TYPE](c-basics.md#gtw_err_wrong_type), [GTW_ERR_NOT_AVAILABLE](c-basics.md#gtw_err_not_available) oder ein anderer Fehler

<a id="gtw_set_int"></a>

### gtw_set_int()

```cpp
gtw_status gtw_set_int(gtw_camera *camera, const char *name, int64_t value);
```

Schreibt ein Feature vom Typ INT oder ENUM (Zahlenwert des Eintrags).

**Parameter**

- `camera` (in): Die Kamera
- `name` (in): Name des Features
- `value` (in): Der Wert, er muss zu Grenzen und Schrittweite passen

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_INVALID_VALUE](c-basics.md#gtw_err_invalid_value), [GTW_ERR_ACCESS_DENIED](c-basics.md#gtw_err_access_denied) oder ein anderer Fehler

<a id="gtw_get_float"></a>

### gtw_get_float()

```cpp
gtw_status gtw_get_float(gtw_camera *camera, const char *name, double *value);
```

Liest ein Feature vom Typ FLOAT, auch INT und ENUM.

**Parameter**

- `camera` (in): Die Kamera
- `name` (in): Name des Features
- `value` (out): Der Wert

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder ein Fehler wie bei [gtw_get_int()](#gtw_get_int)

<a id="gtw_set_float"></a>

### gtw_set_float()

```cpp
gtw_status gtw_set_float(gtw_camera *camera, const char *name, double value);
```

Schreibt ein Feature vom Typ FLOAT.

**Parameter**

- `camera` (in): Die Kamera
- `name` (in): Name des Features
- `value` (in): Der Wert, er muss innerhalb der Grenzen liegen

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder ein Fehler wie bei [gtw_set_int()](#gtw_set_int)

<a id="gtw_get_bool"></a>

### gtw_get_bool()

```cpp
gtw_status gtw_get_bool(gtw_camera *camera, const char *name, int32_t *value);
```

Liest ein Feature vom Typ BOOL.

**Parameter**

- `camera` (in): Die Kamera
- `name` (in): Name des Features
- `value` (out): 0 oder 1

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder ein Fehler wie bei [gtw_get_int()](#gtw_get_int)

<a id="gtw_set_bool"></a>

### gtw_set_bool()

```cpp
gtw_status gtw_set_bool(gtw_camera *camera, const char *name, int32_t value);
```

Schreibt ein Feature vom Typ BOOL.

**Parameter**

- `camera` (in): Die Kamera
- `name` (in): Name des Features
- `value` (in): 0 für false, sonst true

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder ein Fehler wie bei [gtw_set_int()](#gtw_set_int)

<a id="gtw_get_string"></a>

### gtw_get_string()

```cpp
gtw_status gtw_get_string(gtw_camera *camera, const char *name, char *buffer, size_t *size);
```

Liest ein Feature als Text.

Geht für STRING, ENUM (Name des Eintrags), INT, FLOAT (immer mit Dezimalpunkt) und BOOL ("true", "false").

**Parameter**

- `camera` (in): Die Kamera
- `name` (in): Name des Features
- `buffer` (out): Speicher für den Text oder NULL, um nur die Größe zu erfahren
- `size` (in, out): Wie bei [gtw_camera_xml()](c-cameras.md#gtw_camera_xml)

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_BUFFER_TOO_SMALL](c-basics.md#gtw_err_buffer_too_small) oder ein Fehler wie bei [gtw_get_int()](#gtw_get_int)

<a id="gtw_set_string"></a>

### gtw_set_string()

```cpp
gtw_status gtw_set_string(gtw_camera *camera, const char *name, const char *value);
```

Schreibt ein Feature als Text, für dieselben Typen wie [gtw_get_string()](#gtw_get_string).

**Parameter**

- `camera` (in): Die Kamera
- `name` (in): Name des Features
- `value` (in): Der Wert, bei ENUM der Name des Eintrags, Zahlen auch hexadezimal mit 0x

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder ein Fehler wie bei [gtw_set_int()](#gtw_set_int)

<a id="gtw_get_data"></a>

### gtw_get_data()

```cpp
gtw_status gtw_get_data(gtw_camera *camera, const char *name, void *data, size_t *size);
```

Liest die Rohdaten eines Registers, immer das ganze Register.

**Parameter**

- `camera` (in): Die Kamera
- `name` (in): Name des Features vom Typ [GTW_TYPE_REGISTER](#gtw_type_register) oder eines anderen Registers
- `data` (out): Speicher oder NULL, um nur die Größe zu erfahren
- `size` (in, out): Beim Aufruf die Größe von data, danach die Länge des Registers

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_BUFFER_TOO_SMALL](c-basics.md#gtw_err_buffer_too_small) oder ein anderer Fehler

<a id="gtw_set_data"></a>

### gtw_set_data()

```cpp
gtw_status gtw_set_data(gtw_camera *camera, const char *name, const void *data, size_t size);
```

Schreibt die Rohdaten eines Registers.

Darf kürzer sein und beginnt am Anfang des Registers.

**Parameter**

- `camera` (in): Die Kamera
- `name` (in): Name des Registers
- `data` (in): Die Daten
- `size` (in): Zahl der Byte, höchstens die Länge des Registers

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder ein Fehler

<a id="gtw_execute"></a>

### gtw_execute()

```cpp
gtw_status gtw_execute(gtw_camera *camera, const char *name, uint32_t timeout_ms);
```

Führt einen Befehl aus und wartet, bis die Kamera ihn als erledigt meldet.

**Parameter**

- `camera` (in): Die Kamera
- `name` (in): Name des Befehls
- `timeout_ms` (in): Höchste Wartezeit. 0 wartet nicht, das ist richtig für Befehle, die die Kamera neu starten, zum Beispiel DeviceReset.

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder [GTW_ERR_TIMEOUT](c-basics.md#gtw_err_timeout), wenn der Befehl gesendet, aber nicht bestätigt wurde, oder ein anderer Fehler

<a id="gtw_set_cache"></a>

### gtw_set_cache()

```cpp
gtw_status gtw_set_cache(gtw_camera *camera, uint32_t max_age_ms);
```

Registerinhalte zwischenspeichern und höchstens max_age_ms lang wiederverwenden.

Seit 1.2.

Gedacht für Programme, die viele Features wiederholt lesen, zum Beispiel für eine Anzeige. Schreiben und Befehle über dieses gtw_camera verwerfen den ganzen Speicher, danach wird neu gelesen. Nicht bemerkt werden Änderungen

- durch die Kamera selbst, zum Beispiel ExposureTime bei eingeschalteter Automatik, wenn die XML sie nicht als flüchtig kennzeichnet,
- durch andere Programme oder ein anderes gtw_camera,
- durch Befehle, die mit `timeout_ms = 0` gestartet wurden und noch laufen.

Ein gespeicherter Wert kommt auch dann noch, wenn die Kamera nicht mehr erreichbar ist. Zur Prüfung der Verbindung vorher [gtw_set_cache()](#gtw_set_cache) aufrufen oder mit [gtw_read()](c-cameras.md#gtw_read) lesen, das geht immer an die Kamera.

**Parameter**

- `camera` (in): Die Kamera
- `max_age_ms` (in): Höchstalter. 0 schaltet ab (Voreinstellung), [GTW_INFINITE](c-cameras.md#gtw_infinite) hebt die Grenze auf. Jeder Aufruf verwirft außerdem alles bisher Gespeicherte.

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder [GTW_ERR_INVALID_ARGUMENT](c-basics.md#gtw_err_invalid_argument)

---

[Zur Übersicht](README.md)
