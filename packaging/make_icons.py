#!/usr/bin/env python3
"""Generates the application icon in every format the packages need.

    python3 packaging/make_icons.py

Pure Python (no third-party modules) for the drawing; on macOS it also uses
the built-in `sips` and `iconutil` tools to produce the .icns file, and Xcode 26
or newer (`actool`) to compile the icon with a dark appearance.

Outputs (committed to the repository, so builds never need to run this):
    packaging/icons/icon-1024.png         master image
    packaging/icons/icon-{16..512}.png    Linux hicolor sizes / window icon
    packaging/macos/AppIcon.icns          macOS bundle icon without appearances (fallback)
    packaging/macos/AppIcon.icon          the same as layers with light, dark and tinted
                                          colors; opens in Apple's Icon Composer
    packaging/macos/Assets.car            AppIcon.icon compiled; what the app bundle uses
    packaging/windows/app.ico             Windows executable icon
    assets/icons/icon-256.png             window icon loaded at run time
"""

import json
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

# The dark appearance (macOS 26 and newer), close to the app's dark theme.
DARK_BACKGROUND_TOP = (44, 46, 54)
DARK_BACKGROUND_BOTTOM = (22, 23, 27)
DARK_GRID = (62, 65, 75)
DARK_AXIS = (176, 179, 190)
DARK_HALO = (33, 34, 40)
DARK_RED = (232, 104, 99)
DARK_BLUE = (104, 163, 224)

# Half the width of each kind of line, and of the halo that sets a curve off.
GRID_HALF_WIDTH = 2.5
AXIS_HALF_WIDTH = 6.0
CURVE_HALF_WIDTH = 19.0
HALO_HALF_WIDTH = 26.0


def parabola(x):
    return 0.25 * x * x - 1.0


def parabola_slope(x):
    return 0.5 * x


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
        (parabola, parabola_slope, BLUE),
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
            color = blend(color, GRID, max(coverage(gx, GRID_HALF_WIDTH), coverage(gy, GRID_HALF_WIDTH)))
            # Axes
            color = blend(color, AXIS, max(coverage(abs(px - ORIGIN[0]), AXIS_HALF_WIDTH),
                                           coverage(abs(py - ORIGIN[1]), AXIS_HALF_WIDTH)))
            # Curves, each with a thin light halo so they read on the grid
            for f, df, curve_color in curves:
                d = curve_distance(px, py, f, df)
                if d < 40:
                    color = blend(color, BACKGROUND_TOP, coverage(d, HALO_HALF_WIDTH) * 0.9)
                    color = blend(color, curve_color, coverage(d, CURVE_HALF_WIDTH))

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


# --- AppIcon.icon: the same drawing as layers for macOS 26 and newer ----------
#
# The system cuts out the card and adds its shadow, so the layers cover the
# whole canvas: the card of the drawing above, enlarged to 1024 × 1024.

CARD_SCALE = SIZE / (SIZE - 2 * CARD_INSET)


def to_card(x, y):
    return (x - CARD_INSET) * CARD_SCALE, (y - CARD_INSET) * CARD_SCALE


def svg(path):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{SIZE}" height="{SIZE}" '
            f'viewBox="0 0 {SIZE} {SIZE}"><path d="{path}" fill="#000000"/></svg>\n')


def bar(x0, y0, x1, y1):
    return f"M{x0:.2f} {y0:.2f}H{x1:.2f}V{y1:.2f}H{x0:.2f}Z"


def lines_path(xs, ys, half_width):
    """Vertical lines at xs and horizontal ones at ys (drawing coordinates)."""
    half = half_width * CARD_SCALE
    path = [bar(to_card(x, 0)[0] - half, 0, to_card(x, 0)[0] + half, SIZE) for x in xs]
    path += [bar(0, to_card(0, y)[1] - half, SIZE, to_card(0, y)[1] + half) for y in ys]
    return "".join(path)


def curve_path(f, df, half_width):
    """The outline of the graph of f, as wide as the stroke, past both edges."""
    above, below = [], []
    steps = 160
    first, last = CARD_INSET - 40.0, SIZE - CARD_INSET + 40.0
    for i in range(steps + 1):
        px = first + (last - first) * i / steps
        wx = (px - ORIGIN[0]) / UNIT
        py = ORIGIN[1] - f(wx) * UNIT
        length = math.hypot(1.0, df(wx))
        nx, ny = df(wx) / length * half_width, 1.0 / length * half_width
        above.append(to_card(px - nx, py - ny))
        below.append(to_card(px + nx, py + ny))
    return "M" + "L".join(f"{x:.2f} {y:.2f}" for x, y in above + below[::-1]) + "Z"


