"""Python-Schnittstelle zu gentl_wrapper: Kameras über einen GenTL-Producer (.cti) verwenden.

    import gtw

    with gtw.open("GEV||") as cam:          # Producer|Interface|Kamera, leere Teile passen auf alles
        cam["ExposureTime"] = 5000
        img = cam.grab()                    # startet die Aufnahme beim ersten Mal selbst
        print(img.frame_id, img.array().mean())

- Fehler kommen als gtw.Error mit dem Fehlercode in `status` und dem Text der Bibliothek.
- Bilder sind Kopien und gelten unbegrenzt. Ohne Kopie geht es mit `grab(copy=False)`.
- `Image.array()` und `Image.save_pgm()` brauchen NumPy, alles andere nur Python ab 3.9.
- Threads: Verschiedene Threads dürfen dieselbe Kamera verwenden, aber nicht während oder nach close().
  Wartende Threads also vorher beenden, zum Beispiel mit `cancel_grab()`.

Das Modul lädt die Bibliothek gtw.dll (Linux: libgtw.so) aus seinem eigenen Ordner. Einen anderen Pfad nennt die
Umgebungsvariable GTW_LIBRARY.

SPDX-License-Identifier: MIT
"""
import builtins
import ctypes
import gc
import math
import operator
import os
import sys
import time
import weakref
from ctypes import POINTER, byref, c_char, c_char_p, c_double, c_int32, c_int64, c_size_t, c_uint32, c_uint64, c_ubyte, c_void_p
from dataclasses import dataclass
from enum import IntEnum
from pathlib import Path

__all__ = ["Access", "AccessStatus", "Camera", "CameraInfo", "Chunk", "EnumEntry", "Error", "Event", "FeatureAccess", "FeatureInfo",
           "FeatureType", "File", "FileMode", "Image", "Module", "Status", "Visibility", "cameras", "matches", "open", "producers", "version"]


# --- Werte der C-API ---------------------------------------------------------------------------------------------------

class Status(IntEnum):
    """Fehlercodes, siehe gtw_status in gentl_wrapper.h."""
    OK = 0
    INVALID_ARGUMENT = -1
    NOT_FOUND = -2
    LOAD = -3
    BUSY = -4
    ACCESS_DENIED = -5
    TIMEOUT = -6
    ABORTED = -7
    IO = -8
    INVALID_VALUE = -9
    BUFFER_TOO_SMALL = -10
    UNSUPPORTED = -11
    INVALID_DATA = -12
    OUT_OF_MEMORY = -13
    PRODUCER = -14
    INTERNAL = -15
    WRONG_TYPE = -16
    NOT_AVAILABLE = -17
    NOT_RUNNING = -18
    FILE = -19


class Access(IntEnum):
    """Zugriffsart beim Öffnen einer Kamera."""
    READ_ONLY = 0
    CONTROL = 1
    EXCLUSIVE = 2


class AccessStatus(IntEnum):
    """Zustand einer Kamera laut Producer."""
    UNKNOWN = 0
    READ_WRITE = 1
    READ_ONLY = 2
    NO_ACCESS = 3
    BUSY = 4
    OPEN_READ_WRITE = 5
    OPEN_READ_ONLY = 6


class FeatureType(IntEnum):
    """Typ eines Features."""
    UNKNOWN = 0
    INT = 1
    FLOAT = 2
    BOOL = 3
    ENUM = 4
    STRING = 5
    COMMAND = 6
    REGISTER = 7


class FeatureAccess(IntEnum):
    """Zugriffsrecht eines Features."""
    NOT_IMPLEMENTED = 0
    NOT_AVAILABLE = 1
    WRITE_ONLY = 2
    READ_ONLY = 3
    READ_WRITE = 4


class Visibility(IntEnum):
    """Für wen ein Feature gedacht ist."""
    BEGINNER = 0
    EXPERT = 1
    GURU = 2
    INVISIBLE = 3


class Module(IntEnum):
    """Herkunft von Features."""
    CAMERA = 0
    SYSTEM = 1
    INTERFACE = 2
    DEVICE = 3
    STREAM = 4


class FileMode(IntEnum):
    """Art des Öffnens einer Datei in der Kamera."""
    READ = 0
    WRITE = 1
    READ_WRITE = 2


class Error(Exception):
    """Fehler der Bibliothek. `status` ist der Code, zum Beispiel Status.TIMEOUT."""

    def __init__(self, status, text):
        super().__init__(text)
        self.status = _enum(Status, status)

    def __reduce__(self):
        return Error, (self.status, str(self))


def _enum(cls, value):
    """Wert als Aufzählung, unbekannte Werte neuerer Bibliotheken als Zahl."""
    try:
        return cls(value)
    except ValueError:
        return value


# --- Structs der C-API, Aufbau wie in gentl_wrapper.h ------------------------------------------------------------------

class _Struct(ctypes.Structure):
    """Struct mit struct_size als erstem Feld, das der Konstruktor setzt."""

    def __init__(self):
        super().__init__()
        self.struct_size = ctypes.sizeof(self)


class _CameraInfo(_Struct):
    _fields_ = [("struct_size", c_size_t), ("id", c_char * 512), ("interface_id", c_char * 512), ("vendor", c_char * 128),
                ("model", c_char * 128), ("serial", c_char * 128), ("version", c_char * 128), ("user_name", c_char * 128),
                ("display_name", c_char * 256), ("tl_type", c_char * 32), ("access_status", c_int32)]


class _SystemInfo(_Struct):
    _fields_ = [("struct_size", c_size_t), ("id", c_char * 256), ("vendor", c_char * 128), ("model", c_char * 128),
                ("version", c_char * 128), ("tl_type", c_char * 32), ("name", c_char * 256), ("display_name", c_char * 256),
                ("path", c_char * 1024)]


