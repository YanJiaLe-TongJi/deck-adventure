"""Deterministic hand-directed diffuse maps for the hewn-stone arena modules."""

import itertools
import math
import random
import struct
import zlib


def rgb(value):
    return bytes.fromhex(value)


def material_atlas(colors, columns):
    """A horizontal strip keeps the material index stable when a backend flips V."""
    cell = 32
    height = 64
    canvas = Canvas(columns * cell, height, "25232b")
    wood = {"timber", "wood", "bark", "umber"}
    fabric = {"burgundy", "red", "teal", "indigo", "navy", "plum", "violet"}
    metals = {"iron", "silver", "steel", "brass", "copper", "gold"}
    rng = random.Random(5568)
    for index, (name, value) in enumerate(colors.items()):
        base = rgb(value)
        for y in range(height):
            for x in range(cell):
                grain = rng.uniform(-2.8, 2.8)
                if name in wood:
                    grain += 6 * math.sin(x * 0.96 + 1.1 * math.sin(y * 0.12)) + 2 * math.sin(
                        x * 2.26
                    )
                elif name in metals:
                    grain += 6 * math.sin(x * 0.45 + y * 0.14) + 5 * (x / cell)
                elif name in fabric:
                    grain += 3 * ((x + y) % 3 == 0) - 2 * ((x + 2 * y) % 4 == 0)
                else:
                    grain += 2.8 * math.sin(x * 0.17 + y * 0.2) + 2 * math.cos(y * 0.32 - x * 0.12)
                color = shade(base, round(grain))
                at = 3 * (y * canvas.w + index * cell + x)
                canvas.data[at : at + 3] = color
        if name in metals or name.startswith("roof_") or name in ("masonry", "sandstone"):
            for _ in range(7):
                x, y = index * cell + rng.uniform(4, 24), rng.uniform(8, height - 8)
                canvas.line(
                    (x, y), (x + rng.uniform(1, 5), y - rng.uniform(1, 4)), 1.1, shade(base, 13)
                )
    return canvas.png()


def shade(color, amount):
    return bytes(max(0, min(255, c + amount)) for c in color)


class Canvas:
    def __init__(self, width, height, background):
        self.w, self.h = width, height
        self.data = bytearray(rgb(background) * width * height)

    def polygon(self, points, color):
        low = max(0, math.floor(min(y for _, y in points)))
        high = min(self.h, math.ceil(max(y for _, y in points)))
        for y in range(low, high):
            sample = y + 0.5
            intersections = []
            for (x0, y0), (x1, y1) in zip(points, points[1:] + points[:1]):
                if min(y0, y1) <= sample < max(y0, y1):
                    intersections.append(x0 + (sample - y0) * (x1 - x0) / (y1 - y0))
            intersections.sort()
            for x0, x1 in zip(intersections[::2], intersections[1::2]):
                left, right = max(0, math.ceil(x0 - 0.5)), min(self.w, math.ceil(x1 - 0.5))
                if right > left:
                    at = (y * self.w + left) * 3
                    self.data[at : at + 3 * (right - left)] = color * (right - left)

    def line(self, a, b, width, color):
        x, y = a
        dx, dy = b[0] - x, b[1] - y
        d = math.hypot(dx, dy)
        if d == 0:
            return
        u, v = -dy / d * width / 2, dx / d * width / 2
        self.polygon(
            [(x + u, y + v), (b[0] + u, b[1] + v), (b[0] - u, b[1] - v), (x - u, y - v)], color
        )

    def ring(self, center, radius, width, color, sides=36):
        x, y = center
        points = [
            (
                x + radius * math.cos(i * math.tau / sides),
                y + radius * math.sin(i * math.tau / sides),
            )
            for i in range(sides)
        ]
        for a, b in zip(points, points[1:] + points[:1]):
            self.line(a, b, width, color)

    def png(self):
        def chunk(tag, data):
            return (
                struct.pack(">I", len(data))
                + tag
                + data
                + struct.pack(">I", zlib.crc32(tag + data))
            )

        stride = self.w * 3
        rows = b"".join(
            b"\x00" + self.data[y : y + stride] for y in range(0, len(self.data), stride)
        )
        return (
            b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">2I5B", self.w, self.h, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows, 9))
            + chunk(b"IEND", b"")
        )


