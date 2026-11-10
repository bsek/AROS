#!/usr/bin/env python3
"""Generate the AROSModern decorator theme using only Python's standard library."""

from __future__ import annotations

import binascii
import math
import shutil
import struct
import zlib
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "images" / "Themes" / "AROSDefault"
TARGET = ROOT / "images" / "Themes" / "AROSModern"

INK = (25, 42, 61, 255)
MUTED = (91, 108, 126, 255)
BLUE = (54, 111, 169, 255)
BLUE_LIGHT = (111, 166, 220, 255)
FOCUS_BLUE = (49, 99, 145, 255)
ACTIVE_TITLE_TOP = (214, 228, 241, 255)
ACTIVE_TITLE_BOTTOM = (160, 188, 208, 255)
INACTIVE_TITLE_TOP = (220, 224, 229, 255)
INACTIVE_TITLE_BOTTOM = (181, 190, 199, 255)
SURFACE = (245, 247, 250, 255)
SURFACE_LOW = (224, 230, 237, 255)
OUTLINE = (93, 111, 130, 255)
ACCENT_BUTTON_BORDER = (61, 82, 103, 255)
TRANSPARENT = (0, 0, 0, 0)
UI_FONT = "Work Sans Medium.font"
UI_FONT_SIZE = 13
FIXED_FONT = "Vera Mono.font"
FIXED_FONT_SIZE = 14

# The first four entries are the Intuition UI palette.  The remaining four
# retain useful semantic colours for applications that address the classic
# eight-colour palette directly.
PALETTE = (
    SURFACE_LOW[:3],          # 0: UI background/block
    INK[:3],                  # 1: text, detail and shadow
    SURFACE[:3],              # 2: shine and highlighted text
    BLUE_LIGHT[:3],           # 3: selected/fill
    (206, 84, 82),            # 4: red
    (65, 154, 100),           # 5: green
    FOCUS_BLUE[:3],            # 6: dark blue focus/highlight text
    (222, 156, 55),           # 7: amber
)

# DETAIL, BLOCK, TEXT, SHINE, SHADOW, FILL, FILLTEXT, BACKGROUND,
# HIGHLIGHTTEXT, BARDETAIL, BARBLOCK and BARTRIM.
DRAWINFO_PENS = (1, 0, 1, 2, 1, 3, 1, 0, 6, 1, 2, 1)
# Four-colour screens cannot address the extra focus-blue colour. Use ink
# there rather than nearly white highlight text on the light UI background.
DRAWINFO_PENS_4 = (1, 0, 1, 2, 1, 3, 1, 0, 1, 1, 2, 1)


def chunk(kind: bytes, data: bytes) -> bytes:
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", binascii.crc32(kind + data) & 0xFFFFFFFF)