class _Feature(_Struct):
    _fields_ = [("struct_size", c_size_t), ("name", c_char * 256), ("display_name", c_char * 256), ("category", c_char * 256),
                ("unit", c_char * 64), ("description", c_char * 1024), ("type", c_int32), ("access", c_int32), ("visibility", c_int32),
                ("representation", c_int32), ("is_selector", c_int32), ("has_range", c_int32), ("int_min", c_int64), ("int_max", c_int64),
                ("int_inc", c_int64), ("float_min", c_double), ("float_max", c_double), ("entry_count", c_size_t)]


class _EnumEntry(_Struct):
    _fields_ = [("struct_size", c_size_t), ("name", c_char * 256), ("display_name", c_char * 256), ("value", c_int64), ("is_available", c_int32)]


class _Category(_Struct):
    _fields_ = [("struct_size", c_size_t), ("name", c_char * 256), ("display_name", c_char * 256), ("parent", c_char * 256),
                ("description", c_char * 1024), ("visibility", c_int32)]


class _FrameInfo(_Struct):
    _fields_ = [("struct_size", c_size_t), ("data", c_void_p), ("size", c_size_t), ("width", c_uint32), ("height", c_uint32),
                ("offset_x", c_uint32), ("offset_y", c_uint32), ("pixel_format", c_uint32), ("padding_x", c_uint32), ("stride", c_size_t),
                ("frame_id", c_uint64), ("timestamp", c_uint64), ("lost_frames", c_uint64), ("has_frame_id", c_int32), ("is_incomplete", c_int32)]


class _Chunk(_Struct):
    _fields_ = [("struct_size", c_size_t), ("id", c_uint64), ("data", c_void_p), ("size", c_size_t)]


class _Event(_Struct):
    _fields_ = [("struct_size", c_size_t), ("id", c_uint64), ("name", c_char * 256), ("size", c_size_t), ("data", c_ubyte * 1024)]


# --- Bibliothek laden --------------------------------------------------------------------------------------------------

_P, _S, _SIZE = c_void_p, c_char_p, POINTER(c_size_t)

# Alle Funktionen der C-API: Rückgabetyp und Parameter. tests/test_python.py vergleicht die Liste mit dem Header.
_FUNCTIONS = {
    "gtw_version": (c_uint32, []),
    "gtw_last_error": (_S, []),
    "gtw_system_open": (c_int32, [_S, POINTER(_P)]),
    "gtw_system_close": (None, [_P]),
    "gtw_system_refresh": (c_int32, [_P, c_uint32, _SIZE]),
    "gtw_system_camera_info": (c_int32, [_P, c_size_t, POINTER(_CameraInfo)]),
    "gtw_system_get_info": (c_int32, [_P, POINTER(_SystemInfo)]),
    "gtw_camera_open": (c_int32, [_P, _S, _S, c_int32, POINTER(_P)]),
    "gtw_camera_close": (None, [_P]),
    "gtw_read": (c_int32, [_P, c_uint64, _P, c_size_t]),
    "gtw_write": (c_int32, [_P, c_uint64, _P, c_size_t]),
    "gtw_camera_xml": (c_int32, [_P, _P, _SIZE]),
    "gtw_feature_count": (c_int32, [_P, _SIZE]),
    "gtw_feature_by_index": (c_int32, [_P, c_size_t, POINTER(_Feature)]),
    "gtw_feature_by_name": (c_int32, [_P, _S, POINTER(_Feature)]),
    "gtw_enum_entry_at": (c_int32, [_P, _S, c_size_t, POINTER(_EnumEntry)]),
    "gtw_module_feature_count": (c_int32, [_P, c_int32, _SIZE]),
    "gtw_module_feature_by_index": (c_int32, [_P, c_int32, c_size_t, POINTER(_Feature)]),
    "gtw_category_count": (c_int32, [_P, c_int32, _SIZE]),
    "gtw_category_by_index": (c_int32, [_P, c_int32, c_size_t, POINTER(_Category)]),
    "gtw_selected_count": (c_int32, [_P, _S, _SIZE]),
    "gtw_selected_by_index": (c_int32, [_P, _S, c_size_t, _P, _SIZE]),
    "gtw_get_int": (c_int32, [_P, _S, POINTER(c_int64)]),
    "gtw_set_int": (c_int32, [_P, _S, c_int64]),
    "gtw_get_float": (c_int32, [_P, _S, POINTER(c_double)]),
    "gtw_set_float": (c_int32, [_P, _S, c_double]),
    "gtw_get_bool": (c_int32, [_P, _S, POINTER(c_int32)]),
    "gtw_set_bool": (c_int32, [_P, _S, c_int32]),
    "gtw_get_string": (c_int32, [_P, _S, _P, _SIZE]),
    "gtw_set_string": (c_int32, [_P, _S, _S]),
    "gtw_get_data": (c_int32, [_P, _S, _P, _SIZE]),
    "gtw_set_data": (c_int32, [_P, _S, _P, c_size_t]),
    "gtw_execute": (c_int32, [_P, _S, c_uint32]),
    "gtw_set_cache": (c_int32, [_P, c_uint32]),
    "gtw_start": (c_int32, [_P, c_uint32]),
    "gtw_wait_frame": (c_int32, [_P, c_uint32, POINTER(_P)]),
    "gtw_cancel_wait": (c_int32, [_P]),
    "gtw_frame_get_info": (c_int32, [_P, POINTER(_FrameInfo)]),
    "gtw_frame_release": (None, [_P]),
    "gtw_stop": (c_int32, [_P]),
    "gtw_frame_chunk_count": (c_int32, [_P, _SIZE]),
    "gtw_frame_chunk_at": (c_int32, [_P, c_size_t, POINTER(_Chunk)]),
    "gtw_frame_get_int": (c_int32, [_P, _S, POINTER(c_int64)]),
    "gtw_frame_get_float": (c_int32, [_P, _S, POINTER(c_double)]),
    "gtw_frame_get_bool": (c_int32, [_P, _S, POINTER(c_int32)]),
    "gtw_frame_get_string": (c_int32, [_P, _S, _P, _SIZE]),
    "gtw_start_events": (c_int32, [_P]),
    "gtw_wait_event": (c_int32, [_P, c_uint32, POINTER(_Event)]),
    "gtw_stop_events": (c_int32, [_P]),
    "gtw_file_open": (c_int32, [_P, _S, c_int32, c_uint32, POINTER(_P)]),
    "gtw_file_size": (c_int32, [_P, POINTER(c_uint64)]),
    "gtw_file_read": (c_int32, [_P, c_uint64, _P, c_size_t, _SIZE]),
    "gtw_file_write": (c_int32, [_P, c_uint64, _P, c_size_t, _SIZE]),
    "gtw_file_close": (c_int32, [_P]),
    "gtw_file_delete": (c_int32, [_P, _S, c_uint32]),
}


