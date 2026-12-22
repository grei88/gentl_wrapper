"""Testet das Python-Modul gegen den Mock-Producer.

Aufruf: python test_python.py <Ordner mit dem Paket gtw> <mock_producer.cti>
"""
import ctypes
import gc
import os
import re
import subprocess
import sys
import tempfile
import threading
import time
import unittest
from pathlib import Path

PACKAGE, CTI = (os.path.abspath(p) for p in sys.argv[1:3])
ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, PACKAGE)
import gtw  # noqa: E402

try:
    import numpy as np
except ImportError:
    np = None

mock = ctypes.CDLL(CTI)
mock.MockSetXml.argtypes = [ctypes.c_char_p]
mock.MockSet.argtypes = [ctypes.c_char_p, ctypes.c_int]


def setting(name, value):
    assert mock.MockSet(name.encode(), value)


def register(tag, name, address, length, access="RW"):
    return (f'<{tag} Name="{name}"><Address>{address}</Address><Length>{length}</Length><AccessMode>{access}</AccessMode>'
            f'<pPort>Device</pPort></{tag}>')


def choice(name, target, entries):
    items = "".join(f'<EnumEntry Name="{e}"><Value>{i}</Value></EnumEntry>' for i, e in enumerate(entries))
    return f'<Enumeration Name="{name}">{items}<pValue>{target}</pValue></Enumeration>'


BASE = ('<Category Name="Root"><pFeature>Width</pFeature><pFeature>PixelFormat</pFeature></Category>' + register("IntReg", "Width", 0, 4) +
        '<Integer Name="OffsetX"><Value>0</Value></Integer><Integer Name="OffsetY"><Value>0</Value></Integer>'
        '<Integer Name="Height"><Value>4</Value><Min>1</Min><Max>4</Max></Integer>'
        '<Float Name="ExposureTime"><Value>100</Value><Min>1</Min><Max>1e6</Max></Float><Boolean Name="Flip"><Value>0</Value></Boolean>'
        '<Enumeration Name="PixelFormat"><EnumEntry Name="Mono8"><Value>0x01080001</Value></EnumEntry>'
        '<EnumEntry Name="Mono16"><Value>0x01100007</Value></EnumEntry><Value>0x01080001</Value></Enumeration>'
        '<Integer Name="Run"><Value>0</Value></Integer>'
        '<Command Name="AcquisitionStart"><pValue>Run</pValue><CommandValue>1</CommandValue></Command>'
        '<Command Name="AcquisitionStop"><pValue>Run</pValue><CommandValue>0</CommandValue></Command>' +
        register("Register", "Blob", 128, 8) + '<Port Name="Device"/>')
PAYLOAD = '<Integer Name="PayloadSize"><Value>{}</Value></Integer>'
CHUNKS = ('<Integer Name="ChunkFrameID"><pValue>IdReg</pValue></Integer><IntReg Name="IdReg"><Address>0</Address><Length>8</Length>'
          '<pPort>IdPort</pPort><Endianess>BigEndian</Endianess></IntReg><Float Name="ChunkFloat"><pValue>IdReg</pValue></Float>'
          '<Port Name="IdPort"><ChunkID>07</ChunkID></Port>')
EVENTS = ('<Enumeration Name="EventSelector"><EnumEntry Name="FrameStart"><Value>0x9002</Value></EnumEntry><Value>0x9002</Value></Enumeration>'
          '<IntReg Name="StartCounter"><Address>2</Address><Length>4</Length><pPort>P1</pPort></IntReg>'
          '<Port Name="P1"><EventID>9002</EventID></Port>')
FILES = ("".join(register("IntReg", n, a, 4) for n, a in
                 (("R0", 0), ("R4", 4), ("R8", 8), ("R12", 12), ("FileAccessOffset", 16), ("FileAccessLength", 20))) +
         "".join(register("IntReg", n, a, 4, "RO") for n, a in (("R24", 24), ("FileOperationResult", 28), ("FileSize", 32))) +
         register("Register", "FileAccessBuffer", 64, 64) + choice("FileSelector", "R0", ["UserSet1", "LUT"]) +
         choice("FileOperationSelector", "R4", ["Open", "Close", "Read", "Write", "Delete"]) +
         choice("FileOpenMode", "R12", ["Read", "Write", "ReadWrite"]) + choice("FileOperationStatus", "R24", ["Success", "Failure"]) +
         '<Command Name="FileOperationExecute"><pValue>R8</pValue><CommandValue>1</CommandValue></Command>')


def description(extra="", payload=32):
    return f"<RegisterDescription>{BASE}{PAYLOAD.format(payload)}{extra}</RegisterDescription>"