def grid_lines(origin):
    """Positions of the grid lines on the card, without the axis."""
    reach = range(-SIZE, SIZE)
    return [origin + n * GRID_STEP for n in reach
            if n != 0 and CARD_INSET < origin + n * GRID_STEP < SIZE - CARD_INSET]


def icon_color(rgb, alpha=1.0):
    return "srgb:" + ",".join(f"{c / 255:.5f}" for c in rgb) + f",{alpha:.5f}"


def by_appearance(light, dark, tinted=None):
    values = [{"value": light}, {"appearance": "dark", "value": dark}]
    if tinted is not None:
        values.append({"appearance": "tinted", "value": tinted})
    return values


def icon_layer(name, light, dark, tinted):
    """A one-color layer; tinted is the gray the system tints."""
    return {
        "name": name,
        "image-name": f"{name}.svg",
        "glass": False,
        "fill-specializations": by_appearance(*({"solid": icon_color(c)} for c in (light, dark, tinted))),
    }


def icon_group(name, layers):
    return {
        "name": name,
        "layers": layers,
        "shadow": {"kind": "none", "opacity": 0.5},
        "specular": False,
        "translucency": {"enabled": False, "value": 0.5},
    }


def write_layered_icon(path):
    shutil.rmtree(path, ignore_errors=True)
    assets = os.path.join(path, "Assets")
    os.makedirs(assets)

    images = {
        "sine": curve_path(math.sin, math.cos, CURVE_HALF_WIDTH),
        "sine-halo": curve_path(math.sin, math.cos, HALO_HALF_WIDTH),
        "parabola": curve_path(parabola, parabola_slope, CURVE_HALF_WIDTH),
        "parabola-halo": curve_path(parabola, parabola_slope, HALO_HALF_WIDTH),
        "axes": lines_path([ORIGIN[0]], [ORIGIN[1]], AXIS_HALF_WIDTH),
        "grid": lines_path(grid_lines(ORIGIN[0]), grid_lines(ORIGIN[1]), GRID_HALF_WIDTH),
    }
    for name, outline in images.items():
        with open(os.path.join(assets, f"{name}.svg"), "w") as f:
            f.write(svg(outline))

    def gray(level):
        return (level, level, level)

    # Front to back.
    document = {
        "fill-specializations": by_appearance(
            {"linear-gradient": [icon_color(BACKGROUND_TOP), icon_color(BACKGROUND_BOTTOM)]},
            {"linear-gradient": [icon_color(DARK_BACKGROUND_TOP), icon_color(DARK_BACKGROUND_BOTTOM)]}),
        "groups": [
            icon_group("Sine", [icon_layer("sine", RED, DARK_RED, gray(255)),
                                icon_layer("sine-halo", BACKGROUND_TOP, DARK_HALO, gray(30))]),
            icon_group("Parabola", [icon_layer("parabola", BLUE, DARK_BLUE, gray(170)),
                                    icon_layer("parabola-halo", BACKGROUND_TOP, DARK_HALO, gray(30))]),
            icon_group("Plane", [icon_layer("axes", AXIS, DARK_AXIS, gray(120)),
                                 icon_layer("grid", GRID, DARK_GRID, gray(60))]),
        ],
        "supported-platforms": {"squares": ["macOS"]},
    }
    with open(os.path.join(path, "icon.json"), "w") as f:
        json.dump(document, f, indent=2)
        f.write("\n")


def compile_layered_icon(path, target):
    """Compiles an .icon document into the asset catalog an app bundle holds."""
    with tempfile.TemporaryDirectory() as tmp:
        result = subprocess.run(
            ["xcrun", "actool", path, "--compile", tmp, "--app-icon", "AppIcon", "--platform", "macosx",
             "--minimum-deployment-target", "13.3", "--output-partial-info-plist", os.path.join(tmp, "Info.plist"),
             "--errors", "--warnings"], capture_output=True, text=True)
        catalog = os.path.join(tmp, "Assets.car")
        if result.returncode != 0 or not os.path.exists(catalog):
            sys.exit(f"actool could not compile {path} (Xcode 26 or newer is needed):\n{result.stdout}{result.stderr}")
        shutil.copy(catalog, target)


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

    print("Building AppIcon.icon and Assets.car")
    layered = os.path.join(ROOT, "packaging", "macos", "AppIcon.icon")
    write_layered_icon(layered)
    compile_layered_icon(layered, os.path.join(ROOT, "packaging", "macos", "Assets.car"))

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
