<a id="feature"></a>

# gtw::Feature

Ein Feature über `cam["Name"]`: lesen durch Umwandlung, schreiben durch Zuweisung.

```cpp
double e = cam["ExposureTime"];
cam["Width"] = 640;
cam["PixelFormat"] = "Mono8";
```

Das Objekt merkt sich nur Kamera und Namen. Es gilt so lange wie die Kamera.

## Methoden

<a id="feature-feature"></a>

### Feature()

```cpp
Feature(Camera &camera, std::string name);
```

Verweis auf ein Feature.

**Parameter**

- `camera`: Die Kamera
- `name`: Name des Features

<a id="feature-get"></a>

### get()

```cpp
template <class T>
T get() const;
```

Liest den Wert.

**Template-Parameter**

- `T`: Ganzzahl, double, bool oder std::string

**Rückgabe:** Der Wert

<a id="feature-operator"></a>

### operator=()

```cpp
template <class T>
Feature & operator=(const T &value);
```

Schreibt den Wert wie [gtw::Camera::set()](cpp-camera.md#camera-set).

**Parameter**

- `value`: Der Wert, auch ein String-Literal

**Rückgabe:** Dieses Feature

<a id="feature-operator-int64_t"></a>

### operator int64_t()

```cpp
operator int64_t() const;
```

Liest als ganze Zahl.

**Rückgabe:** Der Wert

<a id="feature-operator-double"></a>

### operator double()

```cpp
operator double() const;
```

Liest als Gleitkommazahl.

**Rückgabe:** Der Wert

<a id="feature-operator-bool"></a>

### operator bool()

```cpp
operator bool() const;
```

Liest als bool.

**Rückgabe:** Der Wert

<a id="feature-operator-std-string"></a>

### operator std::string()

```cpp
operator std::string() const;
```

Liest als Text.

**Rückgabe:** Der Wert

<a id="feature-info"></a>

### info()

```cpp
FeatureInfo info() const;
```

Beschreibung.

**Rückgabe:** Wie [gtw::Camera::info()](cpp-camera.md#camera-info)

<a id="feature-entries"></a>

### entries()

```cpp
std::vector< EnumEntry > entries() const;
```

Einträge einer Auswahl.

**Rückgabe:** Wie [gtw::Camera::entries()](cpp-camera.md#camera-entries)

<a id="feature-execute"></a>

### execute()

```cpp
void execute(uint32_t timeoutMs=1000) const;
```

Führt den Befehl aus.

**Parameter**

- `timeoutMs`: Wie bei [gtw::Camera::execute()](cpp-camera.md#camera-execute)

---

[Zur Übersicht](README.md)