class Base(unittest.TestCase):
    def setUp(self):
        for name in ("framesToSend", "chunks", "eventsToSend", "fileAccess"):
            setting(name, 0)
        directory = os.path.dirname(CTI)
        os.environ["GENICAM_GENTL64_PATH"] = os.pathsep.join(["gibt/es/nicht", directory, directory])
        self.addCleanup(self.check_clean)

    def check_clean(self):
        gc.collect()
        self.assertEqual(mock.MockOpenCount(), 0)  # nichts offen, keine falschen Aufrufe

    def camera(self, extra="", payload=32):
        mock.MockSetXml(description(extra, payload).encode())
        cam = gtw.open("||CAM-A", cti=CTI)
        self.addCleanup(cam.close)
        if extra != FILES:
            cam["Width"] = 8
        return cam

    def fails(self, status, call, *args, **kwargs):
        with self.assertRaises(gtw.Error) as caught:
            call(*args, **kwargs)
        self.assertEqual(caught.exception.status, status)
        self.assertTrue(str(caught.exception))


class Header(Base):
    """Funktionen, Werte und Structs müssen zu gentl_wrapper.h passen."""

    header = (ROOT / "include/gentl_wrapper.h").read_text(encoding="utf-8")

    def test_functions(self):
        declared = dict(re.findall(r"^(?:gtw_status|void|uint32_t|const char\*) (gtw_\w+)\((.*)\);", self.header, re.M))
        self.assertGreater(len(declared), 50)
        self.assertEqual(set(declared), set(gtw._FUNCTIONS))
        for name, parameters in declared.items():
            count = 0 if parameters == "void" else parameters.count(",") + 1
            self.assertEqual(count, len(gtw._FUNCTIONS[name][1]), name)
        exports = (ROOT / "python/gtw.def").read_text(encoding="utf-8").split("EXPORTS")[1].split()
        self.assertEqual(set(exports), set(declared))
        hpp = (ROOT / "include/gtw.hpp").read_text(encoding="utf-8")
        self.assertEqual(set(re.findall(r"^GTW_FUNCTION\((\w+)\)", hpp, re.M)), set(declared))

    def test_values(self):
        for cls, prefix in ((gtw.Status, "GTW_ERR_"), (gtw.Access, "GTW_ACCESS_"), (gtw.AccessStatus, "GTW_STATUS_"),
                            (gtw.FeatureType, "GTW_TYPE_"), (gtw.FeatureAccess, "GTW_FEATURE_"), (gtw.Visibility, "GTW_VISIBILITY_"),
                            (gtw.Module, "GTW_MODULE_"), (gtw.FileMode, "GTW_FILE_")):
            values = {n: int(v) for n, v in re.findall(rf"^\s+{prefix}(\w+) = (-?\d+)", self.header, re.M)}
            if cls is gtw.Status:
                values["OK"] = 0
            self.assertEqual(values, {m.name: m.value for m in cls})

    def test_structs(self):
        types = {"size_t": ctypes.c_size_t, "char": ctypes.c_char, "unsigned char": ctypes.c_ubyte, "const void*": ctypes.c_void_p,
                 "double": ctypes.c_double, "int64_t": ctypes.c_int64, "uint64_t": ctypes.c_uint64, "uint32_t": ctypes.c_uint32}
        structs = {"gtw_camera_info": gtw._CameraInfo, "gtw_system_info": gtw._SystemInfo, "gtw_feature": gtw._Feature,
                   "gtw_enum_entry": gtw._EnumEntry, "gtw_category": gtw._Category, "gtw_frame_info": gtw._FrameInfo, "gtw_chunk": gtw._Chunk, "gtw_event": gtw._Event}
        found = dict(re.findall(r"^typedef struct (\w+) \{\n(.*?)^\}", self.header, re.M | re.S))
        self.assertEqual(set(found), set(structs))
        for name, body in found.items():
            fields = []
            for kind, field, length in re.findall(r"^\s+((?:unsigned |const )?\w+\*?) (\w+)(?:\[(\d+)\])?;", body, re.M):
                kind = types.get(kind, ctypes.c_int32)  # übrig sind int32_t und die Aufzählungen, die ebenfalls int32_t sind
                fields.append((field, kind * int(length) if length else kind))
            self.assertEqual(fields, structs[name]._fields_, name)

    def test_version(self):
        parts = [re.search(rf"GTW_VERSION_{n} (\d+)", self.header)[1] for n in ("MAJOR", "MINOR", "PATCH")]
        self.assertEqual(gtw.version(), ".".join(parts))


