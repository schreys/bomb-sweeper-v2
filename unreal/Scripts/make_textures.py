#!/usr/bin/env python3
"""Paint the tileable surface textures (albedo and normal map) into unreal/Saved/Textures."""
import math
import random
import struct
import zlib
from pathlib import Path

SIZE = 256
OUT = Path(__file__).resolve().parents[1] / "Saved/Textures"


def write_png(path, pixels):
    raw = bytearray()
    for y in range(SIZE):
        raw.append(0)
        for r, g, b in pixels[y * SIZE:(y + 1) * SIZE]:
            raw += bytes((min(255, max(0, int(r))), min(255, max(0, int(g))), min(255, max(0, int(b)))))

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    header = struct.pack(">IIBBBBB", SIZE, SIZE, 8, 2, 0, 0, 0)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
                     + chunk(b"IDAT", zlib.compress(bytes(raw), 6)) + chunk(b"IEND", b""))


def noise(cells_x, cells_y, seed):
    """Tileable value noise in [0, 1]."""
    rng = random.Random(seed)
    grid = [[rng.random() for _ in range(cells_x)] for _ in range(cells_y)]
    out = []
    for y in range(SIZE):
        fy = y * cells_y / SIZE
        iy, ty = int(fy), fy % 1
        ty = ty * ty * (3 - 2 * ty)
        a, b = grid[iy], grid[(iy + 1) % cells_y]
        for x in range(SIZE):
            fx = x * cells_x / SIZE
            ix, tx = int(fx), fx % 1
            tx = tx * tx * (3 - 2 * tx)
            jx = (ix + 1) % cells_x
            top = a[ix] + (a[jx] - a[ix]) * tx
            bottom = b[ix] + (b[jx] - b[ix]) * tx
            out.append(top + (bottom - top) * ty)
    return out


def fbm(base, seed, octaves=4):
    total = [0.0] * (SIZE * SIZE)
    for o in range(octaves):
        layer = noise(base << o, base << o, seed + o)
        total = [t + v * 0.5 ** (o + 1) for t, v in zip(total, layer)]
    scale = 1 / (1 - 0.5 ** octaves)
    return [t * scale for t in total]


def save(name, albedo, height, strength):
    write_png(OUT / f"T_{name}.png", albedo)
    normals = []
    for y in range(SIZE):
        for x in range(SIZE):
            dx = (height[y * SIZE + (x + 1) % SIZE] - height[y * SIZE + (x - 1) % SIZE]) * strength
            dy = (height[(y + 1) % SIZE * SIZE + x] - height[(y - 1) % SIZE * SIZE + x]) * strength
            n = 1 / math.sqrt(dx * dx + dy * dy + 1)
            normals.append(((-dx * n + 1) * 127.5, (-dy * n + 1) * 127.5, (n + 1) * 127.5))
    write_png(OUT / f"T_{name}_N.png", normals)


def shade(color, k):
    return (color[0] * k, color[1] * k, color[2] * k)


def mix(a, b, t):
    t = min(1, max(0, t))
    return tuple(p + (q - p) * t for p, q in zip(a, b))


def concrete():
    big, fine, pits = fbm(4, 1), noise(128, 128, 9), noise(64, 64, 17)
    albedo, height = [], []
    for b, f, p in zip(big, fine, pits):
        pit = max(0, p - 0.78) * 4
        albedo.append(shade((196, 184, 166), 0.62 + 0.6 * b + 0.18 * (f - 0.5) - 0.3 * pit))
        height.append(b * 0.6 + f * 0.25 - pit)
    save("Concrete", albedo, height, 2.0)


def plate():
    """One riveted steel floor plate; the UVs repeat it once per plate."""
    big, fine, grime = fbm(4, 31), noise(128, 128, 33), fbm(3, 37)
    albedo, height = [], []
    for y in range(SIZE):
        for x in range(SIZE):
            i = y * SIZE + x
            edge = min(x, y, SIZE - 1 - x, SIZE - 1 - y)
            rivet = min(math.hypot(x - rx, y - ry) for rx in (22, SIZE - 23) for ry in (22, SIZE - 23))
            k = 0.7 + 0.5 * big[i] + 0.14 * (fine[i] - 0.5)
            h = fine[i] * 0.12 + big[i] * 0.2 + min(edge, 8) / 8 * 1.5
            if edge < 4:
                k *= 0.35
            elif edge < 9:
                k *= 1.18
            if rivet < 7:
                k *= 1.35 - rivet / 14
                h += (7 - rivet) / 7
            color = mix((112, 106, 100), (96, 70, 48), (grime[i] - 0.52) * 3)
            albedo.append(shade(color, k))
            height.append(h)
    save("Plate", albedo, height, 1.6)


def metal():
    """Near white painted steel with scratches; tinted by the material colour."""
    streak, big, chips = noise(8, 128, 41), fbm(4, 43), fbm(16, 47, 3)
    albedo, height = [], []
    for s, b, c in zip(streak, big, chips):
        chip = max(0, c - 0.68) * 6
        k = 0.82 + 0.3 * b + 0.14 * (s - 0.5)
        albedo.append(mix(shade((235, 235, 235), k), (90, 82, 76), chip))
        height.append(b * 0.4 + s * 0.1 - chip * 0.4)
    save("Metal", albedo, height, 1.5)


def rust():
    big, spots, fine = fbm(3, 51), fbm(12, 53, 3), noise(128, 128, 57)
    albedo, height = [], []
    for b, s, f in zip(big, spots, fine):
        color = mix((74, 66, 62), (150, 82, 38), (b - 0.42) * 4)
        color = mix(color, (48, 30, 22), (s - 0.6) * 5)
        albedo.append(shade(color, 0.85 + 0.3 * f))
        height.append(s * 0.5 + f * 0.2)
    save("Rust", albedo, height, 2.0)


def rock():
    big, ridge, fine = fbm(3, 61), fbm(6, 63), noise(128, 128, 67)
    albedo, height = [], []
    for b, r, f in zip(big, ridge, fine):
        crack = 1 - min(1, abs(r - 0.5) * 9)
        albedo.append(shade((104, 88, 76), 0.45 + 0.9 * b + 0.25 * (f - 0.5) - 0.35 * crack))
        height.append(b * 2 + f * 0.3 - crack)
    save("Rock", albedo, height, 3.0)


def hazard():
    wear, fine = fbm(6, 71), noise(128, 128, 73)
    albedo, height = [], []
    for y in range(SIZE):
        for x in range(SIZE):
            i = y * SIZE + x
            yellow = (x + y) % (SIZE // 2) < SIZE // 4
            color = (232, 165, 22) if yellow else (34, 30, 28)
            albedo.append(mix(shade(color, 0.85 + 0.3 * fine[i]), (90, 80, 70), (wear[i] - 0.6) * 4))
            height.append(wear[i] * 0.2)
    save("Hazard", albedo, height, 1.0)


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    for paint in (concrete, plate, metal, rust, rock, hazard):
        paint()
    print(f"Textures written to {OUT}")
