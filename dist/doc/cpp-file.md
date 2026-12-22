<a id="file"></a>

# gtw::File

Eine offene Datei in der Kamera, siehe [gtw::Camera::open()](cpp-camera.md#camera-open).

Der Destruktor schließt sie, verliert dabei aber einen Fehler. Nach dem Schreiben deshalb [close()](#file-close) aufrufen.

## Methoden

<a id="file-file"></a>

### File()

```cpp
File()=default;
```

Keine Datei.

<a id="file-destruct-file"></a>

### ~File()

```cpp
~File();
```

Schließt die Datei, ein Fehler dabei geht verloren.

<a id="file-file-2"></a>

### File()

```cpp
File(File &&other) noexcept;
```

Übernimmt die Datei, other ist danach leer.

**Parameter**

- `other`: Die bisherige Datei

<a id="file-operator"></a>

### operator=()

```cpp
File & operator=(File &&other) noexcept;
```

Schließt die eigene Datei und übernimmt other.

**Parameter**

- `other`: Die bisherige Datei

**Rückgabe:** Diese Datei

<a id="file-size"></a>

### size()

```cpp
uint64_t size() const;
```

Größe laut Kamera.

**Rückgabe:** Bytes

<a id="file-read"></a>

### read()

```cpp
size_t read(uint64_t offset, void *data, size_t size);
```

Liest aus der Datei.

**Parameter**

- `offset`: Position in der Datei
- `data`: Speicher für size Byte
- `size`: Gewünschte Zahl der Byte

**Rückgabe:** Gelesene Byte, am Dateiende weniger als verlangt

<a id="file-write"></a>

### write()

```cpp
void write(uint64_t offset, const void *data, size_t size);
```

Schreibt in die Datei.

**Parameter**

- `offset`: Position in der Datei
- `data`: Die Daten
- `size`: Zahl der Byte

**Ausnahmen**

- `Error`: mit [GTW_ERR_FILE](c-basics.md#gtw_err_file), wenn die Kamera weniger angenommen hat

<a id="file-close"></a>

### close()

```cpp
void close();
```

Schließt die Datei und meldet Fehler. Danach ist das Objekt leer.

---

[Zur Übersicht](README.md)