def _load():
    """Lädt die Bibliothek und trägt die Signaturen ein."""
    name = "gtw.dll" if sys.platform == "win32" else "libgtw.so"
    path = os.path.abspath(os.environ.get("GTW_LIBRARY") or Path(__file__).with_name(name))
    if not os.path.isfile(path):
        raise ImportError(f"{path} is missing. The build creates the complete package under build/python, see README.md of gentl_wrapper.")
    lib = ctypes.CDLL(path)
    for function, (result, arguments) in _FUNCTIONS.items():
        f = getattr(lib, function)
        f.restype, f.argtypes = result, arguments
    return lib


_lib = _load()


def _check(status):
    """Löst Error aus, wenn status nicht OK ist."""
    if status != Status.OK:
        raise Error(status, _str(_lib.gtw_last_error()))


def _str(raw):
    return raw.decode("utf-8", "replace")


def _text(get):
    """Holt einen Text über Puffer und Größe. Er kann zwischen beiden Aufrufen wachsen, daher etwas Reserve."""
    size = c_size_t()
    _check(get(None, byref(size)))
    buffer = ctypes.create_string_buffer(size.value + 64)
    size.value = len(buffer)
    _check(get(buffer, byref(size)))
    return _str(buffer.value)


def _count(function, *arguments):
    """Ruft eine Funktion auf, deren letzter Parameter eine Anzahl liefert."""
    n = c_size_t()
    _check(function(*arguments, byref(n)))
    return n.value


def _int64(value):
    """Ganze Zahl für die C-API. ctypes würde zu große Zahlen stillschweigend abschneiden."""
    value = operator.index(value)
    if not -2**63 <= value < 2**63:
        raise OverflowError(f"{value} does not fit into 64 bits")
    return value


def _wait(call, timeout_ms):
    """Wartet in Abschnitten, damit Strg+C auch während des Wartens wirkt. None wartet unbegrenzt."""
    end = None if timeout_ms is None else time.monotonic() + timeout_ms / 1000
    while True:
        left = math.inf if end is None else max(0, math.ceil((end - time.monotonic()) * 1000))
        status = call(int(min(left, 200)))
        if status != Status.TIMEOUT or left <= 200:
            _check(status)
            return


def version():
    """Version der Bibliothek, zum Beispiel "1.8.1"."""
    v = _lib.gtw_version()
    return f"{v >> 16}.{v >> 8 & 255}.{v & 255}"


# --- Kameras finden ----------------------------------------------------------------------------------------------------

@dataclass(frozen=True)
class CameraInfo:
    """Beschreibung einer gefundenen Kamera, siehe cameras()."""
    producer: str      # Pfad der .cti
    id: str            # ID der Kamera beim Producer
    interface_id: str  # ID des Interfaces
    vendor: str
    model: str
    serial: str
    version: str       # Firmware-Version
    user_name: str     # Vom Benutzer vergebener Name
    display_name: str
    tl_type: str       # Technik, zum Beispiel "GEV"
    status: AccessStatus  # Ob die Kamera frei ist
    tl_id: str         # ID des Producers, zum Beispiel "SVGenTLGev"
    tl_model: str      # Modell des Producers
    tl_name: str       # Dateiname der .cti laut Producer


def producers():
    """Pfade aller .cti in den Verzeichnissen aus GENICAM_GENTL64_PATH, in dieser Reihenfolge."""
    result = []
    for directory in os.environ.get("GENICAM_GENTL64_PATH", "").split(os.pathsep):
        try:
            names = sorted(os.listdir(directory)) if directory else []
        except OSError:
            continue
        paths = [os.path.join(directory, n) for n in names if n.lower().endswith(".cti")]
        result += [p for p in paths if os.path.isfile(p)]
    return list(dict.fromkeys(result))


def matches(info, selector):
    """Prüft, ob eine Kamera zur Auswahl "Producer|Interface|Kamera" passt.

    Jeder Teil darf fehlen, leer oder "*" sein, Groß- und Kleinschreibung zählt nicht (außer bei Seriennummer und Benutzername).
    - Producer: Teil des Dateinamens der .cti, die Technik wie "GEV", "U3V", "CXP" (auch "GEVTL"), oder genau ID, Modell oder
      Dateiname laut Producer
    - Interface: Teil der Interface-ID
    - Kamera: Teil der ID oder des Modells, Seriennummer oder Benutzername
    """
    producer, interface, camera = ("" if p == "*" else p for p in (selector.split("|", 2) + ["", ""])[:3])
    p, c = producer.lower(), camera.lower()
    exact = [s.lower() for s in (info.tl_type, info.tl_type + "TL", info.tl_id, info.tl_model, info.tl_name)]
    return ((not p or p in os.path.basename(info.producer).lower() or p in exact)
            and interface.lower() in info.interface_id.lower()
            and (not c or c in info.id.lower() or c in info.model.lower() or camera in (info.serial, info.user_name)))


