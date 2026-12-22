# gentl_wrapper

Kleine C/C++-Bibliothek, die Industriekameras über einen GenTL-Producer (`.cti`) findet, einstellt und Bilder aufnimmt. Nach außen gibt es eine C-API, damit sie sich in verschiedene Programme einbinden lässt, dazu eine Headerdatei für C++ und ein Modul für Python.

**Status:** Version 1.8.1. Producer laden und ihre Angaben abfragen, Kameras auflisten und öffnen, Features wie `ExposureTime` über ihren Namen lesen und schreiben, Befehle ausführen, Kategorienbaum und Selektoren abfragen, direkter Registerzugriff, Bilder mit Chunk-Daten aufnehmen, Events der Kamera empfangen, Dateien in der Kamera lesen und schreiben. Der Dateizugriff ist bisher nur mit dem Mock-Producer getestet. Unter Linux bisher nur mit dem Mock-Producer getestet. Fehlertexte sind englisch. Die C-API bleibt innerhalb von 1.x kompatibel.

| Producer (Windows) | Getestet mit |
|---|---|
| SVS-Vistek SVCam Kit 2.5, GigE | eco285MVGE_r4 |
| Allied Vision Vimba X, GigE | eco285MVGE_r4 |
| Allied Vision Vimba X, Kamerasimulator | drei simulierte Kameras |

## Rahmen

- Statisch gelinkt, keine zusätzlichen DLLs. Nur der Producer wird zur Laufzeit geladen. Für Python, andere Sprachen und MinGW gibt es dieselbe C-API zusätzlich als `gtw.dll`.
- Fremdcode nur mit permissiver Lizenz und als Quelltext im Repo.
- Keine GenApi-Referenzimplementierung, kein Hersteller-SDK, kein Aravis.
- Windows mit MSVC und Linux mit GCC, nur 64 Bit (x86-64). C++-Programme mit MinGW verwenden die fertige `gtw.dll`.

Auf dem Ziel-PC muss ein GenTL-Producer installiert sein, der zur Kamera passt. Er kommt meist mit der Software des Kameraherstellers.

## Fertige Dateien

