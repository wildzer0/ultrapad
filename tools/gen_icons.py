#!/usr/bin/env python3
"""Draws the custom profile icons and writes them for BOTH the firmware and the web app.

Why: LVGL's built-in symbol font has no bug, star or terminal glyph. The icons are simple
shapes, rasterised here to 48x48 8-bit alpha masks (supersampled, so edges are smooth):
  - firmware/src/ui/icon_bitmaps.cpp / .h   A8 arrays, recoloured by LVGL with the profile colour
  - webapp/src/model/iconBitmaps.ts         the same masks as PNG data URIs (preview in the browser)

To change an icon: edit the SHAPES table below and run  python3 tools/gen_icons.py
(add --ascii to print the result in the terminal). No dependencies beyond the standard library.
"""
import base64
import math
import struct
import sys
import zlib
from pathlib import Path

SIZE = 48         # pixels per side
SUPERSAMPLE = 6   # samples per pixel side (6 x 6 = 36 samples)

# ---- Shapes ------------------------------------------------------------------------------------
# Each icon = list of (operation, shape). Operations: "+" adds to the picture, "-" carves it out.
# Shapes (coordinates in pixels, origin top-left):
#   ("poly", [(x, y), ...])                      filled polygon
#   ("line", (x1, y1), (x2, y2), width)          segment with round ends
#   ("ellipse", cx, cy, rx, ry)                  filled ellipse
#   ("rrect", x1, y1, x2, y2, radius)            filled rounded rectangle


def star_points(cx, cy, outer, inner, points=5):
    pts = []
    for index in range(points * 2):
        radius = outer if index % 2 == 0 else inner
        angle = -math.pi / 2 + index * math.pi / points
        pts.append((cx + radius * math.cos(angle), cy + radius * math.sin(angle)))
    return pts


def mirrored(shape):
    """Mirror a "line" shape around the vertical axis of the canvas."""
    _, (x1, y1), (x2, y2), width = shape
    return ("line", (SIZE - x1, y1), (SIZE - x2, y2), width)


BUG_LEGS = [
    ("line", (16, 22), (6, 17), 2.6),
    ("line", (15, 28), (4, 28), 2.6),
    ("line", (16, 34), (6, 40), 2.6),
]
SHAPES = {
    "star": [("+", ("poly", star_points(24, 25.5, 21.5, 8.6)))],
    "terminal": [
        ("+", ("rrect", 3, 8, 45, 40, 5.5)),
        ("-", ("rrect", 6.2, 11.2, 41.8, 36.8, 3.0)),
        ("+", ("line", (13, 17), (22, 24), 3.6)),
        ("+", ("line", (22, 24), (13, 31), 3.6)),
        ("+", ("line", (26, 31.5), (35, 31.5), 3.6)),
    ],
    "bug": [
        ("+", ("ellipse", 24, 29, 9.5, 12.5)),
        ("+", ("ellipse", 24, 14, 5.5, 5.0)),
        ("+", ("line", (21, 11), (16, 4), 2.4)),
        ("+", ("line", (27, 11), (32, 4), 2.4)),
    ] + [("+", leg) for leg in BUG_LEGS] + [("+", mirrored(leg)) for leg in BUG_LEGS] + [
        ("-", ("line", (24, 19.5), (24, 41), 1.4)),
    ],
}

# ---- Rasteriser --------------------------------------------------------------------------------


def inside_polygon(x, y, pts):
    result = False
    j = len(pts) - 1
    for i in range(len(pts)):
        xi, yi = pts[i]
        xj, yj = pts[j]
        if (yi > y) != (yj > y) and x < (xj - xi) * (y - yi) / (yj - yi) + xi:
            result = not result
        j = i
    return result


def distance_to_segment(x, y, p1, p2):
    (x1, y1), (x2, y2) = p1, p2
    dx, dy = x2 - x1, y2 - y1
    length_sq = dx * dx + dy * dy
    t = 0.0 if length_sq == 0 else max(0.0, min(1.0, ((x - x1) * dx + (y - y1) * dy) / length_sq))
    return math.hypot(x - (x1 + t * dx), y - (y1 + t * dy))


def inside_rrect(x, y, x1, y1, x2, y2, radius):
    if not (x1 <= x <= x2 and y1 <= y <= y2):
        return False
    corner_x = min(max(x, x1 + radius), x2 - radius)
    corner_y = min(max(y, y1 + radius), y2 - radius)
    return math.hypot(x - corner_x, y - corner_y) <= radius