class _System:
    """Ein geladener Producer, für with."""

    def __init__(self, cti):
        self.cti = os.path.abspath(cti)
        self.handle = _P()

    def __enter__(self):
        _check(_lib.gtw_system_open(self.cti.encode("utf-8"), byref(self.handle)))
        return self

    def __exit__(self, *_):
        _lib.gtw_system_close(self.handle)

    def cameras(self, timeout_ms):
        """Sucht Kameras."""
        count = _count(_lib.gtw_system_refresh, self.handle, timeout_ms)
        tl = _SystemInfo()
        _check(_lib.gtw_system_get_info(self.handle, byref(tl)))
        result = []
        for i in range(count):
            c = _CameraInfo()
            _check(_lib.gtw_system_camera_info(self.handle, i, byref(c)))
            texts = (c.id, c.interface_id, c.vendor, c.model, c.serial, c.version, c.user_name, c.display_name, c.tl_type)
            result.append(CameraInfo(self.cti, *map(_str, texts), _enum(AccessStatus, c.access_status), *map(_str, (tl.id, tl.model, tl.name))))
        return result

    def open(self, info, access):
        """Öffnet eine gefundene Kamera und liefert ihr Handle."""
        handle = _P()
        _check(_lib.gtw_camera_open(self.handle, info.interface_id.encode("utf-8"), info.id.encode("utf-8"), access, byref(handle)))
        return handle


def cameras(selector="", cti=None, timeout_ms=1000):
    """Alle passenden Kameras, Auswahl wie bei matches().

    Ohne cti werden alle Producer aus GENICAM_GENTL64_PATH befragt. Solche, die sich nicht laden lassen, werden übersprungen.
    Mit cti, dem Pfad eines Producers, gilt nur dieser, und ein Fehler beim Laden wird gemeldet.
    """
    result = []
    for path in producers() if cti is None else [cti]:
        try:
            with _System(path) as system:
                result += [c for c in system.cameras(timeout_ms) if matches(c, selector)]
        except Error:
            if cti is not None:
                raise
    return result


def open(selector="", access=Access.CONTROL, cti=None, timeout_ms=1000):
    """Öffnet die erste passende Kamera, Auswahl wie bei matches(), cti wie bei cameras().

    Beispiele: "" erste Kamera, "GEV||" erste GigE-Kamera, "||9896" Seriennummer, "sv_gev_tl||" über diesen Producer.
    Passt keine oder lässt sich keine öffnen, nennt der Fehler (Status.NOT_FOUND) die Gründe je Producer und Kamera.
    """
    problems = ""
    for path in producers() if cti is None else [cti]:
        try:
            with _System(path) as system:
                for info in system.cameras(timeout_ms):
                    if matches(info, selector):
                        try:
                            return Camera(info, access, _handle=system.open(info, access))
                        except Error as e:
                            problems += f"\n  {info.model} {info.serial}: {e}"
        except Error as e:
            problems += f"\n  {path}: {e}"
    raise Error(Status.NOT_FOUND, f'Keine passende Kamera für "{selector}"{problems}')


# --- Bilder ------------------------------------------------------------------------------------------------------------

@dataclass(frozen=True)
class Chunk:
    """Ein Chunk als Rohdaten."""
    id: int
    data: bytes


class _Frame:
    """Ein ausgeliehenes Bild der C-API. Geht zurück, sobald niemand mehr darauf verweist, auch keine Ansicht der Daten."""

    def __init__(self, camera, handle):
        self.camera, self.handle = camera, handle
        camera._frames.add(self)

    def __del__(self):
        if self.camera._handle:  # sonst ist das Bild mit der Kamera schon freigegeben
            _lib.gtw_frame_release(self.handle)