class Search(Base):
    def test_list(self):
        mock.MockSetXml(b"<RegisterDescription/>")
        self.assertEqual(gtw.producers(), [CTI])
        for selector, count in (("", 3), ("|IF1|", 1), ("||Modell CAM-A", 2), ("mock_PRODUCER||", 3), ("GEV||", 0),
                                ('mock"ü\n||', 3), ("*|*|*", 3), ("||777", 0)):
            self.assertEqual(len(gtw.cameras(selector)), count, selector)
        self.assertIn("CAM-ü", [c.id for c in gtw.cameras()])
        with gtw.Camera(gtw.cameras("||ü")[0]) as cam:  # Latin-1-ID findet zurück zum Producer
            self.assertEqual(cam.info.id, "CAM-ü")
        self.fails(gtw.Status.NOT_FOUND, gtw.open, "||gibt-es-nicht")
        self.fails(gtw.Status.NOT_FOUND, gtw.cameras, cti="gibt-es-nicht.cti")
        os.environ["GENICAM_GENTL64_PATH"] = ""
        self.assertEqual(gtw.producers() + gtw.cameras(), [])


class Features(Base):
    def test_values(self):
        cam = self.camera()
        cam["Width"] = 16
        cam["Height"] = 4 / 2  # ganzzahliges Ergebnis einer Division
        cam["PixelFormat"] = "Mono16"
        cam["Flip"] = True
        cam["ExposureTime"] = 500
        self.assertEqual([cam[n] for n in ("Width", "Height", "PixelFormat", "Flip", "ExposureTime")], [16, 2, "Mono16", True, 500.0])
        self.assertIsInstance(cam["ExposureTime"], float)
        self.assertIsInstance(cam["Flip"], bool)
        self.assertEqual(cam.get_int("PixelFormat"), 0x01100007)
        self.assertEqual(cam.read(0, 4), b"\x10\0\0\0")
        cam["ExposureTime"] = "250.5"
        self.assertEqual(cam["ExposureTime"], 250.5)
        cam["Blob"] = b"12345678"
        self.assertEqual((cam["Blob"], cam.read(128, 8)), (b"12345678", b"12345678"))
        cam.write(128, b"ab")
        self.assertEqual(cam["Blob"], b"ab345678")
        if np:
            cam["Width"] = np.int32(24)
            cam["ExposureTime"] = np.float32(8)
            self.assertEqual((cam["Width"], cam["ExposureTime"]), (24, 8))
        cam.set_roi(0, 0, 8, 4)
        self.assertEqual((cam["Width"], cam["Height"]), (8, 4))

    def test_errors(self):
        cam = self.camera()
        self.fails(gtw.Status.INVALID_VALUE, cam.set, "ExposureTime", 0.5)
        self.fails(gtw.Status.NOT_FOUND, cam.get, "Nix")
        self.fails(gtw.Status.WRONG_TYPE, cam.get, "AcquisitionStart")
        with self.assertRaises(TypeError):
            cam["Width"] = 1.5
        with self.assertRaises(OverflowError):
            cam["Width"] = 2**64 + 8  # darf nicht als 8 ankommen
        with self.assertRaises(TypeError):
            iter(cam)

    def test_info(self):
        cam = self.camera()
        self.assertTrue("Width" in cam and "Nix" not in cam)
        height, exposure = cam.feature("Height"), cam.feature("ExposureTime")
        self.assertEqual((height.type, height.min, height.max, height.inc), (gtw.FeatureType.INT, 1, 4, 1))
        self.assertEqual((exposure.min, exposure.max, exposure.inc), (1.0, 1e6, None))
        self.assertTrue(height.readable and height.writable and height.available)
        self.assertEqual([f.name for f in cam.features()], ["Width", "PixelFormat"])
        self.assertEqual(cam.categories(), [])
        self.assertEqual(cam.selected("Width"), [])
        self.assertEqual([(e.name, e.value) for e in cam.entries("PixelFormat")], [("Mono8", 0x01080001), ("Mono16", 0x01100007)])
        self.assertIn("RegisterDescription", cam.xml())
        cam.cache(1000)

    def test_closed(self):
        cam = self.camera()
        cam.close()
        cam.close()
        self.fails(gtw.Status.INVALID_ARGUMENT, cam.get, "Width")
        self.fails(gtw.Status.INVALID_ARGUMENT, cam.grab)