def covers(shape, x, y):
    kind = shape[0]
    if kind == "poly":
        return inside_polygon(x, y, shape[1])
    if kind == "line":
        return distance_to_segment(x, y, shape[1], shape[2]) <= shape[3] / 2
    if kind == "ellipse":
        _, cx, cy, rx, ry = shape
        return ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1
    if kind == "rrect":
        return inside_rrect(x, y, *shape[1:])
    raise ValueError(kind)


def rasterise(operations):
    """Returns SIZE*SIZE alpha values (0..255), row by row."""
    out = bytearray()
    for row in range(SIZE):
        for col in range(SIZE):
            hits = 0
            for sy in range(SUPERSAMPLE):
                for sx in range(SUPERSAMPLE):
                    x = col + (sx + 0.5) / SUPERSAMPLE
                    y = row + (sy + 0.5) / SUPERSAMPLE
                    painted = False
                    for op, shape in operations:
                        if covers(shape, x, y):
                            painted = op == "+"
                    hits += painted
            out.append(round(255 * hits / (SUPERSAMPLE * SUPERSAMPLE)))
    return bytes(out)


# ---- Writers -----------------------------------------------------------------------------------


def png_white_with_alpha(alpha):
    """A SIZE x SIZE PNG: white pixels whose alpha is the mask (usable as a CSS / SVG mask)."""
    raw = b"".join(b"\x00" + b"".join(bytes((255, 255, 255, alpha[row * SIZE + col])) for col in range(SIZE))
                   for row in range(SIZE))

    def chunk(tag, data):
        body = tag + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", SIZE, SIZE, 8, 6, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def camel(name):
    return "".join(part.capitalize() for part in name.split("-"))


def write_firmware(masks, root):
    header = root / "firmware/src/ui/icon_bitmaps.h"
    source = root / "firmware/src/ui/icon_bitmaps.cpp"
    header.write_text(
        "/**\n * @file icon_bitmaps.h\n * @brief GENERATED by tools/gen_icons.py (do not edit): 8-bit alpha masks of the custom icons.\n */\n"
        "#pragma once\n\n#include <cstdint>\n\nconstexpr int kIconBitmapSize = %d;  ///< width = height, pixels\n\n%s\n"
        % (SIZE, "\n".join("extern const uint8_t kBitmap%s[kIconBitmapSize * kIconBitmapSize];" % camel(n) for n in masks)))
    lines = ["/**\n * @file icon_bitmaps.cpp\n * @brief GENERATED by tools/gen_icons.py (do not edit). See icon_bitmaps.h.\n */",
             '#include "ui/icon_bitmaps.h"', ""]
    for name, alpha in masks.items():
        lines.append("// clang-format off")
        lines.append("const uint8_t kBitmap%s[kIconBitmapSize * kIconBitmapSize] = {" % camel(name))
        for row in range(SIZE):
            lines.append("    " + ", ".join("%3d" % v for v in alpha[row * SIZE:(row + 1) * SIZE]) + ",")
        lines += ["};", "// clang-format on", ""]
    source.write_text("\n".join(lines))


def write_webapp(masks, root):
    path = root / "webapp/src/model/iconBitmaps.ts"
    entries = []
    for name, alpha in masks.items():
        uri = "data:image/png;base64," + base64.b64encode(png_white_with_alpha(alpha)).decode()
        entries.append("  '%s': '%s'," % (name, uri))
    path.write_text(
        "/**\n * GENERATED by tools/gen_icons.py (do not edit): the custom profile icons as white PNGs whose alpha is the\n"
        " * shape. They are used as masks, so the preview can take the profile colour like the pad does.\n */\n"
        "export const ICON_BITMAPS: Record<string, string> = {\n" + "\n".join(entries) + "\n};\n\n"
        "export const ICON_BITMAP_SIZE = %d;\n" % SIZE)


def main():
    root = Path(__file__).resolve().parent.parent
    masks = {name: rasterise(ops) for name, ops in SHAPES.items()}
    if "--ascii" in sys.argv:
        for name, alpha in masks.items():
            print(name)
            for row in range(SIZE):
                print("".join(" .:+#"[min(4, alpha[row * SIZE + col] * 5 // 256)] * 2 for col in range(SIZE)))
    write_firmware(masks, root)
    write_webapp(masks, root)
    print("written:", ", ".join(masks))


if __name__ == "__main__":
    main()