class Image:
    """Ein aufgenommenes Bild aus Camera.grab().

    Felder: width, height, offset_x, offset_y, pixel_format (nach PFNC, zum Beispiel 0x01080001 für Mono8), stride (Bytes je Zeile,
    0 wenn Zeilen nicht an Bytegrenzen beginnen), frame_id, has_frame_id, timestamp (Takte der Kamera), lost_frames (fehlende Bilder
    seit dem vorigen), is_incomplete, data (memoryview der Rohdaten).
    """

    def __init__(self, info, data, frame=None):
        for name in ("width", "height", "offset_x", "offset_y", "pixel_format", "stride", "frame_id", "timestamp", "lost_frames"):
            setattr(self, name, getattr(info, name))
        self.has_frame_id, self.is_incomplete = bool(info.has_frame_id), bool(info.is_incomplete)
        self._info, self._data, self._frame = info, data, frame

    def __repr__(self):
        return f"<gtw.Image {self.frame_id}: {self.width} x {self.height}, 0x{self.pixel_format:08X}>"

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.release()

    @property
    def data(self):
        """Rohdaten ohne Kopie. Bei copy=False bleibt der Buffer ausgeliehen, solange es eine Ansicht darauf gibt."""
        if self._data is None:
            raise Error(Status.INVALID_ARGUMENT, "Image has already been released")
        return memoryview(self._data).cast("B")

    def release(self):
        """Gibt das Bild frei, nötig nur bei grab(copy=False). Das Objekt ist danach leer."""
        self._data = self._frame = None

    def copy(self):
        """Eigenständige Kopie, ohne Chunk-Daten."""
        return Image(self._info, bytes(self.data))

    @property
    def bits_per_pixel(self):
        """Belegte Bits je Pixel, zum Beispiel 12 bei Mono12Packed und 16 bei Mono12."""
        return self.pixel_format >> 16 & 0xFF

    @property
    def max_value(self):
        """Größter möglicher Pixelwert, zum Beispiel 4095 bei Mono12."""
        pf, bits = self.pixel_format, self.bits_per_pixel
        if pf in (0x02180014, 0x02180015):  # RGB8, BGR8
            bits = 8
        elif pf == 0x010C0004 or 0x010C0026 <= pf <= 0x010C0029:  # Mono10Packed, Bayer..10Packed
            bits = 10
        elif pf == 0x01100003 or 0x0110000C <= pf <= 0x0110000F:  # Mono10, Bayer..10
            bits = 10
        elif pf == 0x01100005 or 0x01100010 <= pf <= 0x01100013:  # Mono12, Bayer..12
            bits = 12
        elif pf == 0x01100025:  # Mono14
            bits = 14
        return (1 << bits) - 1

    def array(self):
        """Pixel als eigenes NumPy-Array: (Höhe, Breite) mit uint8 oder uint16, bei RGB8 und BGR8 (Höhe, Breite, 3) mit uint8.

        Für Graustufen und Bayer mit 8 bis 16 Bit, auch gepackt (Mono10Packed und Mono12Packed nach GigE Vision, Mono10p und Mono12p
        nach PFNC). Bayer bleibt ein Rohbild. Andere Formate melden Status.UNSUPPORTED.
        """
        import numpy as np
        pf, bits, w, h = self.pixel_format, self.bits_per_pixel, self.width, self.height
        color = pf in (0x02180014, 0x02180015)
        if not color and (pf >> 24 != 0x01 or not 8 <= bits <= 16):
            raise Error(Status.UNSUPPORTED, f"Pixel format 0x{pf:08X} cannot be unpacked")
        data = np.frombuffer(self.data, np.uint8)
        # Ohne stride beginnen Zeilen nicht an Bytegrenzen: Das Bild ist ein durchgehender Bitstrom, also eine lange Zeile.
        lines, pixels = (h, w) if self.stride else (1, w * h)
        used = (pixels * bits + 7) // 8
        stride = self.stride or used
        if stride < used or lines * stride > data.size:
            raise Error(Status.INVALID_DATA, "Frame is smaller than stated")
        data = data[:lines * stride].reshape(lines, stride)[:, :used]
        if color:
            return data.reshape(h, w, 3).copy()
        if bits == 8:
            return data.reshape(h, w).copy()
        if bits == 16:
            return np.ascontiguousarray(data).view("<u2").reshape(h, w).astype(np.uint16)

        def groups(size):
            """Zeilen in Gruppen fester Bytezahl, am Ende mit Nullen aufgefüllt."""
            return np.pad(data, ((0, 0), (0, -used % size))).reshape(lines, -1, size).astype(np.uint32)

        if pf in (0x010C0004, 0x010C0006) or 0x010C0026 <= pf <= 0x010C002D:
            # Packed nach GigE Vision: zwei Pixel in drei Byte, die unteren Bits beider im mittleren
            b = groups(3)
            extra = self.max_value.bit_length() - 8
            mask = (1 << extra) - 1
            values = [b[..., 0] << extra | b[..., 1] & mask, b[..., 2] << extra | b[..., 1] >> 4 & mask]
        else:
            # Mono10p, Mono12p: Bitstrom, niedrigste Bits zuerst. Nach 8 Pixeln beginnt wieder eines an einer Bytegrenze.
            b = np.pad(groups(bits), ((0, 0), (0, 0), (0, 2)))
            values = []
            for i in range(8):
                byte, shift = divmod(i * bits, 8)
                word = b[..., byte] | b[..., byte + 1] << 8 | b[..., byte + 2] << 16
                values.append(word >> shift & (1 << bits) - 1)
        return np.stack(values, axis=-1).astype(np.uint16).reshape(lines, -1)[:, :pixels].reshape(h, w)

    def save_pgm(self, path):
        """Speichert Graustufen und Bayer als PGM mit 8 oder 16 Bit."""
        pixels = self.array()
        if pixels.ndim != 2:
            raise Error(Status.UNSUPPORTED, "PGM supports grayscale only")
        with builtins.open(path, "wb") as f:
            f.write(b"P5\n%d %d\n%d\n" % (self.width, self.height, self.max_value))
            f.write(pixels.astype(">u2" if pixels.itemsize == 2 else "u1").tobytes())  # PGM verlangt BigEndian

    def _need_frame(self):
        if self._frame is None:
            raise Error(Status.UNSUPPORTED, "Chunk data is only available with grab(copy=False) and before release()")
        return self._frame

    def chunks(self):
        """Chunk-Daten als Rohdaten (Kopien), nur bei grab(copy=False)."""
        frame = self._need_frame()
        result = []
        for i in range(_count(_lib.gtw_frame_chunk_count, frame.handle)):
            c = _Chunk()
            _check(_lib.gtw_frame_chunk_at(frame.handle, i, byref(c)))
            result.append(Chunk(c.id, ctypes.string_at(c.data, c.size) if c.size else b""))
        return result

    def get(self, name):
        """Liest ein Feature mit den Werten dieses Bilds, zum Beispiel get("ChunkExposureTime"), nur bei grab(copy=False)."""
        frame = self._need_frame()
        return _get(frame.camera._type(name), frame.handle, name, _lib.gtw_frame_get_int, _lib.gtw_frame_get_float,
                    _lib.gtw_frame_get_bool, _lib.gtw_frame_get_string)


# --- Kamera ------------------------------------------------------------------------------------------------------------

