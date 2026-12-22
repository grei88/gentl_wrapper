"""Kameras auflisten, die erste öffnen und fünf Bilder aufnehmen. Braucht das Paket gtw und NumPy.

Aufruf: python gtw_python.py [Auswahl], zum Beispiel "GEV||" oder "||Seriennummer"
"""
import sys

import gtw


def main():
    selector = sys.argv[1] if len(sys.argv) > 1 else ""
    for c in gtw.cameras(selector):
        print(f"{c.vendor} {c.model} {c.serial} ({c.tl_type}, {c.producer})")
    with gtw.open(selector) as cam:
        print(f"Geöffnet: {cam.info.model}, {cam['Width']} x {cam['Height']}, {cam['PixelFormat']}")
        for _ in range(5):
            img = cam.grab()
            print(f"Bild {img.frame_id}: {img.width} x {img.height}, verloren: {img.lost_frames}, Mittelwert {img.array().mean():.1f}")


if __name__ == "__main__":
    try:
        main()
    except gtw.Error as e:
        sys.exit(f"Fehler: {e}")