def scatter(c, rng, center, radius, count, base):
    cx, cy = center
    for _ in range(count):
        x = cx + radius * rng.uniform(-1, 1)
        y = cy + radius * rng.uniform(-0.45, 0.45)
        size = rng.uniform(1.5, 4.8)
        c.polygon(
            [(x - size, y), (x + size * 0.25, y - size * 0.65), (x + size, y), (x, y + size * 0.6)],
            shade(base, rng.randint(-6, 5)),
        )


def masonry(c, rng, columns, rows, palette):
    span_x, span_y = c.w / columns, c.h / rows
    for row in range(rows):
        y0, y1 = row * span_y, (row + 1) * span_y
        offset = 0.5 if row % 2 else 0
        bounds = [
            (j - offset) * span_x + (rng.uniform(-0.10, 0.10) * span_x if 0 < j < columns else 0)
            for j in range(-1, columns + 3)
        ]
        for x0, x1 in itertools.pairwise(bounds):
            if x1 < 0 or x0 >= c.w:
                continue
            margin = 1.0
            chip = rng.uniform(0.035, 0.12) * span_y
            top = y0 + 1.0
            bottom = y1 - 1.3
            x0 += margin
            x1 -= margin
            p = [
                (x0 + chip, top),
                (x1 - chip * 0.7, top + 0.5),
                (x1, top + chip * 0.65),
                (x1, bottom - chip),
                (x1 - chip * 1.15, bottom),
                (x0 + chip * 0.8, bottom - 0.2),
                (x0, bottom - chip),
                (x0, top + chip),
            ]
            stone = shade(rgb(rng.choice(palette)), rng.randint(-3, 3))
            c.polygon(p, stone)
            c.line(p[0], p[1], 1.7, shade(stone, 9))
            c.line(p[1], p[2], 1.4, shade(stone, 8))
            c.line(p[4], p[5], 2.0, shade(stone, -11))
            if rng.random() < 0.51:
                a = (x0 + span_x * rng.uniform(0.1, 0.87), y1 - 2)
                mid = (a[0] - rng.uniform(-6, 9), a[1] - rng.uniform(5, 14))
                c.line(a, mid, 1.25, shade(stone, -16))
                c.line(mid, (mid[0] + 5, mid[1] - 4), 1.0, shade(stone, -13))
            for _ in range(7):
                x, y = rng.uniform(x0, x1), rng.uniform(top, bottom)
                c.line(
                    (x, y), (x + rng.uniform(1, 4), y - 0.5), 0.8, shade(stone, rng.choice((-5, 5)))
                )
            if rng.random() < 0.23:
                scatter(c, rng, (x0 + 4, bottom), 6.5, 8, rgb("435345"))


def inlay(c, x, y, radius, intensity):
    rim = shade(rgb("927953"), intensity)
    pale = shade(rgb("a88c62"), intensity)
    c.ring((x, y), radius, 3, rim, 8)
    c.ring((x, y), radius * 0.86, 1.8, pale, 40)
    for i in range(8):
        a = i * math.tau / 8
        dx, dy = math.cos(a), math.sin(a)

        def point(u, v, axis_x=dx, axis_y=dy):
            return (x + axis_x * u - axis_y * v, y + axis_y * u + axis_x * v)

        wide = radius * (0.09 if i % 2 == 0 else 0.04)
        c.polygon(
            [
                point(radius * 0.12, 0),
                point(radius * 0.33, wide),
                point(radius * (0.74 if i % 2 == 0 else 0.57), 0),
                point(radius * 0.33, -wide),
            ],
            rim,
        )
        c.line(point(radius * 0.94, -2), point(radius * 1.05, -2), 2, pale)
    c.ring((x, y), radius * 0.105, 2, pale, 4)


def boss_mosaic():
    width, height = 1024, 512
    c = Canvas(width, height, "292f3d")
    palette = ("4a515f", "515867", "505968", "545866", "4c5460")
    masonry(c, random.Random(1461), 14, 8, palette)
    for inset in (8, 17):
        x0, y0, x1, y1 = inset, inset, width - inset, height - inset
        d = 19 if inset == 8 else 16
        points = [
            (x0 + d, y0),
            (x1 - d, y0),
            (x1, y0 + d),
            (x1, y1 - d),
            (x1 - d, y1),
            (x0 + d, y1),
            (x0, y1 - d),
            (x0, y0 + d),
        ]
        for a, b in zip(points, points[1:] + points[:1]):
            c.line(a, b, 3 if inset == 8 else 1.5, rgb("736457" if inset == 8 else "a48a62"))
    inlay(c, width / 2, height / 2, 155, 0)
    for x in (109, width - 109):
        inlay(c, x, height * 0.5, 32, -9)
    return c.png()