@dataclass(frozen=True)
class FeatureInfo:
    """Beschreibung eines Features. Ohne Grenzen sind min, max und inc None, inc gibt es nur bei INT."""
    name: str          # Name, mit Vorsatz bei Modulen des Producers
    display_name: str
    category: str
    unit: str
    description: str
    type: FeatureType
    access: FeatureAccess  # Zugriffsrecht zum Zeitpunkt der Abfrage
    visibility: Visibility
    is_selector: bool
    min: object
    max: object
    inc: object
    entry_count: int

    @property
    def readable(self):
        """Lässt sich lesen."""
        return self.access in (FeatureAccess.READ_ONLY, FeatureAccess.READ_WRITE)

    @property
    def writable(self):
        """Lässt sich schreiben oder ausführen."""
        return self.access in (FeatureAccess.WRITE_ONLY, FeatureAccess.READ_WRITE)

    @property
    def available(self):
        """Ist zurzeit verwendbar."""
        return self.access > FeatureAccess.NOT_AVAILABLE


@dataclass(frozen=True)
class EnumEntry:
    """Ein Eintrag eines Auswahl-Features."""
    name: str
    display_name: str
    value: int
    available: bool


@dataclass(frozen=True)
class CategoryInfo:
    """Eine Kategorie des Feature-Baums, parent ist auf der obersten Ebene leer."""
    name: str
    display_name: str
    parent: str
    description: str
    visibility: Visibility


@dataclass(frozen=True)
class Event:
    """Ein empfangenes Event der Kamera, data hat höchstens 1024 Byte."""
    id: int
    name: str
    data: bytes


def _convert(f):
    """Wandelt gtw_feature um."""
    low = high = inc = None
    if f.has_range:
        low, high, inc = (f.float_min, f.float_max, None) if f.type == FeatureType.FLOAT else (f.int_min, f.int_max, f.int_inc)
    return FeatureInfo(_str(f.name), _str(f.display_name), _str(f.category), _str(f.unit), _str(f.description), _enum(FeatureType, f.type),
                       _enum(FeatureAccess, f.access), _enum(Visibility, f.visibility), bool(f.is_selector), low, high, inc, f.entry_count)


def _get(kind, handle, name, get_int, get_float, get_bool, get_string):
    """Liest einen Wert passend zum Typ, für Kamera und Bild."""
    raw = name.encode("utf-8")
    simple = {FeatureType.INT: (c_int64, get_int), FeatureType.FLOAT: (c_double, get_float), FeatureType.BOOL: (c_int32, get_bool)}
    if kind not in simple:
        return _text(lambda buffer, size: get_string(handle, raw, buffer, size))
    ctype, function = simple[kind]
    value = ctype()
    _check(function(handle, raw, byref(value)))
    return bool(value.value) if kind == FeatureType.BOOL else value.value