class Frames(Base):
    def test_copies(self):
        cam = self.camera()
        setting("framesToSend", 20)  # mehr als Buffer: Kopien dürfen keine belegen
        images = [cam.grab() for _ in range(20)]
        self.assertEqual([i.frame_id for i in images], list(range(1, 21)))
        self.assertTrue(cam.is_running)
        cam.stop()
        cam.close()
        first = images[0]
        self.assertEqual(bytes(images[4].data), bytes([5]) * 32)
        self.assertEqual((first.width, first.height, first.stride, first.is_incomplete), (8, 4, 8, False))
        self.fails(gtw.Status.UNSUPPORTED, first.chunks)

    def test_borrowed(self):
        cam = self.camera()
        setting("framesToSend", 2)
        img = cam.grab(copy=False)
        self.fails(gtw.Status.BUSY, cam.stop)
        view = img.data[4:8]
        copy = img.copy()
        img.release()
        self.fails(gtw.Status.INVALID_ARGUMENT, lambda: img.data)
        self.fails(gtw.Status.BUSY, cam.stop)  # die Ansicht hält den Buffer
        self.fails(gtw.Status.BUSY, cam.close)
        self.assertEqual(cam["Width"], 8)  # noch offen
        self.assertEqual(bytes(view), b"\1" * 4)
        del view
        cam.stop()
        self.assertEqual(bytes(copy.data), b"\1" * 32)
        setting("framesToSend", 1)
        kept = cam.grab(copy=False)
        cam.close()  # gibt kept selbst frei
        self.fails(gtw.Status.INVALID_ARGUMENT, lambda: kept.data)

    @unittest.skipUnless(np, "NumPy fehlt")
    def test_borrowed_numpy(self):
        cam = self.camera()
        setting("framesToSend", 1)
        with cam.grab(copy=False) as img:
            own, view = img.array(), np.frombuffer(img.data, np.uint8)[::2]
        self.fails(gtw.Status.BUSY, cam.close)
        self.assertEqual(view.sum(), 16)
        del view
        cam.close()
        self.assertEqual(own.sum(), 32)

    def test_wait(self):
        cam = self.camera()
        start = time.monotonic()
        self.fails(gtw.Status.TIMEOUT, cam.grab, 450)
        self.assertGreaterEqual(time.monotonic() - start, 0.44)
        self.fails(gtw.Status.TIMEOUT, cam.grab, 0)
        timer = threading.Timer(0.5, cam.cancel_grab)  # klappt nur, wenn das Warten andere Threads laufen lässt
        timer.start()
        self.fails(gtw.Status.ABORTED, cam.grab, None)
        timer.join()

    def test_chunks(self):
        cam = self.camera(CHUNKS, payload=56)
        setting("chunks", 1)
        setting("framesToSend", 1)
        with cam.grab(copy=False) as img:
            self.assertEqual([(c.id, len(c.data)) for c in img.chunks()], [(1, 32), (7, 8)])
            self.assertEqual((img.get("ChunkFrameID"), img.get("ChunkFloat")), (1, 1.0))
        self.fails(gtw.Status.UNSUPPORTED, img.chunks)
        self.fails(gtw.Status.NOT_AVAILABLE, cam.get, "ChunkFrameID")

    def test_forgotten(self):
        """Ohne close() räumt Python auf, auch am Programmende mit laufender Aufnahme und ausgeliehenem Bild."""
        mock.MockSetXml(description().encode())
        cam = gtw.open("||CAM-A", cti=CTI)
        cam["Width"] = 8
        setting("framesToSend", 1)
        img = cam.grab(copy=False)
        del cam, img
        gc.collect()
        self.assertEqual(mock.MockOpenCount(), 0)
        code = ("import sys, ctypes; sys.path.insert(0, sys.argv[1]); import gtw; m = ctypes.CDLL(sys.argv[2]); m.MockSetXml(sys.argv[3].encode());"
                "m.MockSet(b'framesToSend', -1); cam = gtw.open('||CAM-A', cti=sys.argv[2]); cam['Width'] = 8;"
                "img = cam.grab(copy=False); view = img.data")
        done = subprocess.run([sys.executable, "-B", "-c", code, PACKAGE, CTI, description()], capture_output=True, timeout=30)
        self.assertEqual((done.returncode, done.stderr), (0, b""))