Für Windows liegt der gebaute Stand unter [dist](dist), Bauen ist dafür nicht nötig. Derselbe Ordner hängt als ZIP an jedem [Release](https://github.com/grei88/gentl_wrapper/releases).

| Ordner | Inhalt |
|---|---|
| `dist/windows` | Installation mit `gentl_wrapper.lib` (`/MT`), `bin/gtw.dll` ohne weitere Abhängigkeiten, Header, CMake-Paket und Lizenztexten |
| `dist/windows-md` | dasselbe mit `gentl_wrapper_md.lib` (`/MD`), die DLL braucht hier die VC-Laufzeit |
| `dist/python` | Python-Paket `gtw` samt DLL, installieren mit `pip install dist/python` |
| `dist/bin` | die Beispielprogramme wie `gtw_list` und `gtw_grab`, laufen ohne weitere DLLs |
| `dist/doc` | API-Dokumentation als Markdown |

Nur Release. Wer im eigenen Programm Debug braucht, baut die Bibliothek selbst. Neu erzeugen, nach bestandenen Tests (braucht auch Doxygen und Python):

```
cmake -P cmake/dist.cmake
```

## Bauen

Voraussetzung: CMake ab 3.21 und Visual Studio 2022 (auch Build Tools) oder GCC ab 11 mit Make.

```
cmake --preset windows
cmake --build --preset windows
ctest --preset windows
```

| Preset | Ergebnis |
|---|---|
| `windows` | `gentl_wrapper.lib`, statische MSVC-Laufzeit (`/MT`), das Programm braucht keine weiteren DLLs |
| `windows-md` | `gentl_wrapper_md.lib` für Programme mit dynamischer Laufzeit (`/MD`, Voreinstellung in Visual Studio) |
| `linux` | `libgentl_wrapper.a` |

Dazu entstehen immer die DLL (`gtw.dll`, unter Linux `libgtw.so`) und das Python-Paket unter `build/python/Release`. Für Python das Preset `windows` nehmen, dann braucht die DLL keine weiteren Dateien.

Debug-Varianten heißen zusätzlich `_debug`. Unter Windows muss die Variante zum eigenen Programm passen. C++-Programme bricht der Linker sonst mit `LNK2038` ab, bei reinen C-Programmen gibt es oft nur Warnungen oder Fehler zu doppelten Symbolen (`LNK4098`, `LNK2005`).

Installieren mit Header, CMake-Paket und Lizenztexten:

```
cmake --install build --config Release --prefix <Verzeichnis>
```

| Option | Bedeutung |
|---|---|
| `GTW_BUILD_SHARED` | DLL und Python-Paket bauen. Voreinstellung: an, als Teilprojekt aus |
| `GTW_EMVA_HEADER` | Pfad eines vorhandenen `GenTL_v1_5.h`. Baut zusätzlich `test_abi`, das die eigenen GenTL-Definitionen damit vergleicht |
| `GTW_MINGW_CXX` | Pfad der `g++.exe` von MinGW, zum Beispiel aus Qt. Prüft zusätzlich `gtw.hpp` mit `GTW_DYNAMIC` unter MinGW |

## Verwenden

### C++

Für C++ gibt es [include/gtw.hpp](include/gtw.hpp): ins Projekt aufnehmen, gegen `gentl_wrapper` linken, fertig. Sie verlangt C++17.

```cpp
#include <gtw.hpp>

int main() {
    try {
        gtw::Camera cam = gtw::open("GEV||");  // erste GigE-Kamera, Producer aus GENICAM_GENTL64_PATH
        cam["PixelFormat"] = "Mono8";
        cam.setRoi(0, 0, 640, 480);
        cam["ExposureTime"] = 5000.0;
        for (int i = 0; i < 10; ++i) {
            gtw::Image img = cam.grab();     // startet die Aufnahme beim ersten Mal selbst
            std::printf("Bild %llu: Mittelwert %.1f\n", (unsigned long long)img.frameId(), img.mean());
        }                                    // jedes Image gibt seinen Buffer selbst zurück
        cam.grab().savePgm("bild.pgm");
    } catch (const gtw::Error& e) {
        std::printf("Fehler: %s\n", e.what());
    }
}
```

| Auswahl für `gtw::open` | Bedeutung |
|---|---|
| `""` | erste Kamera |
| `"GEV\|\|"`, `"U3V\|\|"`, `"CXP\|\|"` | erste Kamera dieser Technik |
| `"sv_gev_tl\|\|"` | erste Kamera über den Producer, dessen Dateiname das enthält |
| `"GEVTL\|\|"`, `"SVGenTLGev\|\|"` | Modell oder ID des Producers, genau wie er sie meldet |
| `"\|\|9896"` | Seriennummer, Benutzername oder Teil von Modell oder ID |

Ein `gtw::Image` aus `grab` zeigt direkt in den Buffer und muss vor `stop` freigegeben sein. `grabCopy` oder `img.copy()` liefert eine eigenständige Kopie. `img.pixels()` entpackt Graustufen und Bayer mit 8 bis 16 Bit, auch Mono12Packed sowie Mono10p und Mono12p. Beispiel: [examples/gtw_cpp.cpp](examples/gtw_cpp.cpp)

#### Mit gtw.dll statt statischer Bibliothek, auch für MinGW

Mit dem Define `GTW_DYNAMIC` lädt `gtw.hpp` die `gtw.dll` selbst zur Laufzeit. Es wird nichts gelinkt, und Compiler, Laufzeit (`/MT`, `/MD`) und Debug oder Release des Programms sind egal. Der Code bleibt gleich. Nötig sind drei Dateien aus `dist/windows`: `include/gtw.hpp`, `include/gentl_wrapper.h` und `bin/gtw.dll`, die DLL gehört neben das Programm.

Mit qmake:

```
CONFIG += c++17
DEFINES += GTW_DYNAMIC
INCLUDEPATH += C:/dev/gentl_wrapper/dist/windows/include
```

Von Hand:

```
g++ -std=c++17 -DGTW_DYNAMIC -Idist/windows/include main.cpp -o main.exe
```

- Das Define gehört in die Projekteinstellungen, damit es in allen Quelldateien gleich ist.
- Liegt die DLL woanders, vor allen anderen Aufrufen `gtw::loadLibrary("C:/Pfad/gtw.dll")`.
- Fehlt die DLL, kommt beim ersten Aufruf ein `gtw::Error` mit `GTW_ERR_LOAD`.
- Funktionen der C-API heißen dann `gtw::gtw_read(cam.get(), ...)` statt `gtw_read(...)`.
- Unter Linux geht es genauso mit `libgtw.so`. Sie wird dort nicht neben dem Programm gesucht, also `gtw::loadLibrary` oder `LD_LIBRARY_PATH` verwenden.

Getestet mit MinGW 13.1 (64 Bit) aus Qt.

### C

Es gibt drei Wege, das Programm darf reines C sein:

- **Installiert, mit CMake:** `find_package(gentl_wrapper 1.0 REQUIRED)` und `target_link_libraries(programm PRIVATE gentl_wrapper::gentl_wrapper)`. Vorlage zum Kopieren: [examples/standalone](examples/standalone/CMakeLists.txt)
- **Als Teilprojekt:** `add_subdirectory(gentl_wrapper)` und dieselbe Zeile für `target_link_libraries`. Es gelten die Compiler-Einstellungen des eigenen Projekts.
- **Ohne CMake:** Header und Bibliothek einbinden. Mit GCC für ein C-Programm: `gcc main.c -I<inst>/include -L<inst>/lib -lgentl_wrapper -l:libstdc++.a -lm -static-libgcc`

Wer ein Programm damit weitergibt, muss die Lizenztexte aus `share/gentl_wrapper/licenses` beilegen.

```c
#include <gentl_wrapper.h>
#include <stdio.h>

int main(void) {
    gtw_system* system;
    size_t count, i;
    if (gtw_system_open("C:/Pfad/zum/producer.cti", &system) != GTW_OK || gtw_system_refresh(system, 1000, &count) != GTW_OK) {
        puts(gtw_last_error());
        return 1;
    }
    for (i = 0; i < count; ++i) {
        gtw_camera_info info;
        info.struct_size = sizeof info;
        if (gtw_system_camera_info(system, i, &info) == GTW_OK) printf("%s %s\n", info.model, info.serial);
    }
    gtw_system_close(system);
    return 0;
}
```

Features einer Kamera aus der Liste, `info` wie oben:

```c
gtw_camera* camera;
double exposure;
if (gtw_camera_open(system, NULL, info.id, GTW_ACCESS_CONTROL, &camera) == GTW_OK) {
    if (gtw_set_string(camera, "PixelFormat", "Mono8") != GTW_OK || gtw_set_float(camera, "ExposureTime", 5000.0) != GTW_OK)
        puts(gtw_last_error());
    gtw_get_float(camera, "ExposureTime", &exposure);
    gtw_camera_close(camera);
}
```

Welche Features es gibt, hängt von der Kamera ab. `gtw_feature ... list` zeigt sie mit Typ, Zugriffsrecht, Wert und Grenzen.

Auch der Producer auf der PC-Seite kann Features haben, zum Beispiel Paketgröße oder Statistik. Sie haben einen Vorsatz: `System:`, `Interface:`, `Device:` oder `Stream:`. Beispiel: `gtw_get_int(camera, "Stream:StatFrameDropped", &value)` bei Vimba X.

Jeder Aufruf liest neu von der Kamera. Wer viele Features wiederholt anzeigt, schaltet mit `gtw_set_cache(camera, 1000)` einen Zwischenspeicher ein, hier mit höchstens 1 s alten Werten. Schreiben verwirft ihn von selbst. Einschränkungen stehen im [Header](include/gentl_wrapper.h), vor allem bei Werten, die die Kamera selbst ändert.

Bilder aufnehmen:

```c
gtw_frame* frame;
int i;
if (gtw_start(camera, 0) == GTW_OK) {
    for (i = 0; i < 10 && gtw_wait_frame(camera, 5000, &frame) == GTW_OK; ++i) {
        gtw_frame_info f;
        f.struct_size = sizeof f;
        gtw_frame_get_info(frame, &f);
        printf("Bild %llu: %u x %u, verloren: %llu\n", (unsigned long long)f.frame_id, f.width, f.height, (unsigned long long)f.lost_frames);
        gtw_frame_release(frame); /* danach ist f.data ungültig */
    }
    gtw_stop(camera);
}
```

Bilder werden nicht kopiert. Wer sie länger braucht, kopiert `f.data` oder startet mit mehr Buffern. Während der Aufnahme sind Einstellungen wie `Width` und `PixelFormat` gesperrt.

### Python

Das Paket `gtw` braucht Python ab 3.9 (64 Bit) und für `array()` und `save_pgm()` NumPy. Nach dem Bauen installieren:

```
pip install build/python/Release
```

Ohne Installation reicht es, den Ordner `build/python/Release/gtw` neben das eigene Programm zu kopieren.

```python
import gtw

with gtw.open("GEV||") as cam:              # Auswahl wie bei gtw::open, siehe oben
    cam["PixelFormat"] = "Mono8"
    cam["ExposureTime"] = 5000
    print(cam["Width"], cam.feature("ExposureTime").max)
    for _ in range(10):
        img = cam.grab()                    # startet die Aufnahme beim ersten Mal selbst
        print(img.frame_id, img.lost_frames, img.array().mean())
    img.save_pgm("bild.pgm")
```

- `gtw.cameras()` listet die Kameras auf. Mit `cti="C:/Pfad/zum/producer.cti"` gilt bei `cameras` und `open` nur dieser Producer.
- Fehler sind `gtw.Error`, der Code steht in `status`: `if e.status == gtw.Status.TIMEOUT`.
- Bilder sind Kopien und bleiben gültig. `with cam.grab(copy=False) as img:` spart das Kopieren und ist für Chunk-Daten nötig (`img.get("ChunkExposureTime")`).
- `img.array()` entpackt dieselben Formate wie `pixels()` in C++, dazu RGB8 und BGR8. Bayer bleibt ein Rohbild.
- Events und Dateien: `start_events`, `wait_event`, `open_file`, `read_file`. Alle Methoden sind in [python/gtw/\_\_init\_\_.py](python/gtw/__init__.py) beschrieben, auch über `help(gtw.Camera)`.

Beispiel: [examples/gtw_python.py](examples/gtw_python.py)

Andere Sprachen wie C# oder LabVIEW können `gtw.dll` direkt laden, die Funktionen beschreibt der [Header](include/gentl_wrapper.h). `cmake --install` legt sie nach `bin`.

### Chunk-Daten, Events und Dateien

- **Chunk-Daten** sind Zusatzangaben zu jedem Bild, zum Beispiel die tatsächliche Belichtungszeit: `gtw_frame_get_float(frame, "ChunkExposureTime", &value)`. Vorher in der Kamera einschalten.
- **Events** meldet die Kamera von sich aus, zum Beispiel das Ende der Belichtung: `gtw_start_events`, dann `gtw_wait_event`, am besten in einem eigenen Thread. Beispiel: [gtw_events.c](examples/gtw_events.c)
- **Dateien** in der Kamera lesen und schreiben `gtw_file_open`, `gtw_file_read`, `gtw_file_write` und `gtw_file_close`. Vorsicht: Darunter kann die Firmware sein. Beispiel zum Lesen: [gtw_file.c](examples/gtw_file.c)

Einzelheiten stehen im [Header](include/gentl_wrapper.h). Kommen keine Events an, kann die Windows-Firewall das Programm blockieren.

### Wenn die Verbindung abreißt

Wird das Kabel gezogen, meldet `gtw_wait_frame` meist nur `GTW_ERR_TIMEOUT`, wie bei einem ausbleibenden Trigger. Zur Unterscheidung ein Feature lesen, zum Beispiel `Width`: `GTW_ERR_IO` bedeutet, dass die Kamera nicht erreichbar ist. Mit eingeschaltetem Cache vorher `gtw_set_cache` erneut aufrufen, sonst kommt der gespeicherte Wert. Auch nach dem Einstecken läuft die Aufnahme nicht von selbst weiter:

1. `gtw_stop`, `gtw_camera_close` und `gtw_system_close` aufrufen. `gtw_stop` meldet dabei einen Fehler und kann einige Sekunden dauern, räumt aber auf.
2. `gtw_system_open`, `gtw_system_refresh`, `gtw_camera_open` und `gtw_start` wiederholen, bis es klappt.

| Beispielprogramm | Zweck |
|---|---|
| [gtw_cpp](examples/gtw_cpp.cpp) `[Auswahl]` | C++: Kameras auflisten, öffnen, fünf Bilder aufnehmen |
| [gtw_python.py](examples/gtw_python.py) `[Auswahl]` | dasselbe in Python |
| [gtw_list](examples/gtw_list.c) `<producer.cti> [--open] [--xml <Datei>]` | Kameras auflisten, XML speichern |
| [gtw_feature](examples/gtw_feature.c) `<producer.cti> [--camera <ID>] list [<Modul>] \| get <Name> \| set <Name> <Wert> \| run <Name>` | Features auflisten, lesen, schreiben, ausführen |
| [gtw_grab](examples/gtw_grab.c) `<producer.cti> [--camera <ID>] [--frames <n>] [--buffers <n>] [--cycles <n>] [--save <Datei>]` | Bilder aufnehmen, Verluste melden, letztes Bild speichern |
| [gtw_events](examples/gtw_events.c) `<producer.cti> [--grab] <Event> [<Event> ...]` | Events der Kamera anzeigen, mit `--grab` während einer Aufnahme |
| [gtw_file](examples/gtw_file.c) `<producer.cti> [<Datei in der Kamera> <Ziel>]` | Dateien in der Kamera auflisten oder herunterladen |

## Dokumentation erzeugen

Der Code ist im Doxygen-Stil kommentiert. Mit Doxygen 1.9 oder neuer:

```
doxygen docs/Doxyfile
```

Ergebnis: `build/doxygen/html/index.html`, Warnungen in `build/doxygen/warnings.txt`. Der Einstieg für Programme sind die Gruppen der C-API in [gentl_wrapper.h](include/gentl_wrapper.h) und die Klasse `gtw::Camera` in [gtw.hpp](include/gtw.hpp).

Als Markdown, nur die öffentliche Schnittstelle (braucht zusätzlich Python ab 3.9):

```
python docs/markdown.py
```

Ergebnis: `build/doxygen/markdown/README.md`. Ein anderer Zielordner lässt sich als Argument angeben. Liegt Doxygen nicht im `PATH`, den Pfad in der Umgebungsvariablen `DOXYGEN` setzen.

## Lizenz

MIT, siehe [LICENSE](LICENSE). Enthält [miniz](third_party/miniz/README.md) und [pugixml](third_party/pugixml/README.md), beide ebenfalls MIT.