class Camera:
    """Eine offene Kamera, meist aus gtw.open(). Am besten mit `with` verwenden, sonst close() aufrufen.

    Features über ihren Namen: `cam["ExposureTime"]` liest, `cam["ExposureTime"] = 5000` schreibt. Der Typ richtet sich nach dem
    Feature: int, float, bool, str (auch bei Auswahlen, dort der Name des Eintrags) oder bytes bei Registern. Namen mit Vorsatz wie
    "Stream:" gehen an die Module des Producers.
    """

    def __init__(self, info, access=Access.CONTROL, _handle=None):
        """Öffnet genau diese Kamera aus cameras()."""
        self._handle = None
        self.info = info
        self._types = {}
        self._running = False
        self._frames, self._images, self._files = weakref.WeakSet(), weakref.WeakSet(), weakref.WeakSet()
        if _handle is None:
            with _System(info.producer) as system:
                system.cameras(1000)
                _handle = system.open(info, access)
        self._handle = _handle

    def __repr__(self):
        return f"<gtw.Camera {self.info.model} {self.info.serial}{'' if self._handle else ', closed'}>"

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()

    def __del__(self):
        handle, self._handle = getattr(self, "_handle", None), None
        if handle:
            _lib.gtw_camera_close(handle)

    def close(self):
        """Stoppt eine laufende Aufnahme und schließt die Kamera. Mehrfacher Aufruf ist erlaubt.

        Bilder aus grab(copy=False) werden freigegeben. Gibt es noch Ansichten auf deren Daten, zum Beispiel über Image.data, bleibt
        die Kamera offen und es kommt ein Fehler mit Status.BUSY, weil sonst Zugriffe auf freigegebenen Speicher möglich wären.
        """
        if not self._handle:
            return
        for image in list(self._images):
            image.release()
        if len(self._frames):
            gc.collect()
        if len(self._frames):
            raise Error(Status.BUSY, "There are still views on image data (Image.data), the camera stays open")
        for file in list(self._files):
            try:
                file.close()
            except Error:
                pass  # Wer Fehler beim Schreiben sehen will, schließt die Datei selbst
        handle, self._handle, self._running = self._handle, None, False
        _lib.gtw_camera_close(handle)

    def _need(self):
        if not self._handle:
            raise Error(Status.INVALID_ARGUMENT, "Camera is not open")
        return self._handle

    # Features

    def _raw(self, name):
        f = _Feature()
        _check(_lib.gtw_feature_by_name(self._need(), name.encode("utf-8"), byref(f)))
        return f

    def _type(self, name):
        """Typ eines Features. Er ändert sich nicht und wird deshalb gemerkt."""
        if name not in self._types:
            self._types[name] = self._raw(name).type
        return self._types[name]

    def get(self, name):
        """Liest ein Feature, wie `cam[name]`."""
        handle, kind = self._need(), self._type(name)
        if kind == FeatureType.REGISTER:
            raw = name.encode("utf-8")
            size = c_size_t()
            _check(_lib.gtw_get_data(handle, raw, None, byref(size)))
            buffer = ctypes.create_string_buffer(size.value)
            _check(_lib.gtw_get_data(handle, raw, buffer, byref(size)))
            return buffer.raw[:size.value]
        return _get(kind, handle, name, _lib.gtw_get_int, _lib.gtw_get_float, _lib.gtw_get_bool, _lib.gtw_get_string)

    def get_int(self, name):
        """Liest ein Feature vom Typ INT oder ENUM als Zahl, bei einer Auswahl den Zahlenwert des Eintrags."""
        value = c_int64()
        _check(_lib.gtw_get_int(self._need(), name.encode("utf-8"), byref(value)))
        return value.value

    def set(self, name, value):
        """Schreibt ein Feature, wie `cam[name] = value`. Text geht für alle Typen außer Registern, dort sind es bytes."""
        handle, raw = self._need(), name.encode("utf-8")
        if isinstance(value, str):
            _check(_lib.gtw_set_string(handle, raw, value.encode("utf-8")))
            return
        if isinstance(value, (bytes, bytearray, memoryview)):
            value = bytes(value)
            _check(_lib.gtw_set_data(handle, raw, value, len(value)))
            return
        kind = self._type(name)
        if kind == FeatureType.FLOAT:
            _check(_lib.gtw_set_float(handle, raw, float(value)))
        elif kind == FeatureType.BOOL:
            _check(_lib.gtw_set_bool(handle, raw, bool(value)))
        else:
            if isinstance(value, float) and value.is_integer():  # zum Beispiel ein Ergebnis wie 1280 / 2
                value = int(value)
            _check(_lib.gtw_set_int(handle, raw, _int64(value)))

    def __getitem__(self, name):
        return self.get(name)

    def __setitem__(self, name, value):
        self.set(name, value)

    # Ohne diese Zeile würde Python über __getitem__ mit 0, 1, 2, ... durch die Kamera laufen.
    __iter__ = None

    def __contains__(self, name):
        return self.has(name)

    def has(self, name):
        """Ob es das Feature gibt und es zurzeit verwendbar ist, wie `name in cam`. False auch bei Fehlern."""
        f = _Feature()
        status = _lib.gtw_feature_by_name(self._need(), name.encode("utf-8"), byref(f))
        return status == Status.OK and f.access > FeatureAccess.NOT_AVAILABLE

    def execute(self, name, timeout_ms=1000):
        """Führt einen Befehl aus und wartet auf die Bestätigung. 0 wartet nicht, richtig zum Beispiel für DeviceReset."""
        _check(_lib.gtw_execute(self._need(), name.encode("utf-8"), timeout_ms))

    def feature(self, name):
        """Beschreibung eines Features."""
        return _convert(self._raw(name))

    def features(self, module=Module.CAMERA):
        """Beschreibung aller Features eines Moduls in der Reihenfolge des Kategorienbaums."""
        result = []
        for i in range(_count(_lib.gtw_module_feature_count, self._need(), module)):
            f = _Feature()
            _check(_lib.gtw_module_feature_by_index(self._need(), module, i, byref(f)))
            result.append(_convert(f))
        return result

    def categories(self, module=Module.CAMERA):
        """Alle Kategorien eines Moduls, jede nach ihrer übergeordneten. Die Wurzel "Root" ist nicht dabei."""
        result = []
        for i in range(_count(_lib.gtw_category_count, self._need(), module)):
            c = _Category()
            _check(_lib.gtw_category_by_index(self._need(), module, i, byref(c)))
            result.append(CategoryInfo(_str(c.name), _str(c.display_name), _str(c.parent), _str(c.description), _enum(Visibility, c.visibility)))
        return result

    def selected(self, name):
        """Namen der Features, die sich auf ein Auswahl-Feature beziehen, zum Beispiel "Gain" bei "GainSelector"."""
        raw = name.encode("utf-8")
        result = []
        for i in range(_count(_lib.gtw_selected_count, self._need(), raw)):
            text = ctypes.create_string_buffer(256)
            _check(_lib.gtw_selected_by_index(self._need(), raw, i, text, byref(c_size_t(256))))
            result.append(_str(text.value))
        return result

    def entries(self, name):
        """Alle Einträge eines Auswahl-Features."""
        result = []
        for i in range(self._raw(name).entry_count):
            e = _EnumEntry()
            _check(_lib.gtw_enum_entry_at(self._need(), name.encode("utf-8"), i, byref(e)))
            result.append(EnumEntry(_str(e.name), _str(e.display_name), e.value, bool(e.is_available)))
        return result

    def set_roi(self, offset_x, offset_y, width, height):
        """Setzt den Bildausschnitt, in einer Reihenfolge ohne unzulässige Zwischengrößen."""
        for name, value in (("OffsetX", 0), ("OffsetY", 0), ("Width", width), ("Height", height), ("OffsetX", offset_x), ("OffsetY", offset_y)):
            self.set(name, value)

    def set_full_roi(self):
        """Setzt den größtmöglichen Bildausschnitt."""
        self.set("OffsetX", 0)
        self.set("OffsetY", 0)
        self.set("Width", self._raw("Width").int_max)
        self.set("Height", self._raw("Height").int_max)

    def read(self, address, size):
        """Liest size Byte ab einer Registeradresse."""
        buffer = ctypes.create_string_buffer(size)
        _check(_lib.gtw_read(self._need(), address, buffer, size))
        return buffer.raw

    def write(self, address, data):
        """Schreibt Byte ab einer Registeradresse."""
        data = bytes(data)
        _check(_lib.gtw_write(self._need(), address, data, len(data)))

    def xml(self):
        """GenICam-XML der Kamera."""
        return _text(lambda buffer, size: _lib.gtw_camera_xml(self._need(), buffer, size))

    def cache(self, max_age_ms):
        """Registerinhalte zwischenspeichern, 0 schaltet ab. Einschränkungen siehe gtw_set_cache in gentl_wrapper.h."""
        _check(_lib.gtw_set_cache(self._need(), max_age_ms))

    # Bilder

    @property
    def is_running(self):
        """Ob die Aufnahme läuft."""
        return self._running

    def start(self, buffers=0):
        """Startet die Aufnahme. Meist unnötig, weil grab() das selbst tut. 0 nimmt eine Voreinstellung."""
        _check(_lib.gtw_start(self._need(), buffers))
        self._running = True

    def stop(self):
        """Stoppt die Aufnahme. Meldet Status.BUSY, solange noch Bilder aus grab(copy=False) ausgeliehen sind."""
        status = _lib.gtw_stop(self._need())
        if status != Status.BUSY:  # bei jedem anderen Fehler ist die Aufnahme trotzdem beendet
            self._running = False
        _check(status)

    def grab(self, timeout_ms=5000, copy=True):
        """Nächstes Bild, startet die Aufnahme bei Bedarf. timeout_ms=None wartet unbegrenzt.

        copy=False spart das Kopieren und ist für Chunk-Daten nötig. Das Bild belegt dann einen Buffer der Aufnahme, bis es
        freigegeben ist, am besten mit `with cam.grab(copy=False) as img:`.
        """
        self._need()
        if not self._running:
            self.start()
        handle = _P()
        _wait(lambda ms: _lib.gtw_wait_frame(self._need(), ms, byref(handle)), timeout_ms)
        frame = _Frame(self, handle)
        info = _FrameInfo()
        _check(_lib.gtw_frame_get_info(handle, byref(info)))
        if copy:
            return Image(info, ctypes.string_at(info.data, info.size) if info.size else b"")
        data = (c_ubyte * info.size).from_address(info.data) if info.size else (c_ubyte * 0)()
        data._frame = frame  # jede Ansicht hält damit den Buffer
        image = Image(info, data, frame)
        self._images.add(image)
        return image

    def cancel_grab(self):
        """Beendet ein laufendes grab() aus einem anderen Thread mit Status.ABORTED. Wartet niemand, trifft es das nächste."""
        _check(_lib.gtw_cancel_wait(self._need()))

    # Events

    def start_events(self):
        """Meldet Events an. Danach je Event EventSelector wählen und EventNotification auf "On" setzen."""
        _check(_lib.gtw_start_events(self._need()))

    def wait_event(self, timeout_ms=None):
        """Wartet auf das nächste Event, None wartet unbegrenzt. Danach liefern die zugehörigen Features seine Werte."""
        event = _Event()
        _wait(lambda ms: _lib.gtw_wait_event(self._need(), ms, byref(event)), timeout_ms)
        return Event(event.id, _str(event.name), bytes(event.data[:min(event.size, len(event.data))]))

    def stop_events(self):
        """Meldet Events ab und beendet ein laufendes wait_event()."""
        _check(_lib.gtw_stop_events(self._need()))

    # Dateien in der Kamera. Vorsicht: Darunter kann die Firmware sein.

    def open_file(self, name, mode=FileMode.READ, timeout_ms=10000):
        """Öffnet eine Datei in der Kamera. name ist ein Eintrag von FileSelector, timeout_ms gilt je Operation."""
        return File(self, name, mode, timeout_ms)

    def read_file(self, name, timeout_ms=10000):
        """Liest eine ganze Datei aus der Kamera."""
        with self.open_file(name, FileMode.READ, timeout_ms) as file:
            data = bytearray()
            while True:
                block = file.read(len(data), 65536)
                data += block
                if len(block) < 65536:
                    return bytes(data)

    def write_file(self, name, data, timeout_ms=10000):
        """Ersetzt den Inhalt einer Datei in der Kamera. Vorsicht: Darunter kann die Firmware sein."""
        with self.open_file(name, FileMode.WRITE, timeout_ms) as file:
            file.write(0, data)

    def delete_file(self, name, timeout_ms=10000):
        """Löscht eine Datei in der Kamera."""
        _check(_lib.gtw_file_delete(self._need(), name.encode("utf-8"), timeout_ms))