@unittest.skipUnless(np, "NumPy fehlt")
class Unpack(Base):
    @staticmethod
    def image(pf, w, h, data, stride=None):
        info = gtw._FrameInfo()
        info.width, info.height, info.pixel_format = w, h, pf
        bits = w * (pf >> 16 & 0xFF)
        info.stride = stride if stride is not None else 0 if bits % 8 else bits // 8
        return gtw.Image(info, bytes(data))

    def test_formats(self):
        for pf, w, h, data, expected in (
                (0x01080001, 2, 1, [7, 200], [[7, 200]]),
                (0x01100005, 2, 1, [0x34, 0x0B, 0xFF, 0x0F], [[0xB34, 0xFFF]]),  # Mono12
                (0x010C0006, 2, 1, [0xAB, 0x21, 0xCD], [[0xAB1, 0xCD2]]),        # Mono12Packed
                (0x010C0006, 3, 1, [0xAB, 0x21, 0xCD, 0x12, 0x03], [[0xAB1, 0xCD2, 0x123]]),  # ungerade Breite
                (0x010C0004, 2, 1, [0xAB, 0x21, 0xCD], [[0x2AD, 0x336]]),        # Mono10Packed
                (0x010C0047, 2, 1, [0xBC, 0x1A, 0x23], [[0xABC, 0x231]]),        # Mono12p
                (0x010A0046, 4, 1, [0x01, 0x08, 0x30, 0x00, 0x40], [[1, 2, 3, 0x100]]),  # Mono10p
                (0x010C0047, 3, 1, [0xBC, 0x1A, 0x23, 0x45, 0x06], [[0xABC, 0x231, 0x645]]),
                (0x02180014, 1, 2, [1, 2, 3, 4, 5, 6], [[[1, 2, 3]], [[4, 5, 6]]])):  # RGB8
            self.assertEqual(self.image(pf, w, h, data).array().tolist(), expected, hex(pf))
        self.assertEqual(self.image(0x01080001, 2, 2, [1, 2, 9, 3, 4, 9], stride=3).array().tolist(), [[1, 2], [3, 4]])
        self.fails(gtw.Status.UNSUPPORTED, self.image(0x02100032, 1, 1, [1, 2]).array)
        self.fails(gtw.Status.INVALID_DATA, self.image(0x01100007, 2, 2, [1, 2, 3]).array)

    def test_bitstream(self):
        """Mono10p, Mono12p und Mono14p mit Zufallswerten, auch wenn Zeilen mitten im Byte beginnen."""
        rng = np.random.default_rng(1)
        for pf, bits in ((0x010A0046, 10), (0x010C0047, 12), (0x010E0104, 14)):
            for w in (5, 8, 16, 7):
                values = rng.integers(0, 1 << bits, (3, w))
                stream = sum(int(v) << i * bits for i, v in enumerate(values.flat))
                img = self.image(pf, w, 3, stream.to_bytes((3 * w * bits + 7) // 8, "little"))
                self.assertTrue((img.array() == values).all(), (bits, w))

    def test_pgm(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "bild.pgm"
            self.image(0x01080001, 2, 1, [7, 200]).save_pgm(path)
            self.assertEqual(path.read_bytes(), b"P5\n2 1\n255\n\x07\xc8")
            self.image(0x01100005, 1, 1, [0x34, 0x0B]).save_pgm(path)
            self.assertEqual(path.read_bytes(), b"P5\n1 1\n4095\n\x0b\x34")


class EventsAndFiles(Base):
    def test_events(self):
        cam = self.camera(EVENTS)
        self.fails(gtw.Status.NOT_RUNNING, cam.wait_event, 0)
        cam.start_events()
        self.fails(gtw.Status.TIMEOUT, cam.wait_event, 10)
        setting("eventsToSend", 1)
        event = cam.wait_event(1000)
        self.assertEqual((event.id, event.name, len(event.data)), (0x9002, "FrameStart", 6))
        self.assertEqual(cam["StartCounter"], 100)
        cam.stop_events()

    def test_files(self):
        cam = self.camera(FILES)
        setting("fileAccess", 1)
        data = bytes(i * 7 + 1 & 255 for i in range(300))
        cam.write_file("LUT", data)
        self.assertEqual(cam.read_file("LUT"), data)
        with cam.open_file("LUT") as file:
            self.assertEqual((file.size, file.read(290, 5), file.read(300, 5)), (300, data[290:295], b""))
            self.fails(gtw.Status.FILE, file.write, 0, b"1234")
        self.fails(gtw.Status.INVALID_ARGUMENT, file.read, 0, 1)
        cam.delete_file("LUT")
        self.fails(gtw.Status.INVALID_VALUE, cam.open_file, "Nix")
        forgotten = cam.open_file("LUT", gtw.FileMode.WRITE)
        cam.close()  # schließt die Datei vorher
        self.fails(gtw.Status.INVALID_ARGUMENT, forgotten.read, 0, 1)


if __name__ == "__main__":
    unittest.main(argv=sys.argv[:1])