def write_png(path: Path, width: int, height: int, pixels: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    rows = b"".join(b"\0" + pixels[y * width * 4:(y + 1) * width * 4] for y in range(height))
    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def make_palette_prefs() -> None:
    """Write an endian-independent AROS Palette preferences file."""
    unused_pens = (0xFFFF,) * (32 - len(DRAWINFO_PENS))
    pens = DRAWINFO_PENS + unused_pens

    colors = bytearray()
    for index, (red, green, blue) in enumerate(PALETTE):
        colors.extend(struct.pack(">4H", index, red * 257, green * 257, blue * 257))
    colors.extend(struct.pack(">4H", 0xFFFF, 0, 0, 0))
    colors.extend(bytes((32 - len(PALETTE) - 1) * 8))

    palette_data = (
        struct.pack(">4I", 0, 0, 0, 0)
        + struct.pack(">32H", *(DRAWINFO_PENS_4 + unused_pens))
        + struct.pack(">32H", *pens)
        + colors
    )
    if len(palette_data) != 400:
        raise AssertionError("PalettePrefs must be exactly 400 bytes")

    def iff_chunk(kind: bytes, data: bytes) -> bytes:
        return kind + struct.pack(">I", len(data)) + data + (b"\0" if len(data) & 1 else b"")

    pref_header = bytes((0, 0, 0, 0, 0, 0))
    body = b"PREF" + iff_chunk(b"PRHD", pref_header) + iff_chunk(b"PALT", palette_data)
    path = TARGET / "Env-Archive/SYS/palette.prefs"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(b"FORM" + struct.pack(">I", len(body)) + body)


def make_font_prefs() -> None:
    """Write Work Sans based Workbench and screen font preferences."""
    fonts = (
        (0, UI_FONT, UI_FONT_SIZE),
        # IPrefs rejects proportional system fonts. Vera Mono is installed
        # with its .font/.otag files and is a true fixed-pitch outline font.
        (1, FIXED_FONT, FIXED_FONT_SIZE),
        (2, UI_FONT, UI_FONT_SIZE),
    )

    def iff_chunk(kind: bytes, data: bytes) -> bytes:
        return kind + struct.pack(">I", len(data)) + data + (b"\0" if len(data) & 1 else b"")

    chunks = [iff_chunk(b"PRHD", bytes(6))]
    for font_type, name, size in fonts:
        encoded_name = name.encode("ascii")
        if len(encoded_name) >= 128:
            raise AssertionError("Font preference name is too long")
        font_data = (
            bytes(12)                         # reserved
            + struct.pack(">H", 0)           # reserved
            + struct.pack(">H", font_type)
            + bytes((1, 0, 0, 0))            # ink/background, JAM1, padding
            + bytes(4)                       # unused on-disk ta_Name pointer
            + struct.pack(">H", size)
            + bytes((0, 2))                  # FS_NORMAL, FPF_DISKFONT
            + encoded_name.ljust(128, b"\0")
        )
        if len(font_data) != 156:
            raise AssertionError("FontPrefs must be exactly 156 bytes")
        chunks.append(iff_chunk(b"FONT", font_data))

    body = b"PREF" + b"".join(chunks)
    path = TARGET / "Env-Archive/SYS/font.prefs"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(b"FORM" + struct.pack(">I", len(body)) + body)


class Canvas:
    def __init__(self, width: int, height: int, scale: int = 4, color=TRANSPARENT):
        self.width = width
        self.height = height
        self.scale = scale
        self.w = width * scale
        self.h = height * scale
        self.pixels = bytearray(color * (self.w * self.h))

    def _blend(self, x: int, y: int, color) -> None:
        if not (0 <= x < self.w and 0 <= y < self.h):
            return
        i = (y * self.w + x) * 4
        sr, sg, sb, sa = color
        if sa == 255:
            self.pixels[i:i + 4] = bytes(color)
            return
        if sa == 0:
            return
        dr, dg, db, da = self.pixels[i:i + 4]
        a = sa / 255.0
        oa = a + da / 255.0 * (1.0 - a)
        if oa <= 0:
            self.pixels[i:i + 4] = b"\0\0\0\0"
            return
        self.pixels[i] = round((sr * a + dr * da / 255.0 * (1.0 - a)) / oa)
        self.pixels[i + 1] = round((sg * a + dg * da / 255.0 * (1.0 - a)) / oa)
        self.pixels[i + 2] = round((sb * a + db * da / 255.0 * (1.0 - a)) / oa)
        self.pixels[i + 3] = round(oa * 255)

    def rect(self, x0, y0, x1, y1, color) -> None:
        xa, ya = max(0, round(x0 * self.scale)), max(0, round(y0 * self.scale))
        xb, yb = min(self.w, round(x1 * self.scale)), min(self.h, round(y1 * self.scale))
        if color[3] == 255:
            row = bytes(color) * max(0, xb - xa)
            for y in range(ya, yb):
                i = (y * self.w + xa) * 4
                self.pixels[i:i + len(row)] = row
        else:
            for y in range(ya, yb):
                for x in range(xa, xb):
                    self._blend(x, y, color)

    def gradient(self, x0, y0, x1, y1, top, bottom) -> None:
        ya, yb = round(y0 * self.scale), round(y1 * self.scale)
        for y in range(max(0, ya), min(self.h, yb)):
            t = (y - ya) / max(1, yb - ya - 1)
            color = tuple(round(top[i] * (1 - t) + bottom[i] * t) for i in range(4))
            self.rect(x0, y / self.scale, x1, (y + 1) / self.scale, color)

    def rounded_rect(self, x0, y0, x1, y1, radius, color, outline=None, stroke=1) -> None:
        s = self.scale
        xa, ya, xb, yb, rr = x0 * s, y0 * s, x1 * s, y1 * s, radius * s

        def inside(px, py, inset=0):
            ax, ay, bx, by, r = xa + inset, ya + inset, xb - inset, yb - inset, max(0, rr - inset)
            qx = min(max(px, ax + r), bx - r)
            qy = min(max(py, ay + r), by - r)
            return (px - qx) ** 2 + (py - qy) ** 2 <= r ** 2

        for y in range(max(0, math.floor(ya)), min(self.h, math.ceil(yb))):
            for x in range(max(0, math.floor(xa)), min(self.w, math.ceil(xb))):
                px, py = x + 0.5, y + 0.5
                if inside(px, py):
                    use = color
                    if outline and not inside(px, py, stroke * s):
                        use = outline
                    self._blend(x, y, use)

    def rounded_gradient_rect(self, x0, y0, x1, y1, radius, top, bottom, outline, stroke=1) -> None:
        """Draw a vertically graded rounded rectangle with a crisp outline."""
        s = self.scale
        xa, ya, xb, yb, rr = x0 * s, y0 * s, x1 * s, y1 * s, radius * s

        def inside(px, py, inset=0):
            ax, ay, bx, by, r = xa + inset, ya + inset, xb - inset, yb - inset, max(0, rr - inset)
            qx = min(max(px, ax + r), bx - r)
            qy = min(max(py, ay + r), by - r)
            return (px - qx) ** 2 + (py - qy) ** 2 <= r ** 2

        for y in range(max(0, math.floor(ya)), min(self.h, math.ceil(yb))):
            t = max(0.0, min(1.0, (y + 0.5 - ya) / max(1.0, yb - ya)))
            fill = tuple(round(top[i] * (1 - t) + bottom[i] * t) for i in range(4))
            for x in range(max(0, math.floor(xa)), min(self.w, math.ceil(xb))):
                px, py = x + 0.5, y + 0.5
                if inside(px, py):
                    self._blend(x, y, outline if not inside(px, py, stroke * s) else fill)

    def ellipse(self, x0, y0, x1, y1, color, outline=None, stroke=1) -> None:
        s = self.scale
        cx, cy = (x0 + x1) * s / 2, (y0 + y1) * s / 2
        rx, ry = (x1 - x0) * s / 2, (y1 - y0) * s / 2
        for y in range(max(0, math.floor(y0 * s)), min(self.h, math.ceil(y1 * s))):
            for x in range(max(0, math.floor(x0 * s)), min(self.w, math.ceil(x1 * s))):
                d = ((x + 0.5 - cx) / max(rx, 1)) ** 2 + ((y + 0.5 - cy) / max(ry, 1)) ** 2
                if d <= 1:
                    use = outline if outline and d >= (1 - stroke * s / max(rx, ry)) ** 2 else color
                    self._blend(x, y, use)

    def line(self, x0, y0, x1, y1, color, width=1.5) -> None:
        s = self.scale
        ax, ay, bx, by = x0 * s, y0 * s, x1 * s, y1 * s
        r = width * s / 2
        vx, vy = bx - ax, by - ay
        length2 = vx * vx + vy * vy
        for y in range(max(0, math.floor(min(ay, by) - r)), min(self.h, math.ceil(max(ay, by) + r))):
            for x in range(max(0, math.floor(min(ax, bx) - r)), min(self.w, math.ceil(max(ax, bx) + r))):
                px, py = x + 0.5, y + 0.5
                t = 0 if length2 == 0 else max(0, min(1, ((px - ax) * vx + (py - ay) * vy) / length2))
                if (px - (ax + t * vx)) ** 2 + (py - (ay + t * vy)) ** 2 <= r * r:
                    self._blend(x, y, color)

    def polygon(self, points, color) -> None:
        pts = [(x * self.scale, y * self.scale) for x, y in points]
        minx, maxx = math.floor(min(x for x, _ in pts)), math.ceil(max(x for x, _ in pts))
        miny, maxy = math.floor(min(y for _, y in pts)), math.ceil(max(y for _, y in pts))
        for y in range(max(0, miny), min(self.h, maxy)):
            for x in range(max(0, minx), min(self.w, maxx)):
                px, py, inside = x + 0.5, y + 0.5, False
                j = len(pts) - 1
                for i, (xi, yi) in enumerate(pts):
                    xj, yj = pts[j]
                    if (yi > py) != (yj > py) and px < (xj - xi) * (py - yi) / (yj - yi) + xi:
                        inside = not inside
                    j = i
                if inside:
                    self._blend(x, y, color)

    def save(self, path: Path) -> None:
        if self.scale == 1:
            write_png(path, self.width, self.height, bytes(self.pixels))
            return
        out = bytearray(self.width * self.height * 4)
        samples = self.scale * self.scale
        for y in range(self.height):
            for x in range(self.width):
                color_totals = [0, 0, 0]
                alpha_total = 0
                for yy in range(y * self.scale, (y + 1) * self.scale):
                    for xx in range(x * self.scale, (x + 1) * self.scale):
                        i = (yy * self.w + xx) * 4
                        alpha = self.pixels[i + 3]
                        alpha_total += alpha
                        for channel in range(3):
                            color_totals[channel] += self.pixels[i + channel] * alpha
                o = (y * self.width + x) * 4
                if alpha_total:
                    out[o:o + 3] = bytes(round(v / alpha_total) for v in color_totals)
                out[o + 3] = round(alpha_total / samples)
        write_png(path, self.width, self.height, bytes(out))


def symbol(c: Canvas, name: str, x: float, y: float, w: float, h: float, color, shift=0) -> None:
    x += shift
    y += shift
    cx, cy = x + w / 2, y + h / 2
    if name in ("close", "title_close"):
        # A slightly firmer stroke avoids isolated low-alpha end pixels after
        # supersampling, which otherwise show up as dots below the X.
        extent = 3.6 if name == "title_close" else 3.5
        stroke = 1.8 if name == "title_close" else 2.2
        c.line(cx - extent, cy - extent, cx + extent, cy + extent, color, stroke)
        c.line(cx + extent, cy - extent, cx - extent, cy + extent, color, stroke)
    elif name == "depth":
        c.rounded_rect(cx - 4.5, cy - 5, cx + 3.5, cy + 3, 1, TRANSPARENT, color, 1.3)
        c.rounded_rect(cx - 1.5, cy - 2, cx + 6.5, cy + 6, 1, TRANSPARENT, color, 1.3)
    elif name == "title_depth":
        # Two compact windows with only a slight overlap.  Larger rectangles
        # merge into one shape when rendered at the native gadget size.
        c.rounded_rect(cx - 4.5, cy - 4.5, cx + 0.5, cy + 0.5, 0.65, TRANSPARENT, color, 1.1)
        c.rounded_rect(cx - 0.5, cy - 0.5, cx + 4.5, cy + 4.5, 0.65, TRANSPARENT, color, 1.1)
    elif name == "zoom":
        c.rounded_rect(cx - 5, cy - 5, cx + 5, cy + 5, 1, TRANSPARENT, color, 1.4)
        c.line(cx - 1, cy + 4.5, cx + 4.5, cy - 1, color, 1.3)
    elif name == "maximize":
        c.rounded_rect(cx - 3, cy - 3, cx + 3, cy + 3, 0.35, TRANSPARENT, color, 1.2)
    elif name == "iconify":
        c.line(cx - 5, cy, cx + 5, cy, color, 1.8)
    elif name == "minimize":
        c.line(cx - 4, cy + 1.5, cx + 4, cy + 1.5, color, 1.6)
    elif name == "size":
        for d in (0, 3, 6):
            c.line(cx + 5 - d, cy + 5, cx + 5, cy + 5 - d, color, 1.1)
    elif name in ("up", "down", "left", "right"):
        pts = {"up": [(cx, cy - 4), (cx - 5, cy + 3), (cx + 5, cy + 3)],
               "down": [(cx, cy + 4), (cx - 5, cy - 3), (cx + 5, cy - 3)],
               "left": [(cx - 4, cy), (cx + 3, cy - 5), (cx + 3, cy + 5)],
               "right": [(cx + 4, cy), (cx - 3, cy - 5), (cx - 3, cy + 5)]}[name]
        c.polygon(pts, color)
    elif name == "cycle":
        c.line(cx - 5, cy - 2, cx + 4, cy - 2, color, 1.4)
        c.polygon([(cx + 5, cy - 2), (cx + 2, cy - 5), (cx + 2, cy + 1)], color)
        c.line(cx + 5, cy + 3, cx - 4, cy + 3, color, 1.4)
        c.polygon([(cx - 5, cy + 3), (cx - 2, cy), (cx - 2, cy + 6)], color)
    elif name == "radio":
        c.ellipse(cx - 5, cy - 5, cx + 5, cy + 5, TRANSPARENT, color, 1.4)
    elif name == "popup":
        c.polygon([(cx - 4, cy - 2), (cx + 4, cy - 2), (cx, cy + 3)], color)
    elif name == "check":
        c.line(cx - 5, cy, cx - 1, cy + 4, color, 2)
        c.line(cx - 1, cy + 4, cx + 6, cy - 5, color, 2)


def make_window_gadget(
    path: str,
    cell_w: int,
    cell_h: int,
    name: str,
    columns=4,
    dark_surface=False,
    integrated=False,
    title_button=False,
    accent_normal=False,
    square_title_button=False,
) -> None:
    c = Canvas(cell_w * columns, cell_h)
    for state in range(columns):
        x = state * cell_w
        if integrated:
            if state == 0:
                icon = INK
            elif state == 1:
                c.rect(x + 1, 1, x + cell_w - 1, cell_h - 1, (54, 111, 169, 225))
                icon = (255, 255, 255, 255)
            elif state == 2:
                icon = (91, 108, 126, 175)
            else:
                c.rect(x + 1, 1, x + cell_w - 1, cell_h - 1, (190, 202, 214, 235))
                icon = INK
            symbol(c, name, x, 0, cell_w, cell_h, icon, 1 if state in (1, 3) else 0)
            continue
        if title_button:
            if dark_surface:
                if state == 0:
                    top, bottom, border, icon = (
                        (108, 128, 148, 255),
                        (76, 97, 119, 255),
                        ACCENT_BUTTON_BORDER,
                        (245, 250, 255, 255),
                    )
                else:
                    top, bottom, border, icon = (
                        (87, 109, 131, 255),
                        (62, 82, 104, 255),
                        ACCENT_BUTTON_BORDER,
                        (255, 255, 255, 255),
                    )
            elif state == 0 and accent_normal:
                top, bottom, border, icon = (
                    (112, 153, 185, 255),
                    (79, 119, 151, 255),
                    ACCENT_BUTTON_BORDER,
                    (245, 250, 255, 255),
                )
            elif state == 1 and accent_normal:
                top, bottom, border, icon = (
                    (90, 132, 164, 255),
                    (61, 101, 134, 255),
                    ACCENT_BUTTON_BORDER,
                    (255, 255, 255, 255),
                )
            elif state == 0:
                top, bottom, border, icon = (
                    (246, 250, 253, 245),
                    (204, 216, 226, 245),
                    (88, 107, 125, 235),
                    (68, 86, 105, 255),
                )
            elif state == 1:
                top, bottom, border, icon = (
                    (76, 153, 218, 255),
                    (39, 111, 179, 255),
                    (31, 86, 140, 255),
                    (255, 255, 255, 255),
                )
            elif state == 2:
                top, bottom, border, icon = (
                    (241, 245, 248, 175),
                    (211, 219, 227, 175),
                    (122, 138, 153, 155),
                    (105, 119, 134, 180),
                )
            else:
                top, bottom, border, icon = (
                    (205, 216, 226, 235),
                    (173, 188, 202, 235),
                    (78, 98, 118, 235),
                    (39, 56, 74, 255),
                )
            inset_y = 4
            button_h = cell_h - inset_y * 2
            button_w = min(cell_w - 4, button_h if square_title_button else button_h + 4)
            left = x + (cell_w - button_w) / 2
            c.rounded_gradient_rect(
                left,
                inset_y,
                left + button_w,
                inset_y + button_h,
                0 if square_title_button else 2,
                top,
                bottom,
                border,
                1,
            )
            symbol(c, name, x, 0, cell_w, cell_h, icon, 1 if state in (1, 3) else 0)
            continue
        if state == 0 and dark_surface:
            bg, border, icon = (255, 255, 255, 20), (255, 255, 255, 80), (250, 252, 255, 255)
        elif state == 0:
            bg, border, icon = (255, 255, 255, 78), (100, 127, 151, 125), INK
        elif state == 1:
            bg, border, icon = (105, 166, 222, 235), (177, 215, 247, 255), (255, 255, 255, 255)
        elif state == 2:
            bg, border, icon = (255, 255, 255, 115), (107, 124, 142, 130), (91, 105, 120, 220)
        else:
            bg, border, icon = (163, 177, 192, 210), (95, 112, 130, 220), (45, 61, 78, 240)
        c.rounded_rect(x + 3, 3, x + cell_w - 3, cell_h - 3, 3, bg, border, 1)
        symbol(c, name, x, 0, cell_w, cell_h, icon, 1 if state in (1, 3) else 0)
    c.save(TARGET / path)


def make_choice_control(path: str, cell_size: int, kind: str, states=4) -> None:
    c = Canvas(cell_size * states, cell_size)
    # These controls are displayed at their native size. Keep the geometry on
    # the pixel grid so the outline stays crisp after supersampling.
    inset = 2 if cell_size >= 14 else 1
    radius = 1.75 if cell_size >= 17 else 1.25
    stroke = 1.0

    for state in range(states):
        x = state * cell_size
        selected = state % 2 == 1
        inactive = state >= 2

        fill = (244, 246, 248, 255) if inactive else (248, 250, 252, 255)
        outline = (145, 155, 165, 255) if inactive else (84, 101, 119, 255)
        accent = (139, 151, 163, 255) if inactive else BLUE

        if kind == "check" and selected:
            fill = (162, 173, 184, 255) if inactive else BLUE
            outline = (128, 139, 150, 255) if inactive else (39, 86, 132, 255)

        if kind == "radio":
            c.ellipse(
                x + inset,
                inset,
                x + cell_size - inset,
                cell_size - inset,
                fill,
                outline,
                stroke,
            )
            if selected:
                # A restrained centre dot reads as a selected radio button;
                # a larger dot merges visually with the outline at 17 px.
                dot = cell_size * 0.145
                center = cell_size / 2
                c.ellipse(x + center - dot, center - dot, x + center + dot, center + dot, accent)
        else:
            c.rounded_rect(
                x + inset,
                inset,
                x + cell_size - inset,
                cell_size - inset,
                radius,
                fill,
                outline,
                stroke,
            )
            if selected:
                mark = (250, 252, 255, 255)
                c.line(
                    x + cell_size * 0.28,
                    cell_size * 0.52,
                    x + cell_size * 0.43,
                    cell_size * 0.66,
                    mark,
                    max(1.6, cell_size * 0.105),
                )
                c.line(
                    x + cell_size * 0.43,
                    cell_size * 0.66,
                    x + cell_size * 0.74,
                    cell_size * 0.33,
                    mark,
                    max(1.6, cell_size * 0.105),
                )

    c.save(TARGET / path)


def make_zune_action_control(path: str, kind: str) -> None:
    if kind in ("arrow_up", "arrow_down", "arrow_left", "arrow_right"):
        # Match the decorator's arrow artwork pixel for pixel. Zune brushes
        # need the normal and selected cells of the four-state window strip.
        make_window_gadget(path, 17, 17, kind[len("arrow_"):], columns=2)
        return

    if kind == "cycle":
        cell_w, cell_h, framed = 15, 12, False
    else:
        cell_w, cell_h, framed = 17, 17, True

    c = Canvas(cell_w * 2, cell_h)
    for state in range(2):
        x = state * cell_w
        selected = state == 1
        shift = 0.5 if selected else 0

        if framed:
            fill = BLUE if selected else (248, 250, 252, 255)
            outline = (39, 86, 132, 255) if selected else (84, 101, 119, 255)
            icon = (250, 252, 255, 255) if selected else INK
            c.rounded_rect(x + 1.5, 1.5, x + cell_w - 1.5, cell_h - 1.5,
                           2, fill, outline, 1)
        else:
            icon = BLUE if selected else INK

        cx = x + cell_w / 2 + shift
        cy = cell_h / 2 + shift
        if kind == "cycle":
            c.line(cx - 5, cy - 2.5, cx + 3.5, cy - 2.5, icon, 1.25)
            c.polygon([(cx + 5, cy - 2.5), (cx + 2, cy - 5), (cx + 2, cy)], icon)
            c.line(cx + 5, cy + 2.5, cx - 3.5, cy + 2.5, icon, 1.25)
            c.polygon([(cx - 5, cy + 2.5), (cx - 2, cy), (cx - 2, cy + 5)], icon)
        elif kind == "popup":
            c.line(cx - 3.5, cy - 1.5, cx, cy + 2, icon, 1.6)
            c.line(cx, cy + 2, cx + 3.5, cy - 1.5, icon, 1.6)
        elif kind == "file":
            c.line(cx - 4, cy - 5, cx + 1, cy - 5, icon, 1.2)
            c.line(cx + 1, cy - 5, cx + 4, cy - 2, icon, 1.2)
            c.line(cx + 4, cy - 2, cx + 4, cy + 5, icon, 1.2)
            c.line(cx + 4, cy + 5, cx - 4, cy + 5, icon, 1.2)
            c.line(cx - 4, cy + 5, cx - 4, cy - 5, icon, 1.2)
            c.line(cx + 1, cy - 5, cx + 1, cy - 2, icon, 1.0)
            c.line(cx + 1, cy - 2, cx + 4, cy - 2, icon, 1.0)
        elif kind == "drawer":
            c.line(cx - 5, cy - 3.5, cx - 1, cy - 3.5, icon, 1.2)
            c.line(cx - 1, cy - 3.5, cx + 0.5, cy - 1.5, icon, 1.2)
            c.line(cx + 0.5, cy - 1.5, cx + 5, cy - 1.5, icon, 1.2)
            c.line(cx + 5, cy - 1.5, cx + 4, cy + 4.5, icon, 1.2)
            c.line(cx + 4, cy + 4.5, cx - 4, cy + 4.5, icon, 1.2)
            c.line(cx - 4, cy + 4.5, cx - 5, cy - 3.5, icon, 1.2)

    c.save(TARGET / path)


def zune_theme_settings() -> dict[int, str | int]:
    """Appearance-only Zune settings, independent of an inherited preset.

    IDs are MUICFG_* from muimaster/classes/configdata.h. MUI pens m0, m2,
    m5, m6 and m7 mean shine, background, text, fill and mark respectively;
    they are not direct screen palette indices.
    """
    def rgb(color):
        return ",".join(f"{v * 0x01010101:08x}" for v in color[:3])

    def gradient(top, bottom):
        return f"7:0,{rgb(top)}-{rgb(bottom)}"

    def font(name, size):
        return f"{name.removesuffix('.font')}/{size}"

    button = gradient((246, 250, 253), (204, 216, 226))
    selected = gradient((160, 193, 222), BLUE_LIGHT)
    return {
        0x01: 8, 0x02: 8, 0x03: 8, 0x04: 8,  # Window inner margins.
        0x05: 6, 0x06: 4,                     # Radio spacing.
        0x07: 8, 0x08: 6,                     # Group spacing.
        0x0B: 3,                              # Extra list-row leading.
        0x10: 0,                              # Plain group-title text.
        0x1E: font(UI_FONT, UI_FONT_SIZE),
        0x1F: "",                             # List inherits normal font.
        0x20: font(UI_FONT, 11),
        0x21: font(FIXED_FONT, FIXED_FONT_SIZE),
        0x22: font("Work Sans SemiBold.font", UI_FONT_SIZE),
        0x23: font(UI_FONT, 18),
        0x80: "", 0x88: "",                  # Button/knob inherit normal.
        # Gray, square borders; format: type, recessed, L/R/T/B padding.
        0x18: "900000",                       # Drag frame.
        0x2B: "904433", 0x2C: "902211",      # Text/image buttons.
        0x2D: "912222", 0x2E: "914433",      # Text/string fields.
        0x2F: "912222", 0x30: "912222",      # Read/input lists.
        0x31: "000000",                       # Themed prop paints its frame.
        0x32: "910000", 0x33: "904444",      # Gauge/group.
        0x34: "904433", 0x35: "912222",      # Popup/virtual group.
        # Configurable frame: square corners (radius 0), one-pixel border,
        # no inner spacing. Its layout insets match the selected thickness.
        0x36: "b1000001", 0x90: "904422",    # Slider/knob.
        0x37: "2:m2", 0x38: "2:m2",          # Window/requester background.
        0x39: button,
        0x3A: "2:m0", 0x3B: "2:m2",          # List/text background.
        0x3C: "5:THEMES:AROSModern/system/Config",
        0x3D: "2:m2", 0x3E: selected,         # Popup/pressed button.
        0x3F: "2:m6",                         # List cursor: light blue.
        0x40: f"2:r{rgb((190, 213, 234))}",    # Selected row without cursor.
        0x41: "2:m6",                         # Selected row with cursor.
        0x42: "4:AROSModern/ArrowUp.mim",
        0x43: "4:AROSModern/ArrowDown.mim",
        0x44: "4:AROSModern/ArrowLeft.mim",
        0x45: "4:AROSModern/ArrowRight.mim",
        0x46: "4:AROSModern/Checkmark.mim",
        0x47: "4:AROSModern/Radio.mim",
        0x48: "4:AROSModern/Cycle.mim",
        0x49: "4:AROSModern/PopUp.mim",
        0x4A: "4:AROSModern/PopFile.mim",
        0x4B: "4:AROSModern/PopDrawer.mim",
        0x4C: "2:m6",                         # Fallback prop knob.
        0x54: "2:m2", 0x5A: "2:m2",          # Register/framed group.
        0x5B: "2:m2", 0x5C: button,           # Slider background/knob.
        0x83: 2,                              # Custom shared scrollbar.
        0x84: "2:m0", 0x85: "m5",            # String background/text.
        0x86: "2:m0", 0x87: "m5",            # Active string background/text.
        0x8F: "m7",                           # Keyboard focus: dark blue.
        0x95: "2:m2", 0x96: "2:m0",          # Page/read-list background.
        0x400: "m6",                          # String cursor.
        0x401: "m6", 0x402: "m5",            # Marked string background/text.
    }


def write_zune_prefs(path: Path, merge=False) -> None:
    """Write a clean theme preset, or merge appearance into existing prefs.

    Merging preserves unrelated keys such as application/MCC preferences,
    keyboard bindings and saved positions. The theme preset itself is built
    from explicit settings and does not inherit foreign binary records.
    """
    settings = zune_theme_settings()
    encoded = {
        key: struct.pack(">I", value) if isinstance(value, int) else value.encode("ascii") + b"\0"
        for key, value in settings.items()
    }
    entries = b"".join(struct.pack(">II", key, len(value)) + value for key, value in encoded.items())
    chunks = []
    found = False
    if merge and path.exists():
        prefs = path.read_bytes()
        if prefs[:4] != b"FORM" or prefs[8:12] != b"PREF" or struct.unpack_from(">I", prefs, 4)[0] != len(prefs) - 8:
            raise ValueError(f"Unsupported Zune preferences file: {path}")
        offset = 12
        while offset + 8 <= len(prefs):
            chunk_id = prefs[offset:offset + 4]
            size = struct.unpack_from(">I", prefs, offset + 4)[0]
            data = prefs[offset + 8:offset + 8 + size]
            if len(data) != size:
                raise ValueError(f"Truncated preferences chunk: {path}")
            offset += 8 + size + (size & 1)
            if chunk_id == b"MUIC":
                kept = []
                pos = 0
                while pos + 8 <= len(data):
                    key, length = struct.unpack_from(">II", data, pos)
                    end = pos + 8 + length
                    if end > len(data):
                        raise ValueError(f"Truncated MUIC entry: {path}")
                    if key not in encoded:
                        kept.append(data[pos:end])
                    pos = end
                if pos != len(data):
                    raise ValueError(f"Invalid MUIC entries: {path}")
                data = b"".join(kept) + entries
                found = True
            chunks.append((chunk_id, data))
        if offset != len(prefs):
            raise ValueError(f"Invalid preferences chunk alignment: {path}")
    else:
        chunks.append((b"PRHD", bytes(6)))
    if not found:
        chunks.append((b"MUIC", entries))
    body = b"PREF" + b"".join(
        tag + struct.pack(">I", len(data)) + data + (b"\0" if len(data) & 1 else b"")
        for tag, data in chunks
    )
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(b"FORM" + struct.pack(">I", len(body)) + body)


def configure_zune_controls() -> None:
    make_choice_control("zune/Checkmark.mim", 17, "check", states=2)
    make_choice_control("zune/Radio.mim", 17, "radio", states=2)
    make_zune_action_control("zune/Cycle.mim", "cycle")
    make_zune_action_control("zune/PopUp.mim", "popup")
    make_zune_action_control("zune/PopFile.mim", "file")
    make_zune_action_control("zune/PopDrawer.mim", "drawer")
    make_zune_action_control("zune/ArrowUp.mim", "arrow_up")
    make_zune_action_control("zune/ArrowDown.mim", "arrow_down")
    make_zune_action_control("zune/ArrowLeft.mim", "arrow_left")
    make_zune_action_control("zune/ArrowRight.mim", "arrow_right")

    # Imageadjust's "External" page scans IMAGES:Zune/.  AROS prepends the
    # active theme's Images directory to IMAGES:, so place selectable copies
    # there as well as keeping the theme-local source copies above.
    external_dir = TARGET / "images/Zune/AROSModern"
    external_dir.mkdir(parents=True, exist_ok=True)
    for filename in ("Checkmark.mim", "Radio.mim", "Cycle.mim",
                     "PopUp.mim", "PopFile.mim", "PopDrawer.mim",
                     "ArrowUp.mim", "ArrowDown.mim", "ArrowLeft.mim",
                     "ArrowRight.mim"):
        shutil.copy2(TARGET / "zune" / filename, external_dir / filename)

    write_zune_prefs(TARGET / "Env-Archive/Zune/global.prefs")


def make_titlebars() -> None:
    c = Canvas(303, 50, scale=2)

    # The decorator fills the title bar and borders from one window-sized
    # gradient. Keep the atlas transparent so the gradient remains continuous
    # around the corners and down both sides.
    c.save(TARGET / "system/Titlebar/default")

    screen = Canvas(1600, 20, scale=1)
    screen.gradient(0, 0, 1600, 20, (232, 240, 247, 255), (201, 218, 232, 255))
    screen.rect(0, 19, 1600, 20, (126, 153, 176, 255))
    screen.save(TARGET / "system/STitlebar/default")


def make_borders() -> None:
    for name, top, bottom in (
        ("default", ACTIVE_TITLE_BOTTOM, (148, 176, 196, 255)),
        ("default_deactivated", INACTIVE_TITLE_BOTTOM, (170, 178, 187, 255)),
    ):
        c = Canvas(500, 200, scale=1)
        c.gradient(0, 0, 500, 200, top, bottom)
        c.rect(0, 0, 500, 1, (255, 255, 255, 180))
        c.save(TARGET / f"system/Borders/{name}")


def make_scrollbars() -> None:
    h = Canvas(296, 26, scale=2)
    v = Canvas(26, 296, scale=2)
    for state in range(2):
        y = state * 13
        bg = (218, 225, 233, 255) if state == 0 else (229, 233, 238, 255)
        h.rounded_rect(1, y + 2, 295, y + 11, 4, bg, (142, 157, 173, 255), 1)
        h.rect(7, y + 5, 289, y + 8, (239, 243, 247, 180))
        x = state * 13
        v.rounded_rect(x + 2, 1, x + 11, 295, 4, bg, (142, 157, 173, 255), 1)
        v.rect(x + 5, 7, x + 8, 289, (239, 243, 247, 180))
    h.save(TARGET / "system/Container/Horizontal")
    v.save(TARGET / "system/Container/Vertical")

    hk = Canvas(140, 39, scale=2)
    vk = Canvas(39, 140, scale=2)
    knob_colors = [(86, 144, 201, 255), (53, 111, 169, 255), (168, 181, 194, 255)]
    for state, color in enumerate(knob_colors):
        y = state * 13
        hk.rounded_rect(1, y + 2, 139, y + 11, 4, color, (49, 85, 121, 255), 1)
        hk.line(67, y + 5, 73, y + 5, (226, 240, 252, 230), 1)
        hk.line(67, y + 8, 73, y + 8, (226, 240, 252, 230), 1)
        x = state * 13
        vk.rounded_rect(x + 2, 1, x + 11, 139, 4, color, (49, 85, 121, 255), 1)
        vk.line(x + 5, 67, x + 5, 73, (226, 240, 252, 230), 1)
        vk.line(x + 8, 67, x + 8, 73, (226, 240, 252, 230), 1)
    hk.save(TARGET / "system/Knob/Horizontal")
    vk.save(TARGET / "system/Knob/Vertical")


def make_small_controls() -> None:
    for name in ("up", "down", "left", "right"):
        # The scrollbar track is 13 px across.  Keep arrow images odd-sized as
        # well, so both have the same pixel centre inside the 25 px border.
        make_window_gadget(f"system/Arrow{name}/default", 17, 17, name)
    for directory, name in (("Cycle", "cycle"), ("Popup", "popup")):
        make_window_gadget(f"system/{directory}/default", 17, 17, name)
    make_choice_control("system/Radio/default", 17, "radio")
    make_choice_control("system/Checkmark/default.png", 17, "check")
    make_choice_control("system/Checkmark/Default", 14, "check")
    # Share the close button's accent colours for both screen depth states.
    # SDepth itself has only two states.
    make_window_gadget("system/SDepth/Default", 24, 20, "title_depth", columns=2, title_button=True, accent_normal=True)


def toolbar_icon(name: str) -> Canvas:
    c = Canvas(20, 20)
    color = INK
    accent = BLUE
    if name in ("OK", "Use"):
        c.ellipse(2, 2, 18, 18, BLUE, None)
        c.line(6, 10, 9, 13, (255, 255, 255, 255), 1.8)
        c.line(9, 13, 15, 6, (255, 255, 255, 255), 1.8)
    elif name == "Cancel":
        c.ellipse(2, 2, 18, 18, (206, 84, 82, 255), None)
        c.line(7, 7, 13, 13, (255, 255, 255, 255), 1.7)
        c.line(13, 7, 7, 13, (255, 255, 255, 255), 1.7)
    elif name == "Save":
        c.rounded_rect(3, 2, 17, 18, 1.5, SURFACE, color, 1.2)
        c.rect(6, 3, 14, 8, accent)
        c.rounded_rect(6, 11, 14, 17, 1, (255, 255, 255, 255), color, 1)
    elif name == "Search":
        c.ellipse(3, 3, 13, 13, TRANSPARENT, color, 1.8)
        c.line(12, 12, 17, 17, color, 2)
    elif name == "Help":
        c.ellipse(2, 2, 18, 18, BLUE, None)
        c.line(8, 7, 10, 5.5, (255, 255, 255, 255), 1.6)
        c.line(10, 5.5, 13, 7, (255, 255, 255, 255), 1.6)
        c.line(13, 7, 10, 11, (255, 255, 255, 255), 1.6)
        c.ellipse(9, 14, 11, 16, (255, 255, 255, 255))
    elif name in ("Previous", "Next", "Below", "DirUp"):
        direction = {"Previous": "left", "Next": "right", "Below": "down", "DirUp": "up"}[name]
        symbol(c, direction, 0, 0, 20, 20, accent)
    elif name == "Revert":
        c.line(5, 9, 8, 5, accent, 1.8)
        c.line(8, 5, 13, 5, accent, 1.8)
        c.line(13, 5, 16, 9, accent, 1.8)
        c.line(16, 9, 15, 14, accent, 1.8)
        c.line(15, 14, 10, 16, accent, 1.8)
        c.polygon([(4, 9), (9, 8), (7, 13)], accent)
    elif name == "Test":
        c.line(7, 3, 13, 3, color, 1.3)
        c.line(8, 3, 8, 8, color, 1.3)
        c.line(12, 3, 12, 8, color, 1.3)
        c.polygon([(8, 8), (4, 17), (16, 17), (12, 8)], (103, 169, 219, 255))
        c.line(4, 17, 16, 17, color, 1.2)
    return c


def make_toolbar_icons() -> None:
    for name in ("Below", "Cancel", "DirUp", "Help", "Next", "OK", "Previous", "Revert", "Save", "Search", "Test", "Use"):
        toolbar_icon(name).save(TARGET / f"images/Gadgets/{name}")


def make_menu() -> None:
    bg = Canvas(71, 71, scale=3)
    # Keep one border at the actual edge of the nine-slice image. An inset
    # panel plus a translucent shadow produced a second vertical edge on the
    # right side of popup menus.
    bg.rect(0, 0, 71, 71, OUTLINE)
    bg.rect(1, 1, 70, 70, SURFACE_LOW)
    bg.rect(1, 1, 70, 2, SURFACE)
    bg.save(TARGET / "menu/Background/default")

    check = Canvas(15, 12)
    check.line(2, 6, 6, 10, BLUE, 2.2)
    check.line(6, 10, 13, 1.5, BLUE, 2.2)
    check.save(TARGET / "menu/Checkmark/default")

    submenu = Canvas(13, 12)
    submenu.polygon([(4, 2), (10, 6), (4, 10)], BLUE)
    submenu.save(TARGET / "menu/SubMenu/default")

    amiga = Canvas(20, 17)
    amiga.rounded_rect(1, 1, 19, 16, 3, (231, 237, 244, 255), OUTLINE, 1)
    amiga.line(6, 12, 9, 5, BLUE, 1.6)
    amiga.line(9, 5, 12, 12, BLUE, 1.6)
    amiga.line(7, 9, 11, 9, BLUE, 1.3)
    amiga.line(13.5, 5, 13.5, 12, INK, 1.3)
    amiga.save(TARGET / "menu/AmigaKey/default")

    menu_config = """TileTop = 15
TileRight = 13
TileBottom = 15
TileLeft = 6

InnerTop = 6
InnerRight = 12
InnerBottom = 11
InnerLeft = 6

HighlightTint = 0x806fa6dc
BackgroundTransparency = 0
BarUsesScreenTitle = Yes
"""
    (TARGET / "menu/config").write_text(menu_config, encoding="ascii")


def make_config() -> None:
    config = """/* ===================== AROS Modern theme ============================== */
CloseRight          = No
BaseColors          = 0x00bed3e6 0x00cfd4da

RightBorderGads     = 25
BottomBorderGads    = 25

ContainerTop        = 0    11
ContainerVertTile   = 12  272
ContainerBottom     = 284  12
ContainerLeft       = 0    11
ContainerHorTile    = 12  272
ContainerRight      = 284  12

KnobTop             = 0     4
KnobTileTop         = 4    54
KnobVertGripper     = 64   10
KnobTileBottom      = 75   52
KnobBottom          = 136   4
KnobLeft            = 0     4
KnobTileLeft        = 4    54
KnobHorGripper      = 64   10
KnobTileRight       = 75   52
KnobRight           = 136   4

UseGradients        = Yes
ActivatedGradient   = 0xd6e4f1 0xa0bcd0 0
DeactivatedGradient = 0xdce0e5 0xb5bec7 0
NoInactiveSelected  = No

SBarHeight          = 20
LogoOffset          = 0
TitleOffset         = 20
ScreenTitleOffsetY  = 0
ScreenTitlePaddingY = 7
SBarChildPre        = 1010   19
SBarChildFill       = 1030   24
SBarChildPost       = 1055   19
SBarGadPre          = 1542   42
SBarGadFill         = 1585    8
SBarGadPost         = 1594    5

FillTitleBar        = Yes
BarHeight           = 25
ScaleTitleGadgets   = No
WindowTitleOffsetY  = 0
WindowTitlePaddingY = 12
BarLayout           = Vertical
BarRounded          = No
BarMasking          = No
FrameStyle          = 2
ShadeValues         = 320 240 176

BarPre              =   0     5
BarPreGadget        =   0     5
BarLGadgetFill      =   7     8
BarJoinGB           =  15     2
BarLFill            =  15     8
BarJoinBT           =  15     2
BarTitleFill        =  15     8
BarJoinTB           =  76     8
BarRFill            =  84     8
BarJoinBG           = 210     8
BarRGadgetFill      = 255     8
BarPostGadget       = 295     8
BarPost             = 295     5

LeftBorder          = 5
RightBorder         = 5
BottomBorder        = 5
"""
    (TARGET / "system/Config").write_text(config, encoding="ascii")


def main() -> None:
    shutil.copytree(SOURCE, TARGET, dirs_exist_ok=True, ignore=shutil.ignore_patterns(".DS_Store"))
    for metadata_file in TARGET.rglob(".DS_Store"):
        metadata_file.unlink()
    make_titlebars()
    make_borders()
    make_scrollbars()
    make_window_gadget("system/Close/default", 26, 22, "title_close", title_button=True, accent_normal=True, square_title_button=True)
    make_window_gadget("system/Close/extra.png", 29, 25, "title_close", title_button=True, accent_normal=True, square_title_button=True)
    make_window_gadget("system/Depth/default", 26, 22, "title_depth", title_button=True, square_title_button=True)
    make_window_gadget("system/Zoom/default", 26, 22, "maximize", title_button=True, square_title_button=True)
    make_window_gadget("system/Iconify/default", 26, 22, "minimize", title_button=True, square_title_button=True)
    make_window_gadget("system/Size/default", 20, 20, "size")
    make_small_controls()
    configure_zune_controls()
    make_palette_prefs()
    make_font_prefs()
    make_toolbar_icons()
    make_menu()
    make_config()
    print(f"Generated {TARGET.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