class File:
    """Eine offene Datei in der Kamera, siehe Camera.open_file(). Mit `with` verwenden oder close() aufrufen."""

    def __init__(self, camera, name, mode, timeout_ms):
        self._camera, self._handle = camera, None
        handle = _P()
        _check(_lib.gtw_file_open(camera._need(), name.encode("utf-8"), mode, timeout_ms, byref(handle)))
        self._handle = handle
        camera._files.add(self)

    def __enter__(self):
        return self

    def __exit__(self, kind, *_):
        try:
            self.close()
        except Error:
            if kind is None:  # sonst den ursprünglichen Fehler nicht verdecken
                raise

    def __del__(self):
        if getattr(self, "_handle", None) and self._camera._handle:
            _lib.gtw_file_close(self._handle)

    def _need(self):
        if not self._handle:
            raise Error(Status.INVALID_ARGUMENT, "File is not open")
        return self._handle

    @property
    def size(self):
        """Größe laut Kamera in Byte."""
        n = c_uint64()
        _check(_lib.gtw_file_size(self._need(), byref(n)))
        return n.value

    def read(self, offset, size):
        """Liest höchstens size Byte ab offset, am Dateiende weniger."""
        buffer = ctypes.create_string_buffer(size)
        done = _count(_lib.gtw_file_read, self._need(), offset, buffer, size)
        return buffer.raw[:done]

    def write(self, offset, data):
        """Schreibt ab offset. Nimmt die Kamera weniger an, kommt Status.FILE."""
        data = bytes(data)
        _count(_lib.gtw_file_write, self._need(), offset, data, len(data))

    def close(self):
        """Schließt die Datei und meldet Fehler, manche Kameras prüfen und speichern erst jetzt."""
        if self._handle:
            handle, self._handle = self._handle, None
            _check(_lib.gtw_file_close(handle))
