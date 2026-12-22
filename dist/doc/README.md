# gentl_wrapper 1.8.2: API-Dokumentation

C-API von gentl_wrapper: Kameras über einen GenTL-Producer (.cti) verwenden.

Grundregeln für alle Funktionen:

- Jede Funktion mit [gtw_status](c-basics.md#gtw_status) liefert [GTW_OK](c-basics.md#gtw_ok) oder einen negativen Fehlercode. Den Text dazu liefert [gtw_last_error()](c-basics.md#gtw_last_error).
- Alle Texte sind UTF-8 und enden mit 0.
- Structs: vor dem Aufruf `struct_size = sizeof(struct)` setzen.
- Verschiedene Handles dürfen gleichzeitig aus mehreren Threads verwendet werden, dasselbe Handle auch, aber nicht während oder nach seinem Schließen.
- Innerhalb von 1.x bleiben Funktionen, Werte und der Aufbau der Structs erhalten. Neue Felder kommen nur am Ende dazu, neue Fehlercodes sind möglich. Deshalb jeden Wert ungleich [GTW_OK](c-basics.md#gtw_ok) als Fehler behandeln.

Für C++ gibt es darüber die Headerdatei [gtw.hpp](cpp.md).

SPDX-License-Identifier: MIT

## C-API (gentl_wrapper.h)

| Bereich | Inhalt |
| --- | --- |
| [Grundlagen](c-basics.md) | Version, Fehlercodes und Fehlertexte. |
| [Producer und Kameras](c-cameras.md) | Producer laden, Kameras suchen, öffnen und direkt auf Register zugreifen. |
| [Features](c-features.md) | Einstellungen über ihren Namen, zum Beispiel "ExposureTime". |
| [Bilder aufnehmen](c-frames.md) | [gtw_start()](c-frames.md#gtw_start), dann wiederholt [gtw_wait_frame()](c-frames.md#gtw_wait_frame) und [gtw_frame_release()](c-frames.md#gtw_frame_release), am Ende [gtw_stop()](c-frames.md#gtw_stop). |
| [Chunk-Daten](c-chunks.md) | Zusatzangaben, die die Kamera mit jedem Bild überträgt, zum Beispiel die tatsächliche Belichtungszeit. |
| [Events der Kamera](c-events.md) | Meldungen, die die Kamera von sich aus schickt, zum Beispiel "Belichtung beendet". |
| [Dateien in der Kamera](c-files.md) | Für Kameras mit den Features der Gruppe FileAccessControl. |

## C++ (gtw.hpp)

| Seite | Inhalt |
| --- | --- |
| [Überblick, Funktionen und Structs](cpp.md) | C++-Schnittstelle über der C-API aus [gentl_wrapper.h](README.md). |
| [gtw::Error](cpp-error.md) | Fehler der Bibliothek mit Code und Text. |
| [gtw::Image](cpp-image.md) | Ein aufgenommenes Bild. |
| [gtw::Feature](cpp-feature.md) | Ein Feature über `cam["Name"]`: lesen durch Umwandlung, schreiben durch Zuweisung. |
| [gtw::Camera](cpp-camera.md) | Eine offene Kamera. |
| [gtw::File](cpp-file.md) | Eine offene Datei in der Kamera, siehe [gtw::Camera::open()](cpp-camera.md#camera-open). |
