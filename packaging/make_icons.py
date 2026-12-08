#!/usr/bin/env python3
"""Generates the application icon in every format the packages need.

    python3 packaging/make_icons.py

Pure Python (no third-party modules) for the drawing; on macOS it also uses
the built-in `sips` and `iconutil` tools to produce the .icns file.

Outputs (committed to the repository, so builds never need to run this):
    packaging/icons/icon-1024.png         master image
    packaging/icons/icon-{16..512}.png    Linux hicolor sizes / window icon
    packaging/macos/AppIcon.icns          macOS bundle icon
    packaging/windows/app.ico             Windows executable icon
    assets/icons/icon-256.png             window icon loaded at run time
"""

import math
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SIZE = 1024

# --- Geometry (in a 1024 × 1024 canvas, following the macOS icon grid) -------

CARD_INSET = 100          # transparent margin around the card
CARD_RADIUS = 185         # corner radius of the card
ORIGIN = (452.0, 560.0)   # where the axes cross
UNIT = 118.0              # pixels per world unit
GRID_STEP = UNIT / 2

BACKGROUND_TOP = (255, 255, 255)
BACKGROUND_BOTTOM = (236, 238, 245)
GRID = (222, 225, 234)
AXIS = (70, 72, 84)
RED = (214, 69, 65)
BLUE = (45, 112, 179)


def clamp01(v):
    return 0.0 if v < 0.0 else 1.0 if v > 1.0 else v


def coverage(distance, half_width):
    """Anti-aliased coverage of a stroke at a given distance from its centre."""
    return clamp01(half_width - distance + 0.5)


def rounded_box_distance(x, y):
    """Signed distance to the card: negative inside."""
    cx = cy = SIZE / 2
    half = SIZE / 2 - CARD_INSET
    qx = abs(x - cx) - (half - CARD_RADIUS)
    qy = abs(y - cy) - (half - CARD_RADIUS)
    outside = math.hypot(max(qx, 0.0), max(qy, 0.0))
    inside = min(max(qx, qy), 0.0)
    return outside + inside - CARD_RADIUS


def curve_distance(px, py, f, df):
    """Approximate distance from a pixel to the graph of f (world units in, pixels out)."""
    wx = (px - ORIGIN[0]) / UNIT
    sy = ORIGIN[1] - f(wx) * UNIT
    slope = df(wx)
    return abs(py - sy) / math.sqrt(1.0 + slope * slope)


def blend(base, color, alpha):
    return tuple(b + (c - b) * alpha for b, c in zip(base, color))


def render():
    curves = [
        (lambda x: 0.25 * x * x - 1.0, lambda x: 0.5 * x, BLUE),
        (math.sin, math.cos, RED),
    ]
    rows = []
    for y in range(SIZE):
        row = bytearray()
        t = clamp01((y - CARD_INSET) / (SIZE - 2 * CARD_INSET))
        background = blend(BACKGROUND_TOP, BACKGROUND_BOTTOM, t)
        for x in range(SIZE):
            px, py = x + 0.5, y + 0.5
            card = clamp01(0.5 - rounded_box_distance(px, py))
            if card <= 0.0:
                row += b"\x00\x00\x00\x00"
                continue

            color = background
            # Grid
            gx = abs(((px - ORIGIN[0]) / GRID_STEP + 0.5) % 1.0 - 0.5) * GRID_STEP
            gy = abs(((py - ORIGIN[1]) / GRID_STEP + 0.5) % 1.0 - 0.5) * GRID_STEP
            color = blend(color, GRID, max(coverage(gx, 2.5), coverage(gy, 2.5)))
            # Axes
            color = blend(color, AXIS, max(coverage(abs(px - ORIGIN[0]), 6.0),
                                           coverage(abs(py - ORIGIN[1]), 6.0)))
            # Curves, each with a thin light halo so they read on the grid
            for f, df, curve_color in curves:
                d = curve_distance(px, py, f, df)
                if d < 40:
                    color = blend(color, BACKGROUND_TOP, coverage(d, 26.0) * 0.9)
                    color = blend(color, curve_color, coverage(d, 19.0))

            row += bytes((round(color[0]), round(color[1]), round(color[2]), round(card * 255)))
        rows.append(bytes(row))
        if y % 128 == 0:
            print(f"  rendering… {100 * y // SIZE}%", flush=True)
    return rows


def write_png(path, rows, width, height):
    raw = b"".join(b"\x00" + row for row in rows)

    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n")
        out.write(chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)))
        out.write(chunk(b"IDAT", zlib.compress(raw, 9)))
        out.write(chunk(b"IEND", b""))


def resize(source, size, target):
    subprocess.run(["sips", "-z", str(size), str(size), source, "--out", target],
                   check=True, stdout=subprocess.DEVNULL)


def write_ico(path, png_paths):
    """An .ico file whose entries are PNG images (supported since Windows Vista)."""
    images = []
    for size, png in png_paths:
        with open(png, "rb") as f:
            images.append((size, f.read()))
    header = struct.pack("<HHH", 0, 1, len(images))
    offset = 6 + 16 * len(images)
    entries, data = b"", b""
    for size, blob in images:
        dim = 0 if size >= 256 else size
        entries += struct.pack("<BBBBHHII", dim, dim, 0, 0, 1, 32, len(blob), offset + len(data))
        data += blob
    with open(path, "wb") as f:
        f.write(header + entries + data)


def main():
    if not (shutil.which("sips") and shutil.which("iconutil")):
        sys.exit("This script needs macOS (sips and iconutil) to produce all formats.")

    icons = os.path.join(ROOT, "packaging", "icons")
    os.makedirs(icons, exist_ok=True)
    master = os.path.join(icons, "icon-1024.png")

    print("Drawing the 1024×1024 master icon")
    write_png(master, render(), SIZE, SIZE)

    print("Resizing")
    for size in (16, 32, 48, 64, 128, 256, 512):
        resize(master, size, os.path.join(icons, f"icon-{size}.png"))

    print("Building AppIcon.icns")
    with tempfile.TemporaryDirectory() as tmp:
        iconset = os.path.join(tmp, "AppIcon.iconset")
        os.makedirs(iconset)
        for size in (16, 32, 128, 256, 512):
            resize(master, size, os.path.join(iconset, f"icon_{size}x{size}.png"))
            resize(master, size * 2, os.path.join(iconset, f"icon_{size}x{size}@2x.png"))
        os.makedirs(os.path.join(ROOT, "packaging", "macos"), exist_ok=True)
        subprocess.run(["iconutil", "-c", "icns", iconset, "-o",
                        os.path.join(ROOT, "packaging", "macos", "AppIcon.icns")], check=True)

    print("Building app.ico")
    os.makedirs(os.path.join(ROOT, "packaging", "windows"), exist_ok=True)
    write_ico(os.path.join(ROOT, "packaging", "windows", "app.ico"),
              [(s, os.path.join(icons, f"icon-{s}.png")) for s in (16, 32, 48, 64, 128, 256)])

    print("Copying the window icon into assets")
    os.makedirs(os.path.join(ROOT, "assets", "icons"), exist_ok=True)
    shutil.copy(os.path.join(icons, "icon-256.png"), os.path.join(ROOT, "assets", "icons", "icon-256.png"))
    print("Done")


if __name__ == "__main__":
    main()
