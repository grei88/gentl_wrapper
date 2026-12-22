# Events der Kamera

Meldungen, die die Kamera von sich aus schickt, zum Beispiel "Belichtung beendet".

Seit 1.3.

Zuerst [gtw_start_events()](#gtw_start_events), dann die Events einschalten: je Event EventSelector wählen und EventNotification auf "On". Danach wiederholt [gtw_wait_event()](#gtw_wait_event) aufrufen. Das geht unabhängig von einer Aufnahme und aus einem eigenen Thread.

## Typen

<a id="gtw_event"></a>

### gtw_event

```cpp
typedef struct gtw_event gtw_event;
```

Ein empfangenes Event.

| Feld | Typ | Beschreibung |
| --- | --- | --- |
| <a id="gtw_event-struct_size"></a>`struct_size` | `size_t` | Vor dem Aufruf auf `sizeof(gtw_event)` setzen. |
| <a id="gtw_event-id"></a>`id` | `uint64_t` | Nummer des Events laut Kamera. |
| <a id="gtw_event-name"></a>`name` | `char[256]` | Eintrag von EventSelector mit dieser Nummer, sonst leer. |
| <a id="gtw_event-size"></a>`size` | `size_t` | Länge der Daten, kann größer sein als data. |
| <a id="gtw_event-data"></a>`data` | `unsigned char[1024]` | Rohdaten, gekürzt auf die Größe des Felds. |

## Funktionen

<a id="gtw_start_events"></a>

### gtw_start_events()

```cpp
gtw_status gtw_start_events(gtw_camera *camera);
```

Meldet beim Producer an, dass Events abgeholt werden.

Mehrfacher Aufruf ist erlaubt.

**Parameter**

- `camera` (in): Die Kamera

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_UNSUPPORTED](c-basics.md#gtw_err_unsupported) oder ein anderer Fehler

<a id="gtw_wait_event"></a>

### gtw_wait_event()

```cpp
gtw_status gtw_wait_event(gtw_camera *camera, uint32_t timeout_ms, gtw_event *event);
```

Wartet auf das nächste Event.

Danach liefern die zugehörigen Features seine Werte, zum Beispiel `gtw_get_int(camera, "EventExposureEndTimestamp", ...)`, bis das nächste Event mit derselben Nummer abgeholt wird.

**Parameter**

- `camera` (in): Die Kamera
- `timeout_ms` (in): Höchste Wartezeit, [GTW_INFINITE](c-cameras.md#gtw_infinite) wartet unbegrenzt
- `event` (in, out): Ergebnis, `struct_size` muss gesetzt sein

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok), [GTW_ERR_TIMEOUT](c-basics.md#gtw_err_timeout), [GTW_ERR_ABORTED](c-basics.md#gtw_err_aborted), [GTW_ERR_NOT_RUNNING](c-basics.md#gtw_err_not_running) oder ein anderer Fehler

<a id="gtw_stop_events"></a>

### gtw_stop_events()

```cpp
gtw_status gtw_stop_events(gtw_camera *camera);
```

Meldet die Events wieder ab und beendet ein laufendes [gtw_wait_event()](#gtw_wait_event) mit [GTW_ERR_ABORTED](c-basics.md#gtw_err_aborted).

EventNotification bleibt, wie es ist.

**Parameter**

- `camera` (in): Die Kamera

**Rückgabe:** [GTW_OK](c-basics.md#gtw_ok) oder [GTW_ERR_INVALID_ARGUMENT](c-basics.md#gtw_err_invalid_argument)

---

[Zur Übersicht](README.md)
