#!/usr/bin/env python3
"""Draw the placeholder logos that MicrosoftGame.config refers to (amber hazard stripes on dark steel)."""
import struct
import zlib
from pathlib import Path

out = Path(__file__).resolve().parents[1] / "assets"
out.mkdir(exist_ok=True)

DARK = (14, 14, 17)
AMBER = (242, 128, 5)
CREAM = (217, 199, 158)


def pixel(x, y, w, h):
    # Diagonal hazard stripes in a band across the middle, a thin cream frame around the edge.
    edge = max(1, min(w, h) // 32)
    if x < edge or y < edge or x >= w - edge or y >= h - edge:
        return CREAM
    if h * 0.38 < y < h * 0.62:
        return AMBER if ((x + y) // max(2, min(w, h) // 10)) % 2 == 0 else DARK
    return DARK


def write_png(name, w, h):
    rows = b"".join(b"\x00" + b"".join(bytes(pixel(x, y, w, h)) for x in range(w)) for y in range(h))

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b"")
    (out / name).write_bytes(png)


for name, w, h in [("StoreLogo.png", 100, 100), ("Square44x44Logo.png", 44, 44), ("Square150x150Logo.png", 150, 150),
                   ("Square480x480Logo.png", 480, 480), ("SplashScreen.png", 1920, 1080)]:
    write_png(name, w, h)
print("Logos written to", out)
